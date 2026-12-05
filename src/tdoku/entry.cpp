#include <cstddef>
#include <cstdint>
#include "tdoku.h"

// ABI shared by all first-solution adapters. Input and output use digits 0..9.
extern "C" int race_tdoku(const uint8_t* in, uint8_t* out) {
    alignas(32) char puzzle[96]{}, answer[96]{};
    for (int i=0; i<81; ++i) puzzle[i] = in[i] ? char('0'+in[i]) : '.';
    size_t guesses = 0;
    int count = TdokuSolverDpllTriadSimd(puzzle, 1, 0, answer, &guesses);
    if (count) for (int i=0; i<81; ++i) out[i] = answer[i]-'0';
    return count;
}
