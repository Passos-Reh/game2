#include "build/Projeto.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <initializer_list>
#include <numeric>
#include "world/Layout.h"

namespace {

// Volume da fundação de pedra gerada sob uma peça do nível 0 (m³)
float VolumeFundacao(const Peca& p) {
    return (p.sx * GRADE + 0.2f) * (p.sz * GRADE + 0.2f) * (0.5f + BASE_Y);
}

int Pos(const Peca& p, int e) { return e == 0 ? p.ix : (e == 1 ? p.iy : p.iz); }
int Tam(const Peca& p, int e) { return e == 0 ? p.sx : (e == 1 ? p.sy : p.sz); }

// Avalia um vão: maior buraco sem apoio e balanços nas pontas. Devolve a razão (>= 1 = quebra).
float AvaliaVao(const std::vector<char>& coberto, float vao) {
    const int n = (int)coberto.size();
    int primeiro = -1, ultimo = -1;
    for (int k = 0; k < n; ++k)
        if (coberto[k]) { if (primeiro < 0) primeiro = k; ultimo = k; }
    if (primeiro < 0) return 99.f;

    const float balanco = std::max(primeiro, n - 1 - ultimo) * GRADE;
    int maiorBuraco = 0, corrida = 0;
    for (int k = primeiro; k <= ultimo; ++k) {
        if (!coberto[k]) { ++corrida; maiorBuraco = std::max(maiorBuraco, corrida); }
        else corrida = 0;
    }
    return std::max(maiorBuraco * GRADE / vao, balanco / (vao * 0.35f));
}

} // namespace

Peca Projeto::Cria(int tipo, int material, int ix, int iy, int iz, bool girada,
                   int cx, int cy, int cz) const {
    const TipoPeca& t = cat_.Tipos()[tipo];
    const int lx = (cx > 0) ? std::min(cx, t.sx) : t.sx;
    const int ly = (cy > 0) ? std::min(cy, t.sy) : t.sy;
    const int lz = (cz > 0) ? std::min(cz, t.sz) : t.sz;

    Peca p;
    p.tipo = tipo;
    p.material = material;
    p.ix = ix; p.iy = iy; p.iz = iz;
    p.girada = girada;
    p.sx = girada ? lz : lx;
    p.sy = ly;
    p.sz = girada ? lx : lz;
    return p;
}

bool Projeto::PodeColocar(const Peca& p) const {
    if (p.iy < 0 || p.iy + p.sy > ALTURA_MAX) return false;

    const float x0 = p.ix * GRADE, x1 = (p.ix + p.sx) * GRADE;
    const float z0 = p.iz * GRADE, z1 = (p.iz + p.sz) * GRADE;
    const float e = 1e-3f;
    if (x0 < Layout::PLOT_X0 - e || x1 > Layout::PLOT_X1 + e) return false;
    if (z0 < Layout::PLOT_Z0 - e || z1 > Layout::PLOT_Z1 + e) return false;

    for (const Peca& q : pecas_) {
        bool sobrepoe = p.ix < q.ix + q.sx && q.ix < p.ix + p.sx &&
                        p.iy < q.iy + q.sy && q.iy < p.iy + p.sy &&
                        p.iz < q.iz + q.sz && q.iz < p.iz + p.sz;
        if (sobrepoe) return false;
    }
    return true;
}

std::vector<int> Projeto::ApoiosDe(int i) const {
    std::vector<int> r;
    const Peca& p = pecas_[i];
    for (int j = 0; j < (int)pecas_.size(); ++j) {
        if (j == i) continue;
        const Peca& q = pecas_[j];
        if (q.iy + q.sy != p.iy) continue;
        int ox = std::min(p.ix + p.sx, q.ix + q.sx) - std::max(p.ix, q.ix);
        int oz = std::min(p.iz + p.sz, q.iz + q.sz) - std::max(p.iz, q.iz);
        if (ox > 0 && oz > 0) r.push_back(j);
    }
    return r;
}

