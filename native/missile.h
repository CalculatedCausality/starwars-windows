// Original native artwork. EU 0x8007a070 is a single untextured mesh:
// 16 body triangles and four two-sided fins. Keep its +Y flight axis
// and +40 to -60 span. No change to the shot's body or flight model.
static Vec missilePoint(const Matrix *m,float x,float y,float z){
    Vec p;
    p.x=m->t[0]+(x*m->m[0][0]+y*m->m[1][0]+z*m->m[2][0])/4096.f;
    p.y=m->t[1]+(x*m->m[0][1]+y*m->m[1][1]+z*m->m[2][1])/4096.f;
    p.z=m->t[2]+(x*m->m[0][2]+y*m->m[1][2]+z*m->m[2][2])/4096.f;
    return p;
}

// The shot matrix keeps the barrel position. `from` moves forward when
// the motor ignites, so using it would leave a gap at the tank.
static void tankExhaust(const Shot *s,Vec nozzle){
    Vec muzzle=transform(&s->matrix,0,0,0);
    Vec travel=fxOffset(nozzle,muzzle,-1);
    float distance=sqrtf(travel.x*travel.x+travel.y*travel.y+travel.z*travel.z);
    if(distance<1)return;
    float flash=max(0.f,1-s->age/1100.f);
    if(flash>0){
        fxGlow(muzzle,112,0x217dff,flash);
        fxGlow(muzzle,49,0xc7ffff,flash);
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    // Anchor puffs in world space. The oldest rise and disperse first.
    for(float d=max(0.f,16*ceilf((distance-1500)/16));d<distance;d+=16){
        float age=(distance-d)/1500;
        Vec p=fxOffset(muzzle,travel,d/distance);
        p.z+=age*(18*age+6*sinf(.051f*d));
        p.y+=age*5*cosf(.034f*d);
        fxGlow(p,14+age*(35+9*sinf(.077f*d)),0xd6e1ec,.48f*(1-age));
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}

static void drawMissile(const Matrix *m,const Shot *s){
    // Lathe stations: distance, radius and the finish of the following band.
    static const struct {float y,r;u32 color;} profile[]={
        {40,0,0x565d64},{32,3.8f,0xe1edf3},{20,8,0xe1edf3},
        {15,8.6f,0x2429d4},{9,8.6f,0x302d29},{7,8.6f,0xd7e0e4},
        {-21,8.6f,0x53493c},{-24,8.6f,0xb1bbc2},{-38,8,0x302d29},
        {-45,7,0x828891},{-49,7.8f,0x393538},{-54,7.8f,0x747682},
        {-57,9,0x252433},{-57,6,0x166eff},{-56,0,0}
    };
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glBegin(GL_QUADS);
    for(int i=0;i<12;i++){
        float a=i*.52359878f,b=(i+1)*.52359878f;
        float x=cosf(a),z=sinf(a),u=cosf(b),v=sinf(b);
        float light=.76f+.36f*((x+u)*m->m[0][2]+(z+v)*m->m[2][2])/8192.f;
        for(unsigned j=0;j+1<sizeof profile/sizeof *profile;j++){
            u32 c=profile[j].color;
            float k=light/255.f;
            glColor3f((c&255)*k,((c>>8)&255)*k,((c>>16)&255)*k);
            for(int h=0;h<4;h++){
                unsigned t=j+(h>=2);
                float r=profile[t].r;
                Vec p=missilePoint(m,(h==1||h==2?u:x)*r,profile[t].y,(h==1||h==2?v:z)*r);
                glVertex3f(p.x,p.y,p.z);
            }
        }
    }
    // Four swept stabilisers with contrasting tips and a thick trailing edge.
    for(int i=0;i<4;i++){
        float a=.78539816f+i*1.57079633f,x=cosf(a),z=sinf(a);
        for(int side=-1;side<=1;side+=2){
            float dx=-z*side,dz=x*side;
            Vec root=missilePoint(m,7*x+dx,-20,7*z+dz);
            Vec mid=missilePoint(m,17*x+dx,-38,17*z+dz);
            Vec back=missilePoint(m,17*x+dx,-57,17*z+dz);
            fxVertex(root,0xe2edf0,1);fxVertex(mid,0xafbfc8,1);
            fxVertex(back,0x524d46,1);fxVertex(missilePoint(m,6*x+dx,-46,6*z+dz),0x332c25,1);
            fxVertex(mid,0x2835ee,1);fxVertex(missilePoint(m,21*x+dx,-45,21*z+dz),0x2136e5,1);
            fxVertex(missilePoint(m,21*x+dx,-60,21*z+dz),0x121989,1);fxVertex(back,0x2025bb,1);
        }
        for(int j=0;j<4;j++){
            float r=j==1||j==2?21:6,t=j<2?-1:1;
            fxVertex(missilePoint(m,r*x-z*t,r==21?-60:-46,r*z+x*t),r==21?0x2634df:0xb0b6b8,1);
        }
    }
    glEnd();
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    Vec nozzle=transform(m,0,-58,0);
    if(s->kind==SHOT_TANK)tankExhaust(s,nozzle);
    fxGlow(nozzle,7,0xaaffff,1);
    if(s->flags&SHOT_ACTS)return;
    int length=42+((s->age>>4)%13);
    fxBeam(nozzle,transform(m,0,-58-length,0),10,0x168aff,1,0);
    fxBeam(nozzle,transform(m,0,-84,0),5,0xdfffff,1,0);
    fxGlow(nozzle,17,0x247bff,.78f);
    if(s->kind==SHOT_TANK)return;
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<12;i++){
        int d=12*i+((s->age>>3)%12);
        if(d>s->time/2)break;
        fxGlow(transform(m,0,-88-d,d*d/1400),10+d*.18f,0xb6b2ac,.28f*(1-d/144.f));
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}
