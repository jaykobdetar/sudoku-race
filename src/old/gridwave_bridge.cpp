#define GRID_LEVEL 2
#define GRID_LIMIT 20
#include "packed_cells.hpp"
#include "symbol_order.hpp"
#include "search_choice.hpp"
#ifndef GRID_LEVEL
#define GRID_LEVEL 1
#endif
#ifndef GRID_LIMIT
#define GRID_LIMIT 20
#endif
namespace gridwave {
using namespace peel;
inline V row_unique(V x){
    V any=x,dups=zero();
    auto step=[&](V y,V z){dups|=z|(any&y);any|=y;};
    step(_mm256_srli_si256(any,2),_mm256_srli_si256(dups,2));
    step(_mm256_srli_si256(any,4),_mm256_srli_si256(dups,4));
    step(_mm256_srli_si256(any,8),_mm256_srli_si256(dups,8));
    int a=_mm256_extract_epi16(any,0),b=_mm256_extract_epi16(any,8);
    int seen=_mm256_extract_epi16(dups,0)|_mm256_extract_epi16(dups,8)|(a&b);
    return _mm256_set1_epi16((a|b)&~seen);
}
inline V inner_dup(V x) {
    V y=_mm256_srli_epi64(x,16),z=_mm256_srli_epi64(x,32);
    V at=(x&y)|((x|y)&z);
    const V rep=_mm256_setr_epi8(0,1,0,1,0,1,0,1,8,9,8,9,8,9,8,9,0,1,0,1,0,1,0,1,8,9,8,9,8,9,8,9);
    return _mm256_shuffle_epi8(at,rep);
}
// View one operand as three blocks (horizontal) or as three columns in each block (vertical).
template<bool horizontal> inline V left(V x){
    if constexpr(horizontal)return _mm256_permute4x64_epi64(x,_MM_SHUFFLE(3,0,2,1));
    const V s=_mm256_setr_epi8(2,3,4,5,0,1,6,7,10,11,12,13,8,9,14,15,2,3,4,5,0,1,6,7,10,11,12,13,8,9,14,15);
    return _mm256_shuffle_epi8(x,s);
}
template<bool horizontal> inline V right(V x){
    if constexpr(horizontal)return _mm256_permute4x64_epi64(x,_MM_SHUFFLE(3,1,0,2));
    const V s=_mm256_setr_epi8(4,5,0,1,2,3,6,7,12,13,8,9,10,11,14,15,4,5,0,1,2,3,6,7,12,13,8,9,10,11,14,15);
    return _mm256_shuffle_epi8(x,s);
}
inline V three(V x){
    auto low=_mm256_set1_epi16(15);const V lut=_mm256_setr_epi8(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4);
    auto count=_mm256_shuffle_epi8(lut,x&low)+_mm256_shuffle_epi8(lut,_mm256_srli_epi16(x,4)&low)+_mm256_srli_epi16(x,8);
    return _mm256_cmpeq_epi16(count,_mm256_set1_epi16(3));
}
template<bool horizontal> inline void transversal(V& a,V& b,V& c){
    auto forward=a&left<horizontal>(b)&right<horizontal>(c);
    auto back=a&right<horizontal>(b)&left<horizontal>(c);
    a=forward|back;b=right<horizontal>(forward)|left<horizontal>(back);c=left<horizontal>(forward)|right<horizontal>(back);
    if constexpr(GRID_LEVEL>=3){
        // Three possible digits fill the minirow. Force those digits away from
        // its four neighbors in the row/box incidence matrix.
        V f=a&three(a),g=b&three(b),h=c&three(c);
        V fa=f|_mm256_andnot_si256(left<horizontal>(a)|right<horizontal>(a),a);
        V fb=g|_mm256_andnot_si256(left<horizontal>(b)|right<horizontal>(b),b);
        V fc=h|_mm256_andnot_si256(left<horizontal>(c)|right<horizontal>(c),c);
        a=_mm256_andnot_si256(left<horizontal>(f)|right<horizontal>(f)|g|h,a);
        b=_mm256_andnot_si256(left<horizontal>(g)|right<horizontal>(g)|f|h,b);
        c=_mm256_andnot_si256(left<horizontal>(h)|right<horizontal>(h)|f|g,c);
        a=_mm256_blendv_epi8(a,a&fa,three(fa));b=_mm256_blendv_epi8(b,b&fb,three(fb));c=_mm256_blendv_epi8(c,c&fc,three(fc));
    }
}
inline V local_single(V old,V mini){
        return ~(inner_dup(old)|left<true>(mini)|right<true>(mini));
    }
    inline V vect_whole(V x){
        V folded=x|left<true>(x)|right<true>(x);
        return triples(folded);
    }
    inline int logic(V* cells){
    V bands[3],dup[3],box_unique[3],hr[9],mini[9];
    for(int b=0;b<3;++b){
        V x=cells[3*b],y=cells[3*b+1],z=cells[3*b+2],xy=x|y;
        bands[b]=xy|z;dup[b]=(x&y)|(xy&z);
        box_unique[b]=_mm256_andnot_si256(triples(dup[b])|inner_dup(bands[b]),triples(bands[b]));
        if constexpr(GRID_LEVEL>=2){
            hr[3*b]=triples(x);hr[3*b+1]=triples(y);hr[3*b+2]=triples(z);
            for(int k=0;k<3;++k)mini[3*b+k]=hr[3*b+k];
            transversal<true>(hr[3*b],hr[3*b+1],hr[3*b+2]);
        }
    }
    V both=dup[0]|dup[1]|dup[2]|(bands[0]&bands[1])|((bands[0]|bands[1])&bands[2]);
    V col_unique=_mm256_andnot_si256(both,bands[0]|bands[1]|bands[2]);
    if constexpr(GRID_LEVEL>=2)transversal<false>(bands[0],bands[1],bands[2]);
    V changed=zero(),bad=zero();
    for(int r=0;r<9;++r){
        V old=cells[r],assertion=old&(col_unique|box_unique[r/3]|local_single(old,mini[r]));
        V mask=old;
        if constexpr(GRID_LEVEL>=2)mask&=hr[r]&bands[r/3];
        mask=_mm256_blendv_epi8(mask,mask&assertion,_mm256_xor_si256(_mm256_cmpeq_epi16(assertion,zero()),_mm256_set1_epi16(-1)));
        bad|=_mm256_cmpeq_epi16(mask,zero())|(assertion&_mm256_sub_epi16(assertion,_mm256_set1_epi16(1)));
        changed|=old^mask;cells[r]=mask;
    }
    // Test empty-lane predicates separately from the low nine mask bits of contradictions.
    if(!_mm256_testz_si256(bad,all()))return -1;
    return !_mm256_testz_si256(changed,changed);
}
}
namespace gridwave {
inline bool fixed_consistent(const V* fixed){
    V columns=zero(),conflict=zero();
    for(int b=0;b<3;++b){
        V a=fixed[3*b],d=fixed[3*b+1],e=fixed[3*b+2],band=a|d|e;
        conflict|=(a&d)|((a|d)&e)|(columns&band);
        columns|=band;
        V next=_mm256_srli_epi64(band,16),last=_mm256_srli_epi64(band,32);conflict|=(band&next)|((band|next)&last);
        for(int r=0;r<3;++r){
            V x=fixed[3*b+r];
            V mini=x|_mm256_srli_epi64(x,16)|_mm256_srli_epi64(x,32);
            conflict|=mini&_mm256_permute4x64_epi64(mini,_MM_SHUFFLE(3,0,2,1));
        }
    }
    return _mm256_testz_si256(conflict,all());
}
template<int digit> inline void plane_slice(V x,V y,V z,uint32_t* dest){
    constexpr unsigned sample=0x2a2a2a;
    int a=_pext_u32(_mm256_movemask_epi8(x),sample),b=_pext_u32(_mm256_movemask_epi8(y),sample),c=_pext_u32(_mm256_movemask_epi8(z),sample);
    dest[digit]=a|(b<<9)|(c<<18);
    if constexpr(digit>0)plane_slice<digit-1>(_mm256_slli_epi16(x,1),_mm256_slli_epi16(y,1),_mm256_slli_epi16(z,1),dest);
}
}
namespace gridwave {
// The three live 64-bit lanes of a packed row are its three minirows.
// Transpose the three rows into three boxes by interleaving whole lanes.
inline void direct_boxes(const V* cells,uint32_t* output){
    V negative=_mm256_setr_epi16(0,0,0,511,0,0,0,511,0,0,0,511,0,0,0,511);
    V all_digits=_mm256_set1_epi16(511);
    for(int b=0;b<3;++b){
        V a=cells[3*b]|negative,d=cells[3*b+1]|negative,e=cells[3*b+2]|negative;
        V u=_mm256_unpacklo_epi64(a,d),v=_mm256_unpackhi_epi64(a,d);
        V x=_mm256_unpacklo_epi64(e,all_digits),y=_mm256_unpackhi_epi64(e,all_digits);
        _mm256_storeu_si256(reinterpret_cast<V*>(output+24*b),_mm256_permute2x128_si256(u,x,0x20));
        _mm256_storeu_si256(reinterpret_cast<V*>(output+24*b+8),_mm256_permute2x128_si256(v,y,0x20));
        _mm256_storeu_si256(reinterpret_cast<V*>(output+24*b+16),_mm256_permute2x128_si256(u,x,0x31));
    }
}
}

