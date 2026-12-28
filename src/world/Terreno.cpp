#include "world/Terreno.h"
#include <FastNoiseLite.h>
#include <algorithm>
#include <cmath>

namespace {
FastNoiseLite CriaRuido(int semente) {
    FastNoiseLite n(semente);
    n.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    n.SetFractalType(FastNoiseLite::FractalType_FBm);
    n.SetFractalOctaves(4);
    n.SetFrequency(0.015f);
    return n;
}
}

Terreno::Terreno(int semente) : semente_(semente) { GerarMalha(); }

Terreno::~Terreno() { if (modelo_.meshCount > 0) UnloadModel(modelo_); }

float Terreno::Altura(float x, float z) const {
    static thread_local int sementeCache = -1;
    static thread_local FastNoiseLite ruido;
    if (sementeCache != semente_) { ruido = CriaRuido(semente_); sementeCache = semente_; }

    float h = ruido.GetNoise(x, z) * 6.0f;
    // Achata o centro para a futura vila (plataforma suave)
    float d = std::sqrt(x * x + z * z);
    float t = std::clamp((d - 28.f) / 22.f, 0.f, 1.f);
    t = t * t * (3.f - 2.f * t);
    return h * t;
}

void Terreno::GerarMalha() {
    const int N = RES;
    const float passo = TAMANHO / float(N - 1);
    const float meio = TAMANHO * 0.5f;

    alturas_.resize(size_t(N) * N);
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i)
            alturas_[size_t(j) * N + i] = Altura(i * passo - meio, j * passo - meio);

    Mesh m{};
    m.vertexCount   = N * N;
    m.triangleCount = (N - 1) * (N - 1) * 2;
    m.vertices  = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
    m.normals   = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
    m.texcoords = (float*)MemAlloc(m.vertexCount * 2 * sizeof(float));
    m.colors    = (unsigned char*)MemAlloc(m.vertexCount * 4);
    m.indices   = (unsigned short*)MemAlloc(m.triangleCount * 3 * sizeof(unsigned short));

    auto H = [&](int i, int j) {
        i = std::clamp(i, 0, N - 1); j = std::clamp(j, 0, N - 1);
        return alturas_[size_t(j) * N + i];
    };

    const Vector3 grama{110, 160, 70}, grama2{150, 185, 80}, pedra{140, 135, 130};
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            int k = j * N + i;
            float x = i * passo - meio, z = j * passo - meio, y = H(i, j);
            m.vertices[k*3+0] = x; m.vertices[k*3+1] = y; m.vertices[k*3+2] = z;

            // Normal por diferenças finitas
            float dx = H(i + 1, j) - H(i - 1, j);
            float dz = H(i, j + 1) - H(i, j - 1);
            Vector3 nrm = {-dx, 2.f * passo, -dz};
            float len = std::sqrt(nrm.x*nrm.x + nrm.y*nrm.y + nrm.z*nrm.z);
            m.normals[k*3+0] = nrm.x/len; m.normals[k*3+1] = nrm.y/len; m.normals[k*3+2] = nrm.z/len;
            m.texcoords[k*2+0] = 0.f; m.texcoords[k*2+1] = 0.f;   // material 0 = grama
            // Cor por vértice: grama variando com a altura; pedra nas encostas íngremes
            float inclin = 1.f - nrm.y / len;
            float v = std::clamp((y + 6.f) / 12.f, 0.f, 1.f);
            float s = std::clamp((inclin - 0.12f) * 5.f, 0.f, 1.f);
            Vector3 c = {grama.x + (grama2.x - grama.x) * v, grama.y + (grama2.y - grama.y) * v,
                         grama.z + (grama2.z - grama.z) * v};
            c = {c.x + (pedra.x - c.x) * s, c.y + (pedra.y - c.y) * s, c.z + (pedra.z - c.z) * s};
            m.colors[k*4+0] = (unsigned char)c.x; m.colors[k*4+1] = (unsigned char)c.y;
            m.colors[k*4+2] = (unsigned char)c.z; m.colors[k*4+3] = 255;
        }
    }

    int t = 0;
    for (int j = 0; j < N - 1; ++j)
        for (int i = 0; i < N - 1; ++i) {
            unsigned short a = j * N + i, b = a + 1, c = a + N, d = c + 1;
            m.indices[t++] = a; m.indices[t++] = c; m.indices[t++] = b;
            m.indices[t++] = b; m.indices[t++] = c; m.indices[t++] = d;
        }

    UploadMesh(&m, false);
    modelo_ = LoadModelFromMesh(m);
}