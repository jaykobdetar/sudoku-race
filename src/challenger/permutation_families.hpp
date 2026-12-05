#pragma once
#include <algorithm>
#include <cstdint>
#include <immintrin.h>

// A digit is specified by three row permutations (one per band) and three
// column permutations (one per stack). Each box tests just two coordinates.
namespace digit_permutations {
constexpr int perm[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
struct Tables {
    uint8_t allowed[3][8]{};
    constexpr Tables() {
        for(int band=0;band<3;++band)
            for(int cells=0;cells<8;++cells)
                for(int q=0;q<6;++q)
                    if(cells & (1<<perm[q][band]))allowed[band][cells]|=1<<q;
    }
};
constexpr Tables tables{};
struct Choices {
    uint32_t mask[6];
    uint8_t order[6];
    unsigned n=0;
};
inline bool all_stacks(uint32_t mask) {
    // A seven-bit positive byte has its eighth bit set after adding 127.
    return ((mask+0x7f7f7f)&0x808080)==0x808080;
}
inline int build_bands(const uint32_t* planes,int d,Choices (&bands)[3]) {
    for(int b=0;b<3;++b) {
        const uint32_t plane=planes[9*b+d];
        uint32_t allow[3][3];
        for(int s=0;s<3;++s)for(int r=0;r<3;++r)
            allow[s][r]=uint32_t(tables.allowed[b][(plane>>(9*r+3*s))&7])<<(8*s);
        Choices& group=bands[b];
        for(int p=0;p<6;++p) {
            const uint32_t mask=allow[0][perm[p][0]]|allow[1][perm[p][1]]|allow[2][perm[p][2]];
            if(all_stacks(mask)) {
                group.order[group.n]=p;
                group.mask[group.n++]=mask;
            }
        }
        if(!group.n)return 0;
    }
    return 1;
}
// Count with saturation. Materialize witnesses only for a digit selected to branch.
template<bool Emit> inline int walk(const uint32_t* planes,int digit,int limit,uint32_t* output) {
    Choices bands[3];
    if(!build_bands(planes,digit,bands))return 0;
    int order[3]={0,1,2};
    if(bands[0].n>bands[1].n)std::swap(order[0],order[1]);
    if(bands[order[1]].n>bands[2].n)std::swap(order[1],order[2]);
    if(bands[order[0]].n>bands[order[1]].n)std::swap(order[0],order[1]);
    const auto& a=bands[order[0]];const auto& b=bands[order[1]];const auto& c=bands[order[2]];
    int n=0;
    for(unsigned i=0;i<a.n;++i)for(unsigned j=0;j<b.n;++j) {
        uint32_t ab=a.mask[i]&b.mask[j];
        if(!all_stacks(ab))continue;
        for(unsigned k=0;k<c.n;++k) {
            const uint32_t mask=ab&c.mask[k];
            if(!all_stacks(mask))continue;
            unsigned x=mask&63,y=(mask>>8)&63,z=(mask>>16)&63;
            if constexpr(!Emit) {
                n+=__builtin_popcount(x)*__builtin_popcount(y)*__builtin_popcount(z);
                if(n>=limit)return limit;
            } else {
                int row[3];row[order[0]]=a.order[i];row[order[1]]=b.order[j];row[order[2]]=c.order[k];
                for(unsigned xs=x;xs;xs&=xs-1)for(unsigned ys=y;ys;ys&=ys-1)for(unsigned zs=z;zs;zs&=zs-1) {
                    int cols[3]={__builtin_ctz(xs),__builtin_ctz(ys),__builtin_ctz(zs)};
                    for(int h=0;h<3;++h) {
                        uint32_t bits=0;
                        for(int s=0;s<3;++s)bits|=1u<<(9*perm[row[h]][s]+3*s+perm[cols[s]][h]);
                        output[3*n+h]=bits;
                    }
                    if(++n>=limit)return n;
                }
            }
        }
    }
    return n;
}
inline int best_family(const uint32_t* planes,int cap,int trials,int* digit,uint32_t* output) {
    int width[9],order[9];
    for(int d=0;d<9;++d) {
        int w=__builtin_popcount(planes[d])+__builtin_popcount(planes[9+d])+__builtin_popcount(planes[18+d]);
        width[d]=w==9?1000:w;order[d]=d;
    }
    int best=cap+1;
    for(int t=0;t<trials;++t) {
        int k=t;for(int j=t+1;j<9;++j)if(width[order[j]]<width[order[k]])k=j;
        std::swap(order[t],order[k]);int d=order[t];if(width[d]==1000)break;
        int n=walk<false>(planes,d,best,nullptr);
        if(!n)return 0;
        if(n<best){*digit=d;best=n;if(best==1)break;}
    }
    return best<=cap?walk<true>(planes,*digit,best,output):-1;
}
}
