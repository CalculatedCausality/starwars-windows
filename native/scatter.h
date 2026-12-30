// A five-port muzzle fitted to the repeater's animated hand part. In the
// four player meshes the barrel runs along local +Y, -Z. Qui-Gon's is shorter.
static void scatterRing(const Matrix *pose,int x,int y,int z,int radius,int length,
                        unsigned metal,unsigned face){
    static const int ring[][2]={{8,0},{6,6},{0,8},{-6,6},{-8,0},{-6,-6},{0,-8},{6,-6}};
    Vec end[8];
    glBegin(GL_QUAD_STRIP);
    for(int j=0;j<=8;j++){
        int i=j&7;
        int dx=ring[i][0]*radius/8,dy=ring[i][1]*radius/8;
        float shade=.74f+.03f*ring[i][0]-.012f*ring[i][1];
        glColor3ub((metal>>16)*shade,((metal>>8)&255)*shade,(metal&255)*shade);
        Vec v=transform(pose,x+dx,y+dy,z+dy*3/8);
        glVertex3f(v.x,v.y,v.z);
        v=end[i]=transform(pose,x+dx,y+dy+length*3/8,z+dy*3/8-length);
        glVertex3f(v.x,v.y,v.z);
    }
    glEnd();
    glColor3ub(face>>16,face>>8,face);
    glBegin(GL_TRIANGLE_FAN);
    for(int j=0;j<8;j++)glVertex3f(end[j].x,end[j].y,end[j].z);
    glEnd();
}
static void drawScatter(void){
    Player *p=D_8007A7A8;
    Body *b=p->body;
    if(!scatterEnabled || p->weapon!=WEAPON_SCATTER || !b || !(b->flags&BODY_THERE))return;
    int bone=findBodyBoneByKind(b,D_8007A258[WEAPON_SCATTER].bone);
    if(!bone || bone>=32 || !(b->skeleton->drawn&(1u<<bone)))return;
    const Matrix *pose=b->skeleton->bones+bone;
    int y=p->who==QUI_GON?29:32,z=p->who==QUI_GON?-24:-34;
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    scatterRing(pose,1,y-3,z+8,16,13,0x546683,0x26364e);
    scatterRing(pose,1,y-1,z+4,17,4,0xd89d52,0x6f492b);
    static const int port[][2]={{0,0},{9,0},{-9,0},{0,9},{0,-9}};
    for(int i=0;i<5;i++){
        int x=port[i][0]+1,v=y+port[i][1]+1,w=z+port[i][1]*3/8-4;
        scatterRing(pose,x,v,w,4,12,0x8b9db8,0x151c28);
        scatterRing(pose,x,v+4,w-11,5,3,0xc18440,0xf4b85d);
        scatterRing(pose,x,v+5,w-14,3,1,0x3c2924,0x120e12);
    }
    glPopAttrib();
}
