/* Cast banks release the level after baking. Keep textured local meshes
   and the bounds used by the campaign's falling pieces. */
enum { TD_BONES=24 };
typedef struct {
    GLuint list[TD_BONES];
    ModelPart shape[TD_BONES];
    s16 *points[TD_BONES]; /* Only armour needs per-vertex ground contact. */
    s16 scale[3];
    int bones,terrain,armour;
    u32 visible;
} TdDroid;
static BreakRig castRig(const TdDroid *d){
    return (BreakRig){NULL,d->shape,d->points,d->bones,d->armour};
}
static void tdFreePieces(TdDroid *d){
    for(int j=1;j<d->bones;j++){
        if(d->list[j])glDeleteLists(d->list[j],1);
        free(d->points[j]);
    }
    *d=(TdDroid){0};
}
static int tdBakePieces(TdDroid *d,BodyKind *kind,int armour){
    Model *model=&kind->model;
    if(model->boneCount>TD_BONES)return 0;
    d->bones=model->boneCount;
    d->armour=armour;
    for(int k=0;k<3;k++)d->scale[k]=kind->scale;
    Matrix identity={.m={{4096,0,0},{0,4096,0},{0,0,4096}}};
    for(int j=1;j<model->boneCount;j++){
        int part=model->bones[j].part;
        if(part<0)continue;
        d->shape[j]=model->parts[part];
        if(armour){
            const ModelPart *s=d->shape+j;
            if(!s->pointCount)continue;
            if(s->center.pad || s->at<0)return 0;
            size_t bytes=s->pointCount*6;
            d->points[j]=malloc(bytes);
            if(!d->points[j])return 0;
            memcpy(d->points[j],modelCoordinates(modelBank(model),s),bytes);
        }
        for(unsigned k=0;k<materialCount;k++)materials[k].count=0;
        addPart(model,part,&identity,0xffffffff,0,NULL);
        EdPreview mesh={0};
        int ok=edBakeMesh(&mesh);
        d->list[j]=mesh.list;
        if(!ok)return 0;
        d->visible|=1u<<j;
    }
    return 1;
}
static void tdPartMatrix(const Matrix *a,float lift){
    GLfloat mat[16]={0};
    for(int k=0;k<3;k++){
        for(int n=0;n<3;n++)mat[4*k+n]=a->m[k][n]/4096.f;
        mat[12+k]=a->t[k];
    }
    mat[14]+=lift;mat[15]=1;
    glMultMatrixf(mat);
}
static void drawCastPiece(const TdDroid *d,const FallingPart *p,float lift){
    glPushMatrix();
    tdPartMatrix(&p->pose,lift);
    glCallList(d->list[p->bone]);
    glPopMatrix();
}
static void drawFlyingPieces(const TdDroid *d,const Matrix *bones,u32 seed,int age,float span){
    FallingPart part[TD_BONES]={0};
    int count=breakModel(part,castRig(d),bones,d->visible,-1,(SVec){0},(Vec){0},lroundf(span),seed,age);
    for(int j=0;j<count;j++)drawCastPiece(d,part+j,0);
}
