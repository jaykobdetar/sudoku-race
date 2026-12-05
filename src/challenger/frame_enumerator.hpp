#pragma once
#include "coupled_axes.hpp"
namespace frame_enumerator {
using namespace coupled_axes;
struct Slice{uint8_t h[3],vertical[3];};
struct Small{Slice slices[8];int n=0,count=0;};
template<int Start> inline int count(const uint32_t* p,int d,int limit,Small& out){
    Digit digit(p,d);int b0=0;auto raw=digit.frames(0);
    if constexpr(Start==1){
        int best=__builtin_popcountll(raw);for(int b=1;b<3;++b){auto trial=digit.frames(b);int n=__builtin_popcountll(trial);if(n<best){best=n;raw=trial;b0=b;}}
    }else if constexpr(Start==2){
        int widths[3];for(int b=0;b<3;++b)widths[b]=__builtin_popcount(p[9*b+d]);int least=0;
        for(int b=1;b<3;++b)if(widths[b]>widths[least])least=b;b0=(least+1)%3;if(b0!=0)raw=digit.frames(b0);
    }
    int b1=(b0+1)%3,b2=(b0+2)%3;out.n=out.count=0;
    for(uint64_t m=raw;m;m&=m-1){int k=__builtin_ctzll(m),h0=k/6,h1=k%6;
        const int third=digit.extend(b0,h0,h1);
        for(int h=third;h;h&=h-1){
            Slice v{};v.h[b0]=h0;v.h[b1]=h1;v.h[b2]=__builtin_ctz(h);int ways=1;
            for(int s=0;s<3;++s){
                int mask=0;for(int b=0;b<3;++b)mask|=((digit.box[b][s]>>(3*perm[v.h[b]][s]))&7)<<(3*b);
                v.vertical[s]=coupled_axes::link.permitted[mask];ways*=__builtin_popcount(v.vertical[s]);
            }
            out.count+=ways;if(out.count>=limit)return limit;
            out.slices[out.n++]=v;
        }
    }
    return out.count;
}
inline int expand(const Small& q,uint32_t* output){
    int n=0;for(int i=0;i<q.n;++i){const auto& v=q.slices[i];
        for(int c0=v.vertical[0];c0;c0&=c0-1)for(int c1=v.vertical[1];c1;c1&=c1-1)for(int c2=v.vertical[2];c2;c2&=c2-1){
            int cols[]={__builtin_ctz(c0),__builtin_ctz(c1),__builtin_ctz(c2)};
            for(int b=0;b<3;++b){unsigned bits=0;for(int s=0;s<3;++s)bits|=1u<<(9*perm[v.h[b]][s]+3*s+perm[cols[s]][b]);output[3*n+b]=bits;}
            ++n;
        }
    }return n;
}
template<int Start> inline int choose(const uint32_t* p,int cap,int trials,int* digit,uint32_t* out){
    int order[9],widths[9];for(int d=0;d<9;++d){
        int w=__builtin_popcount(p[d])+__builtin_popcount(p[9+d])+__builtin_popcount(p[18+d]);
        order[d]=d;widths[d]=w==9?999:w;
    }
    int best=cap+1,which=0;Small saved[2];
    for(int i=0;i<trials;++i){
        int j=i;for(int k=i+1;k<9;++k)if(widths[order[k]]<widths[order[j]])j=k;
        std::swap(order[i],order[j]);int d=order[i];if(widths[d]==999)break;
        int n=count<Start>(p,d,best,saved[which]);if(!n)return 0;
        if(n<best){best=n;*digit=d;which^=1;if(n==1)break;}
    }
    return best>cap?-1:expand(saved[which^1],out);
}
inline void canonical(int n,uint32_t* p){
    std::array<Planes,8> order;for(int i=0;i<n;++i)std::copy_n(p+3*i,3,order[i].begin());
    std::sort(order.begin(),order.begin()+n);for(int i=0;i<n;++i)std::copy_n(order[i].begin(),3,p+3*i);
}
}
