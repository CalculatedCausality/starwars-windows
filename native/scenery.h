// hand1.c draw_blocks / draw_picture. Pictures have a separate placement
// word, not vertex indices. Keep them out of the world mesh and contacts.
typedef struct {
    Vec anchor;
    int cellX,cellY,cellZ;
    float halfWidth,height;
    unsigned texture;
} SceneryPicture;
static SceneryPicture *scenery;
static unsigned sceneryCount,sceneryCapacity;

static void sceneryReset(void){sceneryCount=0;}
static void sceneryFree(void){
    free(scenery);
    scenery=NULL;
    sceneryCapacity=sceneryCount=0;
}

static void sceneryAdd(int x,int y,int z,u32 b,const Vec *points,u32 face,unsigned kind,u32 place){
    (void)points;
    CHECK(kind<(D_80099128-D_8009A994)/8);
    unsigned tex=word(D_8009A994+8*kind+4)&4095;
    if(!tex)return;
    CHECK(tex<(D_8009A994-D_8009A990)/24);
    u32 add=0,flip=0;
    if(b&0x40000000u){add=0x3f8;flip=0x7f8;}
    if(b&0x80000000u){add|=0x3f800;flip|=0x7f800;}
    place=(place+add)^flip;
    unsigned shift=(b&0x20000000u)?10:2;
    int base=z+256-(int)(place>>18);
    if(base==-32768)return; // draw_picture omits zero in level coordinates
    if(sceneryCount==sceneryCapacity){
        sceneryCapacity=sceneryCapacity?2*sceneryCapacity:128;
        scenery=realloc(scenery,sizeof *scenery*sceneryCapacity);
        CHECK(scenery);
    }
    SceneryPicture *s=scenery+sceneryCount++;
    s->cellX=x/256;s->cellY=y/256;s->cellZ=z/256;
    s->anchor=(Vec){x+(int)((place>>shift)&510),y+(int)((place>>(12-shift))&510),base};
    s->halfWidth=4+4*((face>>20)&31);
    s->height=1+((face>>12)&255);
    s->texture=tex;
}

static void sceneryDraw(int blend){
    if(!sceneryCount)return;
    int cx=(int)floorf(eye.x/256),cy=(int)floorf(eye.y/256);
    int exterior=D_800B6AD4==8 && cityExterior();
    float sx=sinf(yaw),sy=cosf(yaw),cp=cosf(pitch),sp=sinf(pitch);
    Vertex batch[6*128];
    unsigned used=0,mode=4;
    glPushAttrib(GL_CURRENT_BIT|GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,terrainDraw.texture);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,blend?.01f:.45f);
    glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    if(blend){glEnable(GL_BLEND);glDepthMask(GL_FALSE);}
    else{glDisable(GL_BLEND);glDepthMask(GL_TRUE);glColor4f(1,1,1,1);}
    glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3,GL_FLOAT,sizeof(Vertex),batch);
    glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&batch[0].u);
    for(unsigned i=0;i<sceneryCount;i++){
        const SceneryPicture *s=scenery+i;
        if(abs(s->cellX-cx)>31 || abs(s->cellY-cy)>31 || (exterior && s->cellZ<-64))continue;
        Vec a=s->anchor;
        float dx=a.x-eye.x,dy=a.y-eye.y;
        float depth=(dx*sx+dy*sy)*cp+(a.z-eye.z)*sp;
        if(depth+s->height+1.25f*s->halfWidth<4)continue;
        // Animation changes the descriptor as well as the atlas slot.
        unsigned src=currentTile(s->texture);
        WorldTile tile=terrainDraw.tiles.tile[src];
        unsigned slot=blend?tile.blend:src;
        if(blend){
            if(!slot)continue;
            unsigned mix=(tile.page>>4)&3;
            if(mode!=mix){
                if(used){glDrawArrays(GL_TRIANGLES,0,used);used=0;}
                mode=mix;
                worldBlendMode(mode);
                glColor4f(1,1,1,mode==1?.5f:1);
            }
        }
        unsigned u=slot*64%atlasSize,v=slot*64/atlasSize*64;
        float lengthXY=sqrtf(dx*dx+dy*dy);
        if(lengthXY<.001f){dx=sx;dy=sy;lengthXY=1;}
        dx*=s->halfWidth/lengthXY;
        dy*=s->halfWidth/lengthXY;
        // Top edge centred on the anchor; bottom leans toward the eye
        // by three quarters of the half-width, independent of camera pitch.
        static const int order[]={0,1,2,2,1,3};
        for(int j=0;j<6;j++){
            int k=order[j],side=(k&1)?1:-1;
            float lean=k<2?0:.75f;
            Vec p={a.x+side*dy-lean*dx,a.y-side*dx-lean*dy,a.z+(k<2?s->height:0)};
            CHECK(tile.uv[2*k]<64 && tile.uv[2*k+1]<64);
            batch[used++]=(Vertex){p,(u+tile.uv[2*k]+.5f)/atlasSize,
                                     (v+tile.uv[2*k+1]+.5f)/atlasSize};
        }
        if(used==sizeof batch/sizeof *batch){
            glDrawArrays(GL_TRIANGLES,0,used);
            used=0;
        }
    }
    if(used)glDrawArrays(GL_TRIANGLES,0,used);
    glPopClientAttrib();
    glPopAttrib();
}
