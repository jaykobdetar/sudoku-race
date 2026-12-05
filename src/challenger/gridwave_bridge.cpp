#include "paired_axes.hpp"
#define GRID_LEVEL 2
#define GRID_LIMIT 20
#include "packed_cells.hpp"
#include "symbol_order.hpp"
#include "search_choice.hpp"
#include <array>
#include "permutation_families.hpp"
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
// Features 0..29 are the established geometric descriptors. The final twelve
// quantify the fixed point and the work needed to reach it.
struct RootEvidence {
    searchchoice::Geometry base;
    const unsigned* opened;
    int clue_count,logical,sweeps,first_gain,second_gain;
    int get(int k){
        if(k==4)return clue_count;
        if(k<30)return base.get(k);
        switch(k){
        case 30:return logical;
        case 31:return sweeps;
        case 32:return first_gain;
        case 33:return second_gain;
        case 34:return 81-clue_count-base.open;
        case 35:return std::min({__builtin_popcount(opened[0]),__builtin_popcount(opened[1]),__builtin_popcount(opened[2])});
        case 36:return std::max({__builtin_popcount(opened[0]),__builtin_popcount(opened[1]),__builtin_popcount(opened[2])});
        case 37:return get(36)-get(35);
        case 38:return sweeps-logical;
        case 39:return base.get(1)-base.open*2-81;
        case 40:return get(34)*4/(1+logical);
        default:return base.get(2)+base.get(3);
        }
    }
};

struct ActionEvidence {
    RootEvidence& root;
    int axes[12]{},digits[10]{},shapes[6]{};
    bool have_axes=false,have_digits=false,have_shapes=false;
    const uint32_t* planes(){
        auto& g=root.base;
        if(!g.planes_ready){
            for(int b=0;b<3;++b)gridwave::dense_export(g.rows[3*b],g.rows[3*b+1],g.rows[3*b+2],g.planes+9*b);
            g.planes_ready=true;
        }
        return g.planes;
    }
    void axis_counts(){
        const uint32_t* p=planes();
        static const auto frequency=[](){
            std::array<uint8_t,512> t{};
            for(int m=0;m<512;++m)for(int s=0;s<6;++s){
                const auto& a=digit_permutations::perm[s];int bits=1<<a[0]|1<<(3+a[1])|1<<(6+a[2]);
                t[m]+=(m&bits)==bits;
            }
            return t;
        }();
        int size[6]{},minimum=100,maximum=0,ones=0,twos=0,threes=0,both=0,shortest=100,longest=0,severe=0,one_side=0;
        for(int d=0;d<9;++d){
            unsigned col[3]{};int hs=0,vs=0,h2=0,v2=0;
            for(int b=0;b<3;++b){
                unsigned m=p[9*b+d];col[b]=(m|m>>9|m>>18)&511;
                int n=frequency[_pext_u32(m|m>>1|m>>2,0x1249249u)];
                hs+=n;size[b]+=n;ones+=n==1;twos+=n==2;threes+=n==3;h2+=n==2;
            }
            for(int s=0;s<3;++s){
                int m=((col[0]>>(3*s))&7)|((col[1]>>(3*s)&7)<<3)|((col[2]>>(3*s)&7)<<6);
                int n=frequency[m];vs+=n;size[3+s]+=n;ones+=n==1;twos+=n==2;threes+=n==3;v2+=n==2;
            }
            both+=h2&&v2;one_side+=(h2!=0) != (v2!=0);severe+=hs+vs<=11;
            if(hs+vs>6)shortest=std::min(shortest,hs+vs);longest=std::max(longest,hs+vs);
        }
        int total=0,ss=0;for(int n:size){if(n>9)minimum=std::min(minimum,n);maximum=std::max(maximum,n);total+=n;ss+=n*n;}
        int result[]={minimum,maximum,total,ones,twos,threes,both,one_side,shortest,longest,severe,ss};
        std::copy_n(result,12,axes);have_axes=true;
    }
    void digit_counts(){
        const uint32_t* p=planes();int w[9],order[9];
        for(int d=0;d<9;++d){int n=0;for(int b=0;b<3;++b)n+=__builtin_popcount(p[9*b+d]);w[d]=n==9?999:n;order[d]=d;}
        int best=33,next=33,small=0,total=0;
        for(int i=0;i<3;i++){
            int k=i;for(int j=i+1;j<9;j++)if(w[order[j]]<w[order[k]])k=j;
            std::swap(order[k],order[i]);int d=order[i],n=w[d]==999?33:digit_permutations::walk<false>(p,d,33,nullptr);
            digits[i]=n;digits[3+i]=w[d];total+=n;small+=n<=8;
            if(n<best){next=best;best=n;}else if(n<next)next=n;
        }
        digits[6]=best;digits[7]=next;digits[8]=small;digits[9]=total;have_digits=true;
    }
    void shape_counts(){
        const uint32_t* p=planes();int tight=0,one=0,mincost=28,total=0,bc=0,hi=0;
        for(int d=0;d<9;++d){
            int m[9],width=0;for(int b=0;b<3;++b)for(int s=0;s<3;++s){m[3*b+s]=__builtin_popcount(p[9*b+d]&(0x1c0e07u<<(3*s)));width+=m[3*b+s];}
            if(width==9)continue;int best=730;
            for(const auto& q:digit_permutations::perm)best=std::min(best,m[q[0]]*m[3+q[1]]*m[6+q[2]]);
            mincost=std::min(mincost,best);total+=best;one+=best==1;tight+=best<=4;hi=std::max(hi,best);
            for(int n:m)bc+=n==2;
        }
        int result[]={mincost,total,one,tight,bc,hi};std::copy_n(result,6,shapes);have_shapes=true;
    }
    int get(int k){
        if(k<42)return root.get(k);
        if(k<54){if(!have_axes)axis_counts();return axes[k-42];}
        if(k<64){if(!have_digits)digit_counts();return digits[k-54];}
        if(!have_shapes)shape_counts();return shapes[k-64];
    }
};

