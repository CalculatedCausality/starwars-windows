#ifndef NATIVE_DEFENCE_HANGAR_H
#define NATIVE_DEFENCE_HANGAR_H

/* Include after space/play.h. The room borrows only the FEDSHIP map atlas.
   World axes stay fixed, including when looking out from either gun. */
static void tdHangarBegin(void){
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_POLYGON_BIT|
                 GL_DEPTH_BUFFER_BIT|GL_LIGHTING_BIT);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,daAtlas);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glBegin(GL_QUADS);
}

/* Deck-mounted equipment: four faces and a lid, no hidden underside. */
static void tdHousing(float x,float y,float z,float w,float d,float h,int face,int lid){
    for(int s=-1;s<=1;s+=2){
        daQuad(DA_XZ,y+s*d,x-w,z,x+w,z+h,daUV[face],0x536782,0xd6ecff);
        daQuad(DA_YZ,x+s*w,y-d,z,y+d,z+h,daUV[face],0x374864,0x9eb4c9);
    }
    daPanel(DA_XY,z+h,x-w,y-d,x+w,y+d,lid,0xd7eeff);
}

static void tdHull(void){
    /* Long reflected bands across the working deck, independent of cells. */
    for(int j=0;j<7;j++){
        float y=-18+j*4.5f;
        unsigned a=0x576c87,b=0xa3bdd3;
        daGrid(DA_XY,0,-18,y,18,y+4.5f,4.5f,DA_BLUE,j%2?b:a,j%2?a:b);
    }
    for(int s=-1;s<=1;s+=2){
        float l=s<0?-19.5f:18,rail=s<0?-20:19.5f;
        daGrid(DA_XY,0,l,-18,l+1.5f,13.5f,1.5f,DA_TREAD,0x526478,0x8095ac);
        daGrid(DA_YZ,s*20,-18,0,14,5,4,DA_SKIRT,0x41546d,0xb9cde0);
        daGrid(DA_XY,0,rail,-18,rail+.5f,13.5f,3,DA_SKIRT,0x334558,0x4a6079);
        for(int i=0;i<5;i++){
            float y=-18+6.3f*i;
            tdHousing(s*19.78f,y+.32f,0,.26f,.32f,5.2f,DA_BRACE,DA_PLATE);
            daPanel(DA_YZ,s*19.95f,y+.7f,.35f,y+6.2f,1.4f,DA_VENT,0xa4b4c6);
            daPanel(DA_YZ,s*19.95f,y+1,1.6f,y+6,4.6f,i%2?DA_PIPES:DA_COIL,0x839bb8);
        }
        daGrid(DA_XY,5,rail,-18,rail+.5f,14,3,DA_PLATE,0x8295aa,0xb1c7d5);
    }
    daGrid(DA_XZ,13.5f,-9,0,9,6,3,DA_SKIRT,0x53657c,0xb7c8dd);
    for(int i=-1;i<=1;i++){
        float x=5.7f*i;
        daPanel(DA_XZ,13.45f,x-2.4f,.4f,x+2.4f,3.8f,i?DA_PIPES:DA_COIL,0xc4d8ee);
        daPanel(DA_XZ,13.45f,x-2.4f,4,x+2.4f,5.6f,DA_VENT,0xb4c6d9);
    }
    for(int s=-1;s<=1;s+=2){
        float x=s*17.5f;
        daGrid(DA_XZ,13.5f,x-2.5f,0,x+2.5f,6,3,DA_SKIRT,0x53657c,0xb7c8dd);
        daPanel(DA_XZ,13.45f,x-1.6f,.5f,x+1.6f,5.6f,DA_PIPES,0xb8cbe1);
        tdHousing(s*3,13.41f,0,.32f,.24f,6,DA_BRACE,DA_PLATE);
    }
}

/* Both leaves retract into wall pockets. Even at minimum travel the centre
   three metres remain clear: the doors never imply a closed spawn. */
static void tdBay(float x,float travel){
    daGrid(DA_XY,0,x-3,13.5f,x+3,20,3,DA_TREAD,0x94a5be,0x0c1622);
    daPanel(DA_XZ,20,x-3,0,x+3,4.5f,DA_HATCH,0x182737);
    daPanel(DA_XY,4.5f,x-3,13.5f,x+3,20,DA_CASING,0x465870);
    tdHousing(x,13.85f,4.5f,3.5f,.65f,1.5f,DA_VENT,DA_PLATE);
    for(int s=-1;s<=1;s+=2){
        float jamb=x+s*3.25f,edge=x+s*travel;
        daQuad(DA_YZ,x+s*3,13.5f,0,20,4.5f,daUV[DA_CASING],0x182332,0x4e6379);
        daPanel(DA_XZ,13.65f,edge,0,edge+s*3,4.5f,DA_HATCH,0xd5e3f5);
        tdHousing(edge+s*.09f,13.58f,0,.09f,.07f,4.5f,DA_LOCK,DA_PLATE);
        tdHousing(jamb,13.5f,0,.4f,.4f,6.1f,DA_BRACE,DA_PLATE);
        daPanel(DA_XZ,13.08f,jamb-.28f,1,jamb+.28f,2,DA_PANEL,0xffffff);
    }
}

