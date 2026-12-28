#include "build/Catalogo.h"
#include <fstream>
#include <nlohmann/json.hpp>

bool Catalogo::Carrega(const std::string& caminho) {
    std::ifstream arq(caminho);
    if (!arq) {
        TraceLog(LOG_ERROR, "Catalogo: nao abriu %s", caminho.c_str());
        return false;
    }
    nlohmann::json j = nlohmann::json::parse(arq, nullptr, false);
    if (j.is_discarded() || !j.contains("materiais") || !j.contains("pecas")) {
        TraceLog(LOG_ERROR, "Catalogo: JSON invalido em %s", caminho.c_str());
        return false;
    }

    materiais_.clear();
    tipos_.clear();

    for (const auto& m : j["materiais"]) {
        MaterialConstr mat;
        mat.id = m.value("id", std::string());
        mat.nome = m.value("nome", mat.id);
        mat.densidade = m.value("densidade", 500.f);
        mat.compressao = m.value("compressao", 10000.f);
        mat.vaoMaximo = m.value("vaoMaximo", 3.f);
        mat.custoM3 = m.value("custoM3", 50.f);
        mat.estoqueInicial = m.value("estoqueInicial", 0.f);
        auto cor = m.value("cor", std::vector<int>{150, 150, 150});
        if (cor.size() >= 3)
            mat.cor = {(unsigned char)cor[0], (unsigned char)cor[1], (unsigned char)cor[2], 255};
        mat.visual = (m.value("visual", std::string("madeira")) == "pedra") ? 2 : 1;
        materiais_.push_back(mat);
    }

    for (const auto& p : j["pecas"]) {
        TipoPeca t;
        t.id = p.value("id", std::string());
        t.nome = p.value("nome", t.id);
        auto c = p.value("celulas", std::vector<int>{1, 1, 1});
        if (c.size() >= 3) { t.sx = c[0]; t.sy = c[1]; t.sz = c[2]; }
        t.fatorVao = p.value("fatorVao", 1.f);
        t.cargaUtil = p.value("cargaUtil", 0.f);
        tipos_.push_back(t);
    }

    TraceLog(LOG_INFO, "Catalogo: %d materiais, %d pecas", (int)materiais_.size(), (int)tipos_.size());
    return !materiais_.empty() && !tipos_.empty();
}