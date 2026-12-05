#include "verify.hpp"
#include <immintrin.h>
#include <cstring>

// Independent audit path. OR of nine one-hot masks is full exactly for a permutation.
bool verify_scalar(const uint8_t* givens, const uint8_t* answer) {
    uint16_t col[9]{}, box[9]{};
    for(int r=0;r<9;++r) {
        uint16_t row=0;
        for(int c=0;c<9;++c) {
            unsigned d=answer[r*9+c];
            if(d<1 || d>9 || (givens[r*9+c] && givens[r*9+c]!=d)) return false;
            uint16_t bit=1u<<(d-1);
            row|=bit; col[c]|=bit; box[r/3*3+c/3]|=bit;
        }
        if(row!=511) return false;
    }
    for(int i=0;i<9;++i) if(col[i]!=511 || box[i]!=511) return false;
    return true;
}

namespace {
inline __m128i first_nine_bytes(const uint8_t* p,int row) {
    if(row==8) return _mm_srli_si128(_mm_loadu_si128((const __m128i*)(p+65)),7);
    return _mm_loadu_si128((const __m128i*)(p+9*row));
}
inline int row_union(__m128i v) {
    auto u=_mm_or_si128(v,_mm_srli_si128(v,4));
    u=_mm_or_si128(u,_mm_srli_si128(u,2));
    u=_mm_or_si128(u,_mm_srli_si128(u,1));
    return _mm_extract_epi8(u,0)|_mm_extract_epi8(v,8);
}
inline __m256i clue_error(const uint8_t* g,const uint8_t* a) {
    __m256i given=_mm256_loadu_si256((const __m256i*)g);
    __m256i ans=_mm256_loadu_si256((const __m256i*)a);
    return _mm256_andnot_si256(_mm256_cmpeq_epi8(given,ans),given);
}
}

// Byte-sized presence sets for digits 1..8. With at least one instance of each in
// every unit, there is exactly one leftover cell per unit. Nine global 9s force
// those leftovers to be 9s in rows, columns and boxes. Range check precedes pshufb.
extern "C" int verify(const uint8_t* g,const uint8_t* a) {
    const auto zero=_mm256_setzero_si256(), nine=_mm256_set1_epi8(9);
    auto e=_mm256_or_si256(clue_error(g,a),clue_error(g+32,a+32));
    e=_mm256_or_si256(e,clue_error(g+49,a+49));
    const auto x=_mm256_loadu_si256((const __m256i*)a);
    const auto y=_mm256_loadu_si256((const __m256i*)(a+32));
    const auto z=_mm256_loadu_si256((const __m256i*)(a+49));
    auto biggest=_mm256_max_epu8(x,_mm256_max_epu8(y,z));
    e=_mm256_or_si256(e,_mm256_subs_epu8(biggest,nine));
    if(!_mm256_testz_si256(e,e)) return false;
    int n9=__builtin_popcount((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x,nine)))+
           __builtin_popcount((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(y,nine)))+
           __builtin_popcount((unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(z,nine))>>15);
    if(n9!=9) return false;
    const auto lookup=_mm_setr_epi8(0,1,2,4,8,16,32,64,-128,0,0,0,0,0,0,0);
    __m128i columns=_mm_setzero_si128();
    int rows=255, boxes=0x49;
    for(int band=0;band<3;++band) {
        __m128i group=_mm_setzero_si128();
        for(int k=0;k<3;++k) {
            auto v=_mm_shuffle_epi8(lookup,first_nine_bytes(a,3*band+k));
            rows&=row_union(v);
            group=_mm_or_si128(group,v);
        }
        columns=_mm_or_si128(columns,group);
        auto triples=_mm_or_si128(group,_mm_or_si128(_mm_srli_si128(group,1),_mm_srli_si128(group,2)));
        boxes&=_mm_movemask_epi8(_mm_cmpeq_epi8(triples,_mm_set1_epi8(-1)));
    }
    int cols=_mm_movemask_epi8(_mm_cmpeq_epi8(columns,_mm_set1_epi8(-1)))&511;
    return rows==255 && cols==511 && boxes==0x49;
}
