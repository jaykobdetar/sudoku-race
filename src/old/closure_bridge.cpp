#include "compact.hpp"
#include "house_match.hpp"
#include "pair_chart.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
namespace sparseclosure {
using Grid=std::array<uint16_t,81>;
constexpr unsigned full=511;
constexpr int box(int i){return 3*(i/27)+(i%9)/3;}
constexpr int bitpos(int i){return 3*((i/9)%3)+i%3;}
constexpr int point(int b,int p){return 27*(b/3)+3*(b%3)+9*(p/3)+p%3;}
constexpr int housepoint(int h,int p){return h<9?9*h+p:h<18?9*p+h-9:point(h-18,p);}
struct Counters{uint32_t nodes=0,rounds=0,digit_calls=0,match_calls=0,pair_calls=0,unary_refutes=0,house_refutes=0,pair_refutes=0;};
struct Probe{
    unsigned named=0;int limit,mode;
    Counters stats;
    int node(Grid grid){
        if(int(stats.nodes)>=limit)return -1;
        ++stats.nodes;
        uint16_t domains[9][9];
        for(;;){
            ++stats.rounds;bool changed=false;
            for(int b=0;b<9;++b)for(int d=0;d<9;++d){
                unsigned value=0;
                for(int p=0;p<9;++p)value|=unsigned((grid[point(b,p)]>>d)&1)<<p;
                domains[d][b]=value;
            }
            uint16_t before[9][9];std::memcpy(before,domains,sizeof(domains));
            if(!(mode&4))for(int d=0;d<9;++d){
                int twin=-1;
                if(!(named&(1<<d)))for(int z=0;z<d;++z)
                    if(!(named&(1<<z))&&std::memcmp(before[d],before[z],18)==0){twin=z;break;}
                if(twin>=0){std::memcpy(domains[d],domains[twin],18);continue;}
                ternary::Domain dom{};std::memcpy(dom.cells,domains[d],18);
                std::fill_n(dom.horizontal,3,63);std::fill_n(dom.vertical,3,63);
                ++stats.digit_calls;
                bool supported=(mode&16)?compact::filter<true,false,false>(dom):compact::filter<true,false,true>(dom);
                if(!supported){++stats.unary_refutes;return 0;}
                std::memcpy(domains[d],dom.cells,18);
            }
            uint16_t forces[9]{};
            for(int d=0;d<9;++d)for(int b=0;b<9;++b){
                unsigned support=domains[d][b];
                if(!support){++stats.unary_refutes;return 0;}
                if(!(support&(support-1))){
                    if(forces[b]&support){++stats.unary_refutes;return 0;}
                    forces[b]|=support;
                }
            }
            for(int d=0;d<9;++d)for(int b=0;b<9;++b){
                unsigned s=domains[d][b];
                if(s&(s-1))s&=~forces[b];
                unsigned removed=before[d][b]&~s;
                while(removed){
                    int p=__builtin_ctz(removed);removed&=removed-1;
                    auto& cell=grid[point(b,p)];cell&=~(1u<<d);
                    if(!cell){++stats.unary_refutes;return 0;}
                    changed=true;
                }
            }
            if(mode&1)for(int h=0;h<27;++h){
                uint16_t cells[9];
                for(int p=0;p<9;++p)cells[p]=grid[housepoint(h,p)];
                ++stats.match_calls;
                int status=house::filter(cells);
                if(status<0){++stats.house_refutes;return 0;}
                if(status){changed=true;for(int p=0;p<9;++p)grid[housepoint(h,p)]=cells[p];}
            }
            if(!changed)break;
        }
        if(mode&2){
            // Skipping anonymous pairs is safe because the filter only certifies impossibility.
            for(int a=0;a<9;++a)if(named&(1u<<a))for(int b=a+1;b<9;++b)if(named&(1u<<b)){
                ++stats.pair_calls;
                if(!pairchart::evaluate(domains[a],domains[b],0,nullptr,nullptr)){++stats.pair_refutes;return 0;}
            }
        }
        if(int(stats.nodes)>=limit)return -1;
        int nbest=10,which=-1;unsigned candidates=0;
        for(int i=0;i<81;++i){
            int n=__builtin_popcount(grid[i]);
            if(n>1&&n<nbest){nbest=n;which=i;candidates=grid[i];}
        }
        if(which<0)return -1;
        for(unsigned m=candidates;m;m&=m-1){
            auto child=grid;child[which]=m&-m;
            if(node(child)!=0)return -1;
        }
        return 0;
    }
};
}
extern "C" int sparse_closure(const uint8_t* givens,int mode,int limit,uint32_t* counts){
    using namespace sparseclosure;
    Probe p{};p.limit=limit;p.mode=mode;Grid root;
    unsigned row[9]{},col[9]{},boxes[9]{};
    for(int i=0;i<81;++i){
        if(givens[i]>9)return 0;
        root[i]=givens[i]?1u<<(givens[i]-1):full;
        if(givens[i]){
            if((row[i/9]|col[i%9]|boxes[box(i)])&root[i])return 0;
            p.named|=root[i];row[i/9]|=root[i];col[i%9]|=root[i];boxes[box(i)]|=root[i];
        }
    }
    if(mode&8)for(int i=0;i<81;++i)if(!givens[i]){
        root[i]&=~(row[i/9]|col[i%9]|boxes[box(i)]);
        if(!root[i])return 0;
    }
    int result=p.node(root);
    static_assert(sizeof(Counters)==8*sizeof(uint32_t));
    if(counts)std::memcpy(counts,&p.stats,sizeof(p.stats));
    return result;
}
