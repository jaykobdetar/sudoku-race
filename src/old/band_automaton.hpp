#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
namespace chute {
// Counts of six permutation bins, each a two-bit value. A prefix is extendible
// to some admissible profile iff max(even counts)+max(odd counts)<=3.
struct Automaton {
    uint16_t next[4096][6]{};
    constexpr Automaton() {
        for(int state=0;state<4096;++state)for(int k=0;k<6;++k) {
            if(((state>>(2*k))&3)==3)continue;
            int dest=state+(1<<(2*k)),e=0,o=0;
            for(int i=0;i<6;++i) {
                int value=(dest>>(2*i))&3;
                if(i<3)e=e>value?e:value;else o=o>value?o:value;
            }
            if(e+o<=3)next[state][k]=dest;
        }
    }
};
inline constexpr Automaton automaton{};
struct Listing {
    std::array<uint8_t,9> order{},perm{};
    const uint8_t* domains;
    int cap,count=0;
    uint8_t* output;
    Listing(const uint8_t* d,int limit,uint8_t* out):domains(d),cap(limit),output(out) {
        for(int i=0;i<9;++i)order[i]=i;
        // Stable order by size keeps both generation and reproduction deterministic.
        for(int i=1;i<9;++i) {
            int j=i;uint8_t value=order[i];int n=__builtin_popcount(d[value]);
            while(j && __builtin_popcount(d[order[j-1]])>n){order[j]=order[j-1];--j;}
            order[j]=value;
        }
    }
    void enumerate(int depth,int state) {
        if(depth==9){
            if(output && count<cap)std::copy(perm.begin(),perm.end(),output+9*count);
            ++count;return;
        }
        int digit=order[depth];
        for(unsigned m=domains[digit];m;m&=m-1){
            int k=__builtin_ctz(m),next=automaton.next[state][k];if(!next)continue;
            perm[digit]=k;enumerate(depth+1,next);
            if(count>cap)return;
        }
    }
};
}
