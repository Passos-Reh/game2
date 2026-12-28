#pragma once
#include <raylib.h>
#include <vector>
#include "build/Obra.h"
#include "build/Projeto.h"
#include "physics/Fisica.h"

// Teste de queda: simula o projeto no Jolt. Peças que falham viram corpos dinâmicos e caem;
// a cada rodada a estrutura restante é reanalisada (desabamento em cascata).
class TesteQueda {
public:
    TesteQueda(Fisica& fisica, Projeto& projeto, Obra& obra);

    void Inicia();
    void Encerra();
    void Atualiza(float dt);

    bool Ativo() const { return ativo_; }
    int NumQuedas() const { return quedas_; }
    bool Caiu(int i) const { return i >= 0 && i < (int)caiu_.size() && caiu_[i]; }
    Matrix Matriz(int i) const;   // matriz para desenhar a peça i (cubo [0,1]³)

private:
    void Rodada();

    Fisica& fisica_;
    Projeto& projeto_;
    Obra& obra_;
    bool ativo_ = false;
    float tempo_ = 0.f;
    int quedas_ = 0;
    std::vector<int> corpos_;
    std::vector<char> caiu_;
};