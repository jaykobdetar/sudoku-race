#pragma once
#include "cancellation.hpp"
#include <cstdio>
namespace sudoku {
struct alignas(128) WorkTally { uint64_t visits[unsigned(Phase::count)]{}; };
inline WorkTally work_by_lane[2];
inline bool record_work=false;
inline thread_local unsigned work_lane=0;
inline void print_work() {
    for(unsigned lane=0;lane<2;++lane){
        std::fprintf(stderr,"work %u",lane);
        for(auto count:work_by_lane[lane].visits)std::fprintf(stderr," %llu",static_cast<unsigned long long>(count));
        std::fputc('\n',stderr);
    }
}
}
