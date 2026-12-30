#ifndef NATIVE_DEFENCE_SHAFT_H
#define NATIVE_DEFENCE_SHAFT_H

static const char tdFinal[]="modding/extracted/FINAL";
enum { TD_WALK_X=-45 };
typedef struct {unsigned first,count;} TdRun;
static TdRun tdWalk[3],tdSocket[19];

static TdRun tdRun(unsigned i){
    unsigned first=cityRun[i].first,end=i+1<cityRuns?cityRun[i+1].first:vertices;
    return (TdRun){first,end-first};
}

static void tdShaftLoad(void){
    relocate(tdFinal);
    terrainGroupStart(0);
    textures(tdFinal);
    cells();
    /* The crossing runs east-west. The wider walk is split across two
       adjoining blocks. Keep the socket around the left column in draw order. */
    unsigned n=0;
    for(unsigned i=0;i<cityRuns;i++){
        CityRun r=cityRun[i];
        /* Use the lit section beside the column. The identical centre
           sections have black upper corners in FINAL's shadow map. */
        if(r.x==TD_WALK_X && r.y==6 && r.z==-94)tdWalk[0]=tdRun(i);
        if((r.x==-42 || r.x==-41) && r.y==7 && r.z==-88)tdWalk[r.x+43]=tdRun(i);
        if(abs(r.x+49)<=1 && abs(r.y-6)<=1 &&
           (r.z==-97 || r.z==-96 || (r.z==-95 && r.x==-49 && r.y==6))){
            CHECK(n<19);
            tdSocket[n++]=tdRun(i);
        }
    }
    CHECK(n==19 && tdWalk[0].count==18 && tdWalk[1].count==12 && tdWalk[2].count==12);

    /* The placeable barricade uses four rectangular windows. Borrow the
       current atlas for it; terrainDraw retains ownership. */
    daAtlas=terrainDraw.texture;
    const int slot[]={DA_SKIRT,DA_PLATE,DA_BRACE,DA_VENT},tile[]={409,110,145,250};
    for(int i=0;i<4;i++){
        const u8 *uv=terrainDraw.tiles.tile[tile[i]].uv;
        float u=(tile[i]*64%atlasSize+.5f)/atlasSize,v=(tile[i]*64/atlasSize*64+.5f)/atlasSize;
        float w=0,h=0;
        for(int j=0;j<8;j+=2){w=fmaxf(w,uv[j]);h=fmaxf(h,uv[j+1]);}
        daUV[slot[i]]=(DeckUV){u,v,u+w/atlasSize,v+h/atlasSize};
    }
}

/* Fit the original top and edge faces to a defence square. Apply the
   slope to every vertex so that the edge follows the moving span too. */
static void tdSpan(float x,float y,float a,float b,int along){
    for(int j=along;j<=(along?2:0);j++){
        TdRun run=tdWalk[j];
        for(unsigned k=0;k<run.count;k++){
            unsigned id=terrainDraw.index[run.first+k];
            const Vertex *v=mesh+id;
            float dx=v->p.x/256-(along?-41:TD_WALK_X+.5f),dy=v->p.y/256-(along?7:6);
            float dz=v->p.z/256+(along?87.5f:93.5f);
            glColor4ubv((const GLubyte*)(terrainDraw.color+id));
            glTexCoord2f(v->u,v->v);
            glVertex3f(x+dx*(along?2:3),y+3*dy-1.5f,a+dy*(b-a)+3*dz);
        }
    }
}

static int tdChamber(CityRun r,int close){
    if(r.x< -63 || r.x> -21 || r.y< -13 || r.y>23 || r.z< -124 || r.z> -60)return 0;
    /* Cut away the near wall, the south columns and the overhead walks
       only for the orthographic board. Keep both tiers at the far end. */
    if(!close && r.z>=-91 && (r.y<=0 || (r.y<12 && r.x>=-48 && r.x<=-35)))return 0;
    return 1;
}

static void tdWalks(const TdMatch *m){
    float t=m->travel/18.f;
    t=t*t*(3-2*t);
    glBegin(GL_TRIANGLES);
    for(int i=0;i<TD_CELLS;i++){
        int lift=tdBridge(i);
        if(lift<0 && !tdFloor(m,i))continue;
        float drop=lift<0?0:12*(lift==m->bridge?t:1-t),y=tdY(i);
        float a=tdZ(m,y-1.5f)-drop,b=tdZ(m,y+1.5f)-drop;
        tdSpan(tdX(i),y,a,b,a!=b);
    }
    for(int i=-3;i<=3;i++)tdSpan(3*i,tdGunY(m),3,3,0);
    glEnd();
}

static void tdShaftDraw(const TdMatch *m,int close,SpaceView view,float yaw,float pitch){
    /* The playfield fits between the middle pair of beams and between
       the -94 and -88 galleries. One original block is 256 units. */
    const float s=4.5f/256;
    Vec origin={-41*256,6.5f*256,-91.5f*256};
    Vec camera={origin.x+view.eye.x/s,origin.y+view.eye.y/s,origin.z+view.eye.z/s};
    worldBegin(&terrainDraw,mesh,camera,yaw,pitch,1);
    glDisable(GL_CULL_FACE);
    tdWalks(m);
    glPushMatrix();
    glScalef(s,s,s);glTranslatef(-origin.x,-origin.y,-origin.z);
    /* FINAL stores the pit floor and the sloping end wall in the
       distant mesh, with opposite winding to the near blocks. */
    glEnable(GL_CULL_FACE);glFrontFace(GL_CW);
    glBegin(GL_TRIANGLES);
    for(unsigned j=0;j<cityCount;j++){
        const CityVertex *v=cityMesh+j;
        glColor3fv(v->light);glTexCoord2f(v->u,v->v);glVertex3f(v->p.x,v->p.y,v->p.z);
    }
    glEnd();
    glFrontFace(GL_CCW);
    /* The octagonal decks have no separate underside polygons. */
    if(close)glDisable(GL_CULL_FACE);
    for(unsigned i=0;i<cityRuns;){
        if(!tdChamber(cityRun[i],close)){i++;continue;}
        unsigned first=cityRun[i].first;
        do{i++;}while(i<cityRuns && tdChamber(cityRun[i],close));
        worldOpaque(&terrainDraw,mesh,first,(i<cityRuns?cityRun[i].first:vertices)-first);
    }
    worldEnd();
    worldTransparent(&terrainDraw,mesh,1);
    glPopMatrix();

    /* A second instance of the lower collar and its animated discharge
       marks the objective on the last square. */
    glPushMatrix();
    glTranslatef(tdX(tdCore(m)),tdY(tdCore(m)),tdZ(m,tdY(tdCore(m))));
    glScalef(1.f/256,1.f/256,1.f/256);
    glTranslatef(48.5f*256,-6.5f*256,97*256);
    worldBegin(&terrainDraw,mesh,(Vec){-48.5f*256,6.5f*256,-96*256},yaw,pitch,1);
    for(int j=0;j<19;j++)worldOpaque(&terrainDraw,mesh,tdSocket[j].first,tdSocket[j].count);
    worldEnd();
    worldTransparent(&terrainDraw,mesh,1);
    glPopMatrix();
}
#endif
