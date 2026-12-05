#pragma once
#include "verify.hpp"
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#ifndef MIN_ADVANCE
#define MIN_ADVANCE 0
#endif
namespace peel {
using V=__m256i;
inline V zero(){return _mm256_setzero_si256();}
inline V all(){return _mm256_setr_epi16(511,511,511,0,511,511,511,0,511,511,511,0,0,0,0,0);}
inline V single(V v){auto tail=_mm256_sub_epi16(v,_mm256_set1_epi16(1));return v&_mm256_cmpeq_epi16(v&tail,zero());}
inline V triples(V x){
    V low=x|_mm256_srli_epi64(x,16)|_mm256_srli_epi64(x,32);
    const V expand=_mm256_setr_epi8(0,1,0,1,0,1,0,1,8,9,8,9,8,9,8,9,0,1,0,1,0,1,0,1,8,9,8,9,8,9,8,9);
    return _mm256_shuffle_epi8(low,expand);
}
inline V whole(V x){
    // Fold all possible positions in the packed row into its first digit mask.
    __m128i y=_mm_or_si128(_mm256_castsi256_si128(x),_mm256_extracti128_si256(x,1));
    y=_mm_or_si128(y,_mm_srli_si128(y,8));y=_mm_or_si128(y,_mm_srli_si128(y,4));y=_mm_or_si128(y,_mm_srli_si128(y,2));
    return _mm256_broadcastw_epi16(y);
}
inline V load(const uint8_t* g,int r){
    __m128i x=r==8?_mm_srli_si128(_mm_loadu_si128((const __m128i*)(g+65)),7):_mm_loadu_si128((const __m128i*)(g+9*r));
    x=_mm_shuffle_epi8(x,_mm_setr_epi8(0,1,2,-1,3,4,5,-1,6,7,8,-1,-1,-1,-1,-1));
    const auto lo=_mm_setr_epi8(-1,1,2,4,8,16,32,64,-128,0,0,0,0,0,0,0);
    const auto hi=_mm_setr_epi8(1,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0);
    return all()&(_mm256_cvtepu8_epi16(_mm_shuffle_epi8(lo,x))|_mm256_slli_epi16(_mm256_cvtepu8_epi16(_mm_shuffle_epi8(hi,x)),8));
}
inline void save(const V* fixed,uint8_t* out){
    // Top nibble of the 16-bit product by 4945 is distinct on zero and the nine one-hot masks.
    auto perm=_mm_setr_epi8(0,1,2,5,3,9,6,0,0,4,8,0,0,7,0,0);
    V lut=_mm256_broadcastsi128_si256(perm);
    for(int r=0;r<9;++r){
        auto h=_mm256_srli_epi16(_mm256_mullo_epi16(fixed[r],_mm256_set1_epi16(4945)),12);
        auto v=_mm256_shuffle_epi8(lut,h);
        auto packed=_mm_packus_epi16(_mm256_castsi256_si128(v),_mm256_extracti128_si256(v,1));
        auto bytes=_mm_shuffle_epi8(packed,_mm_setr_epi8(0,1,2,4,5,6,8,9,10,-1,-1,-1,-1,-1,-1,-1));
        if(r<8){_mm_storeu_si128((__m128i*)(out+9*r),bytes);}else{_mm_storel_epi64((__m128i*)(out+9*r),bytes);out[9*r+8]=_mm_extract_epi8(bytes,8);}
    }
}
}
