#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
namespace residual_templates {
struct Third{uint16_t col;uint8_t q[3];};
struct Band{Third v[162];int n=0;};
struct CellSet{uint64_t lo=0,hi=0;void add(int i){if(i<64)lo|=uint64_t(1)<<i;else hi|=uint64_t(1)<<(i-64);}};
inline int cell(int b,int q){return 27*(b/3)+3*(b%3)+9*(q/3)+q%3;}
template<class Callback> inline int enumerate(const uint16_t* masks,Callback&& emit){
    Band bands[3];int order[]={0,1,2};for(int h=0;h<3;++h){auto& group=bands[h];
        for(unsigned x=masks[3*h];x;x&=x-1){int a=__builtin_ctz(x),row=7<<(3*(a/3));
            for(unsigned y=masks[3*h+1]&~row;y;y&=y-1){int b=__builtin_ctz(y),other=511^(row|(7<<(3*(b/3))));
                for(unsigned z=masks[3*h+2]&other;z;z&=z-1){int c=__builtin_ctz(z);
                    group.v[group.n++]={uint16_t((1<<(a%3))|(1<<(3+b%3))|(1<<(6+c%3))),{uint8_t(a),uint8_t(b),uint8_t(c)}};
                }
            }}
        if(!group.n)return 0;
    }
    std::sort(order,order+3,[&](int a,int b){return bands[a].n<bands[b].n;});
    auto& A=bands[order[0]];auto& B=bands[order[1]];auto& C=bands[order[2]];
    int head[512]{},next[162],total=0;
    for(int i=0;i<C.n;++i){int m=C.v[i].col;next[i]=head[m];head[m]=i+1;}
    for(int i=0;i<A.n;++i)for(int j=0;j<B.n;++j){int a=A.v[i].col,b=B.v[j].col;if(a&b)continue;
        int need=511^a^b;for(int k=head[need]-1;k>=0;k=next[k]-1){
            const Third* chain[3]={};chain[order[0]]=&A.v[i];chain[order[1]]=&B.v[j];chain[order[2]]=&C.v[k];
            uint8_t q[9];for(int h=0;h<3;++h)for(int s=0;s<3;++s)q[3*h+s]=chain[h]->q[s];++total;
            if(!emit(q))return -total;
        }}
    return total;
}
}
