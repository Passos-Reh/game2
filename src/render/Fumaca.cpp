#include "render/Fumaca.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

Fumaca::Fumaca() {
    // Bolha suave: branco opaco no centro, transparente na borda
    Image img = GenImageGradientRadial(64, 64, 0.f, WHITE, {255, 255, 255, 0});
    tex_ = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex_, TEXTURE_FILTER_BILINEAR);
}

Fumaca::~Fumaca() { UnloadTexture(tex_); }

void Fumaca::Atualiza(float dt) {
    const float intervalo = 0.5f;
    acum_ += dt;
    while (acum_ >= intervalo) {
        acum_ -= intervalo;
        for (const Vector3& e : emissores_) {
            if (ps_.size() >= 600) break;
            ps_.push_back({{e.x + rng_.R(-0.05f, 0.05f), e.y, e.z + rng_.R(-0.05f, 0.05f)},
                           {vento_.x + rng_.R(-0.12f, 0.12f), rng_.R(0.7f, 1.1f),
                            vento_.z + rng_.R(-0.12f, 0.12f)},
                           0.f, rng_.R(3.5f, 5.0f), rng_.R(0.35f, 0.55f)});
        }
    }

    for (size_t i = 0; i < ps_.size();) {
        Particula& p = ps_[i];
        p.idade += dt;
        if (p.idade >= p.vida) {
            ps_[i] = ps_.back();
            ps_.pop_back();
            continue;
        }
        p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
        p.vel.x += vento_.x * 0.2f * dt;
        ++i;
    }
}

void Fumaca::Desenha(const Camera3D& cam) const {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    for (const Particula& p : ps_) {
        float t = p.idade / p.vida;
        float a = std::min(1.f, t * 6.f) * (1.f - t) * 0.55f;
        float tamanho = p.escala * (1.f + 3.f * t);
        Color cor{235, 230, 225, (unsigned char)(a * 255.f)};
        DrawBillboard(cam, tex_, p.pos, tamanho, cor);
    }
    EndBlendMode();
    rlEnableDepthMask();
}

void Fumaca::DesenhaBrilhos(const Camera3D& cam, const std::vector<Vector3>& pos, float tempo) const {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    for (size_t i = 0; i < pos.size(); ++i) {
        float f = 1.f + 0.06f * std::sin(tempo * 5.f + float(i) * 1.9f)
                      + 0.03f * std::sin(tempo * 11.f + float(i));
        DrawBillboard(cam, tex_, pos[i], 3.4f * f, {255, 170, 80, 120});
    }
    EndBlendMode();
    rlEnableDepthMask();
}