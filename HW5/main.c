#include <stdio.h>
#include <stdlib.h>
#include "Scanner.h"

int main(){

Scanner * scan = open();    
char buff[] = "Hello World";

write(scan, buff, 11);

ssize_t tok1 = read(scan, buff, 11);
ssize_t tok2 = read(scan, buff, 11);
ssize_t tok3 = read(scan, buff, 11);
ssize_t tok4 = read(scan, buff, 11);
ssize_t tok5 = read(scan, buff, 11);

printf("Results:\n");
printf("%zd\n", tok1);
printf("%zd\n", tok2);
printf("%zd\n", tok3);
printf("%zd\n", tok4);
printf("%zd\n", tok5);

close(scan);

}