namespace gridwave {
}
namespace gridwave {
inline __m128i low_row(V x){
    x=_mm256_and_si256(x,_mm256_set1_epi16(255));
    auto packed=_mm_packus_epi16(_mm256_castsi256_si128(x),_mm256_extracti128_si256(x,1));
    return _mm_shuffle_epi8(packed,_mm_setr_epi8(0,1,2,4,5,6,8,9,10,-1,-1,-1,-1,-1,-1,-1));
}
template<int d> inline void byte_planes(V board,uint32_t* planes){
    planes[d]=_mm256_movemask_epi8(board);
    if constexpr(d>0)byte_planes<d-1>(_mm256_add_epi8(board,board),planes);
}
inline void dense_export(V x,V y,V z,uint32_t* planes){
    auto a=low_row(x),b=low_row(y),c=low_row(z);
    V joined=_mm256_set_m128i(_mm_or_si128(_mm_srli_si128(b,7),_mm_slli_si128(c,2)),
                              _mm_or_si128(a,_mm_slli_si128(b,9)));
    byte_planes<7>(joined,planes);
    auto ninth=[](V v){return _pext_u32(_mm256_movemask_epi8(_mm256_slli_epi16(v,7)),0x2a2a2a);};
    planes[8]=ninth(x)|(ninth(y)<<9)|(ninth(z)<<18);
}
inline unsigned live_cells(V predicate){return _pext_u32(_mm256_movemask_epi8(predicate),0x2a2a2a);}
inline unsigned pair_cells(V x){
    auto one=_mm256_set1_epi16(1);V tail=x&(x-one);
    return live_cells(_mm256_andnot_si256(_mm256_cmpeq_epi16(tail,zero()),_mm256_cmpeq_epi16(tail&(tail-one),zero())));
}
}

