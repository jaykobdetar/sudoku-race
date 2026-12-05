#pragma once
#include "paired_axes.hpp"
namespace coupled_axes {
using namespace paired_axes;
struct Couplings{
    uint8_t compatible[8][64]{},column[3][64]{},permitted[512]{};
    Couplings(){
        for(int m=0;m<512;++m)for(int v=0;v<6;++v){
            bool good=true;for(int b=0;b<3;++b)good&=m&(1<<(3*b+perm[v][b]))?true:false;
            if(good)permitted[m]|=1<<v;
        }
        for(int domain=0;domain<64;++domain)for(int a=0;a<6;++a)if(domain&(1<<a)){
            for(int b=0;b<3;++b)column[b][domain]|=1<<perm[a][b];
            for(int v=0;v<6;++v){
                int equal=0;for(int b=0;b<3;++b)equal|=(perm[a][b]==perm[v][b])<<b;
                for(int m=0;m<8;++m)if(!(equal&m))compatible[m][domain]|=1<<v;
            }
        }
    }
};
inline const Couplings link{};
struct Horizontal{uint8_t h[3],vertical[3],family;};
struct Choices{Horizontal h[36];int n=0,classes=0,digit=-1;Planes unconstrained{};};
inline int collect_digit(const uint32_t*p,int d,int max_axes,int max_classes,int max_horizontal,Choices& q){
    Digit digit(p,d);uint64_t raw=digit.frames(0);int start=0,width=__builtin_popcountll(raw);
    for(int b=1;b<max_axes;++b){auto x=digit.frames(b);int w=__builtin_popcountll(x);if(w<width){raw=x;width=w;start=b;}}
    if(!raw)return 0;if(width>max_classes+2)return -1;
    int b1=(start+1)%3,b2=(start+2)%3;q.n=q.classes=0;q.digit=d;q.unconstrained={};
    for(auto m=raw;m;m&=m-1){int pair=__builtin_ctzll(m);int h0=pair/6,h1=pair%6;
        int third=digit.extend(start,h0,h1);if(!third)continue;
        if(q.classes==max_classes||q.n+__builtin_popcount(third)>max_horizontal)return -1;
        const int cl=q.classes++;
        auto cand=digit.project(start,h0,h1,third,true);for(int b=0;b<3;++b)q.unconstrained[b]|=cand[b];
        for(int bits=third;bits;bits&=bits-1){auto& g=q.h[q.n++];g.family=cl;g.h[start]=h0;g.h[b1]=h1;g.h[b2]=__builtin_ctz(bits);
            for(int s=0;s<3;++s){int key=0;for(int b=0;b<3;++b)key|=((digit.box[b][s]>>(3*perm[g.h[b]][s]))&7)<<(3*b);
                g.vertical[s]=link.permitted[key];}
        }
    }return q.n;
}
struct Edge{Planes a{},b{};};
struct Result{Edge part[8];int count=0,da=-1,db=-1,nha=0,nhb=0,ca=0,cb=0,edges=0,pairs=0,alive=0,incompatible=0;};
inline void project(const Horizontal& a,const uint8_t* masks,Planes& p){
    for(int s=0;s<3;++s)for(int b=0;b<3;++b)p[b]|=uint32_t(link.column[b][masks[s]])<<(9*perm[a.h[b]][s]+3*s);
}
inline int joint(const uint32_t*p,int trials,int axes,int classes,int horizontal,int maxpairs,int layout,Result& result){
    int order[9],width[9];for(int d=0;d<9;++d){order[d]=d;int w=0;for(int b=0;b<3;++b)w+=__builtin_popcount(p[9*b+d]);width[d]=w==9?999:w;}
    Choices active[2];int n=0;
    for(int k=0;k<trials && n<2;++k){
        int j=k;for(int i=k+1;i<9;++i)if(width[order[i]]<width[order[j]])j=i;std::swap(order[j],order[k]);
        int d=order[k];if(width[d]==999)break;
        int m=collect_digit(p,d,axes,classes,horizontal,active[n]);if(m==0)return 0;if(m>0)++n;
    }
    if(n!=2)return -1;const Choices& a=active[0];const Choices& b=active[1];
    if(a.n*b.n>maxpairs)return -1;
    Edge edges[6][6]{};unsigned partners[6]{};int checks=0,alive=0;
    for(int i=0;i<a.n;++i){const auto& x=a.h[i];for(int j=0;j<b.n;++j){const auto& y=b.h[j];uint8_t va[3],vb[3];bool ok=true;
        for(int s=0;s<3;++s){
            int mask=0;for(int k=0;k<3;++k)mask|=(perm[x.h[k]][s]==perm[y.h[k]][s])<<k;
            vb[s]=y.vertical[s]&link.compatible[mask][x.vertical[s]];if(!vb[s]){ok=false;break;}
            va[s]=x.vertical[s]&link.compatible[mask][y.vertical[s]];
        }
        ++checks;if(!ok)continue;++alive;partners[x.family]|=1u<<y.family;auto& e=edges[x.family][y.family];project(x,va,e.a);project(y,vb,e.b);
    }}
    if(!alive)return 0;
    int nonzero=0;unsigned rows=0,cols=0;for(int i=0;i<a.classes;++i){nonzero+=__builtin_popcount(partners[i]);rows|=(partners[i]!=0)<<i;cols|=partners[i];}
    bool edge=layout==2 && nonzero<=6,flip=layout!=0 && __builtin_popcount(cols)<__builtin_popcount(rows);
    result=Result{};result.da=a.digit;result.db=b.digit;result.nha=a.n;result.nhb=b.n;result.ca=a.classes;result.cb=b.classes;result.edges=nonzero;result.pairs=checks;result.alive=alive;result.incompatible=a.classes*b.classes-nonzero;
    int keys[36];std::fill_n(keys,36,-1);
    for(int i=0;i<a.classes;++i)for(int j=0;j<b.classes;++j)if(partners[i]&(1u<<j)){
        int group=edge?6*i+j:flip?j:i;
        if(keys[group]<0)keys[group]=result.count++;
        Edge& dest=result.part[keys[group]];for(int k=0;k<3;++k){dest.a[k]|=edges[i][j].a[k];dest.b[k]|=edges[i][j].b[k];}
    }
    if(result.count==1){bool changed=false;for(int k=0;k<3;++k)changed|=p[9*k+a.digit]!=result.part[0].a[k]||p[9*k+b.digit]!=result.part[0].b[k];if(!changed)return -1;}
    return result.count;
}
}
