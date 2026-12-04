#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <unistd.h>

#define DEVICE "/dev/Scanner"
#define BUFFER_SIZE 128
#define MAX_READS 256

static int tests_run;
static int tests_failed;

static void check(int condition, const char *name, const char *detail) {
  tests_run++;
  if (condition) {
    printf("PASS: %s\n", name);
  } else {
    tests_failed++;
    printf("FAIL: %s", name);
    if (detail && *detail)
      printf(" (%s)", detail);
    putchar('\n');
  }
}

static int open_scanner(void) {
  int fd = open(DEVICE, O_RDWR);
  if (fd < 0)
    perror("open(" DEVICE ")");
  return fd;
}

static int write_exact(int fd, const char *data, size_t len) {
  ssize_t result = write(fd, data, len);
  if (result < 0)
    perror("write");
  return result == (ssize_t)len;
}

static int set_delimiters(int fd, const char *delimiters) {
  if (ioctl(fd, 0, 0) < 0) {
    perror("ioctl(0)");
    return 0;
  }
  if (!write_exact(fd, delimiters, strlen(delimiters)))
    return 0;
  return 1;
}

static int set_data(int fd, const char *data) {
  return write_exact(fd, data, strlen(data));
}

/*
 * Read until the device reports end of data.  Positive reads are returned as
 * chunks; zero reads represent end-of-token/end-of-data protocol signals.
 */
static ssize_t read_all(int fd, char chunks[][BUFFER_SIZE], size_t *chunk_count,
                        size_t *zero_count, size_t read_size) {
  char buf[BUFFER_SIZE];
  ssize_t result;
  size_t reads = 0;

  *chunk_count = 0;
  *zero_count = 0;
  for (;;) {
    result = read(fd, buf, read_size < BUFFER_SIZE ? read_size : BUFFER_SIZE);
    reads++;
    if (result < 0)
      break;
    if (result == 0) {
      (*zero_count)++;
    } else {
      if (*chunk_count >= MAX_READS)
        return -1;
      if ((size_t)result >= BUFFER_SIZE)
        return -1;
      memcpy(chunks[*chunk_count], buf, (size_t)result);
      chunks[*chunk_count][result] = '\0';
      (*chunk_count)++;
    }
    if (reads >= MAX_READS)
      return -1;
  }
  return (ssize_t)reads;
}

static int chunks_equal(char chunks[][BUFFER_SIZE], size_t count,
                        const char *const expected[], size_t expected_count) {
  size_t i;
  if (count != expected_count)
    return 0;
  for (i = 0; i < count; i++) {
    if (strcmp(chunks[i], expected[i]) != 0)
      return 0;
  }
  return 1;
}

static int chunks_join(char chunks[][BUFFER_SIZE], size_t count,
                       char *joined, size_t joined_size) {
  size_t i;
  size_t used = 0;

  joined[0] = '\0';
  for (i = 0; i < count; i++) {
    size_t len = strlen(chunks[i]);
    if (used + len + 1 > joined_size)
      return 0;
    memcpy(joined + used, chunks[i], len);
    used += len;
  }
  joined[used] = '\0';
  return 1;
}

static void test_default_delimiters(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *expected[] = {"alpha", "beta", "gamma", "omega"};
  char detail[128];

  check(set_data(fd, "alpha beta,gamma\nomega"),
        "default delimiters: write data", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "default delimiters: read completes", "read loop limit reached");
  check(chunks_equal(chunks, count, expected, 4),
        "default delimiters: whitespace and comma cases",
        count == 4 ? "unexpected token text" : "unexpected token count");

  snprintf(detail, sizeof(detail), "chunk_count=%zu", count);
  check(count == 4, "default delimiters: four tokens", detail);
}

static void test_single_custom_delimiter(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *expected[] = {"red", "blue", "green"};

  check(set_delimiters(fd, "|"),
        "single delimiter: set WR=0 and write separators", "");
  check(set_data(fd, "red|blue|green"),
        "single delimiter: switch to data mode and write", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "single delimiter: read completes", "");
  check(chunks_equal(chunks, count, expected, 3),
        "single delimiter: split data", "unexpected tokens");
}

static void test_multiple_custom_delimiters(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *expected[] = {"one", "two", "three four"};

  check(set_delimiters(fd, ",;"),
        "multiple delimiters: write delimiter set", "");
  check(set_data(fd, "one,two;three four"),
        "multiple delimiters: write data", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "multiple delimiters: read completes", "");
  check(chunks_equal(chunks, count, expected, 3),
        "multiple delimiters: comma and semicolon cases",
        "unexpected tokens");
}

