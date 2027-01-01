#ifndef WEB_EDITOR_VIEW_H
#define WEB_EDITOR_VIEW_H

#include "draw.h"

/* The native mesh and gun readers only need these three paths. All file
   publication stays in IndexedDB; no Windows storage calls in this build. */
typedef struct {const char *name,*art,*source;int original;} EdFiles;
#include "../native/editor/source.h"
#include "../native/editor/tripod_files.h"
#include "../native/editor/mesh.h"
#include "../native/editor/pick.h"

/* Use the game's draw stream for the Windows editor's mesh, actor
   display lists and guides. Only terrain batches use world-space vertices.
   The guide pass ends the frame. Apply its coplanar edge bias directly
   to the projection (edViewDraw starts with a fresh matrix each frame). */
static void editorDepthRange(float low,float high){
    float m[16];
    glGetFloatv(GL_PROJECTION_MATRIX,m);
    for(int i=0;i<16;i+=4)m[i+2]=(high-low)*m[i+2]+(high+low-1)*m[i+3];
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(m);
    glMatrixMode(GL_MODELVIEW);
}
#define glColor3ubv(c) glColor3ub((c)[0],(c)[1],(c)[2])
#define glVertex3d glVertex3f
#define glVertex3i glVertex3f
#define glVertex2d glVertex2f
#define glTranslated glTranslatef
#define glRotated glRotatef
#define glRectd glRectf
#define glDepthRange editorDepthRange
#define glPolygonMode(a,b) ((void)0)
static float terrainZ=INFINITY;
static float editorPlane(void){return glIsEnabled(GL_CLIP_PLANE0)?terrainZ:INFINITY;}
static void webModelDraw(int kind,int x,int y,int z,int facing){
    int offset[3];
    if(glIsEnabled(GL_CLIP_PLANE0) && editorModelOffset(kind,offset))
        webTerrainCut(terrainZ-z-offset[2]);
    editorModelDraw(kind,x,y,z,facing);
    webTerrainCut(INFINITY);
}
#define editorModelDraw webModelDraw
#define glClipPlane(a,b) (terrainZ=(b)[3])
#define edMeshOpaque(m,c) do {webTerrainCut(editorPlane());edMeshOpaque(m,c);webTerrainCut(INFINITY);} while(0)
#define edMeshBlend(m) do {webTerrainCut(editorPlane());edMeshBlend(m);webTerrainCut(INFINITY);} while(0)
#include "../native/editor/guides.h"
#include "../native/editor/viewport.h"
#undef glClipPlane
#undef editorModelDraw
#undef edMeshOpaque
#undef edMeshBlend
#undef glPolygonMode
#undef glDepthRange
#undef glRectd
#undef glRotated
#undef glTranslated
#undef glVertex2d
#undef glVertex3i
#undef glVertex3d
#undef glColor3ubv

typedef struct {
    EdMesh mesh;
    EdViewport view;
    unsigned serial;
    int kinds;
    int redraw,whole;
} WebScene;

EM_ASYNC_JS(int, editorDevice,(void),{
    try {
        if(!self.tpmGPU){
            const e=self.tpmMap;
            self.tpmGPU=await self.createTPMRenderer(e.canvas,true);
            if(self.tpmGPU.lost)self.tpmGPU.lost.then(e.stop3D);
        }
        return 1;
    }catch(error){
        console.error(error);
        return 0;
    }
});

static int editorPrepare(WebScene *s,EdDoc *d,const EdFiles *files,char error[160]){
    int changed=!s->mesh.draw.texture || s->serial!=d->now.serial;
    if(!s->mesh.draw.texture){
        if(!editorDevice())return edFail(error,"Could not start the 3D view. You can still edit in the overhead view.");
        if(!edMeshLoad(&s->mesh,files,d,error))return 0;
    }else if(s->serial!=d->now.serial && !edMeshRefresh(&s->mesh,d,error))return 0;
    if(changed)webResetGeometry();
    s->serial=d->now.serial;
    if(s->kinds!=edCount(&d->now,24)){
        EdTextures extra;
        if(!edGunTextures(files,&d->now,&extra,error))return 0;
        int built=!strcmp(files->source,"modding/built");
        int ok=editorModelsLoad(d->now.lvl,d->now.size,files->art,built,&extra,error);
        free(extra.data);
        s->kinds=ok?edCount(&d->now,24):0;
        if(!ok)return 0;
    }
    return 1;
}

/* 0: rendered only, 1: return a new property sheet, -1: input error. */
static int editorView(WebScene *s,EdDoc *d,const EdFiles *files,int a[],int cut,char error[160]){
    if(EM_ASM_INT({return +!!self.tpmMap.stopped;})){
        if(a[0]<7)return 0;
        edFail(error,"3D stopped before the edit. Save a copy, then close and reopen the editor to restart 3D.");
        return -1;
    }
    EdViewport *v=&s->view;
    int op=a[0],x=a[7],y=a[8],whole=a[6];
    if(!editorPrepare(s,d,files,error)){
        EM_ASM({self.tpmMap.send({event:"overhead"});});
        return -1;
    }
    v->camera.w=max(1,min(a[1],1440));v->camera.h=max(1,min(a[2],1024));
    v->type=a[3];v->through=a[4];v->grid=a[5];v->ceiling=cut==100000?INT_MAX:cut;
    if(!v->distance || op==1)edViewFocus(v,d,0);
    switch(op){
    case 2:edViewOrbit(v,x,y);break;
    case 3:edViewPan(v,x,y);break;
    case 4:edViewZoom(v,x/100.);break;
    case 5:
        if(a[10] || a[11])edViewOrbit(v,a[10],a[11]);
        edViewFly(v,x,y,a[9]);
        break;
    case 6:case 7:{
        /* Absolute endpoints make dropping intermediate mouse events safe.
           Only the release changes the document, as one undo step. */
        v->dragging=0;
        if(edViewBegin(v,d,x,y)){
            edViewDrag(v,a[9],a[10]);
            if(op==7){
                v->dragging=0;
                EdVec p=edAdd(v->origin,v->delta);
                if(edDot(v->delta,v->delta)>0)
                    return edMove(d,d->now.selected,round(p.x),round(p.y),round(p.z),whole,error)?1:-1;
                return 1;
            }
        }else if(op==7){
            EdRef ref;
            if(edViewHit(v,d,&s->mesh,x,y,&ref))d->now.selected=ref;
            return 1;
        }
        break;
    }
    case 8:case 9:{
        EdVec p;
        if(edViewFloor(v,d,&s->mesh,x,y,&p)!=ED_SNAPPED){
            edFail(error,"No floor here. Choose another surface.");
            return -1;
        }
        int ok=op==9?edInsertGun(files,d,round(p.x),round(p.y),round(p.z),error):
            edMove(d,d->now.selected,round(p.x),round(p.y),round(p.z),whole,error);
        return ok?1:-1;
    }
    default:v->dragging=0;break;
    }
    s->redraw=1;
    s->whole=whole;
    return 0;
}
#endif
