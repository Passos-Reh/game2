#pragma once
#include <cstdint>

// Gerador pseudoaleatório pequeno e determinístico (xorshift32)
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t semente = 1) : s(semente * 2654435761u + 0x9E3779B9u) {
        if (s == 0) s = 1;
    }
    uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float F() { return float(Next() & 0xFFFFFF) / 16777216.f; }          // [0,1)
    float R(float a, float b) { return a + (b - a) * F(); }               // [a,b)
};