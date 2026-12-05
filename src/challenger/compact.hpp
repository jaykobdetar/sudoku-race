#pragma once
#include "ternary.hpp"
#include <cstring>
namespace compact {
using ternary::Word;
using ternary::Domain;
struct Tables {
    alignas(32) Word factors[3][512][8]{},chosen[64][8]{};
    Word neighbors[27]{};
    uint8_t reverse[256]{}, offsets[27][3]{}, compat[3][64][3]{}, config[3][2]{};
    uint16_t projection[512]{};
    constexpr Tables() {
        for(int s=0;s<3;++s)for(int box=0;box<512;++box) for(int h=0;h<6;++h)
            factors[s][box][h]=ternary::table.coord[s][(box>>(3*ternary::perm[h][s]))&7];
        for(int m=0;m<64;++m)for(int h=0;h<6;++h)chosen[m][h]=(m&(1<<h))?~0u:0u;
        for(int i=0;i<256;++i)for(int j=0;j<8;++j)if(i&(1<<j))reverse[i]|=1<<(7-j);
        for(int x=0;x<27;++x) {
            Word n=ternary::full;
            for(int s=0;s<3;++s){int v=x/ternary::stride[s]%3;offsets[x][s]=v;n&=~ternary::table.coord[s][1<<v];}
            neighbors[x]=n;
        }
        for(int x=0;x<3;++x) {
            int other[2]{},n=0;for(int y=0;y<3;++y)if(y!=x)other[n++]=y;
            for(int high=0;high<2;++high)for(int p=0;p<6;++p)
                if(ternary::perm[p][0]==x && ternary::perm[p][1]==other[high])config[x][high]=p;
        }
        for(int s=0;s<3;++s)for(int m=0;m<64;++m)for(int x=0;x<3;++x)
            for(int rank=0;rank<8;++rank)if(m&(1<<config[x][(rank>>s)&1]))compat[s][m][x]|=1<<rank;
        for(int w=0;w<512;++w) {
            int p0=0,p1=0;
            for(int j=0;j<9;++j)if(w&(1<<j)){p0|=1<<(j%3);p1|=1<<(j/3);}
            projection[w]=p0|(p1<<3);
        }
    }
};
inline constexpr Tables lut{};
template<bool bands,bool compressed,bool skip_clean>
inline bool filter(Domain& d) {
    __m256i pr[3]; Word allowed[3]{};
    for(int b=0;b<3;++b) {
        auto p=_mm256_and_si256(ternary::vector(lut.factors[0][d.cells[3*b]]),
                _mm256_and_si256(ternary::vector(lut.factors[1][d.cells[3*b+1]]),
                                 ternary::vector(lut.factors[2][d.cells[3*b+2]])));
        if constexpr(bands)p=_mm256_and_si256(p,ternary::vector(lut.chosen[d.horizontal[b]]));
        pr[b]=p;allowed[b]=ternary::reduce_union(p);
        if(!allowed[b])return false;
    }
    Word supported[3]{};
    if constexpr(compressed) {
        uint8_t v[3]{};
        for(Word m=allowed[0];m;m&=m-1){
            int x=__builtin_ctz(m);auto n=lut.neighbors[x];
            int paired=_pext_u32(allowed[1],n)&lut.reverse[_pext_u32(allowed[2],n)];
            if constexpr(bands) for(int s=0;s<3;++s)paired&=lut.compat[s][d.vertical[s]][lut.offsets[x][s]];
            if(!paired)continue;
            supported[0]|=1u<<x;
            supported[1]|=_pdep_u32(paired,n);supported[2]|=_pdep_u32(lut.reverse[paired],n);
            if constexpr(bands) {
                constexpr int high[3]={0xaa,0xcc,0xf0};
                for(int s=0;s<3;++s){
                    auto* conf=lut.config[lut.offsets[x][s]];
                    if(paired&high[s])v[s]|=1<<conf[1];
                    if(paired&~high[s])v[s]|=1<<conf[0];
                }
            }
        }
        if(!supported[0])return false;
        if constexpr(bands)std::memcpy(d.vertical,v,3);
    } else {
        auto base=_mm256_set1_epi32(allowed[0]);
        if constexpr(bands)for(int s=0;s<3;++s)base=_mm256_and_si256(base,ternary::vector(ternary::table.vertical[s][d.vertical[s]]));
        base=_mm256_and_si256(base,ternary::translate<1>(_mm256_set1_epi32(allowed[1])));
        base=_mm256_and_si256(base,ternary::translate<0>(_mm256_set1_epi32(allowed[2])));
        if(_mm256_testz_si256(base,base))return false;
        supported[0]=ternary::reduce_union(base);
        supported[1]=ternary::reduce_union(ternary::translate<0>(base));
        supported[2]=ternary::reduce_union(ternary::translate<1>(base));
        if constexpr(bands) {
            alignas(32) Word lanes[8];_mm256_store_si256((__m256i*)lanes,base);
            for(int s=0;s<3;++s) {
                Word side[2]{};for(int l=0;l<8;++l)side[(l>>s)&1]|=lanes[l];
                uint8_t mask=0;
                for(int p=0;p<6;++p)if(side[p<3]&ternary::table.coord[s][1<<ternary::perm[p][0]])mask|=1<<p;
                d.vertical[s]=mask;
            }
        }
    }
    for(int b=0;b<3;++b) {
        if constexpr(skip_clean)if(supported[b]==allowed[b])continue;
        auto q=_mm256_and_si256(pr[b],_mm256_set1_epi32(supported[b]));
        int alive=(~_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpeq_epi32(q,_mm256_setzero_si256()))))&63;
        if constexpr(bands)d.horizontal[b]=alive;
        uint16_t boxes[3]{};alignas(32) Word worlds[8];_mm256_store_si256((__m256i*)worlds,q);
        for(int live=alive;live;live&=live-1){
            int h=__builtin_ctz(live);Word w=worlds[h];
            int low=w&511,mid=(w>>9)&511,hi=w>>18;
            int p=lut.projection[low|mid|hi],top=(!!low)|((!!mid)<<1)|((!!hi)<<2);
            boxes[0]|=(p&7)<<(3*ternary::perm[h][0]);
            boxes[1]|=(p>>3)<<(3*ternary::perm[h][1]);
            boxes[2]|=top<<(3*ternary::perm[h][2]);
        }
        std::memcpy(&d.cells[3*b],boxes,6);
    }
    return true;
}
}