bool Projeto::TemPecaApoiada(int i) const {
    const Peca& p = pecas_[i];
    for (int j = 0; j < (int)pecas_.size(); ++j) {
        if (j == i) continue;
        const Peca& q = pecas_[j];
        if (!q.pronta || q.iy != p.iy + p.sy) continue;
        int ox = std::min(p.ix + p.sx, q.ix + q.sx) - std::max(p.ix, q.ix);
        int oz = std::min(p.iz + p.sz, q.iz + q.sz) - std::max(p.iz, q.iz);
        if (ox > 0 && oz > 0) return true;
    }
    return false;
}

std::vector<Estado> Projeto::EstadosDe(const std::vector<int>& indices) const {
    Projeto tmp(cat_);
    tmp.pecas_.reserve(indices.size());
    for (int i : indices) tmp.pecas_.push_back(pecas_[i]);
    tmp.Analisa();
    std::vector<Estado> r;
    r.reserve(tmp.res_.size());
    for (const auto& x : tmp.res_) r.push_back(x.estado);
    return r;
}

// Quais células da peça 'i', ao longo do eixo, têm apoio embaixo (chão ou outra peça)
std::vector<char> Projeto::Cobertura(int i, int eixo, const ListaApoios& apoios) const {
    const Peca& p = pecas_[i];
    const int n = Tam(p, eixo), p0 = Pos(p, eixo);
    std::vector<char> c(n, p.iy == 0 ? 1 : 0);
    if (p.iy == 0) return c;
    for (const auto& a : apoios[i]) {
        const Peca& q = pecas_[a.first];
        const int q0 = Pos(q, eixo), qn = Tam(q, eixo);
        for (int k = 0; k < n; ++k) {
            const int celula = p0 + k;
            if (celula >= q0 && celula < q0 + qn) c[k] = 1;
        }
    }
    return c;
}

// Procura pares de peças iguais, alinhadas e encostadas topo a topo
void Projeto::CalculaEmendas(const ListaApoios& apoios) {
    emendas_.clear();
    nEmendasFracas_ = 0;
    const int n = (int)pecas_.size();

    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            const Peca& pi = pecas_[i];
            const Peca& pj = pecas_[j];
            if (pi.tipo != pj.tipo || pi.material != pj.material) continue;
            const TipoPeca& t = cat_.Tipos()[pi.tipo];
            const MaterialConstr& m = cat_.Materiais()[pi.material];

            for (int eixo : {0, 1, 2}) {
                // Pilares (sem vão) emendam na vertical; as demais peças, na horizontal
                const bool vertical = (eixo == 1);
                if (vertical != (t.fatorVao <= 0.f)) continue;

                bool alinhada = true;
                for (int o = 0; o < 3; ++o)
                    if (o != eixo && (Pos(pi, o) != Pos(pj, o) || Tam(pi, o) != Tam(pj, o))) alinhada = false;
                if (!alinhada) continue;

                int lo, hi;
                if (Pos(pi, eixo) + Tam(pi, eixo) == Pos(pj, eixo)) { lo = i; hi = j; }
                else if (Pos(pj, eixo) + Tam(pj, eixo) == Pos(pi, eixo)) { lo = j; hi = i; }
                else continue;

                const Peca& a = pecas_[lo];
                Emenda e;
                e.a = lo; e.b = hi; e.eixo = eixo;

                float c[3], f[3];
                for (int o = 0; o < 3; ++o) {
                    if (o == eixo) { c[o] = (Pos(a, o) + Tam(a, o)) * GRADE; f[o] = 0.f; }
                    else           { c[o] = (Pos(a, o) + Tam(a, o) * 0.5f) * GRADE; f[o] = Tam(a, o) * GRADE; }
                }
                c[1] += BASE_Y;
                e.centro = {c[0], c[1], c[2]};
                e.face = {f[0], f[1], f[2]};

                e.valida = true;
                if (!vertical) {
                    // Distância (em células) do apoio mais próximo até a junta
                    const std::vector<char> ca = Cobertura(lo, eixo, apoios);
                    const std::vector<char> cb = Cobertura(hi, eixo, apoios);
                    int dmin = INT_MAX;
                    for (int k = 0; k < (int)ca.size(); ++k)
                        if (ca[k]) dmin = std::min(dmin, (int)ca.size() - 1 - k);
                    for (int k = 0; k < (int)cb.size(); ++k)
                        if (cb[k]) dmin = std::min(dmin, k);
                    const float vao = m.vaoMaximo * t.fatorVao;
                    e.valida = (dmin != INT_MAX) && (dmin * GRADE <= 0.25f * vao + 1e-4f);
                    if (!e.valida) ++nEmendasFracas_;
                }
                emendas_.push_back(e);
            }
        }
    }
}

