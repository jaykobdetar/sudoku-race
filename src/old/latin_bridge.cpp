#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace {
constexpr unsigned all_digits=511;
using Triple=std::array<uint16_t,3>;
constexpr int orders[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
struct Latin {
    uint8_t value[12][3][3]{};
    uint16_t permits[3][3][3]{};
    constexpr Latin() {
        int i=0;
        for(int a=1;a<=2;++a)for(int b=1;b<=2;++b)for(int c=0;c<3;++c,++i)
            for(int r=0;r<3;++r)for(int s=0;s<3;++s){
                int t=(a*r+b*s+c)%3;value[i][r][s]=t;permits[r][s][t]|=1<<i;
            }
    }
};
constexpr Latin latin{};
inline bool compatible(const Triple& g) {
    if((g[0]&g[1])|(g[1]&g[2])|(g[0]&g[2]))return false;
    for(auto x:g)if(__builtin_popcount(x)>3)return false;
    return true;
}
struct Factor {
    Triple groups[3][2]{};  // band, diagonal sign, residue -> given digits
    uint16_t allowed[9][3][3]; // digit, stack, rank -> secondary Latin squares
    bool permitted[3][2]{};
    int band_order[3]{0,1,2};
    int slope[3]{},permutation[3]{};
    bool init(const uint8_t* g) {
        for(auto& d:allowed)for(auto& stack:d)std::fill_n(stack,3,4095);
        int n[3]{};
        for(int i=0;i<81;++i)if(g[i]){
            if(g[i]>9)return false;
            int d=g[i]-1, b=i/27, r=i/9%3, s=i%9/3, c=i%3;
            groups[b][0][(r+s)%3]|=1<<d;
            groups[b][1][(r+2*s)%3]|=1<<d;
            for(int j=0;j<3;++j)allowed[d][s][j]&=latin.permits[b][c][j];
            ++n[b];
        }
        for(int b=0;b<3;++b) {
            for(int sign=0;sign<2;++sign)permitted[b][sign]=compatible(groups[b][sign]);
            if(!permitted[b][0] && !permitted[b][1])return false;
        }
        std::sort(band_order,band_order+3,[&](int a,int b){return n[a]>n[b];});
        return true;
    }
    bool finish(Triple groups,uint8_t* output) const {
        unsigned unused=all_digits^(groups[0]|groups[1]|groups[2]);
        uint8_t digits[3][3],squares[3][3];
        for(int x=0;x<3;++x){
            while(__builtin_popcount(groups[x])<3){unsigned bit=unused&-unused;unused^=bit;groups[x]|=bit;}
            unsigned m=groups[x];
            for(int rank=0;rank<3;++rank){digits[x][rank]=1+__builtin_ctz(m);m&=m-1;}
            for(int s=0;s<3;++s){
                unsigned ok=4095;
                for(int rank=0;rank<3;++rank)ok&=allowed[digits[x][rank]-1][s][rank];
                if(!ok)return false;
                squares[x][s]=__builtin_ctz(ok);
            }
        }
        for(int b=0;b<3;++b)for(int r=0;r<3;++r)for(int s=0;s<3;++s){
            int local=(r+(slope[b]?2:1)*s)%3;
            int x=orders[permutation[b]][local],square=squares[x][s];
            for(int c=0;c<3;++c)output[(b*3+r)*9+3*s+c]=digits[x][latin.value[square][b][c]];
        }
        return true;
    }
    template<int level> bool extend(const Triple& global,uint8_t* output) {
        int b=band_order[level];
        for(int sign=0;sign<2;++sign) if(permitted[b][sign]){
            slope[b]=sign;
            for(int p=0;p<(level==0?1:6);++p){
                Triple next=global;permutation[b]=p;
                for(int i=0;i<3;++i)next[orders[p][i]]|=groups[b][sign][i];
                if(!compatible(next))continue;
                if constexpr(level==2){if(finish(next,output))return true;}
                else {if(extend<level+1>(next,output))return true;}
            }
        }
        return false;
    }
};
}
extern "C" int latin_construct(const uint8_t* givens,uint8_t* out){
    Factor factor;return factor.init(givens) && factor.extend<0>(Triple{},out);
}
extern "C" int clue_count(const uint8_t* givens) {
    auto mask=[&](int offset){auto x=_mm256_loadu_si256((const __m256i*)(givens+offset));
        return ~(unsigned)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x,_mm256_setzero_si256()));};
    return __builtin_popcount(mask(0))+__builtin_popcount(mask(32))+__builtin_popcount(mask(49)>>15);
}