static void test_leading_trailing_and_empty_tokens(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *expected[] = {"middle"};

  check(set_delimiters(fd, "|"),
        "edge delimiters: set delimiter", "");
  check(set_data(fd, "||middle||"),
        "edge delimiters: write leading/consecutive/trailing case", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "edge delimiters: read completes", "");
  check(chunks_equal(chunks, count, expected, 1),
        "edge delimiters: ignore empty and repeated separators",
        "unexpected non-empty tokens");

  check(set_data(fd, ""), "empty data: write zero bytes", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "empty data: read completes", "");
  check(count == 0,
        "empty data: produce no token", "expected zero positive-length reads");
}

static void test_no_matching_delimiter(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *expected[] = {"unchanged text"};

  check(set_delimiters(fd, ":"), "no match: set colon delimiter", "");
  check(set_data(fd, "unchanged text"), "no match: write data", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "no match: read completes", "");
  check(chunks_equal(chunks, count, expected, 1),
        "no match: entire string remains one token", "unexpected chunks");
}

static void test_small_read_buffers(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  char joined[128];
  size_t count, zero_count;

  check(set_delimiters(fd, "|"), "small reads: set delimiter", "");
  check(set_data(fd, "abcdefgh|ij"), "small reads: write data", "");
  check(read_all(fd, chunks, &count, &zero_count, 3) >= 0,
        "small reads: read completes", "");
  check(chunks_join(chunks, count, joined, sizeof(joined)),
        "small reads: collect all chunks", "chunk overflow");
  check(strcmp(joined, "abcdefghij") == 0,
        "small reads: preserve data across short reads",
        joined);
}

static void test_data_reset_on_rewrite(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;
  const char *first[] = {"old"};
  const char *second[] = {"new", "value"};

  check(set_delimiters(fd, " "), "rewrite: set delimiter", "");
  check(set_data(fd, "old"), "rewrite: write first data", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "rewrite: drain first data", "");
  check(chunks_equal(chunks, count, first, 1),
        "rewrite: first data is correct", "");

  check(set_data(fd, "new value"), "rewrite: replace with second data", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "rewrite: drain second data", "");
  check(chunks_equal(chunks, count, second, 2),
        "rewrite: old data is cleared and flags reset", "unexpected chunks");
}

static void test_wr_ioctl_and_invalid_command(int fd) {
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;

  check(ioctl(fd, 1, 0) == 0, "WR ioctl: ioctl(1) enables data mode", "");
  check(set_data(fd, "data mode"), "WR ioctl: write in explicit data mode", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "WR ioctl: read explicit data mode", "");

  check(ioctl(fd, 0, 0) == 0, "WR ioctl: ioctl(0) enables delimiter mode", "");
  check(write_exact(fd, "#", 1), "WR ioctl: delimiter write succeeds", "");
  check(set_data(fd, "left#right"),
        "WR ioctl: data write automatically resets WR to data mode", "");
  check(read_all(fd, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "WR ioctl: read data after automatic WR reset", "");

  if (ioctl(fd, 99, 0) < 0)
    check(errno == EINVAL, "WR ioctl: invalid command returns EINVAL", strerror(errno));
  else
    check(0, "WR ioctl: invalid command returns EINVAL", "ioctl unexpectedly succeeded");
}

static void test_open_instances_are_independent(void) {
  int fd1 = open_scanner();
  int fd2;
  char chunks[MAX_READS][BUFFER_SIZE];
  size_t count, zero_count;

  if (fd1 < 0) {
    check(0, "instances: open first scanner", "device unavailable");
    return;
  }
  fd2 = open_scanner();
  if (fd2 < 0) {
    close(fd1);
    check(0, "instances: open second scanner", "device unavailable");
    return;
  }

  check(set_delimiters(fd1, "|"), "instances: configure first delimiter", "");
  check(set_data(fd1, "a|b"), "instances: write first data", "");
  check(set_data(fd2, "c d"), "instances: write default-delimiter data to second", "");

  check(read_all(fd1, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "instances: read first scanner", "");
  {
    const char *expected1[] = {"a", "b"};
    check(chunks_equal(chunks, count, expected1, 2),
          "instances: first scanner retains custom delimiter", "unexpected chunks");
  }

  check(read_all(fd2, chunks, &count, &zero_count, BUFFER_SIZE) >= 0,
        "instances: read second scanner", "");
  {
    const char *expected2[] = {"c", "d"};
    check(chunks_equal(chunks, count, expected2, 2),
          "instances: second scanner retains default delimiters", "unexpected chunks");
  }

  close(fd1);
  close(fd2);
}

int main(void) {
  int fd = open_scanner();

  if (fd < 0)
    return 1;

  test_default_delimiters(fd);
  test_single_custom_delimiter(fd);
  test_multiple_custom_delimiters(fd);
  test_leading_trailing_and_empty_tokens(fd);
  test_no_matching_delimiter(fd);
  test_small_read_buffers(fd);
  test_data_reset_on_rewrite(fd);
  test_wr_ioctl_and_invalid_command(fd);
  close(fd);

  test_open_instances_are_independent();

  printf("\n%d tests run, %d failed\n", tests_run, tests_failed);
  return tests_failed ? 1 : 0;
}
