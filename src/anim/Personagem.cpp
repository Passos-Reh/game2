#include "anim/Personagem.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "ozz/animation/offline/animation_builder.h"
#include "ozz/animation/offline/raw_animation.h"
#include "ozz/animation/offline/raw_skeleton.h"
#include "ozz/animation/offline/skeleton_builder.h"
#include "ozz/animation/runtime/animation.h"
#include "ozz/animation/runtime/blending_job.h"
#include "ozz/animation/runtime/local_to_model_job.h"
#include "ozz/animation/runtime/sampling_job.h"
#include "ozz/animation/runtime/skeleton.h"
#include "ozz/base/containers/vector.h"
#include "ozz/base/maths/quaternion.h"
#include "ozz/base/maths/simd_math.h"
#include "ozz/base/maths/soa_transform.h"
#include "ozz/base/maths/vec_float.h"
#include "ozz/base/memory/unique_ptr.h"

#include <raymath.h>
#include "render/Malha.h"

namespace {

using ozz::animation::offline::RawAnimation;
using ozz::animation::offline::RawSkeleton;
using F3 = ozz::math::Float3;
using Quat = ozz::math::Quaternion;

// Esqueleto: nome, índice do pai (-1 = raiz) e translação de repouso.
// A frente do personagem é +Z, "E" (esquerda) fica em +X.
struct DefJunta { const char* nome; int pai; F3 t; };

const std::vector<DefJunta>& Juntas() {
    static const std::vector<DefJunta> j = {
        {"quadril",    -1, F3(0.00f, 0.95f, 0.f)},
        {"coluna",      0, F3(0.00f, 0.12f, 0.f)},
        {"cabeca",      1, F3(0.00f, 0.52f, 0.f)},
        {"bracoE",      1, F3(0.26f, 0.42f, 0.f)},
        {"antebracoE",  3, F3(0.00f, -0.30f, 0.f)},
        {"bracoD",      1, F3(-0.26f, 0.42f, 0.f)},
        {"antebracoD",  5, F3(0.00f, -0.30f, 0.f)},
        {"coxaE",       0, F3(0.11f, -0.04f, 0.f)},
        {"canelaE",     7, F3(0.00f, -0.44f, 0.f)},
        {"coxaD",       0, F3(-0.11f, -0.04f, 0.f)},
        {"canelaD",     9, F3(0.00f, -0.44f, 0.f)},
    };
    return j;
}

F3 RestoT(const char* nome) {
    for (const auto& d : Juntas())
        if (std::strcmp(d.nome, nome) == 0) return d.t;
    return F3::zero();
}

void Preenche(RawSkeleton::Joint& j, const DefJunta& d) {
    j.name = d.nome;
    j.transform.translation = d.t;
    j.transform.rotation = Quat::identity();
    j.transform.scale = F3::one();
}

void AdicionaFilhos(const std::vector<DefJunta>& defs, int pai, RawSkeleton::Joint& j) {
    int n = 0;
    for (const auto& d : defs) if (d.pai == pai) ++n;
    j.children.resize(n);
    int k = 0;
    for (int i = 0; i < (int)defs.size(); ++i) {
        if (defs[i].pai != pai) continue;
        Preenche(j.children[k], defs[i]);
        AdicionaFilhos(defs, i, j.children[k]);
        ++k;
    }
}

ozz::unique_ptr<ozz::animation::Skeleton> CriaEsqueleto() {
    RawSkeleton raw;
    const auto& defs = Juntas();
    raw.roots.resize(1);
    Preenche(raw.roots[0], defs[0]);
    AdicionaFilhos(defs, 0, raw.roots[0]);
    ozz::animation::offline::SkeletonBuilder builder;
    return builder(raw);
}

// Parâmetros de cada ciclo (ângulos em radianos)
struct Param {
    float coxa, joelho, braco, cotovelo, inclina, respira, giroCorpo, giroCabeca, bob;
};

const Param kIdle  {0.f,  0.f,  0.03f, 0.10f, 0.f,   0.012f, 0.f,   0.12f, 0.004f};
const Param kAndar {0.60f, 0.75f, 0.50f, 0.35f, 0.05f, 0.f,   0.08f, 0.f,   0.025f};
const Param kCorrer{1.00f, 1.70f, 0.95f, 1.25f, 0.22f, 0.f,   0.14f, 0.f,   0.050f};

Quat Rx(float a) { return Quat::FromAxisAngle(F3::x_axis(), a); }
Quat Ry(float a) { return Quat::FromAxisAngle(F3::y_axis(), a); }

// Rotação local de cada junta na fase w (0..2PI). Rotação negativa em X = perna para frente.
Quat Rot(const char* n, float w, const Param& p) {
    const float s = std::sin(w), c = std::cos(w);
    auto e = [&](const char* nome) { return std::strcmp(n, nome) == 0; };
    if (e("quadril"))    return Ry(-p.giroCorpo * s);
    if (e("coluna"))     return Ry(p.giroCorpo * s * 1.3f) * Rx(p.inclina + p.respira * s);
    if (e("cabeca"))     return Ry(p.giroCabeca * s);
    if (e("coxaE"))      return Rx(-p.coxa * s);
    if (e("coxaD"))      return Rx(p.coxa * s);
    if (e("canelaE"))    return Rx(p.joelho * std::max(0.f, c));
    if (e("canelaD"))    return Rx(p.joelho * std::max(0.f, -c));
    if (e("bracoE"))     return Rx(p.braco * s);
    if (e("bracoD"))     return Rx(-p.braco * s);
    if (e("antebracoE") || e("antebracoD")) return Rx(-p.cotovelo);
    return Quat::identity();
}

// Martelando: braço direito sobe e desce duas vezes por ciclo, o esquerdo segura a peça
Quat RotConstruir(const char* n, float w) {
    const float s = std::sin(2.f * w);
    auto e = [&](const char* nome) { return std::strcmp(n, nome) == 0; };
    if (e("quadril"))    return Ry(0.05f * s);
    if (e("coluna"))     return Rx(0.28f + 0.05f * s);
    if (e("cabeca"))     return Rx(0.25f);
    if (e("bracoE"))     return Rx(-0.95f);
    if (e("antebracoE")) return Rx(-0.85f);
    if (e("bracoD"))     return Rx(-1.25f + 0.45f * s);
    if (e("antebracoD")) return Rx(-0.70f - 0.65f * s);
    if (e("coxaE"))      return Rx(-0.18f);
    if (e("canelaE"))    return Rx(0.25f);
    if (e("coxaD"))      return Rx(0.12f);
    if (e("canelaD"))    return Rx(0.18f);
    return Quat::identity();
}

template <typename Fn>
ozz::unique_ptr<ozz::animation::Animation> CriaAnimacao(const ozz::animation::Skeleton& sk,
                                                        float duracao, int passos, float bob, Fn&& rot) {
    RawAnimation raw;
    raw.duration = duracao;
    raw.tracks.resize(sk.num_joints());
    for (int j = 0; j < sk.num_joints(); ++j) {
        const char* nome = sk.joint_names()[j];
        auto& tr = raw.tracks[j];
        for (int k = 0; k <= passos; ++k) {
            const float u = float(k) / float(passos);
            const float t = duracao * u;
            const float w = 2.f * PI * u;
            F3 pos = RestoT(nome);
            if (std::strcmp(nome, "quadril") == 0) pos.y += bob * std::cos(2.f * w);
            const RawAnimation::TranslationKey tk = {t, pos};
            const RawAnimation::RotationKey rk = {t, rot(nome, w)};
            tr.translations.push_back(tk);
            tr.rotations.push_back(rk);
        }
    }
    ozz::animation::offline::AnimationBuilder builder;
    return builder(raw);
}

int IndiceJunta(const ozz::animation::Skeleton& sk, const char* nome) {
    for (int i = 0; i < sk.num_joints(); ++i)
        if (std::strcmp(sk.joint_names()[i], nome) == 0) return i;
    return 0;
}

float SmoothStep(float a, float b, float x) {
    float t = Clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

} // namespace

struct Personagem::Impl {
    struct Parte { Model modelo; int junta; };

