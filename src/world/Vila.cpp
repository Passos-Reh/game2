#include "world/Vila.h"
#include <FastNoiseLite.h>
#include <algorithm>
#include <cmath>
#include <numeric>
#include "world/Construtor.h"
#include "world/Layout.h"

namespace {

struct Obstaculo { float x, z, r; };

bool Livre(const std::vector<Obstaculo>& obs, float x, float z, float margem) {
    for (const auto& o : obs) {
        float dx = x - o.x, dz = z - o.z, rr = o.r + margem;
        if (dx * dx + dz * dz < rr * rr) return false;
    }
    return true;
}

} // namespace

Vila::Vila(const Terreno& terreno, const Shader& toon, Fisica& fisica) {
    MalhaBuilder mb;
    std::vector<Obstaculo> obs;

    // ---------- Casas, voltadas para a praça ----------
    struct DefCasa { float x, z; bool ardosia; float larg, prof, hp, ht; Color parede; uint32_t sem; };
    const DefCasa casas[] = {
        { 9.0f,   8.5f, false, 5.2f, 4.2f, 2.6f, 2.4f, {232, 218, 190, 255}, 11},
        {-9.5f,   8.5f, true,  4.8f, 4.0f, 2.5f, 2.5f, {214, 196, 160, 255}, 12},
        { 9.5f,  -9.0f, true,  5.6f, 4.4f, 2.8f, 2.6f, {226, 204, 176, 255}, 13},
        {-9.0f,  -9.0f, false, 5.0f, 4.2f, 2.6f, 2.3f, {220, 210, 190, 255}, 14},
        { 18.5f,  5.0f, false, 5.4f, 4.4f, 2.7f, 2.5f, {232, 214, 184, 255}, 15},
        {-18.5f, -5.5f, true,  5.0f, 4.0f, 2.6f, 2.4f, {210, 206, 190, 255}, 16},
        { 6.5f,  16.0f, false, 4.6f, 3.8f, 2.5f, 2.3f, {228, 208, 178, 255}, 17},
    };
    for (const auto& d : casas) {
        ConfigCasa cfg;
        cfg.largura = d.larg;
        cfg.profundidade = d.prof;
        cfg.alturaParede = d.hp;
        cfg.alturaTelhado = d.ht;
        cfg.corParede = d.parede;
        cfg.ardosia = d.ardosia;
        cfg.semente = d.sem;
        float y = terreno.Altura(d.x, d.z);
        float yaw = std::atan2(-d.x, -d.z);
        AdicionaCasa(mb, {d.x, y, d.z}, yaw, cfg, &chamines_);
        obs.push_back({d.x, d.z, 4.3f});
        fisica.CriaCaixaEstatica({d.x, y + 1.6f, d.z},
                                 {d.larg * 0.5f + 0.2f, 1.75f, d.prof * 0.5f + 0.2f}, yaw);
    }

    // ---------- Poço na praça ----------
    {
        float y = terreno.Altura(0.f, 0.f);
        AdicionaPoco(mb, {0.f, y, 0.f});
        obs.push_back({0.f, 0.f, 3.0f});
        fisica.CriaCilindroEstatico({0.f, y - 0.3f, 0.f}, 1.3f, 0.98f);
    }

    // ---------- Lampiões: quatro na praça e oito nas ruas ----------
    const float lamp[][2] = {
        {3.6f, 3.6f}, {-3.6f, 3.6f}, {3.6f, -3.6f}, {-3.6f, -3.6f},
        {1.9f, 8.f}, {-1.9f, -8.f}, {8.f, -1.9f}, {-8.f, 1.9f},
        {1.9f, -14.f}, {-1.9f, 14.f}, {14.f, 1.9f}, {-14.f, -1.9f}};
    for (const auto& l : lamp) {
        float y = terreno.Altura(l[0], l[1]);
        AdicionaLampiao(mb, {l[0], y, l[1]}, &luzes_);
        obs.push_back({l[0], l[1], 0.8f});
        fisica.CriaCilindroEstatico({l[0], y, l[1]}, 2.5f, 0.12f);
    }

    // ---------- Moinho ----------
    const Vector3 moinho{-17.f, terreno.Altura(-17.f, 11.f), 11.f};
    yawMoinho_ = std::atan2(-moinho.x, -moinho.z);
    AdicionaMoinhoCorpo(mb, moinho, yawMoinho_, &hub_);
    obs.push_back({moinho.x, moinho.z, 5.0f});
    fisica.CriaCilindroEstatico(moinho, 5.5f, 2.3f);

    // ---------- Floresta de pinheiros (manchas de ruído) ----------
    FastNoiseLite ruidoFloresta(2024);
    ruidoFloresta.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    ruidoFloresta.SetFractalType(FastNoiseLite::FractalType_FBm);
    ruidoFloresta.SetFractalOctaves(3);
    ruidoFloresta.SetFrequency(0.045f);

    Rng rng(777);
    int arvores = 0;
    for (float gz = -57.f; gz <= 57.f && arvores < 900; gz += 2.1f) {
        for (float gx = -57.f; gx <= 57.f && arvores < 900; gx += 2.1f) {
            float x = gx + rng.R(-0.9f, 0.9f), z = gz + rng.R(-0.9f, 0.9f);
            if (std::fabs(x) > 57.f || std::fabs(z) > 57.f) continue;
            if (Layout::Estrada(x, z) > 0.03f) continue;
            if (Layout::NoTerrenoConstrucao(x, z, 2.f)) continue;
            if (!Livre(obs, x, z, 1.5f)) continue;

            float d = std::sqrt(x * x + z * z);
            float dens = ruidoFloresta.GetNoise(x, z) * 0.5f + 0.5f;
            float borda = std::clamp((d - 20.f) / 16.f, 0.f, 1.f);
            float prob = std::clamp((dens - 0.35f) * 2.4f, 0.f, 1.f) * borda + (d > 16.f ? 0.03f : 0.f);
            if (rng.F() > prob) continue;

            const float esc = rng.R(0.8f, 1.45f);
            const float y = terreno.Altura(x, z);
            AdicionaPinheiro(mb, {x, y - 0.05f, z}, esc, rng.Next());
            fisica.CriaCilindroEstatico({x, y, z}, 2.4f * esc, 0.30f * esc);
            ++arvores;
        }
    }

    // ---------- Rochas ----------
    FastNoiseLite ruidoRocha(99);
    ruidoRocha.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    ruidoRocha.SetFrequency(0.07f);

    int rochas = 0;
    for (float gz = -56.f; gz <= 56.f && rochas < 80; gz += 3.5f) {
        for (float gx = -56.f; gx <= 56.f && rochas < 80; gx += 3.5f) {
            float x = gx + rng.R(-1.4f, 1.4f), z = gz + rng.R(-1.4f, 1.4f);
            if (std::sqrt(x * x + z * z) < 10.f) continue;
            if (Layout::Estrada(x, z) > 0.03f) continue;
            if (!Livre(obs, x, z, 1.5f)) continue;
            if (ruidoRocha.GetNoise(x, z) < 0.35f || rng.F() > 0.55f) continue;

            const float raio = rng.R(0.5f, 1.5f);
            const float y = terreno.Altura(x, z);
            AdicionaRocha(mb, {x, y, z}, raio, rng.Next());
            fisica.CriaCilindroEstatico({x, y, z}, raio * 1.0f, raio * 0.9f);
            ++rochas;
        }
    }

    estatico_ = mb.Gera();
    estatico_.materials[0].shader = toon;

    MalhaBuilder pas;
    AdicionaMoinhoPas(pas);
    pas_ = pas.Gera();
    pas_.materials[0].shader = toon;

    fumaca_.DefineEmissores(chamines_);
    TraceLog(LOG_INFO, "Vila: %d arvores, %d rochas, %d triangulos",
             arvores, rochas, estatico_.meshes[0].triangleCount);
}

