#pragma once
#include <algorithm>
#include <cmath>

// Layout da vila compartilhado entre CPU e shader.
// A mesma fórmula existe em assets/shaders/toon.fs (função estrada).
namespace Layout {

// 1 = dentro da estrada/praça, 0 = fora. Praça circular + duas ruas em cruz.
inline float Estrada(float x, float z) {
    float d = std::sqrt(x * x + z * z);
    float praca = 1.f - std::clamp((d - 4.5f) / 1.2f, 0.f, 1.f);
    float ex = 1.f - std::clamp((std::fabs(z) - 1.0f) / 0.8f, 0.f, 1.f);
    float ez = 1.f - std::clamp((std::fabs(x) - 1.0f) / 0.8f, 0.f, 1.f);
    float lim = 1.f - std::clamp((d - 26.f) / 6.f, 0.f, 1.f);
    return std::max(praca, std::max(ex, ez) * lim);
}

// Terreno do jogador: lote plano onde o modo projeto permite construir
constexpr float PLOT_X0 = 6.f, PLOT_X1 = 18.f;
constexpr float PLOT_Z0 = -21.f, PLOT_Z1 = -14.f;

inline bool NoTerrenoConstrucao(float x, float z, float margem = 0.f) {
    return x > PLOT_X0 - margem && x < PLOT_X1 + margem &&
           z > PLOT_Z0 - margem && z < PLOT_Z1 + margem;
}

} // namespace Layout