#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <immintrin.h>
namespace paired_axes {
using Planes=std::array<uint32_t,3>;
constexpr int perm[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
struct Tables{
    uint8_t viable[8][512][8]{},remaining[8][8][512]{},support[512][3]{},rows[3][8]{},cols[512]{};
    uint64_t frame[3][512]{};
#ifdef RACE_STATIC_TABLES
    constexpr
#endif
    Tables(){
        for(int m=0;m<512;++m){
            unsigned a=m&7,b=(m>>3)&7,c=m>>6;cols[m]=a|b|c;
            for(auto& v:perm)if((a>>v[0])&(b>>v[1])&(c>>v[2])&1)
                for(int k=0;k<3;++k)support[m][k]|=1<<v[k];
        }
        for(int k=0;k<3;++k)for(int m=0;m<512;++m){
            if(m<8)for(int p=0;p<6;++p)if(m&(1<<perm[p][k]))rows[k][m]|=1<<p;
            for(int h=0;h<6;++h)for(int j=0;j<6;++j)
                if(m&(1<<(3*perm[h][k]+perm[j][k])))frame[k][m]|=UINT64_C(1)<<(6*h+j);
        }
        for(int a=0;a<8;++a)for(int b=0;b<8;++b)for(int m=0;m<512;++m)
            for(int r=0;r<3;++r){
                const int q=(m>>(3*r))&7;
                if(support[a|(q<<3)|(b<<6)][0])viable[b][m][a]|=1<<r;
                if(support[a|(b<<3)|(q<<6)][0])remaining[a][b][m]|=1<<r;
            }
    }
};
#ifdef RACE_STATIC_TABLES
inline constexpr Tables tables{};
#else
inline const Tables tables{};
#endif
struct Digit{
    uint16_t box[3][3];
    explicit Digit(const uint32_t* p,int digit){
        for(int b=0;b<3;++b)for(int s=0;s<3;++s)box[b][s]=_pext_u32(p[9*b+digit],0x1c0e07U<<(3*s));
    }
    uint64_t frames(int start)const{
        int b0=start,b1=(start+1)%3,b2=(start+2)%3;
        uint64_t result=(UINT64_C(1)<<36)-1;
        for(int s=0;s<3;++s){
            int a=box[b0][s];auto lookup=tables.viable[tables.cols[box[b2][s]]][box[b1][s]];
            int pairs=lookup[a&7]|(lookup[(a>>3)&7]<<3)|(lookup[a>>6]<<6);
            result&=tables.frame[s][pairs];
        }return result;
    }
    int extend(int b0,int h0,int h1)const{
        int b1=(b0+1)%3,b2=(b0+2)%3,possible=63;
        for(int s=0;s<3;++s){
            int r0=perm[h0][s],r1=perm[h1][s];
            const int x=(box[b0][s]>>(3*r0))&7,y=(box[b1][s]>>(3*r1))&7;
            possible&=tables.rows[s][tables.remaining[x][y][box[b2][s]]];
        }return possible;
    }
    Planes project(int b0,int h0,int h1,int possible,bool fine)const{
        int b1=(b0+1)%3,b2=(b0+2)%3;Planes keep{};
        for(int s=0;s<3;++s){
            const int r0=perm[h0][s],r1=perm[h1][s];
            int x=(box[b0][s]>>(3*r0))&7,y=(box[b1][s]>>(3*r1))&7;
            if(!fine){
                keep[b0]|=x<<(9*r0+3*s);keep[b1]|=y<<(9*r1+3*s);
                // All rows of the remaining band preserve a safe coarse child.
                keep[b2]|=_pdep_u32(box[b2][s],0x1c0e07u<<(3*s));continue;
            }
            for(int r=0;r<3;++r)if(possible&tables.rows[s][1<<r]){
                int z=(box[b2][s]>>(3*r))&7;auto v=tables.support[x|(y<<3)|(z<<6)];
                keep[b0]|=unsigned(v[0])<<(9*r0+3*s);keep[b1]|=unsigned(v[1])<<(9*r1+3*s);
                keep[b2]|=unsigned(v[2])<<(9*r+3*s);
            }
        }return keep;
    }
};
struct Family{Planes child[8];int digit,which,n,relaxed,exact;};
inline int choose(const uint32_t* p,int limit,int digit_trials,int pairs,int accuracy,Family& out){
    int widths[9],order[9];for(int d=0;d<9;++d){int width=0;for(int b=0;b<3;++b)width+=__builtin_popcount(p[9*b+d]);
        widths[d]=width==9?999:width;order[d]=d;}
    int best=limit+1;bool found=false;
    for(int i=0;i<digit_trials;++i){
        int j=i;for(int k=i+1;k<9;++k)if(widths[order[k]]<widths[order[j]])j=k;
        std::swap(order[i],order[j]);int d=order[i];if(widths[d]==999)break;Digit dig(p,d);
        for(int b=0;b<pairs;++b){
            uint64_t valid=dig.frames(b);if(!valid)return 0;
            int loose=__builtin_popcountll(valid);
            if(loose>(accuracy==2?std::min(20,2*limit+2):limit))continue;
            int cnt=0,ids[8],extension[8];for(auto m=valid;m;m&=m-1){
                int f=__builtin_ctzll(m),e=accuracy?dig.extend(b,f/6,f%6):63;if(!e)continue;
                if(++cnt>=best)break;
                ids[cnt-1]=f;extension[cnt-1]=e;
            }
            if(!cnt)return 0;
            if(cnt>=best)continue;
            Family next{};next.digit=d;next.which=b;next.n=cnt;next.relaxed=loose;next.exact=accuracy!=0;
            for(int k=0;k<cnt;++k)next.child[k]=dig.project(b,ids[k]/6,ids[k]%6,extension[k],accuracy!=0);
            if(cnt==1 && next.child[0]==Planes{p[d],p[9+d],p[18+d]})continue;
            out=next;found=true;best=cnt;if(cnt==1)return cnt;
        }
    }return found?best:-1;
}
}
