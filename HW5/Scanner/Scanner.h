#ifndef SCANNER_H
#define SCANNER_H

int WRITE = 1; //defaults to write data to scanner

typedef struct {
    char* delim;
    char* data;
    int pos;
    int EOT;
} Scanner;

// typedef struct {
//     int* fd;
//     char* s;
// } File;

//create an instance of the scanner
static Scanner * open(char * delim);

static int close(Scanner * scanner);

static ssize_t read(Scanner * scanner);

static int write(Scanner * scanner);

static long ioctl();



#endif 
