#pragma once
#include "packed_cells.hpp"
namespace searchchoice {
using peel::V;
inline int width_count(const V* rows,int width) {
    int result=0;
    for(int i=0;i<9;i++){
        V x=rows[i],rest=x;
        for(int k=1;k<width;k++)rest&=rest-_mm256_set1_epi16(1);
        V last=rest & (rest-_mm256_set1_epi16(1));
        V one=_mm256_andnot_si256(_mm256_cmpeq_epi16(rest,peel::zero()),_mm256_cmpeq_epi16(last,peel::zero()));
        result+=__builtin_popcount(unsigned(_mm256_movemask_epi8(one))&0x151515u);
    }
    return result;
}
inline int total_width(const V* rows){
    V sums=peel::zero();
    const V lut=_mm256_setr_epi8(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4);
    V low=_mm256_set1_epi8(15);
    for(int i=0;i<9;i++) {
        V x=rows[i];
        sums=_mm256_add_epi8(sums,_mm256_add_epi8(_mm256_shuffle_epi8(lut,x&low),_mm256_shuffle_epi8(lut,_mm256_srli_epi16(x,4)&low)));
    }
    V sum=_mm256_sad_epu8(sums,peel::zero());
    return _mm256_extract_epi64(sum,0)+_mm256_extract_epi64(sum,1)+_mm256_extract_epi64(sum,2);
}
inline int under_three(const V* rows) {
    // A row has at most one fixed occurrence of each digit.
    unsigned any=0,two=0,three=0;
    for(int i=0;i<9;i++){
        unsigned row=_mm256_extract_epi16(peel::whole(peel::single(rows[i])),0);
        three|=two&row;two|=any&row;any|=row;
    }
    return 9-__builtin_popcount(three);
}
inline int clues(const uint8_t* givens){int n=0;for(int i=0;i<81;i++)n+=givens[i]!=0;return n;}
inline bool missing(const uint8_t* givens){unsigned mask=0;for(int i=0;i<81;i++)mask|=1u<<givens[i];return (mask&1022)!=1022;}
inline bool choose(const V* rows,int open,const uint8_t* givens){
    if(open<=50)return false;
    if(width_count(rows,2)<=2)
        return missing(givens)||(total_width(rows)<=237 && clues(givens)<=24);
    if(under_three(rows)>6)return false;
    return clues(givens)<=25 ? open>51 : total_width(rows)<=219;
}

struct Geometry {
    const V* rows; const uint8_t* givens; int open;
    int value[30]; unsigned computed=0;
    void sample(int f){
        if(f==0){value[f]=open;return;}
        if(f==1){value[f]=total_width(rows);return;}
        if(f==2||f==3){value[f]=width_count(rows,f);return;}
        if(f==4){value[f]=clues(givens);return;}
        if(f>=5&&f<=8 || f>=17&&f<=23 || f==27){
            int g[10]{},h[27]{};
            for(int p=0;p<81;p++)if(int d=givens[p]){int r=p/9,c=p%9;++g[d];++h[r];++h[9+c];++h[18+3*(r/3)+c/3];}
            int low=9,high=0,one=0,two=0,squares=0;
            for(int d=1;d<=9;d++){low=(low<g[d]?low:g[d]);high=(high>g[d]?high:g[d]);one+=g[d]<=1;two+=g[d]<=2;squares+=g[d]*g[d];}
            value[5]=low;value[6]=high;value[7]=one;value[8]=two;value[19]=squares;value[20]=high-low;
            value[17]=value[18]=value[21]=value[22]=value[23]=0;
            for(int k=0;k<27;k++){if(k>=18){value[17]+=h[k]*h[k];value[23]+=!h[k];}else{value[18]+=h[k]*h[k];value[21]+=h[k]<=1;value[22]+=!h[k];}}
            // Each clue occupies a distinct digit slot within its box.
            value[27]=value[17];
            computed|=0x1e0u|0xfe0000u|(1u<<27);return;
        }
        if(f>=9&&f<=16){
            int lo=81,hi=0,a=0,b=0;bool fixed=f<=12;
            V scan[9];for(int r=0;r<9;r++)scan[r]=fixed?peel::single(rows[r]):rows[r];
            for(int d=0;d<9;d++){
                V bit=_mm256_set1_epi16(1<<d);int count=0;
                for(int r=0;r<9;r++)count+=__builtin_popcount(unsigned(_mm256_movemask_epi8(_mm256_cmpeq_epi16(scan[r]&bit,bit)))&0x151515);
                lo=(lo<count?lo:count);hi=(hi>count?hi:count);a+=count<=(fixed?1:16);b+=count<=(fixed?2:18);
            }
            int start=fixed?9:13;value[start]=lo;value[start+1]=hi;value[start+2]=a;value[start+3]=b;computed|=15u<<start;return;
        }
        int support[9][27]{};alignas(32) unsigned short cells[16];
        for(int r=0;r<9;r++){_mm256_store_si256((V*)cells,rows[r]);for(int c=0;c<9;c++){
            unsigned mask=cells[c+c/3];
            for(;mask;mask&=mask-1){int d=__builtin_ctz(mask);++support[d][r];++support[d][9+c];++support[d][18+3*(r/3)+c/3];}
        }}
        value[24]=value[25]=value[26]=value[28]=value[29]=0;
        for(auto& unit:support){int singles=0;for(int k=0;k<27;k++){int n=unit[k];if(k<18)value[24]+=n>=5;else{value[25]+=n>=5;value[26]+=n*n;value[28]+=n>=6;singles+=n==1;}}value[29]+=singles*singles;}
        computed|=0x37000000u;
    }
    int get(int f){if(!(computed&(1u<<f))){sample(f);computed|=1u<<f;}return value[f];}
};
inline int dispatch(const V* rows,int open,const uint8_t* givens,uint32_t*){
    if(open<45)return choose(rows,open,givens);
    Geometry g{rows,givens,open};
    if(g.get(4)<=23){ // clues
        if(g.get(2)<=0){ // cells2
            if(g.get(0)<=56){ // open
                return 2;
            }
            if(g.get(16)<=1){ // livele18
                if(g.get(10)<=4){ // fixedmax
                    return 0;
                }
                return choose(rows,open,givens);
            }
            return 2;
        }
        if(g.get(12)<=5){ // fixedle2
            if(g.get(14)<=34){ // livemax
                if(g.get(3)<=13){ // cells3
                    return 2;
                }
                return choose(rows,open,givens);
            }
            if(g.get(1)<=269){ // width
                return 2;
            }
            return choose(rows,open,givens);
        }
        if(g.get(16)<=1){ // livele18
            if(g.get(12)<=6){ // fixedle2
                return choose(rows,open,givens);
            }
            return 0;
        }
        if(g.get(2)<=3){ // cells2
            return 2;
        }
        return 0;
    }
    if(g.get(14)<=44){ // livemax
        if(g.get(2)<=3){ // cells2
            if(g.get(15)<=2){ // livele16
                if(g.get(13)<=21){ // livemin
                    return 0;
                }
                return choose(rows,open,givens);
            }
            if(g.get(14)<=39){ // livemax
                return 0;
            }
            return choose(rows,open,givens);
        }
        if(g.get(14)<=41){ // livemax
            if(g.get(2)<=16){ // cells2
                return choose(rows,open,givens);
            }
            return 2;
        }
        if(g.get(1)<=237){ // width
            return 2;
        }
        return choose(rows,open,givens);
    }
    if(g.get(13)<=13){ // livemin
        return choose(rows,open,givens);
    }
    if(g.get(2)<=4){ // cells2
        return 2;
    }
    return 0;
}

}
