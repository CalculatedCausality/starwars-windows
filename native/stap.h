static EdPreview lostBike,lostRider,lostPilot;
static void channelCastFree(void){
    tdFreePieces(&lostVehicle);
    if(lostBike.list)glDeleteLists(lostBike.list,1);
    if(lostRider.list)glDeleteLists(lostRider.list,1);
    if(lostPilot.list)glDeleteLists(lostPilot.list,1);
    lostBike=lostRider=lostPilot=(EdPreview){0};
    riverCastFree();
}
/* The STAP's two branches share bone 1. Bones 2..20 are the entire
   pilot; 21..23 are the footboard, column and twin blasters. */
static int lostBakeBike(void){
    BodyKind kind;
    ModelBone pose[32];
    if(!riverKind(&kind,22,"stap.baf",24) || !edSamplePose(&kind,0,0,pose))return 0;
    if(!tdBakePieces(&lostVehicle,&kind,0))return 0;
    ModelBone *original=kind.model.bones;
    kind.model.bones=pose;
    for(int i=2;i<=20;i++)pose[i].part=-1;
    if(!edBakePose(&lostBike,&kind,pose,lostVehicleBones) || lostBike.high[1]<210)return 0;
    for(int i=2;i<=23;i++)pose[i].part=i<=20?original[i].part:-1;
    if(!edBakePreview(&lostPilot,&kind,pose) || lostPilot.high[2]<220)return 0;

    /* Bend Obi-Wan's own rest rig in 4096ths of a turn. Match the grips
       at (+/-55,-68,171) and the sloping steps at (+/-38,-47,17).
       The left and right limbs have slightly different lengths. */
    if(!riverKind(&kind,21,"obiwan.baf",26))return 0;
    memcpy(pose,kind.model.bones,26*sizeof *pose);
    kind.model.bones=pose;
    for(int j=11;j<=16;j++)pose[j].part=-1;
    pose[0].place.y-=108;
    pose[0].place.z-=2;
    pose[7].angles=(SVec){272,0,-424,0};
    pose[8].angles.x=1040;
    pose[9].angles.x=-600;
    pose[17].angles=(SVec){268,0,392,0};
    pose[18].angles.x=1028;
    pose[19].angles.x=-600;
    pose[20].angles=(SVec){456,0,-120,0};
    pose[21].angles.x=-152;
    pose[22].angles=(SVec){-304,0,120,0};
    pose[23].angles=(SVec){524,0,120,0};
    pose[24].angles.x=-280;
    pose[25].angles=(SVec){-244,0,-120,0};
    return edBakePreview(&lostRider,&kind,pose) && lostRider.high[2]>210;
}

static SpaceVec lostCastPoint(SpaceVec origin,float bearing,float x,float y,float z){
    float c=cosf(bearing),s=sinf(bearing);
    return spaceAdd(origin,(SpaceVec){c*x+s*y,c*y-s*x,z});
}
/* In the mounted rig the keel is at -120 and the rider's crown at 221. */
static const float lostBikeScale=.0083f,lostHover=1.26f;
enum { STAP_BIKE_PARTS=0xe00000u }; // 21..23 only; no rider
static float stapLift(unsigned tick){return lostHover+.032f*sinf(tick*.12f);}
static void lostDrawBike(SpaceVec base,float bearing,float lean,GLuint rider,unsigned tick){
    base.z+=stapLift(tick);
    riverCastBegin(base,bearing,lostBikeScale);
    glTranslatef(0,0,92);
    glRotatef(57.29578f*lean,0,1,0);
    glTranslatef(0,0,-92);
    glCallList(lostBike.list);
    if(rider)glCallList(rider);
    glPopMatrix();
    glPopAttrib();
}
static void lostSTAP(SpaceVec base,float bearing,float lean,int aboard,unsigned tick){
    lostDrawBike(base,bearing,lean,aboard?lostRider.list:0,tick);
}
static void lostScout(SpaceVec base,float bearing,unsigned tick){
    lostDrawBike(base,bearing,0,lostPilot.list,tick);
}
static SpaceVec lostSTAPMuzzle(SpaceVec base,float bearing,float lean,int side,unsigned tick){
    /* Rotate the barrel tips about the same pivot as the footboard. */
    float x=side<0?-38:36,s=sinf(lean),c=cosf(lean);
    return lostCastPoint(base,bearing,(x*c+95*s)*lostBikeScale,211*lostBikeScale,
                         stapLift(tick)+(92+95*c-x*s)*lostBikeScale);
}
static TdWreck *breakBike(SpaceVec base,float yaw,unsigned tick,SVec at){
    TdWreck *w=tdSnapshot(&lostVehicle,TD_OBI,base,yaw,lostBikeScale);
    tdLaunch(w,lostVehicleBones,scV(0,0,stapLift(tick)/lostBikeScale),at,1,
             STAP_BIKE_PARTS);
    return w;
}
static void lostWake(const LostMission *m,SpaceView v){
    if(m->aboard && m->walking && m->p.y>10 && m->p.y<171){
        for(int j=0;j<12;j++)for(int side=-1;side<=1;side+=2){
            float d=(j+(m->tick%4)*.25f)*.26f;
            SpaceVec a=spaceAdd(m->p,lostRotate(scV(side*(.35f+.32f*d),-d,.065f),m->heading));
            spaceGlow(a,v.right,v.up,.27f+.14f*d,scV(.63f,.87f,.83f),.29f*(1-d*.29f));
        }
    }
}
