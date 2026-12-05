#pragma once
#include "permutation_families.hpp"
#include <array>
#include <cstring>
namespace saved_frames {
using namespace digit_permutations;
// Six horizontal permutations occupy six byte lanes. Each byte holds the six allowed vertical permutations.
struct BoxLookup{
    std::array<std::array<std::array<uint64_t,512>,3>,3> packed{};
    constexpr BoxLookup(){
        for(int b=0;b<3;++b)for(int s=0;s<3;++s)for(unsigned mask=0;mask<512;++mask){
            uint64_t v=0;for(int h=0;h<6;++h){unsigned row=(mask>>(3*perm[h][s]))&7;v|=uint64_t(tables.allowed[b][row])<<(8*h);}
            packed[b][s][mask]=v;
        }
    }
};
inline constexpr BoxLookup box_table{};
struct Frame{uint32_t mask;uint8_t row[3];};
template<int Mode>inline int band_masks(const uint32_t* p,int d,Choices (&bands)[3]){
    if constexpr(Mode==0)return build_bands(p,d,bands);
    else for(int b=0;b<3;++b){
        uint32_t v=p[9*b+d];uint64_t x=box_table.packed[b][0][_pext_u32(v,0x1c0e07u)],y=box_table.packed[b][1][_pext_u32(v,0xe07038u)],z=box_table.packed[b][2][_pext_u32(v,0x70381c0u)];
        auto& a=bands[b];
        if constexpr(Mode==1){
            for(int h=0;h<6;++h){uint32_t m=(x&63)|((y&63)<<8)|((z&63)<<16);if(all_stacks(m)){a.order[a.n]=h;a.mask[a.n++]=m;}x>>=8;y>>=8;z>>=8;}
        }else{
            constexpr uint64_t plus=0x7f7f7f7f7f7full,hi=0x808080808080ull;
            uint64_t live=(x+plus)&(y+plus)&(z+plus)&hi;
            for(;live;live&=live-1){int h=__builtin_ctzll(live)/8;unsigned shift=8*h;
                uint32_t m=((x>>shift)&63)|(((y>>shift)&63)<<8)|(((z>>shift)&63)<<16);a.order[a.n]=h;a.mask[a.n++]=m;}
        }
        if(!a.n)return 0;
    }
    return 1;
}
template<int Box,int Vector>inline int collect(const uint32_t* p,int d,int cap,Frame* out,int& frames){
    Choices groups[3];frames=0;if(!band_masks<Box>(p,d,groups))return 0;int order[3]={0,1,2};
    if(groups[0].n>groups[1].n)std::swap(order[0],order[1]);
    if(groups[order[1]].n>groups[2].n)std::swap(order[1],order[2]);
    if(groups[order[0]].n>groups[order[1]].n)std::swap(order[0],order[1]);
    auto& a=groups[order[0]];auto& b=groups[order[1]];auto& c=groups[order[2]];int n=0;
    __m256i cm=_mm256_setzero_si256();
    if constexpr(Vector){alignas(32) uint32_t m[8]{};std::memcpy(m,c.mask,4*c.n);cm=_mm256_load_si256((const __m256i*)m);}
    for(unsigned i=0;i<a.n;++i)for(unsigned j=0;j<b.n;++j){
        uint32_t ab=a.mask[i]&b.mask[j];if(!all_stacks(ab))continue;
        unsigned live=(1u<<c.n)-1;
        if constexpr(Vector){
            auto u=cm&_mm256_set1_epi32(ab);auto test=~_mm256_cmpeq_epi8(u,_mm256_setzero_si256());
            auto keep=test&_mm256_srli_epi32(test,8)&_mm256_srli_epi32(test,16);live=_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_slli_epi32(keep,24)));
        }
        for(;live;live&=live-1){
            int k=__builtin_ctz(live);uint32_t m=ab&c.mask[k];if constexpr(!Vector)if(!all_stacks(m))continue;
            n+=__builtin_popcount(m&63)*__builtin_popcount(m&0x3f00)*__builtin_popcount(m&0x3f0000);
            if(n>=cap)return cap;auto& f=out[frames++];f.mask=m;f.row[order[0]]=a.order[i];f.row[order[1]]=b.order[j];f.row[order[2]]=c.order[k];
        }
    }
    return n;
}
inline int emit(Frame* frames,int count,uint32_t* output){
    int n=0;for(int j=0;j<count;++j){
        const auto& f=frames[j];unsigned m=f.mask;
        for(unsigned x=m&63;x;x&=x-1)for(unsigned y=(m>>8)&63;y;y&=y-1)for(unsigned z=m>>16;z;z&=z-1){
            int v[3]={__builtin_ctz(x),__builtin_ctz(y),__builtin_ctz(z)};
            for(int b=0;b<3;++b){uint32_t bits=0;for(int s=0;s<3;++s)bits|=1u<<(9*perm[f.row[b]][s]+3*s+perm[v[s]][b]);output[3*n+b]=bits;}++n;
        }
    }
    return n;
}
template<int Box,int Vector>inline int choose(const uint32_t* p,int cap,int trials,int* digit,uint32_t* output){
    if(cap>8)return best_family(p,cap,trials,digit,output);
    int widths[9],order[9];for(int d=0;d<9;++d){int w=__builtin_popcount(p[d])+__builtin_popcount(p[9+d])+__builtin_popcount(p[18+d]);widths[d]=w==9?1000:w;order[d]=d;}
    int best=cap+1,count=0;Frame frames[2][8];int which=0;
    for(int j=0;j<trials;++j){
        int k=j;for(int l=j+1;l<9;++l)if(widths[order[l]]<widths[order[k]])k=l;
        std::swap(order[k],order[j]);int d=order[j];if(widths[d]==1000)break;
        int used=0,n=collect<Box,Vector>(p,d,best,frames[which],used);if(!n)return 0;
        if(n<best){best=n;count=used;*digit=d;which^=1;if(n==1)break;}
    }
    return best>cap?-1:emit(frames[which^1],count,output);
}
}
