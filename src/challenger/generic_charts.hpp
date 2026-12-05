#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
namespace generalcharts{
// Generate a fixed sequence of generic complete partitions without any puzzle input.
struct Generator{
    uint32_t salt=918733;
    std::array<uint8_t,81> value{};unsigned row[9]{},column[9]{},box[9]{};
    uint32_t random(){salt^=salt<<13;salt^=salt>>17;salt^=salt<<5;return salt;}
    bool fill(int left){
        if(!left)return true;
        int index=-1,best=10;unsigned choices=0;int offset=random()%81;
        for(int j=0;j<81;++j){
            int p=offset+j;if(p>=81)p-=81;if(value[p])continue;
            unsigned legal=511&~(row[p/9]|column[p%9]|box[3*(p/27)+p%9/3]);
            int n=__builtin_popcount(legal);if(!n)return false;
            if(n<best){choices=legal;best=n;index=p;if(n==1)break;}
        }
        int r=index/9,c=index%9,b=3*(index/27)+index%9/3;
        int shift=random()%9;unsigned rot=((choices>>shift)|(choices<<(9-shift)))&511;
        for(;rot;rot&=rot-1){
            int d=(__builtin_ctz(rot)+shift)%9;unsigned bit=1u<<d;
            row[r]|=bit;column[c]|=bit;box[b]|=bit;value[index]=d+1;
            if(fill(left-1))return true;
            row[r]^=bit;column[c]^=bit;box[b]^=bit;value[index]=0;
        }
        return false;
    }
};
struct Bank{
    uint8_t words[8][81]{};
    Bank(){Generator g;for(auto& w:words){
        g.value.fill(0);std::fill_n(g.row,9,0);std::fill_n(g.column,9,0);std::fill_n(g.box,9,0);
        if(!g.fill(81))__builtin_trap();for(int p=0;p<81;++p)w[p]=g.value[p]-1;
    }}
};
inline const Bank& catalog(){static const Bank b;return b;}
}
