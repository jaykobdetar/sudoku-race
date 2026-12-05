#pragma once
#include "packed_cells.hpp"
#include <algorithm>
namespace symbol_order {
using namespace peel;
constexpr int pos(int h,int k){return h<9?9*h+k:h<18?9*k+(h-9):27*((h-18)/3)+3*((h-18)%3)+9*(k/3)+k%3;}
inline int select(const uint8_t* g,int mode){
    int best=-1,score=-1;
    for(int h=0;h<(mode==0?1:mode==1?9:27);++h){
        int n=0;for(int i=0;i<9;++i)n+=bool(g[pos(h,i)]);
        if(n>score){score=n;best=h;}
    }return best;
}
inline void restrict_house(const uint8_t* g,V* cells,V* fixed,unsigned missing,int mode){
    int k=__builtin_popcount(missing);if(k<2)return;
    int h=select(g,mode),q[9],n=0,order[9],z=0;
    for(int j=0;j<9;++j){int c=pos(h,j);if(!g[c])q[n++]=c;}
    for(unsigned m=missing;m;m&=m-1)order[z++]=m&-m;
    // Repeated givens can leave extra holes. A house with too few holes is already unsatisfiable.
    if(n<k)return;
    alignas(32) uint16_t packed[9][16];for(int r=0;r<9;++r)_mm256_store_si256((V*)packed[r],cells[r]);
    for(int i=0;i<n;++i){int allowed=n==k?0:511^missing;
        for(int j=std::max(0,i-n+k);j<=std::min(i,k-1);++j)allowed|=order[j];
        int r=q[i]/9,c=q[i]%9;packed[r][c+c/3]&=allowed;
    }
    for(int r=0;r<9;++r){cells[r]=_mm256_load_si256((V*)packed[r]);fixed[r]=single(cells[r]);}
}
}
