#pragma once
#include "ternary.hpp"
#include <algorithm>
#include <cstdint>
namespace two_digits{
struct Tables{
    uint8_t allowed[729][64]{},reverse[256]{},third[3][256][4]{};
    constexpr Tables(){
        for(int m=0;m<256;++m)for(int z=0;z<8;++z)if(m>>z&1)reverse[m]|=1<<(z^7);
        for(int key=0;key<729;++key){
            int x[3]={key%9,key/9%9,key/81};
            uint8_t perm[6]{};
            for(int z=0;z<8;++z){
                int pos[3]{};for(int i=0;i<3;++i)pos[i]=(z>>i&1)?x[i]/3:x[i]%3;
                for(int p=0;p<6;++p)if(ternary::perm[p][0]==pos[0]&&ternary::perm[p][1]==pos[1]&&ternary::perm[p][2]==pos[2])perm[p]|=1<<z;
            }
            for(int m=1;m<64;++m)allowed[key][m]=allowed[key][m&(m-1)]|perm[__builtin_ctz((unsigned)m)];
        }
        for(int s=0;s<3;++s)for(int mask=0;mask<256;++mask)for(int low=0;low<4;++low)
            for(int z=0;z<8;++z)if(mask&(1<<(low+4*(z>>s&1))))third[s][mask][low]|=1<<z;
    }
};
inline constexpr Tables table{};
// Returns the 9-bit choice vector (one bit per box), or -1 if no coloring exists.
// Assumes exactly two cells in each residual box; the factor tests also enforce
// the original horizontal and vertical permutation restrictions for both digits.
inline int color(const uint16_t* spare,const ternary::Domain& a,const ternary::Domain& b,int pos[9][2]){
    int rkey[3]{},ckey[3]{},given[3]{255,255,255};
    constexpr int weights[3]{1,9,81},bitone[3]{0xaa,0xcc,0xf0};
    for(int i=0;i<9;++i){
        int m=spare[i],u=__builtin_ctz(m),v=__builtin_ctz(m&(m-1));pos[i][0]=u;pos[i][1]=v;
        int band=i/3,stack=i%3;
        if(!(a.cells[i]&(1<<u))||!(b.cells[i]&(1<<v)))given[band]&=bitone[stack];
        if(!(a.cells[i]&(1<<v))||!(b.cells[i]&(1<<u)))given[band]&=255^bitone[stack];
        rkey[band]+=(u/3+3*(v/3))*weights[stack];ckey[stack]+=(u%3+3*(v%3))*weights[band];
    }
    unsigned row[3],col[3];
    for(int i=0;i<3;++i){
        const auto& r=table.allowed[rkey[i]];const auto& c=table.allowed[ckey[i]];
        row[i]=r[a.horizontal[i]]&table.reverse[r[b.horizontal[i]]]&given[i];
        col[i]=c[a.vertical[i]]&table.reverse[c[b.vertical[i]]];
        if(!row[i]||!col[i])return -1;
    }
    for(auto ma=row[0];ma;ma&=ma-1)for(auto mb=row[1];mb;mb&=mb-1){
        int x=__builtin_ctz(ma),y=__builtin_ctz(mb),z=row[2];
        for(int s=0;s<3;++s)z&=table.third[s][col[s]][(x>>s&1)+2*(y>>s&1)];
        if(z)return x|(y<<3)|(__builtin_ctz(z)<<6);
    }
    return -1;
}
}
