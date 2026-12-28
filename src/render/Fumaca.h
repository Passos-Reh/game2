#pragma once
#include <raylib.h>
#include <vector>
#include "core/Rng.h"

// Fumaça de chaminé (partículas em billboard) e halos de luz dos lampiões
class Fumaca {
public:
    Fumaca();
    ~Fumaca();
    Fumaca(const Fumaca&) = delete;
    Fumaca& operator=(const Fumaca&) = delete;

    void DefineEmissores(const std::vector<Vector3>& pos) { emissores_ = pos; }
    void Atualiza(float dt);
    void Desenha(const Camera3D& cam) const;
    void DesenhaBrilhos(const Camera3D& cam, const std::vector<Vector3>& pos, float tempo) const;

private:
    struct Particula { Vector3 pos, vel; float idade, vida, escala; };
    std::vector<Vector3> emissores_;
    std::vector<Particula> ps_;
    Texture2D tex_{};
    Rng rng_{42};
    float acum_ = 0.f;
    Vector3 vento_{0.35f, 0.f, 0.15f};
};