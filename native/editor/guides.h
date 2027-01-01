#ifndef ED_GUIDES_H
#define ED_GUIDES_H

static const GLubyte edGuideInk[ED_TYPES][3]={
    {118,255,164},{111,208,255},{74,241,222},{255,134,82},{168,159,255},
    {255,137,213},{255,201,103},{210,224,240},{181,240,102}
};

static void edGuideVertex(EdVec p){
    glVertex3d(p.x,p.y,p.z);
}

static void edGuideBox(EdVec a,EdVec b){
    EdVec corner[8];
    glBegin(GL_LINES);
    for(int i=0;i<8;i++){
        corner[i]=(EdVec){i&1?b.x:a.x,i&2?b.y:a.y,i&4?b.z:a.z};
        for(int bit=1;bit<=4;bit*=2)if(i&bit){
            edGuideVertex(corner[i^bit]);
            edGuideVertex(corner[i]);
        }
    }
    glEnd();
}

static void edGuideRing(EdVec p,double radius,int axis){
    EdVec u=edPickUnit((axis+1)%3),v=edPickUnit((axis+2)%3);
    glBegin(GL_LINE_LOOP);
    for(int i=0;i<96;i++){
        double t=i*(6.283185307179586/96);
        edGuideVertex(edAdd(p,edAdd(edScale(u,radius*cos(t)),edScale(v,radius*sin(t)))));
    }
    glEnd();
}

static void edGuideMark(EdVec p,int type,int selected){
    glPointSize(selected?11:7);
    glColor3ub(17,23,32);
    glBegin(GL_POINTS);edGuideVertex(p);glEnd();
    glPointSize(selected?7:5);
    if(selected)glColor3ub(255,222,91);
    else glColor3ubv(edGuideInk[type]);
    glBegin(GL_POINTS);edGuideVertex(p);glEnd();
}

static int edGuideKind(const EdVersion *v,EdRef ref){
    if(ref.type==ED_PLAYER)return editorPlayerKind(edCount(v,0x28));
    if(ref.type==ED_ACTOR)return edSpawn(v,ref.id)[65];
    return -1;
}

static void edGuideRoute(const EdVersion *v,EdVec delta,int through,int wholeRoute){
    EdRef ref=v->selected;
    const uint8_t *s=edSpawn(v,ref.id);
    int n=edShort(s+98);
    EdVec previous={0};
    glColor3ubv(edGuideInk[ED_WAY]);
    for(int i=0;i<n;i++){
        const uint8_t *at=s+100+8*i;
        EdVec p={edShort(at),edShort(at+2),edShort(at+4)};
        int active=i==(ref.type==ED_WAY?ref.point:0);
        if(active || (ref.type==ED_ACTOR && wholeRoute))p=edAdd(p,delta);
        if(i){
            glBegin(GL_LINES);edGuideVertex(previous);edGuideVertex(p);glEnd();
        }
        if(!active){
            if(through)glDisable(GL_DEPTH_TEST);
            edGuideMark(p,ED_WAY,0);
            if(through)glEnable(GL_DEPTH_TEST);
        }
        previous=p;
    }
}

static void edGuideCamera(EdVec p,double tilt,double facing){
    double turn=6.283185307179586/4096;
    EdCamera view={p,-facing*turn,tilt*turn,1,1};
    EdVec right,up,forward;
    if(!edBasis(view,&right,&up,&forward))return;
    EdVec end=edAdd(p,edScale(forward,160)),frame[4];
    glBegin(GL_LINES);
    for(int i=0;i<4;i++){
        frame[i]=edAdd(end,edAdd(edScale(right,i==0 || i==3?-64:64),edScale(up,i<2?-40:40)));
        edGuideVertex(p);edGuideVertex(frame[i]);
    }
    edGuideVertex(p);edGuideVertex(end);
    glEnd();
    glBegin(GL_LINE_LOOP);
    for(int i=0;i<4;i++)edGuideVertex(frame[i]);
    glEnd();
}

