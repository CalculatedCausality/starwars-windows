// Both previous callers use atan2f on the same float arguments. Substitute
// every possible binary32 result, comparing the exact bits entering lroundf.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
typedef union {float f;uint32_t bits;} Sample;
static Sample angle,scaled;
#define atan2f(y,x) (angle.f)
#define lroundf(value) (scaled.f=(value),0L)
#include "heading.h"

int main(void){
    volatile float tank=651.8986469f,squad=651.89865f;
    float a=tank,b=squad;
    do{
        floatHeading(0,0);
        Sample left={.f=a*angle.f},right={.f=angle.f*b};
        if(left.bits!=scaled.bits || right.bits!=scaled.bits)return 1;
    }while(++angle.bits);
    puts("All 2^32 atan2f result patterns give identical lroundf inputs");
}
