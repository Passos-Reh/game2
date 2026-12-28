#pragma once
#include <raylib.h>
#include <vector>
#include "build/Catalogo.h"
#include "build/Projeto.h"
#include "physics/Fisica.h"

// Resultado de um quadro de obra, para o personagem e o HUD
struct EstadoObra {
    bool construindo = false;   // martelando uma peça agora
    bool longe = false;         // a próxima peça está além do alcance
    bool semMaterial = false;   // falta material no estoque
    int proxima = -1;           // índice da próxima peça a construir (ou a em andamento)
    Vector3 alvo{0.f, 0.f, 0.f};
};

// Constrói, de baixo para cima, as peças da planta; controla estoque, progresso e colisores.
class Obra {
public:
    Obra(const Catalogo& cat, Projeto& projeto, Fisica& fisica);

    EstadoObra Atualiza(float dt, Vector3 jogador, bool segurando);
    void Cancela();                 // devolve o material da peça em andamento
    bool Demole(int i);             // peça pronta que nada mais apoia; devolve 60% do material
    void Reabastece(float m3);      // teste: soma m³ de cada material

    void CriaColisores();           // colisores das peças prontas
    void RemoveColisores();

    int EmConstrucao() const { return emConstrucao_; }
    float Progresso() const { return progresso_; }
    float Estoque(int mat) const;
    void DefineEstoque(int mat, float v) { if (mat >= 0 && mat < (int)estoque_.size()) estoque_[mat] = v; }
    int NumProntas() const;
    int NumPlanejadas() const;

private:
    struct Custo { int mat = 0; float vol = 0.f; float volFund = 0.f; };

    Custo CustoDe(const Peca& p) const;
    bool Pode(const Custo& c) const;
    void Gasta(const Custo& c);
    void Devolve(const Custo& c, float fator);
    Vector3 Centro(const Peca& p) const;
    int ProximaPeca(Vector3 jogador) const;
    void CriaColisor(int i);

    const Catalogo& cat_;
    Projeto& projeto_;
    Fisica& fisica_;
    std::vector<float> estoque_;
    int matFund_ = 0;
    int emConstrucao_ = -1;
    float progresso_ = 0.f;
    float duracao_ = 1.f;
};