static void edGuideShape(const EdDoc *d,const EdItem *item,EdVec p,EdVec delta){
    const EdVersion *v=&d->now;
    EdRef ref=v->selected;
    glColor3ub(255,222,91);
    switch(ref.type){
    case ED_PLAYER:
    case ED_ACTOR:{
        int kind=edGuideKind(v,ref),xyz[3]={0};
        float lo[3],hi[3];
        if(kind>=0 && editorModelBounds(kind,lo,hi)){
            /* Forward transform of edPickModel, with its fixed pivot. */
            editorModelOffset(kind,xyz);
            glPushMatrix();
            glTranslated(p.x+xyz[0],p.y+xyz[1],p.z+xyz[2]);
            glRotated((item->field[3].value&4092)*(360./4096),0,0,1);
            glTranslated(-xyz[0],-xyz[1],-xyz[2]);
            edGuideBox((EdVec){lo[0],lo[1],lo[2]},(EdVec){hi[0],hi[1],hi[2]});
            glPopMatrix();
        }
        if(item->radius>0){
            glColor3ubv(edGuideInk[ED_ACTOR]);
            edGuideRing(p,item->radius,2);
        }
        break;
    }
    case ED_TRIGGER:
        if(item->radius>0)for(int i=0;i<3;i++)edGuideRing(p,item->radius,i);
        break;
    case ED_CAMERA:{
        const uint8_t *turn=v->lvl+(ref.id==16?0x44:0x50+16*ref.id);
        edGuideCamera(p,edShort(turn),edShort(turn+2));
        break;
    }
    case ED_EMITTER:
        /* Sound wave symbol, independent of attenuation. */
        glColor3ubv(edGuideInk[ED_EMITTER]);
        for(int i=1;i<=3;i++)edGuideRing(p,24*i,2);
        edGuideRing(p,24,0);
        edGuideRing(p,24,1);
        break;
    case ED_MOVER:{
        EdMover m;
        if(edGetMover(v->lvl,v->size,ref.id,d->city,&m)){
            const uint8_t *a=v->lvl+m.head-16;
            edGuideBox((EdVec){edMoverSigned(a),edMoverSigned(a+4),edMoverSigned(a+8)},
                       (EdVec){edMoverSigned(a+2),edMoverSigned(a+6),edMoverSigned(a+10)});
        }
        break;
    }
    case ED_BLOCK:{
        const EdSlot *s=d->terrain.slot+ref.id;
        edGuideBox((EdVec){s->x,s->y,s->z},(EdVec){s->x+256,s->y+256,s->z+256});
        /* Slots are emitted in order. Pull coplanar edges just forward. */
        glDepthRange(0,.999999);
        int first=0,end=d->terrain.triangles;
        while(first<end){
            int mid=first+(end-first)/2;
            if(d->terrain.tri[mid].slot<ref.id)first=mid+1;
            else end=mid;
        }
        for(int i=first;i<d->terrain.triangles;i++){
            const EdTriangle *t=d->terrain.tri+i;
            if(t->slot!=ref.id)break;
            glBegin(GL_LINE_LOOP);
            for(int j=0;j<3;j++)glVertex3i(t->p[j].x,t->p[j].y,t->p[j].z);
            glEnd();
        }
        break;
    }
    case ED_EVENT:{
        const EdEvent *e=d->events+ref.id;
        EdVec a=edAdd((EdVec){e->x,e->y,e->z},delta);
        EdVec b=edAdd((EdVec){e->x2,e->y2,e->z2},delta);
        if(e->shape==4)edGuideBox(a,b);
        if(e->shape==2){
            glBegin(GL_LINE_LOOP);
            edGuideVertex(a);glVertex3d(b.x,a.y,a.z);
            glVertex3d(b.x,b.y,a.z);glVertex3d(a.x,b.y,a.z);
            glEnd();
        }
        if(e->shape==3){
            glBegin(GL_LINES);edGuideVertex(a);edGuideVertex(b);glEnd();
            edGuideMark(b,ED_CAMERA,0);
        }
        break;
    }
    }
}

