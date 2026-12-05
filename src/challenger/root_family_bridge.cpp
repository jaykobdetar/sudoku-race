#include "root_family_cache.hpp"
static thread_local root_family_cache::Cache root_cache;
extern "C" void reset_family_costs(){root_cache.reset();}
extern "C" int read_family_cost(const uint32_t* p,int i){return root_cache.read(p,i);}
extern "C" int retained_digit_choice(const uint32_t* p,int cap,int trials,int* d,uint32_t* out){
    return root_cache.choose(p,cap,trials,d,out,true);
}
