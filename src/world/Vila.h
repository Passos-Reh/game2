#pragma once
#include <raylib.h>
#include <vector>
#include "physics/Fisica.h"
#include "render/Fumaca.h"
#include "world/Terreno.h"

// Monta e desenha a vila inteira e cria os colisores estáticos dela na física.
class Vila {
public:
    Vila(const Terreno& terreno, const Shader& toon, Fisica& fisica);
    ~Vila();
    Vila(const Vila&) = delete;
    Vila& operator=(const Vila&) = delete;

    void Atualiza(float dt);
    void EnviaLuzes(const Shader& sh, int locLuzes, int locN, Vector3 foco) const;

    void DesenhaOpaco();
    void DesenhaTranslucido(const Camera3D& cam);

private:
    Model estatico_{};
    Model pas_{};
    std::vector<Vector3> chamines_;
    std::vector<Vector3> luzes_;
    Vector3 hub_{0.f, 0.f, 0.f};
    float yawMoinho_ = 0.f;
    float tempo_ = 0.f;
    Fumaca fumaca_;
};