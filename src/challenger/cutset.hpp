#pragma once
#include "ternary.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace cutset {
using U=uint64_t;using V=__m128i;using D=ternary::Domain;using ternary::perm;
constexpr U across=0x010101010101ull;
struct Tables{
    struct alignas(16) Bytes{uint8_t v[16]{};};
    Bytes first[3][512]{},second[3][512]{},members[512]{};
    uint8_t rowindex[3][3][2]{},colproject[3][64]{};
    alignas(32) U cellclass[3][12]{};
    uint8_t vm[3][8]{},vt[3][64]{},transpose[6]{};
    uint16_t cellTranspose[512]{},project[3][6][64]{};
    U lifted[3][512]{},rows[64]{};
    constexpr Tables(){
        for(int m=0;m<512;++m)for(int i=0;i<9;++i)if((m>>i)&1){cellTranspose[m]|=1<<(3*(i%3)+i/3);members[m].v[i]=255;}
        for(int s=0;s<3;++s){
            int cnt[3]{};for(int x=0;x<6;++x){int q=perm[x][s];rowindex[s][q][cnt[q]++]=x;}
            for(int m=0;m<64;++m)for(int y=0;y<6;++y)if((m>>y)&1)colproject[s][m]|=1<<perm[y][s];
        }
        for(int b=0;b<3;++b){
            for(int m=0;m<8;++m)for(int v=0;v<6;++v)if((m>>perm[v][b])&1)vm[b][m]|=1<<v;
            for(int m=0;m<64;++m)for(int v=0;v<6;++v)if((m>>v)&1)vt[b][m]|=1<<perm[v][b];
            for(int mask=0;mask<512;++mask)for(int i=0;i<9;++i){
                first[b][mask].v[i]=vm[b][(mask>>(3*(i/3)))&7];
                second[b][mask].v[i]=vm[b][(mask>>(3*(i%3)))&7];
            }
        }
        for(int s=0;s<3;++s)for(int x=0;x<6;++x)for(int y=0;y<6;++y){
            int t=3*perm[x][s]+perm[y][s];U bit=U(1)<<(8*x+y);
            cellclass[s][t]|=bit;
            for(int m=0;m<512;++m)if((m>>t)&1)lifted[s][m]|=bit;
            for(int m=0;m<64;++m)if((m>>y)&1)project[s][x][m]|=1<<t;
        }
        for(int m=0;m<64;++m)for(int x=0;x<6;++x)if((m>>x)&1)rows[m]|=U(63)<<(8*x);
    }
};
inline constexpr Tables t{};
inline V load(const Tables::Bytes& b){return _mm_load_si128((const __m128i*)b.v);}
inline unsigned diagram(U R,int s){
    unsigned mask=0;
    for(int h=0;h<6;++h)mask|=t.project[s][h][(R>>(8*h))&63];
    return mask;
}
template<int mode> inline int backproject(U R,int s){
    if constexpr(mode&32){
        auto broadcast=_mm256_set1_epi64x(R);
        auto bits=[&](int x){auto g=_mm256_load_si256((const __m256i*)(t.cellclass[s]+x));
            auto z=_mm256_cmpeq_epi64(g&broadcast,_mm256_setzero_si256());
            return (~_mm256_movemask_pd(_mm256_castsi256_pd(z)))&15;};
        return bits(0)|(bits(4)<<4)|(int(bool(R&t.cellclass[s][8]))<<8);
    }else{
        int u=0;for(int i=0;i<3;++i){auto p=t.rowindex[s][i];
            int columns=((R>>(8*p[0]))|(R>>(8*p[1])))&63;u|=t.colproject[s][columns]<<(3*i);}
        return u;
    }
}
inline uint16_t pack(int b,U v){return t.vt[b][v&63]|(t.vt[b][(v>>8)&63]<<3)|(t.vt[b][(v>>16)&63]<<6);}
template<int mode> inline void project_fast(D& out,int b0,int b1,int b2,int s,int a,U candidates,V opts){
    int u=backproject<mode>(candidates,s);
    V q=opts&load(t.members[u]);
    V x=_mm_shuffle_epi8(q,_mm_setr_epi8(0,3,6,0,1,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1));
    V y=_mm_shuffle_epi8(q,_mm_setr_epi8(1,4,7,3,4,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1));
    V z=_mm_shuffle_epi8(q,_mm_setr_epi8(2,5,8,6,7,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1));
    U sum=_mm_cvtsi128_si64(x|y|z);int v=(sum|(sum>>8)|(sum>>16))&63;
    out.vertical[s]|=v;
    if constexpr((mode&3)==3){out.cells[3*b1+s]|=pack(b1,sum);out.cells[3*b2+s]|=pack(b2,sum>>24);
        out.cells[3*b0+s]|=t.vt[b0][v]<<(3*perm[a][s]);}
}
inline void flip(const D& d,D& out){
    for(int b=0;b<3;++b)for(int s=0;s<3;++s)out.cells[3*s+b]=t.cellTranspose[d.cells[3*b+s]];
    std::memcpy(out.horizontal,d.vertical,3);std::memcpy(out.vertical,d.horizontal,3);
}
template<int mode> bool evaluate(D& d,int b0){
    int b1=(b0+1)%3,b2=(b0+2)%3;U base=t.rows[d.horizontal[b1]]&(across*d.horizontal[b2]);
    if(!base)return false;
    V pairs[3];for(int s=0;s<3;++s)pairs[s]=load(t.first[b1][d.cells[3*b1+s]])&load(t.second[b2][d.cells[3*b2+s]]);
    uint8_t alive=0;U all=0;D out{};
    for(unsigned choices=d.horizontal[b0];choices;choices&=choices-1){
        int a=__builtin_ctz(choices);U candidates=base;V masks[3];unsigned k[3];
        for(int s=0;s<3;++s){
            int row=perm[a][s];k[s]=d.vertical[s]&t.vm[b0][(d.cells[3*b0+s]>>(3*row))&7];
            masks[s]=_mm_and_si128(pairs[s],_mm_set1_epi8(k[s]));
            int supported=(~_mm_movemask_epi8(_mm_cmpeq_epi8(masks[s],_mm_setzero_si128())))&511;
            candidates&=t.lifted[s][supported];
            if constexpr(mode&8)if(!candidates)break;
        }
        if(!candidates)continue;
        alive|=1<<a;all|=candidates;
        if constexpr((mode&3)>=2){
            for(int s=0;s<3;++s){
                if constexpr(mode&16){project_fast<mode>(out,b0,b1,b2,s,a,candidates,masks[s]);continue;}
                auto u=diagram(candidates,s);alignas(16) uint8_t x[16];_mm_store_si128((V*)x,masks[s]);
                unsigned vertical=0;
                for(;u;u&=u-1){int q=__builtin_ctz(u),v=x[q];vertical|=v;
                    if constexpr((mode&3)==3){out.cells[3*b1+s]|=t.vt[b1][v]<<(3*(q/3));out.cells[3*b2+s]|=t.vt[b2][v]<<(3*(q%3));}
                }
                out.vertical[s]|=vertical;
                if constexpr((mode&3)==3)out.cells[3*b0+s]|=t.vt[b0][vertical]<<(3*perm[a][s]);
            }
        }
    }
    if(!alive)return false;d.horizontal[b0]=alive;
    if constexpr((mode&3)>=1){
        unsigned x=0,y=0;for(int h=0;h<6;++h){int v=(all>>(8*h))&63;y|=v;x|=int(v!=0)<<h;}
        d.horizontal[b1]=x;d.horizontal[b2]=y;
    }
    if constexpr((mode&3)>=2)std::memcpy(d.vertical,out.vertical,3);
    if constexpr((mode&3)==3)std::memcpy(d.cells,out.cells,sizeof(d.cells));
    return true;
}
template<int mode> bool filter(D& d){
    int best=0,width=7;
    for(int k=0;k<((mode&4)?6:3);++k){int m=k<3?d.horizontal[k]:d.vertical[k-3],n=__builtin_popcount(m);if(n<width){width=n;best=k;}}
    if(best<3)return evaluate<mode>(d,best);
    D turned;flip(d,turned);if(!evaluate<mode>(turned,best-3))return false;flip(turned,d);return true;
}
}
