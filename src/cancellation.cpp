#include "cancellation.hpp"
#include <stdexcept>
#include <immintrin.h>
#ifdef RACE_TESTING
#include "diagnostic_work.hpp"
#endif
namespace sudoku {
thread_local PollState poll_state{};
#ifdef RACE_TESTING
thread_local Probe* probe = nullptr;
#endif
extern "C" bool sudoku_race_poll(unsigned number) noexcept {
    #ifdef RACE_TESTING
    if(record_work)++work_by_lane[work_lane].visits[number];
    #endif
    auto& state = poll_state;
    auto phase = static_cast<Phase>(number);
    if (auto* gate=state.config.gate) {
        bool branch=phase==Phase::scalar_branch || phase==Phase::band_branch ||
                    phase==Phase::tdoku_branch || phase==Phase::digit_path;
        bool update=phase==Phase::dense_sweep || phase==Phase::scalar_update;
        if ((branch || (gate->count_updates && update)) && --gate->remaining==0) {
            state.config.gate=nullptr; state.config.winner=gate->activate(gate->owner,phase);
        }
    }
    if (!state.config.winner) return false;
    if (state.noticed) return true;
#ifdef RACE_TESTING
    if (probe && ++probe->seen[number] == probe->visit && int(number) == probe->phase) {
        if(probe->reached){
            probe->reached->store(1,std::memory_order_release);
            while(!state.config.winner->load(std::memory_order_acquire))_mm_pause();
        }else{
            state.noticed = true;
            return true;
        }
    }
#endif
    if (phase == Phase::scalar_update || phase == Phase::dense_sweep || phase == Phase::band_propagate) {
        if (!state.config.updates) return false;
    }
    if (phase == Phase::scalar_branch || phase == Phase::band_branch || phase == Phase::tdoku_branch) {
        if (state.remaining) { --state.remaining; return false; }
        state.remaining = state.config.stride - 1;
    }
    state.noticed = state.config.winner->load(std::memory_order_relaxed) != 0;
    return state.noticed;
}
Status invoke(Search search, const GridData* in, GridData* out, PollConfig config) {
    poll_state = {config, 0, false};
    bool stopped = poll(Phase::entry);
    int code = stopped ? int(Status::cancelled) : search(in, out);
    // This terminal guard is deliberately unconditional even when inner polls are compiled out.
    // A stopped path can never turn into an impossibility proof at the publication boundary.
    stopped = stopped || poll_state.noticed || poll(Phase::returning);
    poll_state = {};
    if (stopped || code == int(Status::cancelled)) return Status::cancelled;
    if (code != 0 && code != 1) throw std::runtime_error("Unsupported kernel result");
    return static_cast<Status>(code);
}
}
