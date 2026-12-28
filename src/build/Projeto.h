#pragma once
#include <raylib.h>
#include <utility>
#include <vector>
#include "build/Catalogo.h"

enum class Estado { Ok, Atencao, Falha, Flutuante };

// Peça posicionada na grade: canto mínimo (ix, iy, iz) e tamanho em células
struct Peca {
    int tipo = 0, material = 0;
    int ix = 0, iy = 0, iz = 0;
    int sx = 1, sy = 1, sz = 1;
    bool girada = false;
    bool pronta = false;   // já construída na obra
    int corpo = -1;        // colisor na física (só peças prontas)
};

struct Resultado {
    Estado estado = Estado::Ok;
    float razao = 0.f;   // carga / capacidade (>= 1 = falha)
    float carga = 0.f;   // kg que passam pela peça (inclui o peso dela)
    float massa = 0.f;
};

// União topo a topo de duas peças iguais e alinhadas
struct Emenda {
    int a = 0, b = 0;        // 'a' vem antes de 'b' ao longo do eixo
    int eixo = 0;            // 0 = X, 1 = Y (pilares empilhados), 2 = Z
    Vector3 centro{};        // centro da face de junção (m)
    Vector3 face{};          // dimensões da seção (m); 0 no eixo da emenda
    bool valida = true;      // transfere esforço? (sobre apoio ou a até 1/4 do vão de um)
};

// Ligação entre um pilar e uma peça horizontal que se tocam (uma sobre a outra)
struct Ligacao {
    int pilar = 0, outra = 0;
    bool pilarEmbaixo = true;   // true: a peça horizontal está sobre o pilar
    Vector3 centro{};           // centro da área de contato, no plano de contato (m)
    Vector3 tamanho{};          // dimensões da área de contato (m); y = 0
};

using ListaApoios = std::vector<std::vector<std::pair<int, float>>>;

// O desenho da estrutura e a análise de estabilidade (grafo de cargas)
class Projeto {
public:
    explicit Projeto(const Catalogo& cat) : cat_(cat) {}

    // cx, cy, cz = tamanho cortado em células nos eixos locais (0 = tamanho máximo)
    Peca Cria(int tipo, int material, int ix, int iy, int iz, bool girada,
              int cx = 0, int cy = 0, int cz = 0) const;
    bool PodeColocar(const Peca& p) const;

    void Adiciona(const Peca& p) { pecas_.push_back(p); }
    void Remove(int i) { pecas_.erase(pecas_.begin() + i); }
    void RemoveUltima() { if (!pecas_.empty() && !pecas_.back().pronta) pecas_.pop_back(); }
    Peca& PecaRef(int i) { return pecas_[i]; }
    void Limpa() { pecas_.clear(); res_.clear(); emendas_.clear(); ligacoes_.clear(); }

    std::vector<int> ApoiosDe(int i) const;       // peças logo abaixo que tocam esta
    bool TemPecaApoiada(int i) const;             // há peça pronta apoiada nesta?
    std::vector<Estado> EstadosDe(const std::vector<int>& indices) const;  // análise de um subconjunto

    void Analisa();

    const std::vector<Peca>& Pecas() const { return pecas_; }
    const std::vector<Resultado>& Resultados() const { return res_; }
    const std::vector<Emenda>& Emendas() const { return emendas_; }
    const std::vector<Ligacao>& Ligacoes() const { return ligacoes_; }
    float MassaTotal() const { return massaTotal_; }
    float CustoTotal() const { return custoTotal_; }
    int NumFalhas() const { return nFalhas_; }
    int NumFlutuantes() const { return nFlutuantes_; }
    int NumAtencao() const { return nAtencao_; }
    int NumEmendas() const { return (int)emendas_.size(); }
    int NumEmendasFracas() const { return nEmendasFracas_; }
    int NumLigacoes() const { return (int)ligacoes_.size(); }

private:
    std::vector<char> Cobertura(int i, int eixo, const ListaApoios& apoios) const;
    void CalculaEmendas(const ListaApoios& apoios);
    void CalculaLigacoes();
    float Flexao(int i, const ListaApoios& apoios) const;

    const Catalogo& cat_;
    std::vector<Peca> pecas_;
    std::vector<Resultado> res_;
    std::vector<Emenda> emendas_;
    std::vector<Ligacao> ligacoes_;
    float massaTotal_ = 0.f, custoTotal_ = 0.f;
    int nFalhas_ = 0, nFlutuantes_ = 0, nAtencao_ = 0, nEmendasFracas_ = 0;
};