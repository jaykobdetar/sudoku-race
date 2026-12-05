#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace pairchart {
using Word=uint64_t;
constexpr Word full=(Word(1)<<36)-1;
constexpr unsigned perms[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
struct Tables{
    Word lift[3][512]{};
    unsigned product[8][8]{};
    constexpr Tables(){
        for(int a=0;a<8;++a)for(int b=0;b<8;++b)
            for(int i=0;i<3;++i)if(a&(1<<i))product[a][b]|=b<<(3*i);
        for(int n=0;n<3;++n){
            for(int p=0;p<6;++p)for(int q=0;q<6;++q)
                lift[n][1<<(3*perms[p][n]+perms[q][n])]|=Word(1)<<(6*p+q);
            for(int m=1;m<512;++m)lift[n][m]=lift[n][m&(m-1)]|lift[n][m&-m];
        }
    }
};
inline constexpr Tables table{};
struct Choice{Word stack[3];};
struct Model{
    Choice options[3][36]{};
    Word alive[3]{full,full,full},vertical[3]{full,full,full};
    void prepare(const uint16_t* a,const uint16_t* z){
        for(int b=0;b<3;++b)for(int s=0;s<3;++s){
            int i=3*b+s;
            Word rel[9];
            for(int j=0;j<3;++j)for(int k=0;k<3;++k){
                unsigned x=(a[i]>>(3*j))&7,y=(z[i]>>(3*k))&7;
                unsigned pairs=table.product[x][y];
                if(j==k)pairs&=~273u;
                rel[3*j+k]=table.lift[b][pairs];
            }
            for(int p=0;p<6;++p)for(int q=0;q<6;++q)
                options[b][6*p+q].stack[s]=rel[3*perms[p][s]+perms[q][s]];
        }
    }
    bool reduce(){
        for(;;){
            Word combined[3]{full,full,full};
            bool changed=false;
            for(int b=0;b<3;++b){
                Word support[3]{};
                Word kept=0;
                for(Word m=alive[b];m;m&=m-1){
                    int h=__builtin_ctzll(m);
                    auto& v=options[b][h].stack;
                    if(!(v[0]&vertical[0])||!(v[1]&vertical[1])||!(v[2]&vertical[2]))continue;
                    kept|=Word(1)<<h;
                    for(int s=0;s<3;++s)support[s]|=v[s];
                }
                if(!kept)return false;
                changed|=kept!=alive[b];alive[b]=kept;
                for(int s=0;s<3;++s)combined[s]&=support[s];
            }
            for(int s=0;s<3;++s){
                Word next=vertical[s]&combined[s];
                if(!next)return false;
                changed|=next!=vertical[s];vertical[s]=next;
            }
            if(!changed)return true;
        }
    }
    // A nonzero count contains at least one complete pair. Feasibility mode exits at its first witness.
    template<bool count,bool project>
    Word join(uint16_t* support_a=nullptr,uint16_t* support_z=nullptr){
        if(!reduce())return 0;
        int order[3]={0,1,2};
        std::sort(order,order+3,[&](int i,int j){return __builtin_popcountll(alive[i])<__builtin_popcountll(alive[j]);});
        Word supported[project?3:1][project?36:1][project?3:1]{};
        Word total=0;
        int x=order[0],y=order[1],z=order[2];
        for(Word ma=alive[x];ma;ma&=ma-1){
            int a=__builtin_ctzll(ma);auto& p=options[x][a];
            for(Word mb=alive[y];mb;mb&=mb-1){
                int b=__builtin_ctzll(mb);auto& q=options[y][b];
                Word v0=p.stack[0]&q.stack[0]&vertical[0],v1=p.stack[1]&q.stack[1]&vertical[1],v2=p.stack[2]&q.stack[2]&vertical[2];
                if(!v0||!v1||!v2)continue;
                for(Word mc=alive[z];mc;mc&=mc-1){
                    int c=__builtin_ctzll(mc);auto& r=options[z][c];
                    Word w[3]={v0&r.stack[0],v1&r.stack[1],v2&r.stack[2]};
                    if(!w[0]||!w[1]||!w[2])continue;
                    if constexpr(!count&&!project)return 1;
                    if constexpr(count)total+=Word(__builtin_popcountll(w[0]))*__builtin_popcountll(w[1])*__builtin_popcountll(w[2]);
                    else total=1;
                    if constexpr(project)for(int s=0;s<3;++s){
                        supported[x][a][s]|=w[s];supported[y][b][s]|=w[s];supported[z][c][s]|=w[s];
                    }
                }
            }
        }
        if constexpr(project){
            for(int b=0;b<3;++b)for(int h=0;h<36;++h)for(int s=0;s<3;++s){
                Word m=supported[b][h][s];
                while(m){
                    int v=__builtin_ctzll(m);m&=m-1;
                    support_a[3*b+s]|=1u<<(3*perms[h/6][s]+perms[v/6][b]);
                    support_z[3*b+s]|=1u<<(3*perms[h%6][s]+perms[v%6][b]);
                }
            }
        }
        return total;
    }
};
inline Word evaluate(const uint16_t* a,const uint16_t* b,int mode,uint16_t* pa,uint16_t* pb){
    Model m;m.prepare(a,b);
    if(mode==0)return m.join<false,false>();
    if(mode==1)return m.join<true,false>();
    std::fill_n(pa,9,0);std::fill_n(pb,9,0);
    return m.join<true,true>(pa,pb);
}
}