// Contatos entre pilares e peças horizontais (um sobre o outro)
void Projeto::CalculaLigacoes() {
    ligacoes_.clear();
    const int n = (int)pecas_.size();
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            const Peca& baixo = pecas_[i];
            const Peca& cima = pecas_[j];
            if (baixo.iy + baixo.sy != cima.iy) continue;

            const bool pilarBaixo = cat_.Tipos()[baixo.tipo].fatorVao <= 0.f;
            const bool pilarCima = cat_.Tipos()[cima.tipo].fatorVao <= 0.f;
            if (pilarBaixo == pilarCima) continue;   // precisa ser um pilar e uma peça horizontal

            const int x0 = std::max(baixo.ix, cima.ix), x1 = std::min(baixo.ix + baixo.sx, cima.ix + cima.sx);
            const int z0 = std::max(baixo.iz, cima.iz), z1 = std::min(baixo.iz + baixo.sz, cima.iz + cima.sz);
            if (x1 <= x0 || z1 <= z0) continue;

            Ligacao l;
            l.pilar = pilarBaixo ? i : j;
            l.outra = pilarBaixo ? j : i;
            l.pilarEmbaixo = pilarBaixo;
            l.centro = {(x0 + x1) * 0.5f * GRADE, BASE_Y + (baixo.iy + baixo.sy) * GRADE,
                        (z0 + z1) * 0.5f * GRADE};
            l.tamanho = {(x1 - x0) * GRADE, 0.f, (z1 - z0) * GRADE};
            ligacoes_.push_back(l);
        }
    }
}

// Verifica vãos e balanços em X e Z; peças ligadas por emendas válidas contam como uma viga só
float Projeto::Flexao(int i, const ListaApoios& apoios) const {
    const Peca& p = pecas_[i];
    const MaterialConstr& m = cat_.Materiais()[p.material];
    const TipoPeca& t = cat_.Tipos()[p.tipo];
    if (t.fatorVao <= 0.f) return 0.f;
    const float vao = m.vaoMaximo * t.fatorVao;
    float pior = 0.f;

    for (int eixo = 0; eixo < 3; eixo += 2) {
        std::vector<int> cadeia{i};
        for (size_t k = 0; k < cadeia.size(); ++k) {
            for (const Emenda& e : emendas_) {
                if (!e.valida || e.eixo != eixo) continue;
                int outro = -1;
                if (e.a == cadeia[k]) outro = e.b;
                else if (e.b == cadeia[k]) outro = e.a;
                if (outro >= 0 && std::find(cadeia.begin(), cadeia.end(), outro) == cadeia.end())
                    cadeia.push_back(outro);
            }
        }

        int minPos = INT_MAX, maxPos = INT_MIN;
        for (int q : cadeia) {
            minPos = std::min(minPos, Pos(pecas_[q], eixo));
            maxPos = std::max(maxPos, Pos(pecas_[q], eixo) + Tam(pecas_[q], eixo));
        }
        std::vector<char> cob(maxPos - minPos, 0);
        for (int q : cadeia) {
            const std::vector<char> c = Cobertura(q, eixo, apoios);
            const int off = Pos(pecas_[q], eixo) - minPos;
            for (int k = 0; k < (int)c.size(); ++k) if (c[k]) cob[off + k] = 1;
        }

        const float vaoEfetivo = (cadeia.size() > 1) ? vao * 0.9f : vao;  // a emenda enfraquece um pouco
        pior = std::max(pior, AvaliaVao(cob, vaoEfetivo));
    }
    return pior;
}

