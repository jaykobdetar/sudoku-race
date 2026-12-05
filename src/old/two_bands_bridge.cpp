#define TWO_BUDGET 2
#define TWO_LAST 3
#define TWO_COLOR 2
#include "ternary.hpp"
#include "band_automaton.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#ifndef TWO_BUDGET
#define TWO_BUDGET 6
#endif
#ifndef TWO_LAST
#define TWO_LAST 0
#endif
#ifndef TWO_COLOR
#define TWO_COLOR 2
#endif
namespace two_bands {
using namespace std;
struct Tables {
    uint8_t allowed[3][3]{},inv[6][3]{},latin[12][3][3]{};
    uint16_t square[3][3][3]{};
    constexpr Tables(){
        for(int p=0;p<6;++p)for(int s=0;s<3;++s){allowed[s][ternary::perm[p][s]]|=1<<p;inv[p][ternary::perm[p][s]]=s;}
        int n=0;for(int a=1;a<3;++a)for(int e=1;e<3;++e)for(int v=0;v<3;++v,++n)
            for(int b=0;b<3;++b)for(int c=0;c<3;++c){int d=(a*b+e*c+v)%3;latin[n][b][c]=d;square[b][c][d]|=1<<n;}
    }
};
inline constexpr Tables tab{};
struct Color {
    int given[3][9]{},row_used[3]{},col_used[9]{},base[9]{};
    int row[3]{0,1,2},order[9]{},opts[2][9]{},picked[2][9]{};
    void clue(int r,int c,int d){int bit=1<<d;given[r][c]=bit;row_used[r]|=bit;col_used[c]|=bit;}
    bool secondary(int i,int used){
#ifdef RACE_DEEP_POLLS
        if(sudoku::poll(sudoku::Phase::sparse_construct))return false;
#endif
        if(i==9)return true;
        int c=order[i];unsigned options=opts[1][c]&~(used|picked[0][c]);
        for(;options;options&=options-1){int m=options&-options;picked[1][c]=m;if(secondary(i+1,used|m))return true;}
        return false;
    }
    bool primary(int i,int used){
        if(i==9)return secondary(0,0);
        int c=order[i];unsigned options=opts[0][c]&~used;
        for(;options;options&=options-1){int m=options&-options;picked[0][c]=m;if(primary(i+1,used|m))return true;}
        return false;
    }
    bool solve(uint8_t* out){
        sort(row,row+3,[&](int a,int b){return __builtin_popcount(row_used[a])>__builtin_popcount(row_used[b]);});
        for(int i=0;i<9;++i){
            for(int k=0;k<2;++k){int r=row[k];opts[k][i]=given[r][i]?given[r][i]&base[i]:base[i]&~(row_used[r]|col_used[i]);
                if(!opts[k][i])return false;}
            int j=i;while(j&&__builtin_popcount(opts[0][order[j-1]])>__builtin_popcount(opts[0][i])){order[j]=order[j-1];--j;}order[j]=i;
        }
        if(!primary(0,0))return false;
        for(int c=0;c<9;++c){
            out[9*row[0]+c]=1+__builtin_ctz(picked[0][c]);out[9*row[1]+c]=1+__builtin_ctz(picked[1][c]);
            out[9*row[2]+c]=1+__builtin_ctz(base[c]^picked[0][c]^picked[1][c]);
        }
        return true;
    }
};
struct Family{
    uint8_t partial[3][6][9],choices[9],domain[9],order[9],grid[81];
    uint16_t compatible[9][3][3];
    int sorted[3]{0,1,2},constrained=0,a,b,last,map,work,per_map;
    Color coloring;
    bool init(const uint8_t* g){
        memcpy(grid,g,81);memset(partial,63,sizeof(partial));
        for(auto& d:compatible)for(auto& st:d)fill_n(st,3,4095);
        int clues[3]{},seen[27]{};
        for(int i=0;i<81;++i)if(g[i]){
            int d=g[i]-1;if(unsigned(d)>=9)return false;int r=i/9,c=i%9,band=r/3,s=c/3,box=3*band+s,bit=1<<d;
            if((seen[r]|seen[9+c]|seen[18+box])&bit)return false;
            seen[r]|=bit;seen[9+c]|=bit;seen[18+box]|=bit;++clues[band];
            for(int m=0;m<6;++m)partial[band][m][d]&=tab.allowed[s][tab.inv[m][r%3]];
            for(int k=0;k<3;++k)compatible[d][s][k]&=tab.square[band][c%3][k];
        }
        sort(sorted,sorted+3,[&](int i,int j){return clues[i]>clues[j];});return true;
    }
    bool color(uint8_t* out){
        unsigned triples[3][3]{};uint8_t dlist[9][3],selected[9];uint16_t ok[9];
        for(int d=0;d<9;++d)for(int s=0;s<3;++s)triples[s][ternary::perm[choices[d]][s]]|=1<<d;
        for(int i=0;i<9;++i){
            unsigned t=triples[i/3][i%3],v=4095;
            for(int k=0;k<3;++k){int d=__builtin_ctz(t);t&=t-1;dlist[i][k]=d;v&=compatible[d][i/3][k];}
            if(!v)return false;ok[i]=v;
        }
        for(int trial=0;trial<TWO_COLOR;++trial){
            fill_n(coloring.base,9,0);
            for(int i=0;i<9;++i){
                unsigned v=ok[i];
                if(trial){int k=(i*5+trial*3+(i^trial))%__builtin_popcount(v);while(k--)v&=v-1;}
                int square=__builtin_ctz(v);selected[i]=square;
                for(int c=0;c<3;++c)coloring.base[3*(i/3)+c]|=1<<dlist[i][tab.latin[square][last][c]];
            }
            if(!coloring.solve(out+27*last))continue;
            for(int i=0;i<9;++i){int s=i/3,q=i%3,sq=selected[i];int r1=3*a+q,r2=3*b+ternary::perm[map][q];
                for(int c=0;c<3;++c){out[9*r1+3*s+c]=1+dlist[i][tab.latin[sq][a][c]];out[9*r2+3*s+c]=1+dlist[i][tab.latin[sq][b][c]];}}
            return true;
        }
        return false;
    }
    bool extend(int j,int state,uint8_t* out){
        if(work>=per_map)return false;
        if(j==constrained){
            for(int t=0;t<=3;++t){int end=j;bool ok=true;
                for(int p=0;p<6;++p){int cap=p<3?t:3-t,v=(state>>(2*p))&3;
                    if(v>cap){ok=false;break;}
                    for(int z=v;z<cap&&end<9;++z)choices[order[end++]]=p;
                }
                if(!ok||end!=9)continue;
                ++work;if(color(out))return true;if(work>=per_map||j==9)break;
            }return false;
        }
        int d=order[j];for(unsigned m=domain[d];m;m&=m-1){
            int p=__builtin_ctz(m),next=chute::automaton.next[state][p];if(!next)continue;
            choices[d]=p;if(extend(j+1,next,out))return true;if(work>=per_map)break;
        }return false;
    }
    bool solve(uint8_t* out){
        for(int trial=0;trial<(TWO_LAST>=3?3:1);++trial){
            int skip=(2-TWO_LAST%3+3-trial)%3;last=sorted[skip];
            a=sorted[skip==0?1:0];b=3-a-last;coloring=Color{};
            for(int i=27*last;i<27*last+27;++i)if(grid[i])coloring.clue(i/9%3,i%9,grid[i]-1);
            for(map=0;map<6;++map){bool ok=true;
                for(int d=0;d<9;++d){domain[d]=partial[a][0][d]&partial[b][map][d];ok&=domain[d]!=0;}
                if(!ok)continue;constrained=0;
                for(int width=1;width<=6;++width)for(int d=0;d<9;++d)if(__builtin_popcount(domain[d])==width)order[constrained++]=d;
                while(constrained&&domain[order[constrained-1]]==63)--constrained;
                work=0;per_map=TWO_BUDGET;
                if(extend(0,0,out))return true;
            }
        }
        return false;
    }
};
}
extern "C" int two_construct(const uint8_t* g,uint8_t* out){two_bands::Family f;return f.init(g)&&f.solve(out);}
