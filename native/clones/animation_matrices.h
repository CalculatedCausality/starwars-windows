#pragma once

// Fixed-point bone transforms, adapted from game_57738.c (MIT, see native/LICENSE).
void buildEulerTransformMatrix(Matrix *m,SVec *angles,SVec *place){
    SinCos x=modelAngles[(angles->x&4095)>>2];
    SinCos y=modelAngles[(angles->y&4095)>>2];
    SinCos z=modelAngles[(angles->z&4095)>>2];
    s32 cc=y.cos*z.cos>>12,cs=y.cos*z.sin>>12;
    s32 sc=y.sin*z.cos>>12,ss=y.sin*z.sin>>12;
    m->t[0]=place->x;
    m->t[1]=place->y;
    m->t[2]=place->z;
    m->m[0][0]=cc-(x.sin*ss>>12);
    m->m[0][1]=sc+(x.sin*cs>>12);
    m->m[0][2]=-z.sin*x.cos>>12;
    m->m[1][0]=-x.cos*y.sin>>12;
    m->m[1][1]=y.cos*x.cos>>12;
    m->m[1][2]=x.sin;
    m->m[2][0]=cs+(x.sin*sc>>12);
    m->m[2][1]=ss-(x.sin*cc>>12);
    m->m[2][2]=z.cos*x.cos>>12;
}

void buildEulerRotationMatrix(Matrix *m,SVec *angles){
    SVec origin={0};
    buildEulerTransformMatrix(m,angles,&origin);
}

// Composition and scaling store the last element as a full word. Euler
// construction above leaves the neighbouring half-word untouched.
static void storeBoneAxisEnd(Matrix *m,s32 value){
    m->m[2][2]=(s16)value;
    m->turn=(u32)value>>16;
}

static s32 projectBoneAxis(const Matrix *parent,int column,s32 x,s32 y,s32 z){
    return (parent->m[0][column]*x+parent->m[1][column]*y+parent->m[2][column]*z)>>12;
}

void composeBoneTransforms(Matrix *out,Matrix *parent,Matrix *local){
    Matrix result; // Either input may also be the destination.
    for(int row=0;row<3;row++){
        const s16 *v=local->m[row];
        result.m[row][0]=projectBoneAxis(parent,0,v[0],v[1],v[2]);
        result.m[row][1]=projectBoneAxis(parent,1,v[0],v[1],v[2]);
        s32 last=projectBoneAxis(parent,2,v[0],v[1],v[2]);
        if(row==2)storeBoneAxisEnd(&result,last);
        else result.m[row][2]=last;
    }
    for(int i=0;i<3;i++)
        result.t[i]=parent->t[i]+projectBoneAxis(parent,i,(s16)local->t[0],(s16)local->t[1],(s16)local->t[2]);
    *out=result;
}

void scaleMatrixAxes(Matrix *m,s16 *scale){
    s32 factors[]={scale[0],scale[1],scale[2]};
    int axis=0;
    while(axis<3 && factors[axis]>=4090 && factors[axis]<4102)axis++;
    if(axis==3)return;
    for(int col=0;col<3;col++)for(int row=0;row<3;row++){
        s32 value=m->m[row][col]*factors[col]>>12;
        if(row==2 && col==2)storeBoneAxisEnd(m,value);
        else m->m[row][col]=value;
    }
}