    ozz::unique_ptr<ozz::animation::Skeleton> esqueleto;
    ozz::unique_ptr<ozz::animation::Animation> idle, andar, correr, construir;
    ozz::animation::SamplingJob::Context ctxIdle, ctxAndar, ctxCorrer, ctxConstruir;
    ozz::vector<ozz::math::SoaTransform> locIdle, locAndar, locCorrer, locConstruir, locMix;
    ozz::vector<ozz::math::Float4x4> modelos;
    std::vector<Parte> partes;
    float faseIdle = 0.f, faseAndar = 0.f, faseConstruir = 0.f, wConstruir = 0.f;

    void Amostra(const ozz::animation::Animation& a, ozz::animation::SamplingJob::Context& ctx,
                 float ratio, ozz::vector<ozz::math::SoaTransform>& saida) {
        ozz::animation::SamplingJob job;
        job.animation = &a;
        job.context = &ctx;
        job.ratio = ratio;
        job.output = ozz::make_span(saida);
        job.Run();
    }
};

Personagem::Personagem(const Shader& toon, const AparenciaPersonagem& ap) : p_(std::make_unique<Impl>()) {
    Impl& s = *p_;
    s.esqueleto = CriaEsqueleto();
    if (!s.esqueleto) { TraceLog(LOG_ERROR, "Personagem: falha ao criar o esqueleto"); return; }

    const auto& sk = *s.esqueleto;
    s.idle = CriaAnimacao(sk, 4.0f, 16, kIdle.bob, [](const char* n, float w) { return Rot(n, w, kIdle); });
    s.andar = CriaAnimacao(sk, 1.0f, 16, kAndar.bob, [](const char* n, float w) { return Rot(n, w, kAndar); });
    s.correr = CriaAnimacao(sk, 1.0f, 16, kCorrer.bob, [](const char* n, float w) { return Rot(n, w, kCorrer); });
    s.construir = CriaAnimacao(sk, 1.2f, 16, 0.01f, [](const char* n, float w) { return RotConstruir(n, w); });
    if (!s.idle || !s.andar || !s.correr || !s.construir) {
        TraceLog(LOG_ERROR, "Personagem: falha nas animacoes");
        return;
    }

    const int nj = sk.num_joints();
    const int nsoa = sk.num_soa_joints();
    s.ctxIdle.Resize(nj);
    s.ctxAndar.Resize(nj);
    s.ctxCorrer.Resize(nj);
    s.ctxConstruir.Resize(nj);
    s.locIdle.resize(nsoa);
    s.locAndar.resize(nsoa);
    s.locCorrer.resize(nsoa);
    s.locConstruir.resize(nsoa);
    s.locMix.resize(nsoa);
    s.modelos.resize(nj);

    // Peças do corpo, modeladas no espaço local de cada junta
    auto parte = [&](const char* junta, auto&& construirParte) {
        MalhaBuilder b;
        construirParte(b);
        Model m = b.Gera();
        m.materials[0].shader = toon;
        s.partes.push_back({m, IndiceJunta(sk, junta)});
    };

    const Color cabeloEsc{(unsigned char)(ap.cabelo.r * 0.7f), (unsigned char)(ap.cabelo.g * 0.7f),
                          (unsigned char)(ap.cabelo.b * 0.7f), 255};
    const Color escuro{40, 32, 30, 255};
    const Color ombro{(unsigned char)(ap.camisa.r * 0.88f), (unsigned char)(ap.camisa.g * 0.88f),
                      (unsigned char)(ap.camisa.b * 0.88f), 255};

    parte("quadril", [&](MalhaBuilder& b) {
        b.Caixa({0, -0.02f, 0}, {0.36f, 0.22f, 0.22f}, ap.calca, Mat::Neutro);
    });
    parte("coluna", [&](MalhaBuilder& b) {
        b.Caixa({0, 0.16f, 0}, {0.40f, 0.60f, 0.24f}, ap.camisa, Mat::Neutro);
        b.Caixa({0, 0.38f, 0}, {0.52f, 0.14f, 0.26f}, ombro, Mat::Neutro);
    });
    parte("cabeca", [&](MalhaBuilder& b) {
        b.Caixa({0, 0.14f, 0}, {0.24f, 0.26f, 0.25f}, ap.pele, Mat::Neutro);
        b.Caixa({0, 0.265f, -0.01f}, {0.26f, 0.08f, 0.27f}, ap.cabelo, Mat::Neutro);
        b.Caixa({0, 0.18f, -0.125f}, {0.26f, 0.20f, 0.04f}, cabeloEsc, Mat::Neutro);
        b.Caixa({0, 0.12f, 0.135f}, {0.04f, 0.06f, 0.04f}, ap.pele, Mat::Neutro);
        b.Caixa({0.06f, 0.17f, 0.127f}, {0.04f, 0.04f, 0.01f}, escuro, Mat::Neutro);
        b.Caixa({-0.06f, 0.17f, 0.127f}, {0.04f, 0.04f, 0.01f}, escuro, Mat::Neutro);
    });
    for (const char* lado : {"E", "D"}) {
        const std::string braco = std::string("braco") + lado;
        const std::string ante = std::string("antebraco") + lado;
        const std::string coxa = std::string("coxa") + lado;
        const std::string canela = std::string("canela") + lado;
        parte(braco.c_str(), [&](MalhaBuilder& b) {
            b.Caixa({0, -0.14f, 0}, {0.12f, 0.30f, 0.12f}, ap.camisa, Mat::Neutro);
        });
        parte(ante.c_str(), [&](MalhaBuilder& b) {
            b.Caixa({0, -0.13f, 0}, {0.11f, 0.26f, 0.11f}, ap.pele, Mat::Neutro);
            b.Caixa({0, -0.30f, 0}, {0.10f, 0.10f, 0.10f}, ap.pele, Mat::Neutro);
        });
        parte(coxa.c_str(), [&](MalhaBuilder& b) {
            b.Caixa({0, -0.21f, 0}, {0.16f, 0.44f, 0.17f}, ap.calca, Mat::Neutro);
        });
        parte(canela.c_str(), [&](MalhaBuilder& b) {
            b.Caixa({0, -0.19f, 0}, {0.14f, 0.40f, 0.15f}, ap.calca, Mat::Neutro);
            b.Caixa({0, -0.42f, 0.05f}, {0.14f, 0.10f, 0.28f}, ap.sapato, Mat::Neutro);
        });
    }
}

Personagem::~Personagem() {
    if (!p_) return;
    for (auto& parte : p_->partes) LiberaModelo(parte.modelo);
}

void Personagem::Atualiza(float dt, float v, bool construindo) {
    Impl& s = *p_;
    if (!s.esqueleto || !s.idle) return;

    const float wIdle = 1.f - SmoothStep(0.15f, 0.9f, v);
    const float wCorrer = SmoothStep(3.2f, 4.4f, v);
    const float comprimento = 2.06f + (3.06f - 2.06f) * wCorrer;  // metros por ciclo de passada

    // Peso da animação de construir: entra e sai suavemente
    s.wConstruir += ((construindo ? 1.f : 0.f) - s.wConstruir) * (1.f - std::exp(-8.f * dt));
    const float wBase = 1.f - s.wConstruir;

    s.faseIdle = std::fmod(s.faseIdle + dt / 4.0f, 1.f);
    s.faseAndar = std::fmod(s.faseAndar + dt * std::max(v, 0.f) / comprimento, 1.f);
    s.faseConstruir = std::fmod(s.faseConstruir + dt / 1.2f, 1.f);

    s.Amostra(*s.idle, s.ctxIdle, s.faseIdle, s.locIdle);
    s.Amostra(*s.andar, s.ctxAndar, s.faseAndar, s.locAndar);
    s.Amostra(*s.correr, s.ctxCorrer, s.faseAndar, s.locCorrer);
    s.Amostra(*s.construir, s.ctxConstruir, s.faseConstruir, s.locConstruir);

    ozz::animation::BlendingJob::Layer camadas[4];
    camadas[0].transform = ozz::make_span(s.locIdle);
    camadas[0].weight = wIdle * wBase;
    camadas[1].transform = ozz::make_span(s.locAndar);
    camadas[1].weight = (1.f - wIdle) * (1.f - wCorrer) * wBase;
    camadas[2].transform = ozz::make_span(s.locCorrer);
    camadas[2].weight = (1.f - wIdle) * wCorrer * wBase;
    camadas[3].transform = ozz::make_span(s.locConstruir);
    camadas[3].weight = s.wConstruir;

    ozz::animation::BlendingJob mistura;
    mistura.threshold = 0.1f;
    mistura.rest_pose = s.esqueleto->joint_rest_poses();
    mistura.layers = ozz::make_span(camadas);
    mistura.output = ozz::make_span(s.locMix);
    mistura.Run();

    ozz::animation::LocalToModelJob ltm;
    ltm.skeleton = s.esqueleto.get();
    ltm.input = ozz::make_span(s.locMix);
    ltm.output = ozz::make_span(s.modelos);
    ltm.Run();
}

void Personagem::Desenha(Vector3 pos, float yaw) {
    Impl& s = *p_;
    if (s.modelos.empty()) return;

    const Matrix mundo = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(pos.x, pos.y, pos.z));
    for (auto& parte : s.partes) {
        // Matriz de coluna do ozz -> Matrix do raylib (mesma ordem de memória)
        float f[16];
        for (int c = 0; c < 4; ++c)
            ozz::math::StorePtrU(s.modelos[parte.junta].cols[c], f + c * 4);
        const Matrix mj = {f[0], f[4], f[8],  f[12],
                           f[1], f[5], f[9],  f[13],
                           f[2], f[6], f[10], f[14],
                           f[3], f[7], f[11], f[15]};
        parte.modelo.transform = MatrixMultiply(mj, mundo);
        DrawModel(parte.modelo, {0.f, 0.f, 0.f}, 1.f, WHITE);
    }
}