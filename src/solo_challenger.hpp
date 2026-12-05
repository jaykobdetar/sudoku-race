#pragma once

extern "C" int race_challenger(const unsigned char*, unsigned char*);
extern "C" int count_challenger(const unsigned char*);

#ifdef SUDOKU_SOLO_CHALLENGER
extern "C" int solve_challenger_solo(const unsigned char*, unsigned char*);
extern "C" int count_challenger_solo(const unsigned char*);
#else
inline int solve_challenger_solo(const unsigned char* in, unsigned char* out) {
    return race_challenger(in, out);
}
inline int count_challenger_solo(const unsigned char* in) {
    return count_challenger(in);
}
#endif