static void tdHangarLights(float x,float travel,unsigned beacon){
    for(int s=-1;s<=1;s+=2){
        float edge=x+s*travel;
        daStroke(DA_XZ,13.5f,edge+s*.08f,.15f,edge+s*.08f,4.35f,.08f,0xffad4b);
        daStroke(DA_XZ,13.06f,x+s*3.25f,2.35f,x+s*3.25f,4.4f,.18f,beacon);
        daStroke(DA_XZ,13.04f,x+s*3.25f,3.7f,x+s*2.1f,4.85f,.36f,0x425976);
        daStroke(DA_XZ,13.02f,x+s*3.25f,3.7f,x+s*2.1f,4.85f,.09f,0xf7b452);
        for(int i=0;i<3;i++){
            float u=x+s*(.7f+i*.72f);
            daStroke(DA_XY,.012f,u,12.55f,u+s*.43f,13.36f,.27f,0xe4a345);
        }
        daStroke(DA_XY,.012f,x+s*2.75f,10.9f,x+s*2.75f,13.5f,.12f,0xf3c379);
    }
    daMetal(DA_XZ,13.18f,x-1.35f,5,x+1.35f,5.3f,0xb53921,beacon);
    daMetal(DA_XZ,13.17f,x-1.15f,5.1f,x+1.15f,5.2f,beacon,0xffefcb);
}

static void tdHullLights(int mounted){
    /* A marked service lane between each bay and the gun rail. */
    for(int s=-1;s<=1;s+=2){
        float x=13.5f*s;
        daStroke(DA_XY,.01f,x,10.5f,x,-7.5f,.12f,0x8ba7bf);
        daStroke(DA_XY,.01f,x,-7.5f,10.5f*s,-10.5f,.12f,0x8ba7bf);
        daStroke(DA_XY,.01f,10.5f*s,-10.5f,3*s,-10.5f,.12f,0x8ba7bf);
        for(int j=0;j<8;j++){
            float y=9.5f-2.2f*j;
            daStroke(DA_XY,.012f,x+s*.25f,y,x+s*.25f,y-.77f,.13f,0xbb9251);
        }
        for(int i=0;i<2;i++){
            float d=i?1.95f:2.23f;
            unsigned ink=i?0x70cbd2:0x477186;
            daStroke(DA_XY,.015f,s*d,-13.5f,s*d,-10.9f,.12f,ink);
            daStroke(DA_XY,.015f,s*d,-10.9f,s*1.1f,-12+d,.12f,ink);
            daStroke(DA_XY,.015f,s*1.1f,-12+d,0,-12+d,.12f,ink);
        }
    }
    for(int s=-1;s<=1;s+=2){
        float x=s*18.3f;
        daStroke(DA_XY,.01f,x,-18,x,13.5f,.32f,0x256481);
        for(int i=0;i<10;i++){
            float y=-17.7f+i*3.15f;
            daStroke(DA_XY,.018f,x,y,x,y+2.55f,.11f,0xb9f6ff);
            float a=i%2?4.7f:1.55f,b=i%2?1.55f:4.7f;
            daStroke(DA_YZ,s*19.8f,y,a,y+3.15f,b,.39f,0x263850);
            daStroke(DA_YZ,s*19.77f,y,a,y+3.15f,b,.19f,0x879eb7);
            daStroke(DA_YZ,s*19.74f,y+.45f,1.45f,y+2.7f,1.45f,.08f,0x98d8ed);
        }
        daStroke(DA_XY,.012f,s*1.8f,-13.65f,s*17.8f,-13.65f,.1f,0xb2c6d4);
        for(int i=0;i<3;i++){
            float u=s*(i*5.7f+2.95f);
            daStroke(DA_XZ,13.1f,u,2.85f,u-s*2,5.7f,.42f,0x283c56);
            daStroke(DA_XZ,13.07f,u,2.85f,u-s*2,5.7f,.17f,0x90a9c1);
        }
        /* Recessed work lamps high on the bulkhead, visible from the guns. */
        daStroke(DA_XZ,13.38f,s*3.8f,4.55f,s*7.6f,4.55f,.16f,
                 mounted?0xd1f6ff:0x8ebbd1);
    }
}