/* Draw in viewport pixels so even foreshortened axes end at the picker's
   exact tip. Triangles avoid driver-dependent wide line support on Windows. */
static void edGuideAxes(EdCamera c,EdVec p,double length){
    static const GLubyte rgb[][3]={{255,83,76},{98,235,119},{77,164,255}};
    double x,y,z;
    if(!(length>0) || !edProject(c,p,&x,&y,&z) || z<4 || z>60000)return;
    glDisable(GL_CLIP_PLANE0);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();glLoadIdentity();glOrtho(0,c.w,c.h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();glLoadIdentity();
    for(int i=0;i<3;i++){
        double u,v;
        if(!edProject(c,edAdd(p,edScale(edPickUnit(i),length)),&u,&v,NULL))continue;
        double dx=u-x,dy=v-y,n=dx*dx+dy*dy;
        if(n<=64)continue;
        double span=sqrt(n);
        dx/=span;dy/=span;
        glPushMatrix();
        glTranslated(x,y,0);
        glRotated(atan2(dy,dx)*(180/3.141592653589793),0,0,1);
        for(int outline=1;outline>=0;outline--){
            double base=span-fmin(13,span*.42)-outline;
            double width=1.5+outline,wing=fmin(5.5,span*.25)+outline;
            if(outline)glColor3ub(17,23,32);
            else glColor3ubv(rgb[i]);
            glRectd(0,-width,base+1,width);
            glBegin(GL_TRIANGLES);
            glVertex2d(base,-wing);glVertex2d(span,0);glVertex2d(base,wing);
            glEnd();
        }
        glPopMatrix();
    }
    edGuideMark((EdVec){x,y,0},0,1);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void edGuides(const EdDoc *d,EdCamera c,int type,int ceiling,EdVec delta,double length,int through,int wholeRoute){
    if(!d || !d->now.lvl)return;
    const EdVersion *v=&d->now;
    EdRef ref=v->selected;
    EdItem item;
    int selected=edItem(d,ref,&item) && item.location;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_LINE_BIT|GL_POINT_BIT|
                 GL_DEPTH_BUFFER_BIT|GL_TRANSFORM_BIT|GL_POLYGON_BIT);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glDisable(GL_LINE_STIPPLE);glDisable(GL_LINE_SMOOTH);glDisable(GL_POINT_SMOOTH);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);
    glLineWidth(1);
    if(through)glDisable(GL_DEPTH_TEST);
    int count[ED_TYPES]={1,edCount(v,0x14c),0,edCount(v,0x158),17,
                         edCount(v,0x1b0),d->terrain.movers,0,d->eventCount};
    for(int k=0;k<ED_TYPES;k++){
        if(type!=-1 && type!=k)continue;
        for(int i=0;i<count[k];i++){
            if(selected && ref.type==k && ref.id==i)continue;
            EdRef other={k,i,0};
            EdItem r;
            if(!edItem(d,other,&r) || !edBelowCut(&r,ceiling))continue;
            if(type==-1 && !through && (k==ED_ACTOR || k==ED_PLAYER)){
                float lo[3],hi[3];
                int kind=edGuideKind(v,other);
                if(kind>=0 && editorModelBounds(kind,lo,hi))continue;
            }
            edGuideMark((EdVec){r.x,r.y,r.z},k,0);
        }
    }
    if(selected){
        if(!item.movable)delta=(EdVec){0};
        EdVec p=edAdd((EdVec){item.x,item.y,item.z},delta);
        glEnable(GL_DEPTH_TEST);
        if(ref.type==ED_ACTOR || ref.type==ED_WAY)edGuideRoute(v,delta,through,wholeRoute);
        if(p.z<=ceiling)edGuideShape(d,&item,p,delta);
        if(p.z<=ceiling){
            if(through)glDisable(GL_DEPTH_TEST);
            edGuideMark(p,ref.type,1);
            if(item.movable)edGuideAxes(c,p,length);
        }
    }
    glPopAttrib();
}

#endif