thread_local int values[70];
struct AxisPrices{
    ActionEvidence& signal;
    int rank[9]{},width[9]{},loose[3][3]{},refined[3][3]{},features[24]{};
    bool ordered=false,ready[3]{},extra[3]{};
    void sort(){
        const uint32_t* p=signal.planes();
        for(int d=0;d<9;++d){rank[d]=d;int v=__builtin_popcount(p[d])+__builtin_popcount(p[9+d])+__builtin_popcount(p[18+d]);width[d]=v==9?999:v;}
        for(int i=0;i<3;++i){int k=i;for(int j=i+1;j<9;++j)if(width[rank[j]]<width[rank[k]])k=j;std::swap(rank[i],rank[k]);}
        ordered=true;
    }
    void prepare(int i,bool detailed){
        if(!ordered)sort();int d=rank[i];const uint32_t* p=signal.planes();paired_axes::Digit digit(p,d);
        for(int b=0;b<3;++b){
            uint64_t m=digit.frames(b);loose[i][b]=__builtin_popcountll(m);refined[i][b]=loose[i][b];
            if(detailed && loose[i][b]<=8){int amount=0;for(;m;m&=m-1){int f=__builtin_ctzll(m);
                amount+=digit.extend(b,f/6,f%6)!=0;}refined[i][b]=amount;}
        }
        ready[i]=true;if(detailed)extra[i]=true;
    }
    int read(int key){
        if(!ordered)sort();
        int i=key/8,j=key%8;if(j==0)return width[rank[i]];
        bool detailed=j>=6;if(!ready[i]||(detailed&&!extra[i]))prepare(i,detailed);
        auto p=detailed?refined[i]:loose[i];
        int lo=std::min({p[0],p[1],p[2]}),hi=std::max({p[0],p[1],p[2]});
        switch(j){case 1:return p[0];case 2:return lo;case 3:return hi;case 4:return p[0]+p[1]+p[2];case 5:return hi-lo;case 6:return lo;default:return p[0]+p[1]+p[2];}
    }
};

