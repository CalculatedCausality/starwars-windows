/* Clip a triangle against Z before projection. Preserve winding and
   interpolate both the atlas coordinates and baked vertex lighting. */
static int editorClip(const WebVertex tri[3],WebVertex out[4],float z){
    int n=0;
    for(int i=0;i<3;i++){
        const WebVertex *a=&tri[(i+2)%3],*b=tri+i;
        float az=a->position[2],bz=b->position[2];
        if((az<z && bz>z) || (az>z && bz<z)){
            float t=(z-az)/(bz-az);
            WebVertex p=*a;
            for(int k=0;k<2;k++){
                p.position[k]+=t*(b->position[k]-a->position[k]);
                p.uvq[k]+=t*(b->uvq[k]-a->uvq[k]);
            }
            p.position[2]=z;
            for(int k=0;k<4;k++)p.color[k]=(int)(.5f+a->color[k]+t*(b->color[k]-a->color[k]));
            out[n++]=p;
        }
        if(bz<=z)out[n++]=*b;
    }
    return n;
}