namespace gridwave {
inline int export_state(const V* cells,const V* fixed,uint32_t* dest,const uint8_t* givens,int& pick){
    if(!fixed_consistent(fixed))return 0;
    unsigned opened[3];int open=0;
    for(int b=0;b<3;++b){
        unsigned a=live_cells(_mm256_cmpeq_epi16(fixed[3*b],zero()));
        unsigned d=live_cells(_mm256_cmpeq_epi16(fixed[3*b+1],zero()));
        unsigned e=live_cells(_mm256_cmpeq_epi16(fixed[3*b+2],zero()));
        opened[b]=a|(d<<9)|(e<<18);open+=__builtin_popcount(opened[b]);
    }
    pick=searchchoice::dispatch(cells,open,givens,dest);
    if(open>50&&!pick){direct_boxes(cells,dest);return -1-open;}
    for(int b=0;b<3;++b){
        V a=cells[3*b],d=cells[3*b+1],e=cells[3*b+2];dense_export(a,d,e,dest+9*b);
        dest[27+b]=opened[b];dest[30+b]=pair_cells(a)|(pair_cells(d)<<9)|(pair_cells(e)<<18);
    }
    return -1-open;
}
}

extern "C" int clue_count(const uint8_t*);
extern "C" int grid_construct(const uint8_t* givens,uint8_t* out,uint32_t* planes){
    using namespace gridwave;
    int clues=clue_count(givens);if(clues<=16)return 512+clues;
    V cells[9],fixed[9];for(int r=0;r<9;++r){cells[r]=load(givens,r);fixed[r]=single(cells[r]);}
    int logical=0,sweep=0;bool closed=false;
    V cols=zero(),boxes[3],row_occ[9];
    auto refresh=[&](){
        cols=zero();
        for(int b=0;b<3;++b){V members=fixed[3*b]|fixed[3*b+1]|fixed[3*b+2];boxes[b]=triples(members);cols|=members;}
        if constexpr(false)for(int r=0;r<9;++r)row_occ[r]=whole(fixed[r]);
    };
    refresh();
    unsigned absent=511 ^ (_mm_extract_epi16(_mm256_castsi256_si128(whole(cols)),0)&511);
    if(absent&(absent-1)){symbol_order::restrict_house(givens,cells,fixed,absent,0);refresh();}
    for(;;){
        if(sudoku::poll(sudoku::Phase::dense_sweep)) return INT32_MIN;
        V empty=zero(),holes=zero(),gains=zero();
        for(int j=0;j<3;++j){
            int b=false?(2-j):j;V band_delta=zero();
            for(int k=0;k<3;++k){
                int r=3*b+(false?(2-k):k);V old=fixed[r];
                V taken=(false?row_occ[r]:whole(old))|boxes[b]|cols;
                V avail=old|_mm256_andnot_si256(taken,cells[r]);cells[r]=avail;
                empty|=_mm256_cmpeq_epi16(avail,zero());V now=single(avail),delta=now^old;
                fixed[r]=now;holes|=avail^now;gains|=delta;band_delta|=delta;
                if constexpr(false)row_occ[r]|=whole(delta);
                if constexpr(3==1){cols|=delta;boxes[b]|=triples(delta);}
                if constexpr(3==2)cols|=delta;
            }
            if constexpr(3!=1){cols|=band_delta;boxes[b]|=triples(band_delta);}
        }
        if(!_mm256_testz_si256(empty,all()))return 0;
        if(_mm256_testz_si256(holes,holes)){V common=cols&boxes[0]&boxes[1]&boxes[2];for(int b=0;b<3;++b)common&=whole(fixed[3*b])&whole(fixed[3*b+1]);if(!_mm256_testc_si256(common,all()))return 0;save(fixed,out);return 1;}
        ++sweep;
        if(!_mm256_testz_si256(gains,gains))continue;
        if(logical++>=GRID_LIMIT)break;
        int changed=logic(cells);if(changed<0)return 0;if(!changed){closed=true;break;}
        for(int r=0;r<9;++r)fixed[r]=single(cells[r]);refresh();
    }
    int pick=0;int v=export_state(cells,fixed,planes,givens,pick);return v<0?v-(closed?128:0)-512*pick:v;
}
