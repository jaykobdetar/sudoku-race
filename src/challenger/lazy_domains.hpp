#pragma once
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace lazy_domains {
inline __m256i ord(__m256i v){return _mm256_permute4x64_epi64(v,0xd8);}
inline void project(const uint16_t* cells,uint32_t* planes){
    for(int h=0;h<3;++h){
        alignas(32) uint16_t q[32]{};
        for(int r=0;r<3;++r)for(int s=0;s<3;++s)
            std::memcpy(q+9*r+3*s,cells+16*(3*h+s)+4*r,8);
        q[27]=0;
        auto lo=_mm256_load_si256((const __m256i*)q),hi=_mm256_load_si256((const __m256i*)(q+16));
        auto mask=_mm256_set1_epi16(255);
        auto ninth=ord(_mm256_packs_epi16(_mm256_cmpgt_epi16(lo,mask),_mm256_cmpgt_epi16(hi,mask)));
        planes[9*h+8]=_mm256_movemask_epi8(ninth);
        auto bytes=ord(_mm256_packus_epi16(lo&mask,hi&mask));
        for(int d=7;d>=0;--d){planes[9*h+d]=_mm256_movemask_epi8(bytes);bytes=_mm256_add_epi8(bytes,bytes);}
    }
}
constexpr int perm[6][3]={{0,1,2},{1,2,0},{2,0,1},{2,1,0},{0,2,1},{1,0,2}};
inline bool accept(const uint16_t* cells,const uint16_t* asserted,const uint16_t* active,const uint8_t* grid){
    uint16_t lines[6][3][3]{};
    for(int bx=0;bx<9;++bx){
        int band=bx/3,stack=bx%3;alignas(32) uint16_t box[16]{};
        auto* h=lines[band][stack];auto* v=lines[3+stack][band];
        for(int r=0;r<3;++r)for(int c=0;c<3;++c){
            int d=grid[27*band+3*stack+9*r+c]-1;
            if(unsigned(d)>=9)return false;
            int bit=1<<d;box[4*r+c]=bit;h[r]|=bit;v[c]|=bit;
        }
        for(int j=0;j<3;++j){box[4*j+3]=511^h[j];box[12+j]=511^v[j];}
        auto actual=_mm256_load_si256((const __m256i*)box);
        auto allowed=_mm256_loadu_si256((const __m256i*)(cells+16*bx));
        auto known=_mm256_loadu_si256((const __m256i*)(asserted+16*bx))&_mm256_set_epi16(0,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1);
        if(!_mm256_testc_si256(allowed,actual)||!_mm256_testc_si256(actual,known))return false;
    }
    for(int a=0;a<6;++a)for(int k=0;k<6;++k){
        int use=lines[a][0][perm[k][0]]&lines[a][1][perm[k][1]]&lines[a][2][perm[k][2]];
        if(use&~active[8*a+k])return false;
    }
    return true;
}
}
