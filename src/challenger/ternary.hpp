#pragma once
#include <array>
#include <cstdint>
#include <immintrin.h>

namespace ternary {
using Word=uint32_t;
constexpr Word full=(1u<<27)-1;
constexpr int perm[6][3]={{0,1,2},{1,2,0},{2,0,1},{2,1,0},{0,2,1},{1,0,2}};
constexpr int stride[3]={1,3,9};
struct Tables {
    Word coord[3][8]{};
    alignas(32) Word left_mask[2][3][8]{}, left_shift[2][3][8]{}, right_shift[2][3][8]{};
    alignas(32) Word vertical[3][64][8]{};
    constexpr Tables() {
        for(int s=0;s<3;++s) for(int subset=0;subset<8;++subset)
            for(int x=0;x<27;++x) if(subset&(1<<(x/stride[s]%3))) coord[s][subset]|=1u<<x;
        for(int rev=0;rev<2;++rev) for(int s=0;s<3;++s) for(int lane=0;lane<8;++lane) {
            bool positive=((lane>>s)&1)^rev;
            int step=positive?1:2;
            left_mask[rev][s][lane]=coord[s][positive?3:1];
            left_shift[rev][s][lane]=step*stride[s];
            right_shift[rev][s][lane]=(3-step)*stride[s];
        }
        for(int s=0;s<3;++s) for(int mask=0;mask<64;++mask) for(int lane=0;lane<8;++lane) {
            bool positive=(lane>>s)&1;
            for(int p=0;p<6;++p) if((mask&(1<<p)) && positive==(p<3))
                vertical[s][mask][lane]|=coord[s][1<<perm[p][0]];
        }
    }
};
inline constexpr Tables table{};
inline __m256i vector(const Word* p){return _mm256_load_si256((const __m256i*)p);}
inline Word reduce_union(__m256i x) {
    __m128i a=_mm_or_si128(_mm256_castsi256_si128(x),_mm256_extracti128_si256(x,1));
    a=_mm_or_si128(a,_mm_shuffle_epi32(a,0x4e));
    a=_mm_or_si128(a,_mm_shuffle_epi32(a,0xb1));
    return (Word)_mm_cvtsi128_si32(a);
}
template<int direction,int axis> inline __m256i translate_axis(__m256i x) {
    auto subset=vector(table.left_mask[direction][axis]);
    return _mm256_or_si256(
        _mm256_sllv_epi32(_mm256_and_si256(subset,x),vector(table.left_shift[direction][axis])),
        _mm256_srlv_epi32(_mm256_andnot_si256(subset,x),vector(table.right_shift[direction][axis])));
}
template<int direction> inline __m256i translate(__m256i x) {
    return translate_axis<direction,2>(translate_axis<direction,1>(translate_axis<direction,0>(x)));
}
struct Domain {
    uint16_t cells[9]; // nine row-major 3x3 digit masks
    uint8_t horizontal[3], vertical[3];
};
inline int project(Word x,int axis) {
    return int(bool(x&table.coord[axis][1])) | (int(bool(x&table.coord[axis][2]))<<1) |
           (int(bool(x&table.coord[axis][4]))<<2);
}

template<bool band_domains>
inline bool filter(Domain& d) {
    Word products[3][6]{}, allowed[3]{};
    for(int b=0;b<3;++b) {
        for(int h=0;h<6;++h) {
            if(band_domains && !(d.horizontal[b]&(1<<h))) continue;
            Word p=full;
            for(int s=0;s<3;++s) {
                int mask=(d.cells[3*b+s]>>(3*perm[h][s]))&7;
                p&=table.coord[s][mask];
            }
            products[b][h]=p; allowed[b]|=p;
        }
        if(!allowed[b])return false;
    }
    auto base=_mm256_set1_epi32(allowed[0]);
    if constexpr(band_domains) for(int s=0;s<3;++s)
        base=_mm256_and_si256(base,vector(table.vertical[s][d.vertical[s]]));
    base=_mm256_and_si256(base,translate<1>(_mm256_set1_epi32(allowed[1])));
    base=_mm256_and_si256(base,translate<0>(_mm256_set1_epi32(allowed[2])));
    if(_mm256_testz_si256(base,base)) return false;
    Word supported[3]={reduce_union(base),reduce_union(translate<0>(base)),reduce_union(translate<1>(base))};
    if constexpr(band_domains) {
        alignas(32) Word lanes[8]; _mm256_store_si256((__m256i*)lanes,base);
        for(int s=0;s<3;++s) {
            Word side[2]{};
            for(int l=0;l<8;++l) side[(l>>s)&1]|=lanes[l];
            uint8_t mask=0;
            for(int p=0;p<6;++p) if(side[p<3]&table.coord[s][1<<perm[p][0]]) mask|=1<<p;
            d.vertical[s]=mask;
        }
    }
    for(int b=0;b<3;++b) {
        uint16_t boxes[3]{};uint8_t hs=0;
        for(int h=0;h<6;++h) {
            Word possible=products[b][h]&supported[b];
            if(!possible) continue;
            hs|=1<<h;
            for(int s=0;s<3;++s) boxes[s]|=project(possible,s)<<(3*perm[h][s]);
        }
        if constexpr(band_domains) d.horizontal[b]=hs;
        for(int s=0;s<3;++s) d.cells[b*3+s]=boxes[s];
    }
    return true;
}
}
