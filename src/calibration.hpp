#pragma once
#include "race.hpp"
#include <algorithm>
#include <array>
#include <cstdio>

namespace sudoku {
struct Calibration {
    unsigned threshold=0, samples=0;
    ns_t handoff_ns=0, work_ns=0, setup_ns=0;
};
namespace calibration_detail {
struct Interval {
    Gate end;
    ns_t begin=0, elapsed=0;
    static const std::atomic<unsigned>* start(void* raw,Phase) {
        auto& self=*static_cast<Interval*>(raw);
        self.begin=now();
        poll_state.config.gate=&self.end;
        return nullptr;
    }
    static const std::atomic<unsigned>* stop(void* raw,Phase) {
        auto& self=*static_cast<Interval*>(raw);
        self.elapsed=now()-self.begin;
        return nullptr;
    }
    Interval():end{this,stop,4,true}{}
};
inline uint32_t next(uint32_t& state) {
    state^=state<<13;state^=state>>17;state^=state<<5;return state;
}
inline Grid board(uint32_t& seed,unsigned ordinal) {
    Grid grid{};
    std::array<unsigned,81> order{};
    for(unsigned i=0;i<81;++i)order[i]=i;
    for(unsigned i=81;i>1;--i)std::swap(order[i-1],order[next(seed)%i]);
    unsigned clues=21+ordinal%17,shift=next(seed)%9;
    for(unsigned i=0;i<clues;++i) {
        unsigned p=order[i],r=p/9,c=p%9;
        grid[p]=1+(r*3+r/3+c+shift)%9;
    }
    return grid;
}
template<size_t N> ns_t median(std::array<ns_t,N>& v,unsigned count) {
    std::sort(v.begin(),v.begin()+count);
    return v[count/2];
}
}
inline Calibration calibrate(Race& race,Search first,unsigned scale) {
    using namespace calibration_detail;
    auto begin=now();Calibration result;uint32_t seed=0x8975a3b1;
    std::array<ns_t,32> handoffs{},intervals{};unsigned nh=0,nw=0;
    for(unsigned j=0;j<32;++j) {
        Grid g=board(seed,j),out{};Observation observation;
        auto answer=race.solve<true>(g,&observation);race.finish();
        if(answer.status!=Status::solved || !verified(g,answer.grid))throw std::runtime_error("Calibration race failed");
        if(j>=2 && observation.began[1]>=observation.dispatch && observation.began[1])
            handoffs[nh++]=observation.began[1]-observation.dispatch;
        Interval interval;
        Gate gate{&interval,Interval::start,1,true};
        auto status=invoke(first,g.data(),out.data(),{nullptr,1,true,&gate});
        if(status!=Status::solved || !verified(g,out))throw std::runtime_error("Calibration solo failed");
        if(j>=2 && interval.elapsed)intervals[nw++]=interval.elapsed;
    }
    if(!nh || !nw)throw std::runtime_error("Insufficient timing samples during calibration");
    result.handoff_ns=median(handoffs,nh);
    result.work_ns=std::max<ns_t>(1,(median(intervals,nw)+2)/4);
    auto budget=scale*result.handoff_ns;
    result.threshold=std::clamp<ns_t>((budget+result.work_ns-1)/result.work_ns,2,32);
    result.samples=nw;race.set_work_threshold(result.threshold);
    result.setup_ns=now()-begin;return result;
}
inline void show_calibration(const Calibration& c){
    std::fprintf(stderr,"calibration threshold=%u handoff_ns=%llu work_ns=%llu setup_ns=%llu samples=%u\n",
        c.threshold,(unsigned long long)c.handoff_ns,(unsigned long long)c.work_ns,(unsigned long long)c.setup_ns,c.samples);
}
}
