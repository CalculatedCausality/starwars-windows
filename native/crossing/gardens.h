#ifndef NATIVE_RIVER_GARDENS_H
#define NATIVE_RIVER_GARDENS_H

/* New quays using the same GARDEN atlas, animated descriptors and two
   texture passes as the campaign. Group faces by reach of the river. */
#ifndef THEED_EXPORT
typedef struct {unsigned first,end;float lo,hi;} RiverGroup;
static RiverGroup riverGroup[64];
static int riverGroups;
static void riverSection(float lo,float hi){
    CHECK(riverGroups<sizeof riverGroup/sizeof *riverGroup);
    if(riverGroups)riverGroup[riverGroups-1].end=vertices;
    riverGroup[riverGroups++]=(RiverGroup){vertices,0,lo,hi};
}
static void riverQuad(int tile,Vec a,Vec b,Vec c,Vec d,unsigned top,unsigned bottom){
    terrainTile((Vec[]){a,b,c,d},(int[]){0,1,2,3},tile,(Contact){0},0,
                (unsigned[]){top,top,bottom,bottom});
}
#endif
static void riverPave(int tile,float x,float y,float w,float h,float z,unsigned tint){
    riverQuad(tile,(Vec){x,y+h,z},(Vec){x+w,y+h,z},(Vec){x,y,z},(Vec){x+w,y,z},tint,tint);
}
static void riverWall(int tile,float x,float y,float dx,float dy,float low,float high,unsigned tint){
    unsigned dark=0xff000000u|(((tint&0xfcfcfcu)>>2)*3);
    riverQuad(tile,(Vec){x,y,high},(Vec){x+dx,y+dy,high},
              (Vec){x,y,low},(Vec){x+dx,y+dy,low},tint,dark);
}
static void riverStonework(float x,float y,float dx,float dy,float z){
    riverWall(6,x,y,dx,dy,-11,-7,0xffb79676);
    riverWall(598,x,y,dx,dy,-7,z-3.25f,0xffd8e5f0);
    riverWall(103,x,y,dx,dy,z-3.25f,z-.55f,0xffeaf5ff);
    riverWall(17,x,y,dx,dy,z-.55f,z,0xffe7f6ff);
}
#ifndef THEED_EXPORT
static void riverPlinth(float x,float y,float w,float h,float z,int tile){
    int nx=(int)ceilf(w/3),ny=(int)ceilf(h/3);
    for(int i=0;i<nx;i++)for(int j=0;j<ny;j++){
        float a=x+i*w/nx,b=y+j*h/ny;
        riverPave(tile,a,b,w/nx,h/ny,z,0xffeff7ff);
    }
    for(int side=0;side<=1;side++){
        for(int j=0;j<ny;j++)riverStonework(x+side*w,y+j*h/ny,0,h/ny,z);
        for(int i=0;i<nx;i++)riverStonework(x+i*w/nx,y+side*h,w/nx,0,z);
    }
}
static void riverGarden(const RiverBank *b,int checkpoint){
    float h=b->end-b->y;
    riverSection(b->y,b->end);
    riverPlinth(b->x-b->half-1.55f,b->y,2*b->half+3.1f,h,0,33);
    if(checkpoint)riverPave(752,b->x-1.6f,b->y+h*.5f-1.6f,3.2f,3.2f,.012f,0xffffffff);
    for(int side=-1;side<=1;side+=2){
        float x=b->x+side*b->half;
        for(int i=0;i<h/2;i++){
            float y=b->y+2*i;
            float length=min(2.f,b->end-y);
            riverPave(checkpoint?327:18,x,y,side*1.55f,length,.03f,0xffffffff);
            riverWall(41,x,y+length,0,-length,.86f,0,0xffefefef);
            riverPave(11,x-.09f,y,.18f,length,.87f,0xffffffff);
        }
        for(int i=0;i<2;i++){
            float y=i?b->end-1.2f:b->y+1.2f,c=x+.8f*side;
            float w=checkpoint?1.65f:1.1f;
            riverWall(594,c-w,y,2*w,0,.05f,2*w,0xffffffff);
            riverWall(594,c,y-w,0,2*w,.05f,2*w,0xffeffffc);
            if(!checkpoint)riverPave(327,c-.72f,y-.72f,1.44f,1.44f,.07f,0xffffffff);
        }
    }
}
static void riverArcade(int k){
    float y=k*12;
    riverSection(y,y+12);
    for(int j=0;j<3;j++)for(int i=-5;i<5;i++){
        float x=i*4,b=y+j*4;
        riverPave(6,x,b,4,4,-10.5f,0xffb49a72);
        riverPave(7,x,b,4,4,RIVER_WATER,0xffffffff);
    }
    for(int side=-1;side<=1;side+=2){
        float x=18*side;
        int falls=(k+side)%3==0;
        for(int j=0;j<3;j++){
            float b=y+j*4;
            riverWall(6,x,b,0,4,-11,-7,0xffb79676);
            riverWall(598,x,b,0,4,-7,-2.5f,0xffe2f6fb);
            riverWall(103,x,b,0,4,-2.5f,.7f,0xffdce4ee);
            riverWall(73,x,b,0,4,.7f,4,0xfff4faff);
            riverWall(17,x,b,0,4,4,4.6f,0xffeeeeff);
            riverWall(406,x,b,0,4,4.6f,9,0xffeffaff);
            riverWall(5,x-.03f*side,b,0,4,6.5f,8.5f,0xffffffff);
            riverWall(130,x+4*side,b,0,4,3,10,0xff939baa);
            riverWall(41,x,b,0,4,10.4f,9,0xfff0fafc);
            if(falls && j==1){
                float lip=x-1.4f*side;
                riverWall(164,x-.05f*side,b,0,4,-8,3.8f,0xff644924);
                riverWall(406,lip,b,0,4,.2f,4.2f,0xffffffff);
                for(int h=-8;h<3;h+=4)riverWall(678,lip+.05f*side,b,0,4,h,h+4,0xffffffff);
                riverPave(823,lip-2*side,b,2*side,4,-7.95f,0xff797470);
                for(int n=0;n<=1;n++){
                    float edge=b+4*n;
                    riverWall(73,x,edge,-1.55f*side,0,-8,4.2f,0xffdeedff);
                    riverWall(330,lip-.15f*side,edge-.27f,0,.54f,-8,4.25f,0xffffffff);
                }
            }else if((k+j+side)%3==0){
                riverWall(406,x-.07f*side,b,0,4,-3,3.9f,0xfff8ffff);
                riverWall(164,x-.03f*side,b,0,4,-3,3.85f,0xff85786f);
                riverWall(5,x-.14f*side,b,0,4,.3f,2.7f,0xffffffff);
            }
        }
        /* A recessed, tiled roof behind the parapet. */
        riverQuad(15,(Vec){x+5*side,y,13},(Vec){x+5*side,y+12,13},
                  (Vec){x,y,9},(Vec){x,y+12,9},0xffffffff,0xffd7efff);
    }
}
static SpaceVec riverBase(const RiverSpan *s){
    return scV(s->side*11.6f,s->y+10,-.4f);
}
static void riverCity(void){
    for(int k=-2;k<=14;k++)riverArcade(k);
    for(int i=0;i<RIVER_BANKS;i++)riverGarden(riverBanks+i,riverTerrace(i));
    for(int i=0;i<RIVER_SPANS;i++){
        SpaceVec p=riverBase(riverSpans+i);
        riverSection(p.y-4,p.y+4);
        riverPlinth(p.x-3.7f,p.y-3.8f,7.4f,7.6f,p.z-.28f,130);
    }
    riverSection(RIVER_GATE,174);
    for(int side=-1;side<=1;side+=2){
        for(int j=0;j<3;j++){
            float x=side*(3.6f+j*4.8f);
            for(int z=-1;z<11;z+=3)riverWall(103,x,RIVER_GATE,side*4.8f,0,z,z+3,0xfff4ffff);
            riverWall(17,x,RIVER_GATE,side*4.8f,0,11,12,0xffffffff);
            riverWall(41,x,RIVER_GATE,side*4.8f,0,12,13,0xffeeeeff);
        }
        float x=side*3.6f;
        riverWall(330,x,RIVER_GATE-.08f,side*1.2f,0,0,7,0xffffffff);
        riverWall(313,x-.15f*side,RIVER_GATE-.12f,side*1.5f,0,1.2f,0,0xffffffff);
        for(int j=0;j<3;j++)riverWall(73,x,RIVER_GATE+j*3,0,3,0,7,0xffd5deea);
        for(int h=-1;h<=1;h+=2)riverPave(325,0,156.3f+h*2.5f,side*2.5f,-h*2.5f,.012f,0xffffffff);
    }
    riverWall(406,-3.6f,RIVER_GATE,7.2f,0,2,11,0xffffffff);
    riverWall(17,-3.6f,RIVER_GATE,7.2f,0,11,12,0xffffffff);
    riverWall(714,-3.6f,168,7.2f,0,0,10,0xff627188);
    riverGroup[riverGroups-1].end=vertices;
}
static void riverLandscape(const RiverRun *r,SpaceView view,float pitch){
    SpaceVec p=view.eye;
    worldBegin(&terrainDraw,mesh,(Vec){p.x,p.y,p.z},0,pitch,0);
    for(int i=0;i<riverGroups;i++){
        RiverGroup g=riverGroup[i];
        if(g.hi>p.y-10 && g.lo<p.y+70)worldOpaque(&terrainDraw,mesh,g.first,g.end-g.first);
    }
    for(int i=0;i<RIVER_SPANS;i++){
        const RiverSpan *s=riverSpans+i;
        int f=riverFrame(r,i);
        if(f>=RIVER_FRAMES || s->y+13<p.y || s->y>p.y+70)continue;
        unsigned first=riverPose[f].first,end=riverPose[f].end;
        /* Let the camera see through rubble above a falling player.
           Other instances can share this pose, so restore its colours. */
        int fade=r->feet.z<-.6f && fabsf(s->x-r->feet.x)<3.4f &&
                 r->feet.y>=s->y-.6f && r->feet.y<=s->y+12.6f;
        if(fade){
            glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glAlphaFunc(GL_GREATER,.01f);glDepthMask(GL_FALSE);
            for(unsigned j=first;j<end;j++){
                Vec a=mesh[j].p;
                float height=a.z-r->feet.z;
                float k=fminf(1,fmaxf(0,(height-.65f)*.65f));
                k*=fminf(1,(-r->feet.z-.6f)*.7f);
                terrainDraw.color[j]=0xffffffu|((unsigned)(255-232*k)<<24);
            }
        }
        glPushMatrix();
        glTranslatef(s->x,s->y,0);
        glScalef(s->scale,1,1);
        glDrawElements(GL_TRIANGLES,end-first,GL_UNSIGNED_INT,terrainDraw.index+first);
        glPopMatrix();
        if(fade){
            memset(terrainDraw.color+first,255,(end-first)*sizeof *terrainDraw.color);
            glAlphaFunc(GL_GREATER,.45f);glDisable(GL_BLEND);glDepthMask(GL_TRUE);
        }
    }
    worldEnd();
    worldTransparent(&terrainDraw,mesh,0);
}
#endif
#endif
