#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace house {
constexpr int full=511;
struct Pairs {
    uint64_t key[512]{};uint16_t digits[36]{};
    constexpr Pairs(){int n=0;for(int i=0;i<9;++i)for(int j=i+1;j<9;++j,++n){int mask=(1<<i)|(1<<j);digits[n]=mask;key[mask]=1ull<<n;}}
};
inline constexpr Pairs pairs{};
inline int pair_filter(uint16_t* cell){
    uint64_t seen=0,twice=0;
    for(int i=0;i<9;++i){auto k=pairs.key[cell[i]];twice|=seen&k;seen|=k;}
    if(!twice)return 0;
    int placed=0;for(auto bits=twice;bits;bits&=bits-1)placed|=pairs.digits[__builtin_ctzll(bits)];
    int changed=0;
    for(int i=0;i<9;++i)if(!(pairs.key[cell[i]]&twice)){
        int v=cell[i]&~placed;if(!v)return -1;changed|=cell[i]^v;cell[i]=v;
    }
    return changed!=0;
}
struct Matching {
    const uint16_t* cell;int8_t owner[9],selected[9];
    explicit Matching(const uint16_t* c):cell(c){std::fill_n(owner,9,-1);}
    bool extend(int row,unsigned& visited){
        int free=0;
        unsigned opts=cell[row]&~visited;
        for(unsigned m=opts;m;m&=m-1){int d=__builtin_ctz(m);if(owner[d]<0){owner[d]=row;selected[row]=d;return true;}}
        while((opts=cell[row]&~visited)){
            int d=__builtin_ctz(opts);visited|=1<<d;
            if(extend(owner[d],visited)){owner[d]=row;selected[row]=d;return true;}
        }
        return false;
    }
};
template<int k> inline __m256i closure(__m256i rows){
    auto src=_mm256_set1_epi16(_mm256_extract_epi16(rows,k));
    auto disabled=_mm256_cmpeq_epi16(rows&_mm256_set1_epi16(1<<k),_mm256_setzero_si256());
    rows|=_mm256_andnot_si256(disabled,src);
    if constexpr(k==8)return rows;else return closure<k+1>(rows);
}
inline int filter(uint16_t* cells){
    Matching match(cells);
    for(int r=0;r<9;++r){unsigned seen=0;if(!match.extend(r,seen))return -1;}
    alignas(32) uint16_t r[16]{};
    for(int d=0;d<9;++d)r[d]=cells[match.owner[d]];
    auto reach=closure<0>(_mm256_load_si256((const __m256i*)r));
    int changed=0;
    for(int d=0;d<9;++d){
        // Bit 1 of each byte pair is redundant; extract a single bit per digit lane.
        auto absent=_mm256_cmpeq_epi16(reach&_mm256_set1_epi16(1<<d),_mm256_setzero_si256());
        int back=_pext_u32(~(unsigned)_mm256_movemask_epi8(absent),0x15555);
        auto& m=cells[match.owner[d]];int next=m&back;changed|=m^next;m=next;
    }
    return changed!=0;
}
}
