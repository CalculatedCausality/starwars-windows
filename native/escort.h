// The point visibility test can pass even when the Queen's shoulder
// catches the corner. Check her full radius and the deck at each step.
static int cityClear(Actor *a,SVec from,SVec to){
    if(findSphereSweepHitFace(&from,&to,102,a->body->radius,3,2,1))return 0;
    int dx=to.x-from.x,dy=to.y-from.y,n=1+max(abs(dx),abs(dy))/64;
    for(int i=1;i<=n;i++){
        SVec p={from.x+dx*i/n,from.y+dy*i/n,to.z};
        FaceHit hit=a->under;
        findGroundFaceAtPoint(&p,&hit);
        if(!hit.face || hit.distance < -32 || hit.distance > 32 ||
           (((Face*)hit.face)->flags&FACE_FALL))return 0;
    }
    return 1;
}

// Only while following the player south into the bend. The ordinary
// pathfinder still handles a blocked waypoint or an obstructed second leg.
int cityDetour(Actor *a,SVec *to){
    if(!mission.cityEscort || a->scriptNumber!=74 || a->label!=17 ||
       a->spawn->wayCount!=7 || a->state!=ACTOR_ACTS || a->health<=0 ||
       a->flags&(ACTOR_PUSHED|ACTOR_FALLING|ACTOR_JUMPING|ACTOR_FLIES))return 0;
    SVec bend=a->spawn->way[5];
    if(abs(a->at.x-bend.x)>256 || a->at.y<=bend.y+258 || a->at.y>bend.y+768 ||
       abs(a->at.z-bend.z)>32 || to->x<=bend.x || to->x>a->spawn->way[6].x+256 ||
       abs(to->y-bend.y)>256 || abs(to->z-bend.z)>32)return 0;
    if(cityClear(a,a->at,*to) || !cityClear(a,a->at,bend) || !cityClear(a,bend,*to))return 0;
    printf("Junction %u from %d %d via %d %d to %d %d\n",ticks,
        a->at.x,a->at.y,bend.x,bend.y,to->x,to->y);
    *to=bend;
    return 1;
}
