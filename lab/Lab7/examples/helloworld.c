#include <stdio.h>
#include <string.h>
#include "qprintf.h"
#include "tceops.h"


const int WA[10] = {0,1,2,3,4,5,6,7,8,9};

int main() {
#ifdef HOST_RUN
    printf("Hello TTA World!\n");
    FILE *wr_ptr = fopen("host_out.bin", "wb"); // dummy file
    fclose(wr_ptr);
#else
    // print a string
    printfs("Hello CGRA World!");
#endif    
    
    int a = 8;
    int b = 10;

    // print some digits
    printfd(WA[7]);
    return 0;
}
