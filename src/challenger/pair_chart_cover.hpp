#pragma once
#include "generic_charts.hpp"
#include <algorithm>
#include <vector>
namespace twocover{
using Word=std::array<uint8_t,81>;
constexpr int perm[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
inline int cell(int b,int s,int r,int c){return 27*b+3*s+9*r+c;}
struct Coverage{
    int16_t witness[81][81]{};
    bool possible[81][81]{};
    std::vector<Word> charts;
    unsigned placements=0,required=0,covered=0,considered=0;
    Coverage(){
        for(auto& row:witness)std::fill_n(row,81,-1);
#ifdef PAIR_COVER_AUDIT
        for(int code=0;code<46656;++code){
            int k=code,orientation[6];for(int& a:orientation){a=k%6;k/=6;}
            int cells[9];bool ok=true;
            for(int b=0;b<3&&ok;++b)for(int s=0;s<3;++s){
                int r=perm[orientation[b]][s],c=perm[orientation[3+s]][b];
                if(r==s&&c==b){ok=false;break;}cells[3*b+s]=cell(b,s,r,c);
            }
            if(!ok)continue;++placements;
            for(int p:cells)for(int q:cells)if(!possible[p][q]){possible[p][q]=true;++required;}
        }
#else
        required=3924;
#endif
        const auto& trades=generalcharts::catalog();
        for(int turns=0;turns<72&&covered<required;++turns)for(int id=0;id<8&&covered<required;++id)
            for(int first=0;first<9&&covered<required;++first){
                int rr[3][3]{},cc[3][3]{};
                for(int p=0;p<81;++p)if(trades.words[id][p]==first){
                    int b=p/27,s=p%9/3;rr[b][s]=p/9%3;cc[s][b]=p%3;
                }
                Word word;int labels[9];for(int i=0;i<9;++i)labels[i]=i==first?0:1+i-(i>first);
                for(int p=0;p<81;++p){
                    int b=p/27,s=p%9/3,r=p/9%3,c=p%3;
                    if(turns>=36){std::swap(b,s);std::swap(r,c);}
                    int hb=perm[turns%6][b],hs=perm[turns/6%6][s];
                    int hr=perm[turns/6%6][r],hc=perm[turns%6][c];
                    word[p]=labels[trades.words[id][cell(hb,hs,rr[hb][hr],cc[hs][hc])]];
                }
                ++considered;bool useful=false;int index=charts.size();
                for(int p=0;p<81;++p)if(word[p])for(int q=p;q<81;++q){
                    if(word[p]!=word[q]||witness[p][q]>=0)continue;
                    witness[p][q]=witness[q][p]=index;covered+=1+(p!=q);useful=true;
                }
                if(useful)charts.push_back(word);
            }
    }
};
#ifdef RACE_STATIC_COVER
#include <generated_cover.inc>
#else
inline const Coverage& bank(){static const Coverage x;return x;}
#endif
}
