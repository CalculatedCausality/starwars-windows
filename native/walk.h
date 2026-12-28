// Native walking controller. Project the foot onto nearby walkable triangles
// and keep a body radius away from steep faces at torso height.
typedef struct {
    Vec a,b,c;
    float left,right,front,back,low,high,area;
    int wall;
} Surface;
static Surface *surfaces;
static unsigned surfaceCount;
static Instance *hero;
static int following;
static float min3(float a,float b,float c){return fminf(a,fminf(b,c));}
static float max3(float a,float b,float c){return fmaxf(a,fmaxf(b,c));}
static void buildSurfaces(void){
    surfaces=calloc(vertices/3,sizeof *surfaces);
    CHECK(surfaces);
    for(unsigned i=0;i<vertices;i+=3){
        Vec a=mesh[i].p,b=mesh[i+1].p,c=mesh[i+2].p;
        float nx=(b.y-a.y)*(c.z-a.z)-(c.y-a.y)*(b.z-a.z);
        float ny=(b.z-a.z)*(c.x-a.x)-(c.z-a.z)*(b.x-a.x);
        float nz=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);
        if(!nx && !ny && !nz)continue;
        int wall=nx*nx+ny*ny>1.2f*nz*nz;
        if(!wall && (faceFlags[i/3]&(FACE_NO_STAND|FACE_WATER))) continue;
        surfaces[surfaceCount++]=(Surface){a,b,c,
            min3(a.x,b.x,c.x),max3(a.x,b.x,c.x),min3(a.y,b.y,c.y),max3(a.y,b.y,c.y),
            min3(a.z,b.z,c.z),max3(a.z,b.z,c.z),nz,wall};
    }
}
static float edgeDistance2(Vec p,Vec a,Vec b){
    float x=b.x-a.x,y=b.y-a.y,l=x*x+y*y;
    float t=l?((p.x-a.x)*x+(p.y-a.y)*y)/l:0;
    t=fminf(1,fmaxf(0,t));
    float dx=p.x-a.x-t*x,dy=p.y-a.y-t*y;
    return dx*dx+dy*dy;
}
static int tryStep(float dx,float dy){
    Vec p=hero->position;
    p.x+=dx;p.y+=dy;
    float radius=hero->kind->radius,ground=-INFINITY;
    for(unsigned i=0;i<surfaceCount;i++){
        Surface *s=surfaces+i;
        if(p.x<s->left-radius || p.x>s->right+radius ||
           p.y<s->front-radius || p.y>s->back+radius)continue;
        Vec a=s->a,b=s->b,c=s->c;
        if(s->wall){
            if(s->high<=p.z+36 || s->low>=p.z+hero->kind->height)continue;
            if(min3(edgeDistance2(p,a,b),edgeDistance2(p,b,c),edgeDistance2(p,c,a))<radius*radius)
                return -1;
            continue;
        }
        float u=((p.x-a.x)*(c.y-a.y)-(p.y-a.y)*(c.x-a.x))/s->area;
        float v=((b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x))/s->area;
        if(u<0 || v<0 || u+v>1)continue;
        float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
        if(z<=p.z+36 && z>=p.z-64) ground=fmaxf(z,ground);
    }
    if(!isfinite(ground))return 0;
    p.z=ground;
    hero->position=p;
    return 1;
}
static void walk(float dx,float dy){
    int steps=(int)ceilf(hypotf(dx,dy)/10);
    Vec from=hero->position;
    for(int j=0;j<steps;j++){
        if(dx)tryStep(dx/steps,0);
        if(dy)tryStep(0,dy/steps);
    }
    float x=hero->position.x-from.x,y=hero->position.y-from.y;
    int clip=0;
    if(x || y){
        hero->heading=lroundf(-atan2f(x,y)*(4096/6.2831853f));
        clip=8;
    }
    if(clip!=hero->clip) playClip(hero,clip);
}
static void follow(void){
    float d=480*cosf(pitch);
    Vec p=hero->position;
    eye=(Vec){p.x-d*sinf(yaw),p.y-d*cosf(yaw),p.z+125-480*sinf(pitch)};
}
static void testWalk(void){
    Vec start=hero->position;
    walk(0,600);
    CHECK(hero->position.y==start.y+600 && hero->position.z==start.z+256 && hero->clip==8);
    walk(1200,0);
    CHECK(tryStep(10,0)==-1 && hero->position.x<=-6456-hero->kind->radius);
    printf("Walk: climbed 256, wall blocked at x=%.0f\n",hero->position.x);
    walk(0,0);
    CHECK(hero->clip==0);
    hero->position=start;
    hero->heading=D_8009A9A0->spawns[126]->around;
}
