// Keep X intact: handlePlayerJumpSidestepAndUse reads its sign for left/right.
static int sidestepAction(int modifier,int x){
    return modifier && x ? ACTION_SIDESTEP : 0;
}
