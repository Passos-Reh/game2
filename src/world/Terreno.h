#pragma once
#include <raylib.h>
#include <vector>

// Terreno procedural: uma única função de altura alimenta malha, física e (futuramente) navmesh.
class Terreno {
public:
    static constexpr int   RES      = 128;   // vértices por lado (128*128 < 65535)
    static constexpr float TAMANHO  = 120.f; // metros por lado

    explicit Terreno(int semente = 1337);
    ~Terreno();

    float Altura(float x, float z) const;        // altura analítica no mundo
    const Model& GetModelo() const { return modelo_; }
    Model& GetModelo() { return modelo_; }

    // Grade de alturas (RES x RES), usada pela colisão HeightField do Jolt
    const std::vector<float>& Alturas() const { return alturas_; }

private:
    void GerarMalha();
    int semente_;
    std::vector<float> alturas_;
    Model modelo_{};
};