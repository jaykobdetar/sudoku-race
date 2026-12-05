#pragma once
#include "pair_chart_cover.hpp"
namespace fewanchor{
using twocover::Word;
using twocover::Coverage;
using twocover::perm;
struct Search{
    unsigned allowed[6]={63,63,63,63,63,63},chosen[6]{};
    int anchor{},extra[2]{},position[2]{},nextra{},active[4]{},nactive{};
    void require(int axis,int arg,int value){
        unsigned keep=0;for(int k=0;k<6;++k)keep|=unsigned(perm[k][arg]==value)<<k;
        allowed[axis]&=keep;
    }
    int canonical(int p)const{
        int b=p/27,s=p%9/3,r=p/9%3,c=p%3;
        auto& row=perm[chosen[b]];auto& col=perm[chosen[3+s]];
        return twocover::cell(b,s,(row[1]==r)+2*(row[2]==r),(col[1]==c)+2*(col[2]==c));
    }
    static int base_value(int p){
        return 3*((p/9%3+3-p%9/3)%3)+(p%3+3-p/27)%3;
    }
    int emit(const Word* w,const int* target,uint8_t* out)const{
        uint8_t ren[9]{};ren[0]=anchor;unsigned spare=511&~(1u<<(anchor-1));
        for(int j=0;j<nextra;++j){ren[target[j]]=extra[j];spare&=~(1u<<(extra[j]-1));}
        for(auto& digit:ren)if(!digit){digit=__builtin_ctz(spare)+1;spare&=spare-1;}
        for(int i=0;i<81;++i){int p=canonical(i);out[i]=ren[w?(*w)[p]:base_value(p)];}
        return 1;
    }
    int lookup(uint8_t* out)const{
        int p[2]{},v[2]{};for(int j=0;j<nextra;++j){p[j]=canonical(position[j]);v[j]=base_value(p[j]);if(v[j]==0)return 0;}
        if(nextra<2||(v[0]==v[1])==(extra[0]==extra[1]))return emit(nullptr,v,out);
        const auto& bank=twocover::bank();
        if(extra[0]==extra[1]){
            int id=bank.witness[p[0]][p[1]];if(id<0)return bank.covered==3924?0:-1;
            const auto& w=bank.charts[id];v[0]=v[1]=w[p[0]];return emit(&w,v,out);
        }
        for(const auto& w:bank.charts)if(w[p[0]]!=w[p[1]]){
            v[0]=w[p[0]];v[1]=w[p[1]];return emit(&w,v,out);
        }
        return -1;
    }
    int visit(int j,uint8_t* out){
#ifdef RACE_DEEP_POLLS
        if(sudoku::poll(sudoku::Phase::sparse_construct))return -2;
#endif
        if(j==nactive)return lookup(out);
        int a=active[j];bool deferred=false;
        for(unsigned u=allowed[a];u;u&=u-1){
            chosen[a]=__builtin_ctz(u);int found=visit(j+1,out);if(found==1 || found==-2)return found;deferred|=found<0;
        }
        return deferred?-1:0;
    }
    int run(const uint8_t* g,uint8_t* out){
        int symbols[3]{},counts[3]{},n=0,total=0;
        for(int i=0;i<81;++i)if(g[i]){
            int d=g[i],j=0;if(d>9)return 0;for(;j<n&&symbols[j]!=d;++j){}
            if(j==n){if(n==3)return -1;symbols[n++]=d;}++counts[j];++total;
        }
        if(!total)return -1;
        int largest=std::max_element(counts,counts+n)-counts;
        if(total-counts[largest]>2)return -1;anchor=symbols[largest];unsigned needed=0;
        for(int p=0;p<81;++p)if(g[p]){
            int b=p/27,s=p%9/3;
            if(g[p]==anchor){require(b,s,p/9%3);require(3+s,b,p%3);}
            else{position[nextra]=p;extra[nextra++]=g[p];needed|=(1u<<b)|(1u<<(3+s));}
        }
        for(int a=0;a<6;++a){
            if(!allowed[a])return 0;chosen[a]=__builtin_ctz(allowed[a]);
            if((needed&(1<<a))&&(allowed[a]&(allowed[a]-1)))active[nactive++]=a;
        }
        return visit(0,out);
    }
};
inline int construct(const uint8_t* g,uint8_t* out){Search search;return search.run(g,out);}
}
