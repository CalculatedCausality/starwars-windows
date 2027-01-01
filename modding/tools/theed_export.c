/* Feed the original plaza authoring calls to the LVL block encoder. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#define _stricmp strcasecmp
#include "../../native/levels.h"
typedef struct {float x,y,z;} Vec;
static void riverQuad(int tile,Vec a,Vec b,Vec c,Vec d,unsigned top,unsigned bottom){
    printf("%d %u %u",tile,top,bottom);
    Vec p[]={a,b,c,d};
    for(int i=0;i<4;i++)printf(" %.9g %.9g %.9g",p[i].x,p[i].y,p[i].z);
    puts("");
}
#define THEED_EXPORT
#include "../../native/crossing/gardens.h"
#include "../../native/theed_scenery.h"
int main(int argc,char **argv){
    if(argc==4)return !tankInside(tankGround(riverLevelId),atoi(argv[1]),atoi(argv[2]),
                                   tankClearance(atoi(argv[3])));
    theedSquare();
    for(unsigned i=0;i<sizeof antiCover/sizeof *antiCover;i++){
        const float *p=antiCover[i];
        printf("cover %g %g %g %g %g\n",p[0],p[1],p[2],p[3],p[4]);
    }
    return ferror(stdout);
}
