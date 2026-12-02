#ifndef SCANNER_H
#define SCANNER_H


typedef struct {
    char* delim;
    char* data;
    int pos;
    int EOT;
    int EOD;
} Scanner;

//create an instance of the scanner
Scanner * open();

int close(Scanner * scanner);

ssize_t read(Scanner * scanner, void * buff, int size);

int write(Scanner * scanner, void * buff, int size);

long ioctl(int request);



#endif 
