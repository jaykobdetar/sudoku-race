#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <random>

// Algorithm X over 324 exact-one columns. Each placement has four incidences.
// Each invocation owns its links. Generation randomizes row order before linking.
namespace {
struct Oracle {
    static constexpr int columns = 324, nodes = 1 + columns + 4 * 729;
    std::array<int,nodes> left{}, right{}, up{}, down{}, header{}, placement{};
    std::array<int,columns+1> size{};
    std::array<int,81> path{};
    uint8_t* output;
    int limit, count=0, used=columns;
    Oracle(const uint8_t* puzzle, uint8_t* out, int cap, uint64_t seed) : output(out), limit(cap) {
        for (int c=0;c<=columns;++c) {
            left[c]=c?c-1:columns;
            right[c]=c==columns?0:c+1;
            up[c]=down[c]=c;
        }
        std::array<int,729> order;
        for (int p=0;p<729;++p) order[p]=p;
        if (seed) { std::mt19937_64 rng(seed); std::shuffle(order.begin(),order.end(),rng); }
        for (int p:order) {
            int cell=p/9, digit=p%9, row=cell/9, col=cell%9;
            if (puzzle[cell] && puzzle[cell]!=digit+1) continue;
            int covers[]={1+cell,82+row*9+digit,163+col*9+digit,244+(row/3*3+col/3)*9+digit};
            int first=used+1;
            for (int c:covers) {
                int k=++used;
                left[k]=first+(k-first+3)%4; right[k]=first+(k-first+1)%4;
                header[k]=c; placement[k]=p; ++size[c];
                down[k]=c; up[k]=up[c]; down[up[c]]=k; up[c]=k;
            }
        }
    }
    void cover(int c) {
        left[right[c]]=left[c]; right[left[c]]=right[c];
        for (int i=down[c];i!=c;i=down[i]) for(int k=right[i];k!=i;k=right[k]) {
            up[down[k]]=up[k]; down[up[k]]=down[k]; --size[header[k]];
        }
    }
    void uncover(int c) {
        for (int i=up[c];i!=c;i=up[i]) for(int k=left[i];k!=i;k=left[k]) {
            ++size[header[k]]; down[up[k]]=k; up[down[k]]=k;
        }
        right[left[c]]=c; left[right[c]]=c;
    }
    void search(int depth) {
        int c=right[0];
        if (!c) {
            if (!count) for(int d=0;d<depth;++d) output[path[d]/9]=1+path[d]%9;
            ++count; return;
        }
        for(int i=right[c];i;i=right[i]) if(size[i]<size[c]) { c=i; if(!size[c]) return; }
        cover(c);
        for(int i=down[c];i!=c && count<limit;i=down[i]) {
            path[depth]=placement[i];
            for(int k=right[i];k!=i;k=right[k]) cover(header[k]);
            search(depth+1);
            for(int k=left[i];k!=i;k=left[k]) uncover(header[k]);
        }
        uncover(c);
    }
};
}
extern "C" int count_solutions(const uint8_t* input,uint8_t* output,int limit,uint64_t seed) {
    Oracle oracle(input,output,limit,seed);
    oracle.search(0);
    return oracle.count;
}
extern "C" int solve(const uint8_t* input,uint8_t* output) { return count_solutions(input,output,1,0); }
