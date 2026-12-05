#include "saved_frames.hpp"
extern "C" int small_digit_family(const uint32_t* p,int cap,int trials,int* digit,uint32_t* out) {
    return saved_frames::choose<2,1>(p,cap,trials,digit,out);
}
extern "C" int audit_family(const uint32_t* p,int digit,int cap,uint32_t* out) {
    return digit_permutations::walk<true>(p,digit,cap,out);
}