void Projeto::Analisa() {
    const int n = (int)pecas_.size();
    res_.assign(n, Resultado{});
    emendas_.clear();
    ligacoes_.clear();
    massaTotal_ = 0.f;
    custoTotal_ = 0.f;
    nFalhas_ = nFlutuantes_ = nAtencao_ = nEmendasFracas_ = 0;
    if (n == 0) return;

    int matFund = 0;
    for (int i = 0; i < (int)cat_.Materiais().size(); ++i)
        if (cat_.Materiais()[i].id == "pedra") matFund = i;

    std::vector<float> massa(n), util(n), recebida(n, 0.f);
    ListaApoios apoios(n);

    for (int i = 0; i < n; ++i) {
        const Peca& p = pecas_[i];
        const MaterialConstr& m = cat_.Materiais()[p.material];
        const TipoPeca& t = cat_.Tipos()[p.tipo];
        const float vol = p.sx * p.sy * p.sz * GRADE * GRADE * GRADE;
        massa[i] = vol * m.densidade;
        util[i] = t.cargaUtil * (p.sx * GRADE) * (p.sz * GRADE);
        massaTotal_ += massa[i];
        custoTotal_ += vol * m.custoM3;
        if (p.iy == 0) custoTotal_ += VolumeFundacao(p) * cat_.Materiais()[matFund].custoM3;

        for (int j = 0; j < n; ++j) {
            if (j == i) continue;
            const Peca& q = pecas_[j];
            if (q.iy + q.sy != p.iy) continue;
            int ox = std::min(p.ix + p.sx, q.ix + q.sx) - std::max(p.ix, q.ix);
            int oz = std::min(p.iz + p.sz, q.iz + q.sz) - std::max(p.iz, q.iz);
            if (ox > 0 && oz > 0) apoios[i].push_back({j, ox * oz * GRADE * GRADE});
        }
    }

    CalculaEmendas(apoios);
    CalculaLigacoes();

    // De cima para baixo: cada peça repassa sua carga total aos apoios
    std::vector<int> ordem(n);
    std::iota(ordem.begin(), ordem.end(), 0);
    std::stable_sort(ordem.begin(), ordem.end(),
                     [&](int a, int b) { return pecas_[a].iy > pecas_[b].iy; });

    for (int i : ordem) {
        const Peca& p = pecas_[i];
        const MaterialConstr& m = cat_.Materiais()[p.material];
        Resultado& r = res_[i];
        r.massa = massa[i];
        r.carga = massa[i] + util[i] + recebida[i];

        const bool noChao = (p.iy == 0);
        float areaApoios = 0.f;
        for (const auto& a : apoios[i]) areaApoios += a.second;

        if (!noChao && areaApoios <= 0.f) {
            r.estado = Estado::Flutuante;
            r.razao = 99.f;
            ++nFlutuantes_;
            continue;
        }

        if (!noChao)
            for (const auto& a : apoios[i]) recebida[a.first] += r.carga * a.second / areaApoios;

        const float areaBase = p.sx * GRADE * p.sz * GRADE;
        const float areaRef = noChao ? areaBase : std::min(areaBase, areaApoios);
        const float razaoCompressao = r.carga / (areaRef * m.compressao);
        const float razaoFlexao = Flexao(i, apoios);
        r.razao = std::max(razaoCompressao, razaoFlexao);

        if (r.razao >= 1.f)       { r.estado = Estado::Falha;   ++nFalhas_; }
        else if (r.razao >= 0.6f) { r.estado = Estado::Atencao; ++nAtencao_; }
        else                      { r.estado = Estado::Ok; }
    }
}