#pragma once
#include <raylib.h>

// Cúpula de céu: HDRI equirretangular (.hdr) ou céu procedural quando não há arquivo.
class Ceu {
public:
    Ceu();
    ~Ceu();
    Ceu(const Ceu&) = delete;
    Ceu& operator=(const Ceu&) = delete;

    bool CarregaHdri(const char* caminho);       // false = segue com o céu procedural
    void DefineSol(Vector3 dirLuz) { dirLuz_ = dirLuz; }   // direção da luz (do sol para a cena)
    void AlternaHdri() { if (temHdri_) usaHdri_ = !usaHdri_; }
    bool UsaHdri() const { return temHdri_ && usaHdri_; }
    Vector3 CorHorizonte() const { return UsaHdri() ? horizonteHdri_ : Vector3{0.78f, 0.84f, 0.90f}; }

    void Desenha(Vector3 posCamera);             // desenhar antes do terreno

private:
    Model esfera_{};
    Shader shader_{};
    Texture2D hdri_{};
    bool temHdri_ = false, usaHdri_ = true;
    float azimuteSolHdri_ = 0.f;                 // azimute do sol dentro da imagem
    float brilhoHdri_ = 0.9f;
    Vector3 horizonteHdri_{0.78f, 0.84f, 0.90f};
    Vector3 dirLuz_{-0.5f, -0.8f, -0.35f};
    int locSol_ = -1, locUsa_ = -1, locGiro_ = -1, locBrilho_ = -1, locTempo_ = -1;
};