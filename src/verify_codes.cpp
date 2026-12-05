#include <immintrin.h>
#include <cstdint>
#include <cstring>
namespace codes {
using X=__m128i;using V=__m256i;
inline X row(const uint8_t* g,int r){return r==8?_mm_srli_si128(_mm_loadu_si128((const X*)(g+65)),7):_mm_loadu_si128((const X*)(g+9*r));}
inline V invalid(const uint8_t* g,const uint8_t* a,int i){
    auto given=_mm256_loadu_si256((const V*)(g+i)),ans=_mm256_loadu_si256((const V*)(a+i));
    auto v=_mm256_sub_epi8(ans,_mm256_set1_epi8(1));
    return _mm256_andnot_si256(_mm256_cmpeq_epi8(given,ans),given)|_mm256_subs_epu8(v,_mm256_set1_epi8(8));
}
inline int sum9(X x){
    auto distances=_mm_sad_epu8(x,_mm_setzero_si128());return _mm_extract_epi16(distances,0)+_mm_extract_epi8(x,8);
}
inline int xor9(X x){
    auto u=x^_mm_srli_si128(x,4);u^=_mm_srli_si128(u,2);u^=_mm_srli_si128(u,1);
    return _mm_extract_epi8(u,0)^_mm_extract_epi8(x,8);
}
template<int mode> int validate(const uint8_t* g,const uint8_t* a){
    auto err=invalid(g,a,0)|invalid(g,a,32)|invalid(g,a,49);if(!_mm256_testz_si256(err,err))return 0;
    constexpr bool arithmetic=mode>=3;constexpr int basis=mode%3;
    const X lut=arithmetic?_mm_setr_epi8(0,0,1,3,7,15,31,63,127,-1,0,0,0,0,0,0):_mm_setr_epi8(0,1,2,4,8,16,32,64,-128,0,0,0,0,0,0,0);
    constexpr int target=arithmetic?246:255;
    auto op=[](X x,X y){if constexpr(arithmetic)return _mm_add_epi8(x,y);else return x^y;};
    X col=_mm_setzero_si128();int bad=0;
    for(int b=0;b<3;++b){
        X v[3];for(int r=0;r<3;++r){v[r]=_mm_shuffle_epi8(lut,row(a,3*b+r));
            if(arithmetic||basis!=1||r<2){if constexpr(arithmetic)bad|=sum9(v[r])^502;else bad|=xor9(v[r])^255;}}
        X group=op(op(v[0],v[1]),v[2]);col=op(col,group);
        if(basis!=2||b<2){X box=op(group,op(_mm_srli_si128(group,1),_mm_srli_si128(group,2)));
            int chk=_mm_movemask_epi8(_mm_cmpeq_epi8(box,_mm_set1_epi8(char(target))));
            bad|=(~chk)&(basis==2?0x09:0x49);}
    }
    int cols=_mm_movemask_epi8(_mm_cmpeq_epi8(col,_mm_set1_epi8(char(target))));
    // Arithmetic rows were all checked exactly and thus determine global digit counts.
    bad|=(~cols)&(basis==1?0xdb:basis==2?255:511);return bad==0;
}
}
extern "C" int xor_full(const uint8_t* g,const uint8_t* a){return codes::validate<0>(g,a);}
extern "C" int xor_box(const uint8_t* g,const uint8_t* a){return codes::validate<1>(g,a);}
extern "C" int xor_row(const uint8_t* g,const uint8_t* a){return codes::validate<2>(g,a);}
extern "C" int sum_full(const uint8_t* g,const uint8_t* a){return codes::validate<3>(g,a);}
extern "C" int sum_box(const uint8_t* g,const uint8_t* a){return codes::validate<4>(g,a);}
extern "C" int sum_row(const uint8_t* g,const uint8_t* a){return codes::validate<5>(g,a);}
