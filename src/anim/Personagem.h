#pragma once
#include <raylib.h>
#include <memory>

struct AparenciaPersonagem {
    Color pele{232, 190, 150, 255};
    Color cabelo{70, 48, 34, 255};
    Color camisa{196, 92, 72, 255};
    Color calca{62, 78, 110, 255};
    Color sapato{58, 42, 34, 255};
};

// Personagem low-poly com esqueleto ozz. Cada peça do corpo é presa a uma junta;
// roupas futuras serão peças extras presas às mesmas juntas.
class Personagem {
public:
    explicit Personagem(const Shader& toon, const AparenciaPersonagem& ap = {});
    ~Personagem();
    Personagem(const Personagem&) = delete;
    Personagem& operator=(const Personagem&) = delete;

    // velocidade = velocidade horizontal real (m/s); construindo = martelando uma peça
    void Atualiza(float dt, float velocidade, bool construindo = false);

    // pos = posição dos pés; yaw = direção em que o personagem olha (frente = +Z local)
    void Desenha(Vector3 pos, float yaw);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};