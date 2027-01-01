/* Compiled by editor_storage.test.mjs with the web loader and saver. */
#include <assert.h>
#include <strings.h>
#define _stricmp strcasecmp
#define MAX_PATH 512
#include "../native/editor/records.h"
#include "../native/editor/steps.h"
#include "../native/editor/raster.h"
#include "../native/levels.h"
typedef struct {const char *name,*art,*source;int original;} EdFiles;
typedef struct {unsigned char *data;unsigned size;} EdTextures;
typedef int WebScene;
static uint8_t *gameResource(const char *path,size_t limit,size_t *size){
    FILE *f=fopen(path,"rb");
    if(!f)perror(path);
    assert(f && !fseek(f,0,SEEK_END));
    *size=ftell(f);
    assert(*size<=limit);
    rewind(f);
    uint8_t *p=malloc(*size+1);
    assert(p && fread(p,1,*size,f)==*size);
    p[*size]=0;fclose(f);
    return p;
}
#include "../native/editor/source.h"
#include "../native/editor/tripod_files.h"
static uint8_t *level,*mission;
static size_t bytes,length;
static int revision,damage,expectedBase,conflicts;
static const char *expectedName;
static FILE *asset(const char *path,const char *mode){
    if(!strcmp(path,"/tpm-copy.LVL"))return fmemopen(level,bytes,mode);
    if(!strcmp(path,"/tpm-copy.MIS"))return fmemopen(mission,length,mode);
    return fopen(path,mode);
}
static int mapStore(const char *name,int base,unsigned source,unsigned mis,int rev,
                    const uint8_t *lvl,int n,const char *text,int len,unsigned lh,unsigned mh,uint32_t *out){
    assert(base==expectedBase && !strcmp(name,expectedName));
    assert(source==edCheck(level,bytes) && mis==edCheck(mission,length));
    if(!lvl){out[0]=source^damage;out[1]=mis;return revision;}
    if(rev!=revision){conflicts++;return -2;}
    assert(n==bytes && len==length && lh==source && mh==mis);
    assert(!memcmp(lvl,level,n) && !memcmp(text,mission,len));
    return ++revision;
}
#define fopen asset
/* production */
static void release(WebMap *m){
    edAtlasFree(&m->atlas);
    edDocumentFree(&m->doc);
}
int main(void){
    assert(campaignCount+customCount==17);
    for(int i=0;i<17;i++){
        int base=i<campaignCount;
        const char *name=mapNameAt(i);
        expectedBase=base;
        expectedName=base?campaignLevels[i]:customLevels[customIdAt(i-campaignCount)];
        char path[128],error[160]={0};
        snprintf(path,sizeof path,"modding/%s/%s.LVL",base?"extracted":"built",name);
        level=gameResource(path,ED_MAX_LEVEL,&bytes);
        length=0;
        if(base)mission=calloc(1,1);
        else{
            snprintf(path,sizeof path,"modding/built/%s.MIS",customLevelName(customMapId(customLevelId(name))));
            mission=gameResource(path,ED_MAX_MIS,&length);
        }
        revision=damage=0;
        for(int j=0;j<2;j++){
            WebMap m={0};
            if(!loadMap(&m,i,base,NULL,error)){fprintf(stderr,"%s: %s\n",name,error);return 1;}
            assert(m.revision==j && saveMap(&m,error) && m.revision==j+1);
            if(j==1){
                revision++; /* another tab committed after our last save */
                m.doc.now.serial++;
                assert(!saveMap(&m,error) && conflicts==i+1);
                assert(revision==3 && m.revision==2 && m.doc.saved!=m.doc.now.serial);
                assert(!strcmp(error,"Another tab saved this map. Reopen it to load that copy."));
                error[0]=0;
            }
            release(&m);
        }
        WebMap bad={0};
        damage=1;
        assert(!loadMap(&bad,i,base,NULL,error) && strstr(error,"damaged"));
        release(&bad);
        free(level);free(mission);
    }
    puts("17 byte-identical original and saved map round trips passed");
}
