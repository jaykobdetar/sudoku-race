#include "latin_cube.hpp"
extern "C" int cube_full(const uint32_t* p,uint32_t* out){return latin_cube::solve(p,out,1);}