Vila::~Vila() {
    LiberaModelo(estatico_);
    LiberaModelo(pas_);
}

void Vila::Atualiza(float dt) {
    tempo_ += dt;
    fumaca_.Atualiza(dt);
    pas_.transform = MatrixMultiply(
        MatrixRotateZ(tempo_ * 0.5f),
        MatrixMultiply(MatrixRotateY(yawMoinho_), MatrixTranslate(hub_.x, hub_.y, hub_.z)));
}

void Vila::EnviaLuzes(const Shader& sh, int locLuzes, int locN, Vector3 foco) const {
    std::vector<int> idx(luzes_.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](int a, int b) {
        return Vector3DistanceSqr(luzes_[a], foco) < Vector3DistanceSqr(luzes_[b], foco);
    });
    int n = (int)std::min<size_t>(8, idx.size());
    float dados[32] = {};
    for (int k = 0; k < n; ++k) {
        const Vector3& p = luzes_[idx[k]];
        float raio = 11.f + 0.9f * std::sin(tempo_ * 5.f + idx[k] * 1.9f)
                          + 0.5f * std::sin(tempo_ * 11.f + float(idx[k]));
        dados[k * 4 + 0] = p.x; dados[k * 4 + 1] = p.y; dados[k * 4 + 2] = p.z; dados[k * 4 + 3] = raio;
    }
    if (n > 0) SetShaderValueV(sh, locLuzes, dados, SHADER_UNIFORM_VEC4, n);
    SetShaderValue(sh, locN, &n, SHADER_UNIFORM_INT);
}

void Vila::DesenhaOpaco() {
    DrawModel(estatico_, {0.f, 0.f, 0.f}, 1.f, WHITE);
    DrawModel(pas_, {0.f, 0.f, 0.f}, 1.f, WHITE);
}

void Vila::DesenhaTranslucido(const Camera3D& cam) {
    fumaca_.DesenhaBrilhos(cam, luzes_, tempo_);
    fumaca_.Desenha(cam);
}