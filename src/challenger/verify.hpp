#pragma once
#include <cstdint>
bool verify_scalar(const uint8_t* givens, const uint8_t* answer);
extern "C" int verify(const uint8_t* givens, const uint8_t* answer);
