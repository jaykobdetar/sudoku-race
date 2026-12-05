#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace linearcharts{
struct Bits{uint64_t lo=0,hi=0;};
inline Bits operator&(Bits a,Bits b){return {a.lo&b.lo,a.hi&b.hi};}
inline Bits operator~(Bits a){return {~a.lo,~a.hi};}
inline bool any(Bits x){return x.lo||x.hi;}
struct Tables{
    std::array<std::array<uint8_t,81>,84> cells{};
    Bits equal[625]{},all{};uint16_t address[81]{};
    uint8_t maps[10][81]{};
    unsigned n=0;
#ifdef RACE_STATIC_TABLES
    constexpr
#endif
    Tables(){
        for(int p=0;p<81;++p){
            int b=p/27,r=p/9%3,s=p%9/3,c=p%3;
            address[p]=125*b+25*r+5*s+c;
            for(int k=0;k<10;++k){
                int rr=r,cc=c;
                if(k>=1&&k<=3&&b==k-1)rr=(r+1)%3;
                if(k>=4&&k<=6&&s==k-4)cc=(c+1)%3;
                if(k>=7&&b==k-7)rr=2-r;
                maps[k][p]=27*b+9*rr+3*s+cc;
            }
        }
        auto add=[&](auto symbol){
            std::array<uint8_t,81> values{};int canon[9];for(auto& v:canon)v=-1;
            int label=0;
            for(int p=0;p<81;++p){
                int v=symbol(p/27,p/9%3,p%9/3,p%3);
                if(canon[v]<0)canon[v]=label++;
                values[p]=canon[v];
            }
            for(unsigned k=0;k<n;++k)if(values==cells[k])return;
            unsigned k=n++;cells[k]=values;
            Bits bit=k<64?Bits{uint64_t(1)<<k,0}:Bits{0,uint64_t(1)<<(k-64)};
            all.lo|=bit.lo;all.hi|=bit.hi;
            for(int x=0;x<625;++x){
                int dc=x%5-2,ds=x/5%5-2,dr=x/25%5-2,db=x/125-2;
                if(symbol(db,dr,ds,dc)==symbol(0,0,0,0)){equal[x].lo|=bit.lo;equal[x].hi|=bit.hi;}
            }
        };
        for(int a=0;a<3;++a)for(int b=1;b<3;++b)for(int c=0;c<3;++c)for(int d=0;d<3;++d){
            if((a*d-b*c+9)%3==0)continue;
            add([=](int B,int r,int S,int t){return 3*((B+a*S+b*t+30)%3)+(r+c*S+d*t+30)%3;});
        }
        const int unit[]={1,2,4,5,7,8};
        for(int other:unit)for(int a:{3,6})for(int b:{3,6})for(int orientation=0;orientation<2;++orientation){
            add([=](int B,int r,int S,int t){
                return (orientation? a*B+r+other*S+b*t+90:B+a*r+b*S+other*t+90)%9;
            });
        }
    }
};
#ifdef RACE_STATIC_TABLES
inline constexpr Tables tables{};
#else
inline const Tables tables{};
#endif
template<int attempts>
inline bool construct(const uint8_t* g,uint8_t* out){
    uint8_t pos[81],dig[81];int count=0;
    for(int begin: {0,32,64}){
        int offset=begin==64?49:begin;
        auto v=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(g+offset));
        uint32_t mask=~uint32_t(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v,_mm256_setzero_si256())));
        if(begin==64)mask&=0xffff8000u;
        while(mask){
            int i=offset+__builtin_ctz(mask);mask&=mask-1;
            if(g[i]>9)return false;
            pos[count]=i;dig[count++]=g[i]-1;
        }
    }
    for(int k=0;k<attempts;++k){
        int first[9];for(int& x:first)x=-1;
        unsigned used=0;Bits live=tables.all;
        for(int i=0;i<count;++i){
            int d=dig[i],p=tables.maps[k][pos[i]],address=tables.address[p];
            if(first[d]<0){first[d]=address;used|=1<<d;}
            else{live=live&tables.equal[312+address-first[d]];if(!any(live))break;}
        }
        if(!any(live))continue;
        for(unsigned a=used;a&&any(live);a&=a-1){
            int d=__builtin_ctz(a);
            for(unsigned b=a&(a-1);b;b&=b-1)live=live&~tables.equal[312+first[d]-first[__builtin_ctz(b)]];
        }
        if(!any(live))continue;
        int id=live.lo?__builtin_ctzll(live.lo):64+__builtin_ctzll(live.hi);
        const auto& grid=tables.cells[id];uint8_t labels[16]{};
        for(int i=0;i<count;++i)labels[grid[tables.maps[k][pos[i]]]]=dig[i]+1;
        unsigned unused=511^used;
        for(int j=0;j<9;++j)if(!labels[j]){labels[j]=__builtin_ctz(unused)+1;unused&=unused-1;}
        if(k==0){
            auto lookup=_mm_loadu_si128(reinterpret_cast<const __m128i*>(labels));
            for(int j=0;j<80;j+=16)_mm_storeu_si128(reinterpret_cast<__m128i*>(out+j),
                _mm_shuffle_epi8(lookup,_mm_loadu_si128(reinterpret_cast<const __m128i*>(grid.data()+j))));
            out[80]=labels[grid[80]];
        }else for(int j=0;j<81;++j)out[j]=labels[grid[tables.maps[k][j]]];
        return true;
    }
    return false;
}
}
