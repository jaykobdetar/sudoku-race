#pragma once
#include "cutset.hpp"
#include "binary_tail.hpp"
#include <array>
#include <algorithm>
namespace paths {
using D=ternary::Domain;using BB=std::array<uint16_t,9>;
inline int low(unsigned x){return __builtin_ctz(x);}
inline int pop(unsigned m){return __builtin_popcount(m);}
struct Metrics{uint32_t nodes=0,trials=0,dead=0,tails=0;};
struct Search{
    D initial[9];uint8_t byclues[9]{},at[9][9]{};int fixed[9]{};
    int cap;uint8_t* solution;Metrics& stats;
    Search(int limit,uint8_t* out,Metrics& m):cap(limit),solution(out),stats(m){}
    bool read(const uint8_t* g){
        uint16_t used[27]{},occupied[9]{},forced[9][9]{};
        for(int i=0;i<81;++i)if(g[i]){
            int d=int(g[i])-1;if(unsigned(d)>=9)return false;
            int r=i/9,c=i%9,b=3*(r/3)+c/3,q=3*(r%3)+c%3,bit=1<<d;
            if((used[r]|used[c+9]|used[b+18])&bit)return false;
            used[r]|=bit;used[c+9]|=bit;used[b+18]|=bit;forced[d][b]=1<<q;occupied[b]|=1<<q;++fixed[d];
        }
        for(int d=0;d<9;++d){
            auto& x=initial[d];std::fill_n(x.horizontal,3,63);std::fill_n(x.vertical,3,63);
            for(int b=0;b<9;++b){int m=forced[d][b];x.cells[b]=m?m:511^occupied[b];
                if(m){int q=low(m);x.horizontal[b/3]&=cutset::t.vm[b%3][1<<(q/3)];x.vertical[b%3]&=cutset::t.vm[b/3][1<<(q%3)];}}
        }return true;
    }
    void init_domains(const D* domains){
        std::copy(domains,domains+9,initial);
        for(int d=0;d<9;++d)for(int b=0;b<9;++b)fixed[d]+=pop(initial[d].cells[b])==1;
    }
    void sort_digits(){
        for(int d=0;d<9;++d){
            int j=d;while(j>0&&fixed[byclues[j-1]]<fixed[d]){byclues[j]=byclues[j-1];--j;}
            byclues[j]=d;
        }
    }
    template<int order> int select(unsigned remain,const BB& free)const{
        if constexpr(order==0)for(auto d:byclues)if(remain&(1<<d))return d;
        int best=10000,which=0;
        for(unsigned mask=remain;mask;mask&=mask-1){int d=low(mask),score=0;
            for(int b=0;b<9;++b){int n=pop(initial[d].cells[b]&free[b]);if(!n)return d;
                score+=order==1?n:order==2?std::min(n,5):2*n+(n!=1)*4;}
            if(score<best){best=score;which=d;}
        }return which;
    }
    void save(){for(int d=0;d<9;++d)for(int b=0;b<9;++b){int q=at[d][b];solution[27*(b/3)+3*(b%3)+9*(q/3)+q%3]=d+1;}}
    int tail(unsigned remain,const BB& free){
        ++stats.tails;int a=low(remain),b=low(remain&(remain-1)),pos[9][2];
        int code=two_digits::color(free.data(),initial[a],initial[b],pos);if(code<0)return 0;
        for(int i=0;i<9;++i){int bit=(code>>i)&1;at[a][i]=pos[i][bit];at[b][i]=pos[i][1-bit];}
        save();return 1;
    }
    template<int order,int pick> int explore(unsigned remain,const BB& free,int depth){
        if(sudoku::poll(sudoku::Phase::digit_path)) return -2;
        ++stats.nodes;if(depth==7)return tail(remain,free);
        int d=select<order>(remain,free);auto c=initial[d];for(int b=0;b<9;++b)c.cells[b]&=free[b];
        int b0=0;if constexpr(pick&1)for(int b=1;b<3;++b)if(pop(c.horizontal[b])<pop(c.horizontal[b0]))b0=b;
        int b1=(b0+1)%3,b2=(b0+2)%3;
        auto base=cutset::t.rows[c.horizontal[b1]]&(cutset::across*c.horizontal[b2]);__m128i pairs[3];
        for(int s=0;s<3;++s)pairs[s]=cutset::load(cutset::t.first[b1][c.cells[3*b1+s]])&cutset::load(cutset::t.second[b2][c.cells[3*b2+s]]);
        for(unsigned choices=c.horizontal[b0];choices;choices&=choices-1){int a=low(choices);uint64_t joint=base;__m128i opts[3];
            for(int s=0;s<3;++s){int row=ternary::perm[a][s],v=c.vertical[s]&cutset::t.vm[b0][(c.cells[3*b0+s]>>(3*row))&7];
                opts[s]=pairs[s]&_mm_set1_epi8(v);int m=(~_mm_movemask_epi8(_mm_cmpeq_epi8(opts[s],_mm_setzero_si128())))&511;
                joint&=cutset::t.lifted[s][m];if(!joint)break;}
            if(!joint)continue;
            alignas(16) uint8_t local[3][16];for(int s=0;s<3;++s)_mm_store_si128((__m128i*)local[s],opts[s]);
            for(;joint;joint&=joint-1){int p=__builtin_ctzll(joint),h[3];h[b0]=a;h[b1]=p/8;h[b2]=p%8;
                unsigned vs[3];for(int s=0;s<3;++s)vs[s]=local[s][3*ternary::perm[h[b1]][s]+ternary::perm[h[b2]][s]];
                for(unsigned m0=vs[0];m0;m0&=m0-1)for(unsigned m1=vs[1];m1;m1&=m1-1)for(unsigned m2=vs[2];m2;m2&=m2-1){
                    if(cap&&stats.trials>=unsigned(cap))return -1;++stats.trials;
                    int vs2[]={low(m0),low(m1),low(m2)};BB next;
                    for(int b=0;b<3;++b)for(int s=0;s<3;++s){
                        int slot=3*b+s,q=3*ternary::perm[h[b]][s]+ternary::perm[vs2[s]][b];at[d][slot]=q;
                        next[slot]=free[slot]^(1<<q);
                    }
                    int got=explore<order,pick>(remain^(1<<d),next,depth+1);if(got)return got;
                }
            }
        }
        ++stats.dead;return 0;
    }
    template<int order,int pick> int run(){sort_digits();BB avail;avail.fill(511);return explore<order,pick>(511,avail,0);}
};
}
