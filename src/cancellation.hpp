#pragma once
#include <atomic>
#include <cstdint>

namespace sudoku {
enum class Status : int { cancelled = -1, impossible = 0, solved = 1 };
enum class Phase : unsigned { entry, dense_sweep, scalar_update, scalar_branch, band_branch, digit_path, handoff, returning, tdoku_branch, band_propagate, sparse_construct, count };
using GridData = unsigned char;
using Search = int (*)(const GridData*, GridData*);

// winner stays at zero until an exact result is published. Its storage lives until both
// calls have returned. An unarmed call never observes cancellation.
struct Gate {
    void* owner;
    const std::atomic<unsigned>* (*activate)(void*, Phase);
    unsigned remaining;
    bool count_updates;
};
struct PollConfig {
    const std::atomic<unsigned>* winner = nullptr;
    unsigned stride = 1;
    bool updates = true;
    Gate* gate = nullptr;
};
struct PollState {
    PollConfig config;
    unsigned remaining = 0;
    bool noticed = false;
};
extern thread_local PollState poll_state;
extern "C" bool sudoku_race_poll(unsigned phase) noexcept;
inline bool poll(Phase phase) {
#ifdef RACE_NO_POLLS
    (void)phase; return false;
#else
    return sudoku_race_poll(static_cast<unsigned>(phase));
#endif
}
Status invoke(Search search, const GridData* in, GridData* out, PollConfig config);
#ifdef RACE_TESTING
struct Probe { int phase = -1; unsigned visit = 1; std::atomic<unsigned>* reached=nullptr; unsigned seen[static_cast<unsigned>(Phase::count)]{}; };
extern thread_local Probe* probe;
#endif
}
