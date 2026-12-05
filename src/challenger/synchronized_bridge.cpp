#define SYNC_BUDGET 24
#include "band_automaton.hpp"
#include "ternary.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#ifndef SYNC_BUDGET
#define SYNC_BUDGET 24
#endif
namespace synchronized_bands {
constexpr unsigned all=511;
struct Tables{
    uint8_t options[3][3]{},inverse[6][3]{};
    uint16_t square[3][3][3]{};
    uint8_t digit[12][3][3]{},fill[4][4096][9]{};
    constexpr Tables(){
        for(int p=0;p<6;++p)for(int s=0;s<3;++s){
            options[s][ternary::perm[p][s]]|=1<<p;inverse[p][ternary::perm[p][s]]=s;
        }
        int i=0;
        for(int a=1;a<3;++a)for(int e=1;e<3;++e)for(int c=0;c<3;++c,++i)
            for(int b=0;b<3;++b)for(int k=0;k<3;++k){
                int rank=(a*b+e*k+c)%3;digit[i][b][k]=rank;square[b][k][rank]|=1<<i;
            }
        for(int t=0;t<=3;++t)for(int state=0;state<4096;++state){
            int n=0;bool ok=true;
            for(int p=0;p<6;++p){int v=(state>>(2*p))&3,cap=p<3?t:3-t;
                if(v>cap){ok=false;break;}
                for(int j=v;j<cap;++j)fill[t][state][n++]=p;
            }
            if(!ok)fill[t][state][0]=255;
        }
    }
};
inline constexpr Tables tab{};
struct Family{
    uint8_t partial[3][6][9],chosen[9]{},mapping[3],order[9],domain[9];
    uint16_t compatible[9][3][3];int by_clues[3]{0,1,2},ncon=0,work=0;
    bool parse(const uint8_t* g){
        std::memset(partial,63,sizeof(partial));
        for(auto& d:compatible)for(auto& s:d)std::fill_n(s,3,4095);
        int clues[3]{},seen[27]{};
        for(int i=0;i<81;++i)if(g[i]){
            int d=g[i]-1;if(d>8)return false;
            int r=i/9,c=i%9,b=r/3,s=c/3,box=3*b+s;
            int bit=1<<d;
            if((seen[r]|seen[9+c]|seen[18+box])&bit)return false;
            seen[r]|=bit;seen[9+c]|=bit;seen[18+box]|=bit;++clues[b];
            for(int map=0;map<6;++map)partial[b][map][d]&=tab.options[s][tab.inverse[map][r%3]];
            for(int k=0;k<3;++k)compatible[d][s][k]&=tab.square[b][c%3][k];
        }
        std::sort(by_clues,by_clues+3,[&](int x,int y){return clues[x]>clues[y];});
        return true;
    }
    bool finish(uint8_t* out){
        int triples[3][3]{};
        for(int d=0;d<9;++d)for(int s=0;s<3;++s)triples[s][ternary::perm[chosen[d]][s]]|=1<<d;
        uint8_t value[3][3][3],square[3][3];
        for(int s=0;s<3;++s)for(int q=0;q<3;++q){
            int m=triples[s][q],ok=4095;
            for(int k=0;k<3;++k){
                int d=__builtin_ctz(m);m&=m-1;value[s][q][k]=d+1;ok&=compatible[d][s][k];
            }
            if(!ok)return false;square[s][q]=__builtin_ctz(ok);
        }
        for(int b=0;b<3;++b)for(int q=0;q<3;++q){
            int row=3*b+ternary::perm[mapping[b]][q];
            for(int s=0;s<3;++s)for(int c=0;c<3;++c)
                out[9*row+3*s+c]=value[s][q][tab.digit[square[s][q]][b][c]];
        }
        return true;
    }
    bool extend(int depth,int state,uint8_t* out){
        if(work>=SYNC_BUDGET)return false;
        if(depth==ncon){
            for(int t=0;t<4;++t){
                const auto& suffix=tab.fill[t][state];if(suffix[0]==255)continue;
                for(int i=depth;i<9;++i)chosen[order[i]]=suffix[i-depth];
                ++work;if(finish(out))return true;
                if(depth==9||work>=SYNC_BUDGET)break;
            }
            return false;
        }
        int d=order[depth];for(unsigned m=domain[d];m;m&=m-1){
            int p=__builtin_ctz(m),next=chute::automaton.next[state][p];
            if(next){chosen[d]=p;if(extend(depth+1,next,out))return true;}
        }
        return false;
    }
    bool solve(uint8_t* out){
        int a=by_clues[0],b=by_clues[1],c=by_clues[2];mapping[a]=0;
        for(int i=0;i<6;++i){
            uint8_t tmp[9];bool ok=true;mapping[b]=i;
            for(int d=0;d<9;++d){tmp[d]=partial[a][0][d]&partial[b][i][d];ok&=tmp[d]!=0;}if(!ok)continue;
            for(int j=0;j<6;++j){
                mapping[c]=j;ok=true;ncon=0;
                for(int d=0;d<9;++d){domain[d]=tmp[d]&partial[c][j][d];ok&=domain[d]!=0;}
                if(!ok)continue;
                for(int n=1;n<=6;++n)for(int d=0;d<9;++d)if(__builtin_popcount(domain[d])==n)order[ncon++]=d;
                while(ncon&&domain[order[ncon-1]]==63)--ncon;
                if(extend(0,0,out))return true;if(work>=SYNC_BUDGET)return false;
            }
        }
        return false;
    }
};
}
extern "C" int sync_construct(const uint8_t* givens,uint8_t* output){
    synchronized_bands::Family family;return family.parse(givens)&&family.solve(output);
}
