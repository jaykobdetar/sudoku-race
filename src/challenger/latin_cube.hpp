#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace latin_cube {
using V=uint32_t __attribute__((vector_size(32)));
constexpr unsigned all=(1u<<27)-1;
constexpr int perm[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
constexpr int radix[3]={1,3,9};
constexpr auto slices=[](){
    std::array<std::array<unsigned,3>,3> a{};
    for(int i=0;i<27;++i)for(int b=0;b<3;++b)a[b][i/radix[b]%3]|=1u<<i;
    return a;
}();
template<int axis,bool up,class T> inline T rot(T x){
    constexpr int s=radix[axis];constexpr unsigned wrap=slices[axis][up?2:0];
    if constexpr(up)return ((x&(all^wrap))<<s)|((x&wrap)>>(2*s));
    else return ((x&(all^wrap))>>s)|((x&wrap)<<(2*s));
}
template<int axis,class T> inline T join_at(T x,T y){
    if constexpr(axis==3)return x&y;
    else return join_at<axis+1>(rot<axis,true>(x),rot<axis,false>(y))|
                join_at<axis+1>(rot<axis,false>(x),rot<axis,true>(y));
}
template<class T>struct Cube{T local[3][6],any[3];};
template<class T> inline void init(const T* bands,Cube<T>& c){
    for(int s=0;s<3;++s){
        T allow[3][3];for(int b=0;b<3;++b)for(int j=0;j<3;++j){
            T x=bands[b]>>(3*s+j);
            allow[b][j]=((x&1u)*slices[b][0])|(((x>>9)&1u)*slices[b][1])|(((x>>18)&1u)*slices[b][2]);
        }
        T any{};for(int v=0;v<6;++v){auto z=allow[0][perm[v][0]]&allow[1][perm[v][1]]&allow[2][perm[v][2]];
            any|=z;c.local[s][v]=z;}c.any[s]=any;
    }
}
template<class T> inline void close(Cube<T>& c){
    T old[3]={c.any[0],c.any[1],c.any[2]};
    for(int s=0;s<3;++s){
        auto ok=join_at<0>(old[(s+1)%3],old[(s+2)%3]);c.any[s]=old[s]&ok;
        for(int v=0;v<6;++v)c.local[s][v]&=ok;
    }
}
template<class T> inline void project(const Cube<T>& c,T* result){
    for(int b=0;b<3;++b){T band{};
        for(int s=0;s<3;++s){
            T col[3]{};for(int v=0;v<6;++v)col[perm[v][b]]|=c.local[s][v];
            for(int j=0;j<3;++j){
                for(int r=0;r<3;++r){T z=col[j]&slices[b][r];
                    band|=((0u-z)>>31)<<(9*r+3*s+j);}
            }
        }result[b]=band;
    }
}
inline void one(const uint32_t* p,int d,uint32_t* out){
    unsigned a[3]={p[d],p[9+d],p[18+d]};Cube<unsigned> c;init(a,c);close(c);project(c,a);for(int b=0;b<3;++b)out[9*b+d]=a[b];
}
inline void packed(const uint32_t* p,uint32_t* out){
    V a[3];for(int b=0;b<3;++b)std::memcpy(a+b,p+9*b,32);Cube<V> c;init(a,c);close(c);project(c,a);
    for(int b=0;b<3;++b)std::memcpy(out+9*b,a+b,32);one(p,8,out);
}
inline int solve(const uint32_t* p,uint32_t* out,int mode){
    if(mode)packed(p,out);else for(int d=0;d<9;++d)one(p,d,out);
    bool diff=false;for(int i=0;i<27;++i){if(!out[i])return 0;diff|=p[i]!=out[i];}return diff?1:-1;
}
constexpr auto cells=[](){std::array<std::array<unsigned,27>,6> a{};for(int v=0;v<6;++v)for(int r=0;r<27;++r)
    for(int b=0;b<3;++b)a[v][r]|=1u<<(9*b+3*(r/radix[b]%3)+perm[v][b]);return a;}();
}
