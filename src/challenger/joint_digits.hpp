#pragma once
#include "ternary.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
namespace joint_digits {
struct Domains{uint16_t box[9][9]{},axis[6][6]{};};
struct ProfileTable{
    uint8_t feasible[64][10]{},tight[64][10]{};
    constexpr ProfileTable(){for(int s=0;s<64;++s){int even=__builtin_popcount(unsigned(s&7)),odd=__builtin_popcount(unsigned(s>>3));
        for(int need=0;need<=9;++need)for(int k=0;k<4;++k){int capacity=k*even+(3-k)*odd;
            if(need<=capacity)feasible[s][need]|=1<<k;if(need==capacity)tight[s][need]|=1<<k;}}}
};
inline constexpr ProfileTable profile{};
inline unsigned hall(uint16_t* bins,unsigned allowed=15){
    uint16_t unions[64]{};for(int j=0;j<6;++j)for(int v=0;v<(1<<j);++v)unions[v+(1<<j)]=unions[v]|bins[j];
    if(unions[63]!=511)return 0;
    uint16_t must[64]{};uint8_t tight[64]{};
    for(int s=1;s<63;++s){must[s]=511^unions[63^s];int n=__builtin_popcount(must[s]);allowed&=profile.feasible[s][n];
        tight[s]=profile.tight[s][n];if(!allowed)return 0;}
    uint16_t result[6]{};
    for(unsigned m=allowed;m;m&=m-1){unsigned bit=m&-m;uint16_t temp[6];std::copy_n(bins,6,temp);
        for(int s=1;s<63;++s)if(tight[s]&bit)for(unsigned q=s;q;q&=q-1)temp[__builtin_ctz(q)]&=must[s];
        for(int p=0;p<6;++p)result[p]|=temp[p];}
    std::copy_n(result,6,bins);return allowed;
}
inline uint16_t fold(__m128i x){
    x|=_mm_srli_si128(x,8);x|=_mm_srli_si128(x,4);x|=_mm_srli_si128(x,2);return _mm_extract_epi16(x,0);
}
struct Frame{uint8_t x[3],axis[3];};
struct Frames{
    Frame f[216]{};
    constexpr Frames(){int i=0;for(int u=0;u<6;++u)for(int v=0;v<6;++v)for(int w=0;w<6;++w){auto& q=f[i++];
        q.axis[0]=u;q.axis[1]=v;q.axis[2]=w;
        for(int b=0;b<3;++b)q.x[b]=ternary::perm[u][b]+3*ternary::perm[v][b]+9*ternary::perm[w][b];}}
};
inline constexpr Frames frames{};
inline bool all_digits(Domains& g){
    __m128i horizontal[3][27];uint16_t allowed[3][27]{},supported[3][27]{},vertical[3][6]{},coverage=0;
    for(int b=0;b<3;++b){
        __m128i chart[3][3];alignas(16) uint16_t hx[8]{};std::copy_n(g.axis[b],6,hx);
        auto hint=_mm_load_si128((const __m128i*)hx);
        for(int s=0;s<3;++s)for(int c=0;c<3;++c){alignas(16) uint16_t cells[8]{};
            for(int p=0;p<6;++p)cells[p]=g.box[3*b+s][3*ternary::perm[p][s]+c];chart[s][c]=_mm_load_si128((const __m128i*)cells);}
        for(int z=0;z<27;++z){auto m=hint&chart[0][z%3]&chart[1][z/3%3]&chart[2][z/9];horizontal[b][z]=m;allowed[b][z]=fold(m);}
    }
    for(auto& f:frames.f){
        auto m=uint16_t(g.axis[3][f.axis[0]]&g.axis[4][f.axis[1]]&g.axis[5][f.axis[2]]&
                        allowed[0][f.x[0]]&allowed[1][f.x[1]]&allowed[2][f.x[2]]);
        if(!m)continue;coverage|=m;for(int b=0;b<3;++b){supported[b][f.x[b]]|=m;vertical[b][f.axis[b]]|=m;}
    }
    if(coverage!=511)return false;
    std::memcpy(g.axis+3,vertical,sizeof vertical);std::memset(g.box,0,sizeof g.box);
    for(int b=0;b<3;++b){__m128i h=_mm_setzero_si128(),out[3][3]{};
        for(int z=0;z<27;++z){auto m=horizontal[b][z]&_mm_set1_epi16(supported[b][z]);h|=m;
            out[0][z%3]|=m;out[1][z/3%3]|=m;out[2][z/9]|=m;}
        alignas(16) uint16_t bytes[8];_mm_store_si128((__m128i*)bytes,h);std::copy_n(bytes,6,g.axis[b]);
        for(int s=0;s<3;++s)for(int c=0;c<3;++c){_mm_store_si128((__m128i*)bytes,out[s][c]);
            for(int p=0;p<6;++p)g.box[3*b+s][3*ternary::perm[p][s]+c]|=bytes[p];}
    }
    return true;
}
inline void from_vector(const uint16_t* boxes,const uint16_t* axes,Domains& d){
    for(int b=0;b<9;++b)for(int k=0;k<9;++k)d.box[b][k]=boxes[16*b+4*(k/3)+k%3];
    for(int a=0;a<6;++a)std::copy_n(axes+8*a,6,d.axis[a]);
}
}
