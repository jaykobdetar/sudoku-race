#pragma once
#include "joint_digits.hpp"
namespace packed_collective {
using namespace joint_digits;
using V=__m128i;
struct Gather {
    alignas(16) uint8_t expand[3][16]{},compact[3][16]{};
    constexpr Gather(){
        for(int k=0;k<3;++k){int n[3]{};
            for(int i=0;i<16;++i)expand[k][i]=compact[k][i]=128;
            for(int p=0;p<6;++p){int r=ternary::perm[p][k];for(int j=0;j<2;++j){
                expand[k][2*p+j]=2*r+j;compact[k][2*(3*n[r]+r)+j]=2*p+j;
            }++n[r];}
        }
    }
};
inline constexpr Gather table{};
inline V pop3(uint16_t a,uint16_t b,uint16_t c,int k){
    V x=_mm_setr_epi16(a,b,c,0,0,0,0,0);return _mm_shuffle_epi8(x,_mm_load_si128((const V*)table.expand[k]));
}
inline V reduce3(V x,int k){
    x=_mm_shuffle_epi8(x,_mm_load_si128((const V*)table.compact[k]));return x|_mm_srli_si128(x,6);
}
inline V six(const uint16_t* a){return _mm_setr_epi16(a[0],a[1],a[2],a[3],a[4],a[5],0,0);}
template<bool Prune> inline bool all(Domains& g){
    V horizontal[3][27],projected[3][9],supported[3][9]{},vertical[2][6]{},last=_mm_setzero_si128();uint16_t allowed[3][27];
    for(int b=0;b<3;++b){
        V chart[3][3],mask=six(g.axis[b]);for(int s=0;s<3;++s){
            auto row=g.box[3*b+s];
            for(int c=0;c<3;++c)chart[s][c]=pop3(row[c],row[3+c],row[6+c],s);
        }
        for(int j=0;j<9;++j){V first=mask&chart[0][j%3]&chart[1][j/3];
            for(int c=0;c<3;++c){int i=j+9*c;V h=first&chart[2][c];horizontal[b][i]=h;allowed[b][i]=fold(h);}
            projected[b][j]=pop3(allowed[b][j],allowed[b][j+9],allowed[b][j+18],b);
        }
    }
    // The six possible permutations on the third stack occupy six lanes.
    V final_axis=six(g.axis[5]);
    for(int u=0;u<6;++u)for(int v=0;v<6;++v){
        int id[3];for(int b=0;b<3;++b)id[b]=ternary::perm[u][b]+3*ternary::perm[v][b];
        uint16_t pass=g.axis[3][u]&g.axis[4][v];if constexpr(Prune){if(!pass)continue;}
        V m=_mm_set1_epi16(pass)&final_axis&projected[0][id[0]]&projected[1][id[1]]&projected[2][id[2]];
        if constexpr(Prune){if(_mm_testz_si128(m,m))continue;}
        for(int b=0;b<3;++b)supported[b][id[b]]|=m;
        vertical[0][u]|=m;vertical[1][v]|=m;last|=m;
    }
    if(fold(last)!=511)return false;
    for(int s=0;s<2;++s)for(int k=0;k<6;++k)g.axis[3+s][k]=fold(vertical[s][k]);
    alignas(16) uint16_t outlane[8];_mm_store_si128((V*)outlane,last);std::copy_n(outlane,6,g.axis[5]);
    for(int b=0;b<3;++b){V h=_mm_setzero_si128(),out[3][3]{};
        for(int j=0;j<9;++j){
            V supp=reduce3(supported[b][j],b);alignas(16) uint16_t k[8];_mm_store_si128((V*)k,supp);
            for(int c=0;c<3;++c){V used=horizontal[b][j+9*c]&_mm_set1_epi16(k[c]);h|=used;
                out[0][j%3]|=used;out[1][j/3]|=used;out[2][c]|=used;}
        }
        _mm_store_si128((V*)outlane,h);std::copy_n(outlane,6,g.axis[b]);
        for(int s=0;s<3;++s)for(int c=0;c<3;++c){V rows=reduce3(out[s][c],s);_mm_store_si128((V*)outlane,rows);
            for(int r=0;r<3;++r)g.box[3*b+s][3*r+c]=outlane[r];}
    }
    return true;
}
}
