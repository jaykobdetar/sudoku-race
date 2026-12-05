#define COMPRESSED false
#define SKIP_CLEAN true
#include "compact.hpp"
#ifndef COMPRESSED
#define COMPRESSED false
#endif
#ifndef SKIP_CLEAN
#define SKIP_CLEAN false
#endif
extern "C" int filter_digit(ternary::Domain* d){return compact::filter<true,COMPRESSED,SKIP_CLEAN>(*d);}
extern "C" int filter_subbands(uint32_t* three) {
    ternary::Domain domain{};
    constexpr unsigned mask=7u|(7u<<9)|(7u<<18);
    for(int b=0;b<3;++b)for(int s=0;s<3;++s)domain.cells[b*3+s]=_pext_u32(three[b]>>(3*s),mask);
    if(!compact::filter<false,COMPRESSED,SKIP_CLEAN>(domain))return 0;
    for(int b=0;b<3;++b) {
        uint32_t merged=0;
        for(int s=0;s<3;++s)merged|=_pdep_u32(domain.cells[b*3+s],mask)<<(3*s);
        three[b]=merged;
    }
    return 1;
}
