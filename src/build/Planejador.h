#pragma once
#include <array>
#include <raylib.h>
#include <string>
#include <vector>
#include "build/Catalogo.h"
#include "build/Macros.h"
#include "build/Obra.h"
#include "build/Projeto.h"
#include "build/TesteQueda.h"
#include "physics/Fisica.h"

// Modo projeto: câmera livre, peça-fantasma com encaixe e cortes, visão de tensão e teste de queda.
// Também desenha todas as peças do projeto (prontas, em obra e plantas) nos dois modos.
class Planejador {
public:
    Planejador(const Shader& toon, const Catalogo& cat, Projeto& projeto, Obra& obra, Fisica& fisica);
    ~Planejador();
    Planejador(const Planejador&) = delete;
    Planejador& operator=(const Planejador&) = delete;

    bool Ativo() const { return ativo_; }
    void Alterna();
    const Camera3D& Camera() const { return camera_; }

    void Atualiza(float dt);                      // entrada e câmera (só age quando ativo)
    void DesenhaMundo();                          // dentro de BeginMode3D
    void DesenhaHud(const EstadoObra& eo) const;  // por cima da tela

private:
    struct Op { bool adicao; std::vector<Peca> pecas; };

    Model CriaCubo(Color cor, int materialVisual) const;
    void DesenhaPeca(Model& modelo, const Peca& p, Color tint, float escalaY = 1.f) const;
    void AtualizaCamera();
    bool CalculaAlvo();
    void DesenhaEmendas() const;
    void DesenhaLigacoes() const;

    const Catalogo& cat_;
    Projeto& projeto_;
    Obra& obra_;
    Shader toon_;
    TesteQueda teste_;

    std::vector<Model> cubos_;     // um por material
    Model cuboNeutro_{};           // branco, para fantasma e tensão
    Model cuboPedra_{};            // fundação

    bool ativo_ = false;
    bool vistaTensao_ = false;
    Camera3D camera_{};
    Vector3 pos_{12.f, 11.f, -31.f};
    float yaw_ = 0.f, pitch_ = -0.55f;

    int tipo_ = 0, material_ = 0, offset_ = 0;
    bool girada_ = false, espelhada_ = false;
    std::vector<std::array<int, 3>> cortes_;   // tamanho atual (em células) de cada tipo de peça

    Modo modo_ = Modo::Peca;
    ParamMacro param_[NUM_MODOS];              // parâmetros de cada modo (índice = Modo)                     // parâmetros de cada modo (índice = Modo)
    int tipoBloco_ = -1;                       // índice do tipo "bloco" no catálogo

    std::vector<Peca> grupo_;                  // peças da fantasma (1 peça ou o conjunto)
    bool temAlvo_ = false, alvoValido_ = false;
    int hover_ = -1;
    std::vector<Op> historico_;

    std::string aviso_;
    float avisoT_ = 0.f;
};