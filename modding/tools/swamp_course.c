#include <stdio.h>
#include <math.h>
#define SWAMP_COURSE_ONLY
#include "../../native/swamp_scenery.h"

int main(void){
    for(unsigned i=0;i<sizeof swampTrees/sizeof *swampTrees;i++){
        const float *t=swampTrees[i];
        printf("tree %ld %ld %ld\n",lroundf(t[0]*128),lroundf(t[1]*128),lroundf(t[2]*128));
    }
    for(unsigned i=0;i<sizeof swampPatrol/sizeof *swampPatrol;i++){
        float y=swampPatrol[i][1],x=swampCentre(y)+swampPatrol[i][0];
        printf("scout %ld %ld %ld\n",lroundf(x*128),lroundf(y*128),lroundf(swampWidth(y)*128));
    }
    return ferror(stdout);
}
