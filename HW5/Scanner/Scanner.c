//kernel libraries
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/limits.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("BSU CS 452 HW5");
MODULE_AUTHOR("<ryleehilde@u.boisestate.edu>");

typedef struct {
  dev_t devno;
  struct cdev cdev;
  char *delim;
  size_t delim_len;
} ScannerDevice;

typedef struct {
  char *delim;
  size_t delim_len;
  char *data;
  size_t data_len;
  size_t pos;
  int EOT;
  int EOD;
  int WR;
} Scanner;

static ScannerDevice device;

/**
 * @brief opens new scanner instance
 * 
 * @param inode - inode struct
 * @param filp - file ptr
 * @return int - 0 on success, other flag on error
 */
static int open(struct inode *inode, struct file *filp) {
  Scanner *scanner = kmalloc(sizeof(*scanner), GFP_KERNEL);
  if (!scanner) {
    printk(KERN_ERR "%s: kmalloc() failed\n", DEVNAME);
    return -ENOMEM;
  }

  scanner->delim = (char *)kmalloc(device.delim_len+1, GFP_KERNEL);
  if (!scanner->delim) {
    printk(KERN_ERR "%s: kmalloc() failed\n", DEVNAME);
    kfree(scanner);
    return -ENOMEM;
  }

  memcpy(scanner->delim, device.delim, device.delim_len+1);
  scanner->delim_len = device.delim_len;  
  scanner->data = NULL; 
  scanner->data_len = 0;
  scanner->pos = 0;
  scanner->EOT = 0;
  scanner->EOD = 0; 
  scanner->WR = 1;
  filp->private_data = scanner;
  return 0;
}

/**
 * @brief frees scanner instance
 * 
 * @param inode - inode struct
 * @param filp - file ptr
 * @return int - 0 on success
 */
static int release(struct inode *inode, struct file *filp) {
  Scanner *scanner = filp->private_data;
  kfree(scanner->delim);
  kfree(scanner->data);
  kfree(scanner);
  return 0;
}

/**
 * @brief reads next token of data from scanner instance and return size of token, EOT, or EOD
 * 
 * @param filp - file ptr
 * @param buf - buffer pointer
 * @param count - size of data in buffer
 * @param f_pos - file postion offset
 * @return ssize_t - size of token, EOT/empty string (0), or EOD
 */
static ssize_t read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos) {
  Scanner *scanner = filp->private_data;
  size_t start = scanner->pos; //calculates starting offset
  size_t copied = 0; 
  size_t i;

  if (!count)
    return 0;

  while (scanner->pos < scanner->data_len && copied < count) {
    char c = scanner->data[scanner->pos];

    for (i = 0;i < scanner->delim_len; i++) { //compares char to see if matching delim
      if (c == scanner->delim[i])
        break;
    }

    if (i < scanner->delim_len) { //delim reached
      if (!scanner->EOT) { //delim gets eaten
        scanner->EOT = 1;
        break;
      }
      scanner->EOT = 0; //delim eaten
      scanner->pos++;
      return 0;
    }

    scanner->pos++;
    copied++;
  }

  if (scanner->pos >= scanner->data_len) {
    if (!scanner->EOT) { //delim gets eaten
      scanner->EOT = 1;
    } else if (!scanner->EOD) { //end of data gets checked
      scanner->EOD = 1;
      copied = 0;
    } else { //end of data "eaten"
      return -1;
    }
  }

  if (copied>0 && copy_to_user(buf,scanner->data+start,copied)) //copies data through buffer to user
    return -EFAULT;

  *f_pos += copied; //remembers file position for scanner
  return copied; //returns size of token if not a EOT or EOD
}

/**
 * @brief writes data to or set delimiters to the scanner instance
 * 
 * @param filp - file ptr
 * @param buf - buffer pointer
 * @param count - size of data in buffer
 * @param f_pos - file position offset
 * @return ssize_t - 0 on success, other flag on error
 */
static ssize_t write(struct file *filp, const char __user *buf, size_t count, loff_t *f_pos) {
  Scanner *scanner = filp->private_data;
  char *new_data;

  new_data = kmalloc(count+1, GFP_KERNEL); //allocate space for user data
  if (!new_data)
    return -ENOMEM;

  if (count && copy_from_user(new_data, buf, count)) { //copy user data from buffer to new_data
    kfree(new_data);
    return -EFAULT;
  }

  if (scanner->WR == 1) { //write data to scanner and set flags
    kfree(scanner->data);
    scanner->data = new_data;
    scanner->data_len = count;
    scanner->pos = 0;
    scanner->EOT = 0;
    scanner->EOD = 0;
  } else { //write delims to scanner and set write flag back to 1
    scanner->WR = 1;
    kfree(scanner->delim);
    if (count) {
      scanner->delim = new_data;
      scanner->delim_len = count;
    } 

  }

  *f_pos += count;
  return count;
}

/**
 * @brief i/o control for the scanner instance. The specific feature for the scanner are to set the WR flag
 * 
 * @param filp - file ptr
 * @param cmd - command
 * @param arg - arguments
 * @return long - 0 on success, other flag on error
 */
static long ioctl(struct file *filp, unsigned int cmd, unsigned long arg) {
  Scanner *scanner = filp->private_data;

  switch (cmd) {
  case 0:
    scanner->WR = 0;
    break;
  case 1:
    scanner->WR = 1;
    break;
  default:
    return -EINVAL;
  }
  return 0;
}

static struct file_operations ops={
  .open = open,
  .release = release,
  .read = read,
  .write = write,
  .unlocked_ioctl = ioctl,
  .owner = THIS_MODULE
};

/**
 * @brief specifies initialization procedure for the Scanner driver including default delimiters
 * 
 * @return int - 0 on success, other flag on error
 */
static int __init scanner_init(void) {
  const char *default_delim = " \n,";
  int err;

  device.delim_len = strlen(default_delim);
  device.delim = kmalloc(device.delim_len+1,GFP_KERNEL);
  if (!device.delim)
    return -ENOMEM;
  memcpy(device.delim, default_delim,device.delim_len+1);

  err = alloc_chrdev_region(&device.devno, 0, 1, DEVNAME);
  if (err<0) {
    printk(KERN_ERR "%s: alloc_chrdev_region() failed\n", DEVNAME);
    kfree(device.delim);
    return err;
  }

  cdev_init(&device.cdev,&ops);
  device.cdev.owner = THIS_MODULE;
  err=cdev_add(&device.cdev,device.devno, 1);
  if (err) {
    printk(KERN_ERR "%s: cdev_add() failed\n", DEVNAME);
    unregister_chrdev_region(device.devno, 1);
    kfree(device.delim);
    return err;
  }

  printk(KERN_INFO "%s: init\n", DEVNAME);
  return 0;
}

/**
 * @brief specifies exit procedure for Scanner driver
 */
static void __exit scanner_exit(void) {
  cdev_del(&device.cdev);
  unregister_chrdev_region(device.devno, 1);
  kfree(device.delim);
  printk(KERN_INFO "%s: exit\n", DEVNAME);
}

module_init(scanner_init);
module_exit(scanner_exit);