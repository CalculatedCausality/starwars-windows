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

#ifdef __SSE2__
#include <emmintrin.h>
#include <string.h>
// Pack a column per lane. Only the first three lanes carry output.
static inline __m128i pairAxes(const Matrix *matrix){
    const s16 (*m)[3]=matrix->m;
    return _mm_set_epi16(0,0,m[1][2],m[0][2],m[1][1],m[0][1],m[1][0],m[0][0]);
}
static inline __m128i lastAxes(const Matrix *matrix){
    const s16 *z=matrix->m[2];
    return _mm_set_epi32(0,z[2],z[1],z[0]);
}
// Accumulate in 32 bits. Poses shift the wrapped value; model
// points convert that same sum to float before scaling.
static inline __m128i projectAxes(__m128i pairs,__m128i last,int xy,int z){
    __m128i a=_mm_madd_epi16(pairs,_mm_set1_epi32(xy));
    __m128i b=_mm_madd_epi16(last,_mm_set1_epi32((u16)z));
    return _mm_add_epi32(a,b);
}
static inline __m128i boneAxes(__m128i pairs,__m128i last,s16 x,s16 y,s16 z){
    int xy=(u16)x | ((u32)(u16)y<<16);
    return _mm_srai_epi32(projectAxes(pairs,last,xy,z),12);
}
void composeBoneTransforms(Matrix *out,Matrix *parent,Matrix *local){
    __m128i pairs=pairAxes(parent),last=lastAxes(parent);
    Matrix result;
    for(int row=0;row<3;row++){
        const s16 *v=local->m[row];
        __m128i p=boneAxes(pairs,last,v[0],v[1],v[2]);
        // Narrow without saturation. Preserve the upper half of the final axis.
        int xy=_mm_cvtsi128_si32(_mm_shufflelo_epi16(p,_MM_SHUFFLE(0,0,2,0)));
        memcpy(result.m[row],&xy,sizeof xy);
        int z=_mm_cvtsi128_si32(_mm_srli_si128(p,8));
        if(row==2)storeBoneAxisEnd(&result,z);
        else result.m[row][2]=z;
    }
    __m128i p=boneAxes(pairs,last,local->t[0],local->t[1],local->t[2]);
    __m128i t=_mm_set_epi32(0,parent->t[2],parent->t[1],parent->t[0]);
    p=_mm_add_epi32(p,t);
    memcpy(result.t,&p,sizeof result.t);
    *out=result;
}
#else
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

#endif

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
