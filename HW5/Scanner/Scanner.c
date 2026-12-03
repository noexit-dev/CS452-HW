//kernel libraries
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>

//user libraries
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Scanner.h"

typedef struct {
  dev_t devno; //device number and other id info
  struct cdev cdev;
  char *delim; //default separators for every open
} ScannerDevice;			/* per-init() data */

typedef struct {
  char* delim; //init data gets copied here for every instance unless overridden
  char* data;
  int pos;
  int EOT;
  int EOD;
} Scanner;				    /* per-open() data */

int WR = 1; //defaults to write data to scanner

static ScannerDevice device;

//create an instance of the scanner
static int open(struct inode *inode, struct file *filp){
  Scanner * scanner = (Scanner *)kmalloc(sizeof(*Scanner), GFP_KERNEL);
  if (!scanner) {
    printk(KERN_ERR "%s: kmalloc() failed\n",DEVNAME);
    return -ENOMEM;
  }

  //TODO: figure out kmalloc here
  scanner->delim = ", "; //inits default delims
  scanner->data = NULL;
  scanner->pos = 0;
  scanner->EOT = 0;
  scanner->EOD = 0;
  return scanner;
}

int close(Scanner * scanner){
  free(scanner);
  return 0;
}

//returns number of chars scanned
//a return value of 0 indicates "end of token"
//a return value of -1 indicates "end of data" EOT
//use string length to find "end of data"      EOD
//buff is the ptr to the buffer
//size is the size of the data
ssize_t read(Scanner * scanner, void * buff, int size){
  
  ssize_t retval = 0; //keeps track of size of token, EOT, EOD

  while (scanner->pos < size) {
    //while current char is not equal to any of the delims
    for (int i = 0; i < strlen(scanner->delim); i++){
      if (scanner->data[scanner->pos] == scanner->delim[i]){

        if (scanner->EOT != 1){ //reached EOT but has not been scanned
          scanner->EOT = 1;
          return retval; //return token value

        } else { //reached EOT and will be scanned
          scanner->EOT = 0;
          scanner->pos++;
          return retval; //return 0 for EOT
        }
      }
    }

    scanner->pos++;
    retval++;
  }

  if (scanner->EOT != 1){ //reached EOT and EOD = handle EOT first
    scanner-> EOT = 1;
    return retval;
  } else { //handle empty and EOD
    if (scanner->EOD != 1){ //empty space
      scanner->EOD = 1;
      return retval;
    } else { //EOD
      retval = -1;
      return retval;
    }
  }
}

//writes delims or data for scanner
//buff is ptr to the buffer
//size is the size of the data for scanner or delims
int write(Scanner * scanner, void * buff, int size){
  //reads ioctl value to determine write location
  //write data into scanner

  if (WR == 1) {
    scanner->data = (char *)buff;
  } else {
    scanner->delim = (char *)buff;
  }
  return 0;
}

//either has write() write the seperator chars or write the data into the scanner 
long ioctl(int request){
  //toggles write location based on request
  if (request == 0){
    WR = 0;
  } else {
    WR = 1;
  }
  return 0;
}

static struct file_operations ops={
  .open=open,
  .release=release,
  .read=read,
  .unlocked_ioctl=ioctl,
  .owner=THIS_MODULE
};

static int __init my_init(void) {
  const char *s="Hello world!\n";
  int err;
  device.s=(char *)kmalloc(strlen(s)+1,GFP_KERNEL);
  if (!device.s) {
    printk(KERN_ERR "%s: kmalloc() failed\n",DEVNAME);
    return -ENOMEM;
  }
  strcpy(device.s,s);
  err=alloc_chrdev_region(&device.devno,0,1,DEVNAME);
  if (err<0) {
    printk(KERN_ERR "%s: alloc_chrdev_region() failed\n",DEVNAME);
    kfree(device.s);
    return err;
  }
  cdev_init(&device.cdev,&ops);
  device.cdev.owner=THIS_MODULE;
  err=cdev_add(&device.cdev,device.devno,1);
  if (err) {
    printk(KERN_ERR "%s: cdev_add() failed\n",DEVNAME);
    unregister_chrdev_region(device.devno,1);
    kfree(device.s);
    return err;
  }
  printk(KERN_INFO "%s: init\n",DEVNAME);
  return 0;
}

static void __exit my_exit(void) {
  cdev_del(&device.cdev);
  unregister_chrdev_region(device.devno,1);
  kfree(device.s);
  printk(KERN_INFO "%s: exit\n",DEVNAME);
}