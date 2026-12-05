#include "frame_enumerator.hpp"
#include "saved_frames.hpp"
#include "original_enumerator.hpp"
extern "C" int strength_family(const uint32_t*p,int cap,int trials,int* digit,uint32_t* out){
    int n=saved_frames::choose<2,1>(p,cap,trials,digit,out);if constexpr(false){if(n>=2)frame_enumerator::canonical(n,out);}return n;
}