extern "C" void reset_family_costs();extern "C" int read_family_cost(const unsigned*,int);
thread_local const uint8_t* family_givens=nullptr;thread_local int family_front[5];
inline int export_state(const V* cells,const V* fixed,uint32_t* dest,const uint8_t* givens,int& pick,int clues,int logical,int sweep,int first_gain,int second_gain,int may_pilot){
    if(!fixed_consistent(fixed))return 0;
    unsigned opened[3];int open=0;
    for(int b=0;b<3;++b){
        unsigned a=live_cells(_mm256_cmpeq_epi16(fixed[3*b],zero()));
        unsigned d=live_cells(_mm256_cmpeq_epi16(fixed[3*b+1],zero()));
        unsigned e=live_cells(_mm256_cmpeq_epi16(fixed[3*b+2],zero()));
        opened[b]=a|(d<<9)|(e<<18);open+=__builtin_popcount(opened[b]);
    }
    bool pairs_ready=false;unsigned saved_pair[3];bool ready=false;int front_choice=0;if(may_pilot){const int pilot=(open<=46?(std::min({__builtin_popcount(opened[0]),__builtin_popcount(opened[1]),__builtin_popcount(opened[2])})<=6?(logical<=5?4:3):(81-open-clues<=22?1:0)):(open<=59?(first_gain<=1?0:11):(logical<=2?0:5)));front_choice=pilot==4?1:pilot;}if(front_choice){pick=front_choice==1?10:front_choice==5?8:10+front_choice;if(front_choice>=2&&front_choice!=5){family_givens=givens;int a[]={clues,logical,sweep,first_gain,second_gain};std::copy_n(a,5,family_front);}}else{RootEvidence ev{{cells,givens,open,dest,opened,ready},opened,clues,logical,sweep,first_gain,second_gain};ActionEvidence signal{ev};int prior=-1;auto incumbent=[&](){if(prior<0){ev.base.computed|=1u<<4;ev.base.value[4]=clues;prior=searchchoice::shared_decision(ev.base);}return prior;};int original=-1;auto base=[&](){if(original<0){pick=open>=42?(signal.get(30)<=2?(signal.get(14)<=43?(signal.get(34)<=0?0:incumbent()):(signal.get(34)<=0?incumbent():3)):(signal.get(3)<=12?(signal.get(3)<=11?3:incumbent()):(signal.get(0)<=47?0:3))):incumbent();if(open>=39 && (pick==3 || pick==0 || pick==2)){AxisPrices geometry{signal};int decision=(clues<=18?(signal.get(14)<=45?(clues<=17?0:(geometry.read(0)<=25?4:2)):(signal.get(2)<=3?0:4)):(signal.get(14)<=52?(signal.get(14)<=46?(signal.get(14)<=31?1:0):(signal.get(36)<=19?4:3)):(signal.get(2)<=2?0:(geometry.read(3)<=2?4:0))));if(decision==1)pick=incumbent();else if(decision==2)pick=9;else if(decision==3)pick=8;else if(decision==4)pick=6;} original=pick;}return original;};if(open>=39){AxisPrices geometry{signal};int cost_choice=(signal.get(14)<=43?(signal.get(39)<=40?(signal.get(13)<=14?(signal.get(2)<=5?(incumbent()<=1?4:1):(signal.get(1)<=199?4:0)):(signal.get(1)<=208?2:(81-open-clues<=4?7:1))):(signal.get(2)<=5?(signal.get(3)<=19?(signal.get(13)<=20?4:0):(signal.get(1)<=243?4:7)):(signal.get(1)<=233?(signal.get(14)<=40?7:4):(81-open-clues<=0?7:5)))):(signal.get(13)<=16?(signal.get(13)<=13?(clues<=21?5:(signal.get(39)<=38?7:4)):(logical<=3?(81-open-clues<=3?0:5):7)):(incumbent()<=1?(signal.get(2)<=1?0:6):(signal.get(2)<=3?(81-open-clues<=1?5:1):(signal.get(39)<=54?6:7)))));switch(cost_choice){case 1:pick=8;break;case 2:pick=9;break;case 3:pick=3;break;case 4:pick=incumbent();break;case 5:pick=6;break;case 6:pick=2;break;case 7:pick=1;break;default:pick=base();break;}}else pick=base();if(may_pilot&&(pick==0||pick==1||pick==2||pick==3||pick==6||pick==9)){int other=((ev.base.computed&(1u<<1)?ev.base.value[1]:-1)<=231?(clues<=23?((ev.base.computed&(1u<<13)?ev.base.value[13]:-1)<=9?((ev.base.computed&(1u<<9)?ev.base.value[9]:-1)<=-1?0:11):(second_gain<=0?((ev.base.computed&(1u<<14)?ev.base.value[14]:-1)<=49?11:0):0)):((ev.base.computed&(1u<<9)?ev.base.value[9]:-1)<=-1?(open<=53?((ev.base.computed&(1u<<14)?ev.base.value[14]:-1)<=43?0:5):((ev.base.computed&(1u<<14)?ev.base.value[14]:-1)<=37?0:20)):((ev.base.computed&(1u<<1)?ev.base.value[1]:-1)<=219?0:11))):((ev.base.computed&(1u<<12)?ev.base.value[12]:-1)<=5?(first_gain<=0?((ev.base.computed&(1u<<0)?ev.base.value[0]:-1)<=57?((ev.base.computed&(1u<<13)?ev.base.value[13]:-1)<=22?0:5):((ev.base.computed&(1u<<13)?ev.base.value[13]:-1)<=19?0:1)):((ev.base.computed&(1u<<14)?ev.base.value[14]:-1)<=44?((ev.base.computed&(1u<<3)?ev.base.value[3]:-1)<=15?0:5):5)):((ev.base.computed&(1u<<2)?ev.base.value[2]:-1)<=1?0:((ev.base.computed&(1u<<13)?ev.base.value[13]:-1)<=11?0:5))));if(other){pick=other==1?10:other==5?8:10+other;
 if(other>=2&&other!=5){family_givens=givens;int t[]={clues,logical,sweep,first_gain,second_gain};std::copy_n(t,5,family_front);}}}if(ev.base.pair_ready){pairs_ready=true;std::copy_n(ev.base.pair_bands,3,saved_pair);}}
    if((open>50&&(!pick||pick==10))||pick==9){direct_boxes(cells,dest);return -1-open;}
    for(int b=0;b<3;++b){
        V a=cells[3*b],d=cells[3*b+1],e=cells[3*b+2];if(!ready)dense_export(a,d,e,dest+9*b);
        dest[27+b]=opened[b];dest[30+b]=pairs_ready?saved_pair[b]:(pair_cells(a)|(pair_cells(d)<<9)|(pair_cells(e)<<18));
    }
    return -1-open;
}
}

