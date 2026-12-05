#pragma once
#include "lazy_domains.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace fast_branch {
struct Pick {int a,d,n;};
struct Clues {int w[9]{},second=99,first=99,total=0,active=0,sparse=0,near=0,thin=0;unsigned planes[27];};
inline int count(unsigned x){return __builtin_popcount(x);}
inline unsigned axial(__m128i x,int d){
    __m128i bit=_mm_set1_epi16(short(1u<<d));return unsigned(_mm_movemask_epi8(_mm_cmpeq_epi16(x&bit,bit)))&0x555;
}
inline Clues count_cells(const uint16_t* boxes){
    Clues g;lazy_domains::project(boxes,g.planes);
    for(int d=0;d<9;++d){int n=count(g.planes[d])+count(g.planes[d+9])+count(g.planes[d+18]);g.w[d]=n;g.total+=n;
        if(n<=9)continue;++g.active;g.sparse+=n<=16;g.thin+=n<=20;
        if(n<g.first){g.second=g.first;g.first=n;}else if(n<g.second)g.second=n;
    }
    for(int n:g.w)g.near+=(n>9 && n<=g.first+3);
    return g;
}
inline int axis_total(const uint16_t* p){
    uint64_t lower;uint32_t tail;std::memcpy(&lower,p,8);std::memcpy(&tail,p+4,4);
    return __builtin_popcountll(lower)+count(tail);
}
template<unsigned F>inline int lookup(int k,int x){
    if(!(F&(1u<<k)))return 0;
    return LUT[k][std::min(x,96)];
}
template<unsigned F,int BANDWIDTH,int GAP,int STRATEGY>
inline int select(const uint16_t* boxes,const uint16_t* axes,int default_axis,int default_bit,Pick* out,int* signals){
    Clues g=count_cells(boxes);int ref=__builtin_ctz(unsigned(default_bit));int diff=g.w[ref]-g.first;
    if(signals){int orig[]={g.first,g.second,g.w[ref],diff,g.sparse,g.near,g.thin,g.active,g.total,0,0,0,0,0,0,0};
        std::copy_n(orig,16,signals);}
    if(g.first==99 || diff<GAP)return 0;
    int axis_score[6]{};__m128i cfg[6];
    for(int a=0;a<6;++a){
        cfg[a]=_mm_loadu_si128((const __m128i*)(axes+8*a));
        axis_score[a]=lookup<F>(2,axis_total(axes+8*a))+lookup<F>(14,a==default_axis);
    }
    int best=-100000000,second=-100000000,ref_score=-100000000;Pick answer{-1,-1,0};
    for(int d=0;d<9;++d){
        int w=g.w[d];if(w<=9 || (BANDWIDTH>=0 && w>g.first+BANDWIDTH))continue;
        int width[6],h=0,v=0,ones=0,twos=0;
        for(int a=0;a<6;++a){
            width[a]=count(axial(cfg[a],d));(a<3?h:v)+=width[a];ones+=width[a]==1;twos+=width[a]==2;
        }
        if(h+v<=6)continue;
        int b1=0,b2=0,hi=0;
        if constexpr(F&((1u<<9)|(1u<<10)|(1u<<11))){
            for(int b=0;b<3;++b)for(int s=0;s<3;++s){
                int n=count(g.planes[9*b+d]&(0x1c0e07u<<(3*s)));b1+=n==1;b2+=n==2;hi=std::max(hi,n);
            }
        }
        int base=lookup<F>(3,w)+lookup<F>(4,h+v)+lookup<F>(5,twos)+lookup<F>(6,ones)+lookup<F>(9,b2)+lookup<F>(10,hi)+lookup<F>(11,b1)+lookup<F>(13,d==ref)+lookup<F>(27,std::abs(h-v));
        int orientation[2]={lookup<F>(7,h)+lookup<F>(8,v),lookup<F>(7,v)+lookup<F>(8,h)};
        for(int a=0;a<6;++a)if(width[a]>1){
            bool def=(a==default_axis && d==ref);
            int score=2*(base+axis_score[a]+orientation[a/3]+lookup<F>(1,width[a]))+def;
            if constexpr(STRATEGY==1)score=-200*(w-g.first)-23*width[a]-(a<3?v:h)+def;
            if constexpr(STRATEGY==2)score=-95*(w-g.first)-30*width[a]-5*(a<3?v:h)-axis_total(axes+8*a)+def;
            if(def)ref_score=score;
            if(score>best){second=best;best=score;answer={a,d,width[a]};}else if(score>second)second=score;
        }
    }
    if(answer.a<0)return 0;
    if(signals){signals[9]=best;signals[10]=second;signals[11]=ref_score;signals[12]=best-second;
        signals[13]=(ref_score< -90000000?32767:std::min(32767,best-ref_score));signals[14]=g.w[answer.d];signals[15]=answer.n;}
    *out=answer;return 1;
}
}
