#include "few_anchor.hpp"
#include "linear_charts.hpp"
#include <cstdint>
extern "C" int sync_construct(const uint8_t*,uint8_t*);
extern "C" int two_construct(const uint8_t*,uint8_t*);
static inline void transpose(const uint8_t* a,uint8_t* b){for(int i=0;i<9;++i)for(int j=0;j<9;++j)b[9*i+j]=a[9*j+i];}
extern "C" int construct_portfolio(const uint8_t* g,uint8_t* out){
uint8_t transposed[81],answer[81];
if(sync_construct(g,out))return 1;
transpose(g,transposed);
if(sync_construct(transposed,answer)){transpose(answer,out);return 1;}
if(two_construct(g,out))return 1;
return 0;
}

extern "C" int solve_linear_chart(const unsigned char* g,unsigned char* out){return linearcharts::construct<1>(g,out);}

extern "C" int solve_anchor_pair(const unsigned char* g,unsigned char* out){return fewanchor::construct(g,out);}