extern "C" int clue_count(const uint8_t*);
template<bool Count>
static int grid_construct_impl(const uint8_t* givens,uint8_t* out,uint32_t* planes){
    using namespace gridwave;
    int clues=clue_count(givens);if(clues<=16)return 512+clues;
    V cells[9],fixed[9];for(int r=0;r<9;++r){cells[r]=load(givens,r);fixed[r]=single(cells[r]);}
    int logical=0,sweep=0,first_gain=0,second_gain=0;bool closed=false;
    V cols=zero(),boxes[3],row_occ[9];
    auto refresh=[&](){
        cols=zero();
        for(int b=0;b<3;++b){V members=fixed[3*b]|fixed[3*b+1]|fixed[3*b+2];boxes[b]=triples(members);cols|=members;}
        if constexpr(false)for(int r=0;r<9;++r)row_occ[r]=whole(fixed[r]);
    };
    refresh();
    unsigned absent=511 ^ (_mm_extract_epi16(_mm256_castsi256_si128(whole(cols)),0)&511);
    if constexpr(!Count) if(absent&(absent-1)){symbol_order::restrict_house(givens,cells,fixed,absent,0);refresh();}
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
        if(sweep<2){
            int affected=__builtin_popcount(unsigned(_mm256_movemask_epi8(_mm256_cmpgt_epi16(gains,zero())))&0x151515);
            if(sweep==0)first_gain=affected;else second_gain=affected;
        }
        ++sweep;
        if(!_mm256_testz_si256(gains,gains))continue;
        if(logical++>=GRID_LIMIT)break;
        int changed=logic(cells);if(changed<0)return 0;if(!changed){closed=true;break;}
        for(int r=0;r<9;++r)fixed[r]=single(cells[r]);refresh();
    }
    if constexpr(Count){
        if(!fixed_consistent(fixed)) return 0;
        for(int b=0;b<3;++b) dense_export(cells[3*b],cells[3*b+1],cells[3*b+2],planes+9*b);
        return -1;
    }
    int pick=0;int v=export_state(cells,fixed,planes,givens,pick,clues,logical,sweep,first_gain,second_gain,1);return v<0?v-(closed?128:0)-512*pick:v;
}

extern "C" int grid_construct(const uint8_t* givens,uint8_t* out,uint32_t* planes){
    return grid_construct_impl<false>(givens,out,planes);
}
extern "C" int grid_count_frontier(const uint8_t* givens,uint8_t* out,uint32_t* planes){
    // Count all completions, including exchanges of digits absent from givens.
    return grid_construct_impl<true>(givens,out,planes);
}

extern "C" void read_root_values(int* out){std::copy_n(gridwave::values,70,out);}

extern "C" int packed_live_frontier(const uint32_t* p,uint32_t* dest){
    using namespace gridwave;
    alignas(32) uint16_t scalar[9][16]{};V cells[9],fixed[9];
    for(int b=0;b<3;++b)for(int d=0;d<9;++d)for(unsigned m=p[9*b+d];m;m&=m-1){
        int i=__builtin_ctz(m),c=i%9;scalar[3*b+i/9][c+c/3]|=1u<<d;}
    for(int r=0;r<9;++r){cells[r]=_mm256_load_si256((const V*)scalar[r]);fixed[r]=single(cells[r]);}
    int pick=0;int v=export_state(cells,fixed,dest,family_givens,pick,family_front[0],family_front[1],family_front[2],family_front[3],family_front[4],0);
    return v<0?v-512*pick:v;
}
