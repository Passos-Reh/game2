#include "build/Obra.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float ALCANCE = 10.f;  // distância máxima (m) entre o personagem e a peça

float Dist2D(Vector3 a, Vector3 b) {
    const float dx = a.x - b.x, dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

} // namespace

Obra::Obra(const Catalogo& cat, Projeto& projeto, Fisica& fisica)
    : cat_(cat), projeto_(projeto), fisica_(fisica) {
    for (const auto& m : cat_.Materiais()) estoque_.push_back(m.estoqueInicial);
    for (int i = 0; i < (int)cat_.Materiais().size(); ++i)
        if (cat_.Materiais()[i].id == "pedra") matFund_ = i;
}

Obra::Custo Obra::CustoDe(const Peca& p) const {
    Custo c;
    c.mat = p.material;
    c.vol = p.sx * p.sy * p.sz * GRADE * GRADE * GRADE;
    if (p.iy == 0) c.volFund = (p.sx * GRADE + 0.2f) * (p.sz * GRADE + 0.2f) * (0.5f + BASE_Y);
    return c;
}

bool Obra::Pode(const Custo& c) const {
    if (estoque_.empty()) return false;
    std::vector<float> precisa(estoque_.size(), 0.f);
    precisa[c.mat] += c.vol;
    precisa[matFund_] += c.volFund;
    for (size_t k = 0; k < estoque_.size(); ++k)
        if (estoque_[k] + 1e-4f < precisa[k]) return false;
    return true;
}

void Obra::Gasta(const Custo& c) {
    estoque_[c.mat] -= c.vol;
    estoque_[matFund_] -= c.volFund;
}

void Obra::Devolve(const Custo& c, float fator) {
    estoque_[c.mat] += c.vol * fator;
    estoque_[matFund_] += c.volFund * fator;
}

Vector3 Obra::Centro(const Peca& p) const {
    return {(p.ix + p.sx * 0.5f) * GRADE,
            BASE_Y + (p.iy + p.sy * 0.5f) * GRADE,
            (p.iz + p.sz * 0.5f) * GRADE};
}

// Peça ainda não construída cujos apoios já estão todos prontos, a mais próxima do jogador
int Obra::ProximaPeca(Vector3 jogador) const {
    const auto& ps = projeto_.Pecas();
    int melhor = -1;
    float menor = 1e9f;
    for (int i = 0; i < (int)ps.size(); ++i) {
        const Peca& p = ps[i];
        if (p.pronta) continue;
        if (p.iy > 0) {
            const std::vector<int> apoios = projeto_.ApoiosDe(i);
            if (apoios.empty()) continue;   // flutuante: não dá para construir
            bool todos = true;
            for (int a : apoios) if (!ps[a].pronta) { todos = false; break; }
            if (!todos) continue;
        }
        const float d = Dist2D(jogador, Centro(p));
        if (d < menor) { menor = d; melhor = i; }
    }
    return melhor;
}

EstadoObra Obra::Atualiza(float dt, Vector3 jogador, bool segurando) {
    EstadoObra e;
    const auto& ps = projeto_.Pecas();

    if (emConstrucao_ < 0) {
        e.proxima = ProximaPeca(jogador);
        if (e.proxima < 0) return e;

        const Peca& p = ps[e.proxima];
        e.alvo = Centro(p);
        if (!segurando) return e;
        if (Dist2D(jogador, e.alvo) > ALCANCE) { e.longe = true; return e; }

        const Custo c = CustoDe(p);
        if (!Pode(c)) { e.semMaterial = true; return e; }

        Gasta(c);
        emConstrucao_ = e.proxima;
        progresso_ = 0.f;
        duracao_ = std::clamp(0.8f + 0.8f * c.vol, 0.8f, 4.0f);
    }

    const Peca& atual = ps[emConstrucao_];
    e.proxima = emConstrucao_;
    e.alvo = Centro(atual);
    if (!segurando) return e;
    if (Dist2D(jogador, e.alvo) > ALCANCE) { e.longe = true; return e; }

    progresso_ += dt / duracao_;
    e.construindo = true;

    if (progresso_ >= 1.f) {
        projeto_.PecaRef(emConstrucao_).pronta = true;
        CriaColisor(emConstrucao_);
        emConstrucao_ = -1;
        progresso_ = 0.f;
    }
    return e;
}

void Obra::Cancela() {
    if (emConstrucao_ >= 0) Devolve(CustoDe(projeto_.Pecas()[emConstrucao_]), 1.f);
    emConstrucao_ = -1;
    progresso_ = 0.f;
}

bool Obra::Demole(int i) {
    const Peca& p = projeto_.Pecas()[i];
    if (!p.pronta || projeto_.TemPecaApoiada(i)) return false;
    Devolve(CustoDe(p), 0.6f);
    if (p.corpo >= 0) fisica_.RemoveCorpo(p.corpo);
    projeto_.Remove(i);
    projeto_.Analisa();
    return true;
}

void Obra::Reabastece(float m3) {
    for (float& e : estoque_) e += m3;
}

void Obra::CriaColisor(int i) {
    Peca& p = projeto_.PecaRef(i);
    // Peças do nível 0 têm o colisor descendo até o chão (inclui a fundação)
    const float yBase = (p.iy == 0) ? 0.f : BASE_Y + p.iy * GRADE;
    const float yTopo = BASE_Y + (p.iy + p.sy) * GRADE;
    const Vector3 c{(p.ix + p.sx * 0.5f) * GRADE, (yBase + yTopo) * 0.5f, (p.iz + p.sz * 0.5f) * GRADE};
    const Vector3 m{p.sx * GRADE * 0.5f, (yTopo - yBase) * 0.5f, p.sz * GRADE * 0.5f};
    p.corpo = fisica_.CriaCorpoCaixa(c, m, 0.f, false);
}

void Obra::CriaColisores() {
    for (int i = 0; i < (int)projeto_.Pecas().size(); ++i) {
        const Peca& p = projeto_.Pecas()[i];
        if (p.pronta && p.corpo < 0) CriaColisor(i);
    }
}

void Obra::RemoveColisores() {
    for (int i = 0; i < (int)projeto_.Pecas().size(); ++i) {
        Peca& p = projeto_.PecaRef(i);
        if (p.corpo >= 0) {
            fisica_.RemoveCorpo(p.corpo);
            p.corpo = -1;
        }
    }
}

float Obra::Estoque(int mat) const {
    return (mat >= 0 && mat < (int)estoque_.size()) ? estoque_[mat] : 0.f;
}

int Obra::NumProntas() const {
    int n = 0;
    for (const Peca& p : projeto_.Pecas()) if (p.pronta) ++n;
    return n;
}

int Obra::NumPlanejadas() const { return (int)projeto_.Pecas().size(); }