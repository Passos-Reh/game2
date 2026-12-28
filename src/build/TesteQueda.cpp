#include "build/TesteQueda.h"
#include <raymath.h>

TesteQueda::TesteQueda(Fisica& fisica, Projeto& projeto, Obra& obra)
    : fisica_(fisica), projeto_(projeto), obra_(obra) {}

void TesteQueda::Inicia() {
    if (ativo_) return;
    projeto_.Analisa();
    obra_.RemoveColisores();   // os colisores da obra são trocados pelos corpos do teste

    const auto& ps = projeto_.Pecas();
    const auto& rs = projeto_.Resultados();
    corpos_.assign(ps.size(), -1);
    caiu_.assign(ps.size(), 0);

    for (int i = 0; i < (int)ps.size(); ++i) {
        const Peca& p = ps[i];
        const Vector3 c{(p.ix + p.sx * 0.5f) * GRADE,
                        BASE_Y + (p.iy + p.sy * 0.5f) * GRADE,
                        (p.iz + p.sz * 0.5f) * GRADE};
        const Vector3 m{p.sx * GRADE * 0.5f, p.sy * GRADE * 0.5f, p.sz * GRADE * 0.5f};
        corpos_[i] = fisica_.CriaCorpoCaixa(c, m, rs[i].massa, true);
    }

    ativo_ = true;
    tempo_ = 0.f;
    quedas_ = 0;
    Rodada();
}

void TesteQueda::Encerra() {
    if (!ativo_) return;
    for (int h : corpos_) fisica_.RemoveCorpo(h);
    corpos_.clear();
    caiu_.clear();
    obra_.CriaColisores();
    ativo_ = false;
}

void TesteQueda::Atualiza(float dt) {
    if (!ativo_) return;
    tempo_ += dt;
    if (tempo_ >= 0.45f) {
        tempo_ = 0.f;
        Rodada();
    }
}

// Reanalisa só as peças ainda fixas; as que falham ou ficaram sem apoio são soltas
void TesteQueda::Rodada() {
    std::vector<int> fixas;
    for (int i = 0; i < (int)caiu_.size(); ++i)
        if (!caiu_[i]) fixas.push_back(i);

    const std::vector<Estado> estados = projeto_.EstadosDe(fixas);
    for (size_t k = 0; k < fixas.size(); ++k) {
        if (estados[k] == Estado::Falha || estados[k] == Estado::Flutuante) {
            const int i = fixas[k];
            fisica_.SoltaCorpo(corpos_[i]);
            caiu_[i] = 1;
            ++quedas_;
        }
    }
}

Matrix TesteQueda::Matriz(int i) const {
    if (i < 0 || i >= (int)corpos_.size()) return MatrixIdentity();
    const Peca& p = projeto_.Pecas()[i];
    return fisica_.MatrizCorpo(corpos_[i], {p.sx * GRADE, p.sy * GRADE, p.sz * GRADE});
}