/* Turn a stepped profile around the generator axis. Equal heights make
   horizontal rings; the ribs are alternating facets of the casing. */
static void tdReactorBand(float r,float z,float outer,float top,unsigned a,unsigned b){
    for(int i=0;i<16;i++){
        float t=i*.39269908f,u=t+.39269908f;
        float x=cosf(t),y=sinf(t),p=cosf(u),q=sinf(u);
        daColor(i%2?a:b);
        glVertex3f(r*x,r*y-12,z);glVertex3f(r*p,r*q-12,z);
        glVertex3f(outer*p,outer*q-12,top);glVertex3f(outer*x,outer*y-12,top);
    }
}

static void tdHangarDraw(unsigned tick,int mounted){
    float phase=(tick%300)*.020943951f;
    float travel=2.12f-.52f*cosf(phase);
    unsigned beacon=0xff5022+((unsigned)(42+42*sinf(phase*4))<<8);
    unsigned core=0x55edff+((unsigned)(62+62*cosf(phase*2))<<16);
    tdHangarBegin();
    tdHull();
    if(mounted){
        daGrid(DA_XY,6,-20,-18,20,13.5f,5,DA_CASING,0x465878,0x899ab8);
        for(int s=-1;s<=1;s+=2)
            daGrid(DA_YZ,s*20,-18,5,13.5f,6,3,DA_VENT,0x7392ae,0x394561);
        for(int i=-2;i<=2;i++){
            float x=8*i;
            daGrid(DA_XY,5.96f,x-1,-18,x+1,13.5f,2,DA_LAMP,0xb4d3e3,0xffffff);
        }
    }
    for(int s=-1;s<=1;s+=2)tdBay(s*12,travel);
    tdHousing(0,-12,0,1.32f,1.32f,.32f,DA_VENT,DA_PLATE);
    for(int s=-1;s<=1;s+=2)for(int j=-1;j<=1;j+=2)
        tdHousing(s*1.06f,-12+j*1.06f,.32f,.23f,.23f,.86f,DA_COIL,DA_LOCK);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    tdHullLights(mounted);
    for(int s=-1;s<=1;s+=2)tdHangarLights(s*12,travel,beacon);
    tdReactorBand(1.15f,.32f,.82f,.68f,0x536882,0x9fb6c9);
    tdReactorBand(.82f,.68f,.82f,1.33f,0x178fae,core);
    for(int i=0;i<3;i++){
        float z=.72f+i*.25f;
        tdReactorBand(.88f,z,.88f,z+.08f,0x26374d,0x425978);
        tdReactorBand(.88f,z+.08f,.82f,z+.08f,0x96b3c8,0xaec5d6);
    }
    tdReactorBand(.82f,1.33f,1,1.33f,0x20364c,0x314567);
    tdReactorBand(1,1.33f,1,1.52f,0x425772,0x283749);
    tdReactorBand(1,1.52f,.76f,1.69f,0xb7c9db,0x798da2);
    tdReactorBand(.76f,1.69f,.58f,1.69f,0x20364c,0x314567);
    tdReactorBand(.58f,1.69f,.39f,1.8f,0x24bdee,core);
    tdReactorBand(.39f,1.8f,0,1.8f,core,0xefffff);
    glEnd();
    glPopAttrib();
}

static void tdBarrierDraw(void){
    tdHangarBegin();
    tdHousing(0,0,0,1.35f,1.35f,.24f,DA_SKIRT,DA_PLATE);
    tdHousing(0,0,.24f,1.22f,1.22f,.72f,DA_BRACE,DA_VENT);
    for(int s=-1;s<=1;s+=2){
        tdHousing(0,s*1.1f,.96f,1.32f,.21f,.14f,DA_SKIRT,DA_PLATE);
        tdHousing(s*1.1f,0,.96f,.21f,.89f,.14f,DA_SKIRT,DA_PLATE);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    for(int s=-1;s<=1;s+=2){
        daStroke(DA_XY,.975f,-.82f,s*.82f,.82f,-s*.82f,.17f,0x8c9eab);
        for(int i=-3;i<=3;i++){
            float x=i*.34f;
            daStroke(DA_XY,1.11f,x-.11f,s*.95f,x+.11f,s*1.25f,.16f,0xffb637);
        }
        for(int plane=DA_XZ;plane<=DA_YZ;plane++)
            daStroke(plane,s*1.23f,-1.16f,.79f,1.16f,.79f,.1f,0xf59d32);
    }
    glEnd();
    glPopAttrib();
}
#endif
