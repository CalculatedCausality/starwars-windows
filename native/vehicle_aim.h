// Metres, +Y forward. A lower cost favours targets near the centre line.
static float vehicleAimCost(float x,float y,float range,float reach){
    if(y<0 || range>reach || fabsf(x)>6+.64f*y)return -1;
    return range+.35f*fabsf(x);
}
