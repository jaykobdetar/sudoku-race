#pragma once
#include "saved_frames.hpp"
namespace root_family_cache {
struct Price{int n=-1,used=0;bool materialized=false;saved_frames::Frame h[8];uint32_t out[24];};
struct Cache{
    bool bound=false;uint32_t p[27];int rank[9],width[9];Price cell[9];
    void reset(){bound=false;}
    void start(const uint32_t* a){
        std::copy_n(a,27,p);for(int d=0;d<9;++d){cell[d].n=-1;cell[d].used=0;cell[d].materialized=false;
            rank[d]=d;int n=__builtin_popcount(a[d])+__builtin_popcount(a[9+d])+__builtin_popcount(a[18+d]);width[d]=n==9?1000:n;}
        for(int i=0;i<9;++i){int k=i;for(int j=i+1;j<9;++j)if(width[rank[j]]<width[rank[k]])k=j;std::swap(rank[i],rank[k]);}
        bound=true;
    }
    Price& price(const uint32_t* a,int i){
        if(!bound)start(a);int d=rank[i];auto& z=cell[d];
        if(z.n<0){z.n=saved_frames::collect<2,1>(p,d,9,z.h,z.used);z.materialized=false;}
        return z;
    }
    int read(const uint32_t* a,int field){
        int i=field/5,k=field%5;auto& z=price(a,i);if(k==0)return z.n;if(k==1)return z.used;if(k==2)return width[rank[i]];
        if(k==3)return z.used?z.n*8/z.used:0;
        int multi=0;for(int j=0;j<z.used;++j){unsigned m=z.h[j].mask;multi+=__builtin_popcount(m&63)>1;multi+=__builtin_popcount((m>>8)&63)>1;multi+=__builtin_popcount(m>>16)>1;}return multi;
    }
    int filtered(const uint32_t* a,int d,int bound_n,uint32_t* out){
        auto& z=cell[d];if(!z.materialized){saved_frames::emit(z.h,z.used,z.out);z.materialized=true;}
        int n=0;for(int i=0;i<z.n;++i){const auto* h=z.out+3*i;
            if((h[0]&~a[d])|(h[1]&~a[9+d])|(h[2]&~a[18+d]))continue;
            if(++n>=bound_n)return bound_n;std::copy_n(h,3,out+3*(n-1));}
        return n;
    }
    int choose(const uint32_t* a,int cap,int trials,int* d,uint32_t* out,bool descendants){
        if(!bound||cap>8)return saved_frames::choose<2,1>(a,cap,trials,d,out);
        bool exact=!std::memcmp(p,a,sizeof p);if(!exact&&!descendants)return saved_frames::choose<2,1>(a,cap,trials,d,out);
        int order[9],w[9];for(int i=0;i<9;++i){
            order[i]=exact?rank[i]:i;int n=exact?width[i]:__builtin_popcount(a[i])+__builtin_popcount(a[9+i])+__builtin_popcount(a[18+i]);w[i]=n==9?1000:n;
        }
        int best=cap+1;uint32_t temp[24];saved_frames::Frame f[8];
        for(int i=0;i<std::min(trials,9);++i){
            if(!exact){int k=i;for(int j=i+1;j<9;++j)if(w[order[j]]<w[order[k]])k=j;std::swap(order[i],order[k]);}
            int e=order[i];if(w[e]==1000)break;
            auto& z=cell[e];bool same=!((a[e]^p[e])|(a[9+e]^p[9+e])|(a[18+e]^p[18+e]));
            int n=0;if(same&&z.n>=0){
                n=z.n;if(n&&n<best){if(!z.materialized){saved_frames::emit(z.h,z.used,z.out);z.materialized=true;}std::copy_n(z.out,3*n,temp);}
            }else if(descendants&&z.n>=0&&z.n<=8&&!((a[e]&~p[e])|(a[9+e]&~p[9+e])|(a[18+e]&~p[18+e])))n=filtered(a,e,best,temp);
            else{int used=0;n=saved_frames::collect<2,1>(a,e,best,f,used);if(n&&n<best)saved_frames::emit(f,used,temp);}
            if(!n)return 0;if(n<best){best=n;*d=e;std::copy_n(temp,3*n,out);if(n==1)break;}
        }return best<=cap?best:-1;
    }
};
}
