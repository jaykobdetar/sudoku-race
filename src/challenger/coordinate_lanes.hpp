#pragma once
#include "joint_digits.hpp"
namespace coordinate_lanes {
using V=__m256i;using joint_digits::Domains;
constexpr auto perm_id=[](){std::array<std::array<int,3>,2> a{};for(int p=0;p<6;++p){
    int r=ternary::perm[p][0],y=ternary::perm[p][1];a[y==(r+1)%3?0:1][r]=p;}return a;}();
inline V const16(unsigned x){return _mm256_set1_epi16(x);}
inline V expand0(unsigned a,unsigned b,unsigned c){return _mm256_set1_epi64x(uint64_t(a)|(uint64_t(b)<<16)|(uint64_t(c)<<32));}
inline V expand1(unsigned a,unsigned b,unsigned c){constexpr uint64_t k=UINT64_C(0x0001000100010001);return _mm256_setr_epi64x(a*k,b*k,c*k,0);}
template<int x,int y>inline V shift(V a){
    constexpr int dx=x==0?1:2,dy=y==0?1:2;
    const auto sh=_mm256_setr_epi8(2*dx,2*dx+1,2*((1+dx)%3),2*((1+dx)%3)+1,2*((2+dx)%3),2*((2+dx)%3)+1,6,7,
        8+2*dx,9+2*dx,8+2*((1+dx)%3),9+2*((1+dx)%3),8+2*((2+dx)%3),9+2*((2+dx)%3),14,15,
        2*dx,2*dx+1,2*((1+dx)%3),2*((1+dx)%3)+1,2*((2+dx)%3),2*((2+dx)%3)+1,6,7,
        8+2*dx,9+2*dx,8+2*((1+dx)%3),9+2*((1+dx)%3),8+2*((2+dx)%3),9+2*((2+dx)%3),14,15);
    if constexpr(dy==1)a=_mm256_permute4x64_epi64(a,_MM_SHUFFLE(3,0,2,1));else a=_mm256_permute4x64_epi64(a,_MM_SHUFFLE(3,1,0,2));
    return _mm256_shuffle_epi8(a,sh);
}
inline void reduce0(V a,uint16_t* q){
    V s=a|_mm256_permute4x64_epi64(a,_MM_SHUFFLE(1,0,3,2));s|=_mm256_permute4x64_epi64(s,_MM_SHUFFLE(2,3,0,1));
    q[0]=_mm256_extract_epi16(s,0);q[1]=_mm256_extract_epi16(s,1);q[2]=_mm256_extract_epi16(s,2);
}
inline void reduce1(V a,uint16_t* q){
    a|=_mm256_srli_epi64(a,16)|_mm256_srli_epi64(a,32);
    q[0]=_mm256_extract_epi16(a,0);q[1]=_mm256_extract_epi16(a,4);q[2]=_mm256_extract_epi16(a,8);
}
inline unsigned reduce(V a){
    auto b=_mm_or_si128(_mm256_castsi256_si128(a),_mm256_extracti128_si256(a,1));
    b|=_mm_srli_si128(b,8);b|=_mm_srli_si128(b,4);b|=_mm_srli_si128(b,2);return _mm_extract_epi16(b,0);
}
struct Join{
    V a[3][3]{},keep[3][3]{},h0[2],h1[2],h2[2][3],seen0[2]{},seen1[2]{},seen2[2][3]{};
    template<int x,int y>inline void sign(){
        V ay[3],az[3],h=h0[x]&h1[y];
        for(int i=0;i<3;++i){ay[i]=shift<x,y>(a[1][i]);az[i]=shift<1-x,1-y>(a[2][i]);}
        for(int k=0;k<3;++k){
            V first=a[0][k]&h;int j=(k+1)%3,l=(k+2)%3;
            V z=first&ay[j]&az[l]&h2[0][k],w=first&ay[l]&az[j]&h2[1][k];
            seen2[0][k]|=z;seen2[1][k]|=w;V any=z|w;keep[0][k]|=any;seen0[x]|=any;seen1[y]|=any;
            keep[1][j]|=shift<1-x,1-y>(z);keep[2][l]|=shift<x,y>(z);
            keep[1][l]|=shift<1-x,1-y>(w);keep[2][j]|=shift<x,y>(w);
        }
    }
};
inline bool run(Domains& g){
    Join h;V local[3][6][3];
    for(int s=0;s<3;++s){
        V bx[3],by[3];for(int c=0;c<3;++c){auto x=g.box[s],y=g.box[3+s];bx[c]=expand0(x[c],x[c+3],x[c+6]);by[c]=expand1(y[c],y[c+3],y[c+6]);}
        for(int v=0;v<6;++v){auto pv=ternary::perm[v];V vxy=const16(g.axis[3+s][v])&bx[pv[0]]&by[pv[1]];
            for(int z=0;z<3;++z){V t=vxy&const16(g.box[6+s][3*z+pv[2]]);local[s][v][z]=t;h.a[s][z]|=t;}}
    }
    for(int k=0;k<2;++k){auto id=perm_id[k];h.h0[k]=expand0(g.axis[0][id[0]],g.axis[0][id[1]],g.axis[0][id[2]]);
        h.h1[k]=expand1(g.axis[1][id[0]],g.axis[1][id[1]],g.axis[1][id[2]]);for(int z=0;z<3;++z)h.h2[k][z]=const16(g.axis[2][id[z]]);}
    h.sign<0,0>();h.sign<0,1>();h.sign<1,0>();h.sign<1,1>();
    if(reduce(h.keep[0][0]|h.keep[0][1]|h.keep[0][2])!=511)return false;
    for(int side=0;side<2;++side){uint16_t m[3],n[3];reduce0(h.seen0[side],m);reduce1(h.seen1[side],n);
        for(int i=0;i<3;++i){int k=perm_id[side][i];g.axis[0][k]=m[i];g.axis[1][k]=n[i];g.axis[2][k]=reduce(h.seen2[side][i]);}}
    for(int s=0;s<3;++s){V x[3]{},y[3]{},z[3][3]{};
        for(int v=0;v<6;++v){V sum=_mm256_setzero_si256();auto p=ternary::perm[v];for(int k=0;k<3;++k){V t=local[s][v][k]&h.keep[s][k];sum|=t;z[p[2]][k]|=t;}
            x[p[0]]|=sum;y[p[1]]|=sum;g.axis[3+s][v]=reduce(sum);}
        for(int c=0;c<3;++c){uint16_t a[3],b[3];reduce0(x[c],a);reduce1(y[c],b);for(int r=0;r<3;++r){
            g.box[s][3*r+c]=a[r];g.box[3+s][3*r+c]=b[r];g.box[6+s][3*r+c]=reduce(z[c][r]);}}
    }return true;
}
}
