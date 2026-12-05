#include "residual_templates.hpp"
#include <immintrin.h>
#include <algorithm>

// Return an exhaustive small list for a digit, or -1 when no tested digit
// fits the cap. Entry j consists of three 27-bit planes.
extern "C" int small_digit_family(const uint32_t* planes,int cap,int trials,int* digit,uint32_t* output){
    int widths[9],order[9];
    for(int d=0;d<9;++d){
        int n=0;for(int b=0;b<3;++b)n+=__builtin_popcount(planes[9*b+d]);
        widths[d]=n==9?1000:n;order[d]=d;
    }
    int best=cap+1;
    for(int t=0;t<trials;++t){
        int chosen=t;for(int j=t+1;j<9;++j)if(widths[order[j]]<widths[order[chosen]])chosen=j;
        std::swap(order[t],order[chosen]);int d=order[t];if(widths[d]>=1000)break;
        uint16_t boxes[9];for(int b=0;b<3;++b)for(int s=0;s<3;++s)
            boxes[3*b+s]=_pext_u32(planes[9*b+d],0x1c0e07u<<(3*s));
        int count=0;uint32_t found[8][3]{};
        residual_templates::enumerate(boxes,[&](const uint8_t* slots){
            if(++count>=best)return false;
            for(int b=0;b<9;++b){int p=residual_templates::cell(b,slots[b]);found[count-1][p/27]|=1u<<(p%27);}
            return true;
        });
        if(!count)return 0;
        if(count<best){best=count;*digit=d;for(int j=0;j<count;++j)std::copy_n(found[j],3,output+3*j);if(best==1)break;}
    }
    return best<=cap?best:-1;
}
