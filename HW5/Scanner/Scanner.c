#include <stdio.h>
#include <string.h>
#include "Scanner.h"

//create an instance of the scanner
static Scanner * open(char * delim){
  Scanner * scanner = malloc(sizeof(Scanner*));
  scanner->delim = ", "; //inits default delims
  scanner->data = NULL;
  scanner->pos = 0;
  scanner->EOT = 0;
  return scanner;
}

static int close(Scanner * scanner){
  free(scanner);
}

//returns number of chars scanned
//a return value of 0 indicates "end of token"
//a return value of -1 indicates "end of data" EOT
//use string length to find "end of data"      EOD
//buff is the ptr to the buffer
//size is the size of the data
static ssize_t read(Scanner * scanner, void * buff, int size){
  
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

  retval = -1;
  return retval; //return EOD 
}

//writes delims or data for scanner
//buff is ptr to the buffer
//size is the size of the data for scanner or delims
static int write(Scanner * scanner, void * buff, int size){
  //reads ioctl value to determine write location
  //write data into scanner

  if (WRITE == 1) {
    scanner->data = (char *)buff;
  } else {
    scanner->delim = (char *)buff;
  }
}

//either has write() write the seperator chars or write the data into the scanner 
static long ioctl(int request){
  //toggles write location based on request
  if (request == 0){
    WRITE = 0;
  } else {
    WRITE = 1;
  }
}
