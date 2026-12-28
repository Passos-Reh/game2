#include "build/Persistencia.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

bool SalvaProjeto(const std::string& caminho, const Catalogo& cat, const Projeto& projeto, const Obra& obra) {
    nlohmann::json j;
    j["versao"] = 1;

    nlohmann::json estoque = nlohmann::json::object();
    for (int k = 0; k < (int)cat.Materiais().size(); ++k)
        estoque[cat.Materiais()[k].id] = obra.Estoque(k);
    j["estoque"] = estoque;

    nlohmann::json pecas = nlohmann::json::array();
    for (const Peca& p : projeto.Pecas()) {
        nlohmann::json e;
        e["tipo"] = cat.Tipos()[p.tipo].id;
        e["material"] = cat.Materiais()[p.material].id;
        e["pos"] = {p.ix, p.iy, p.iz};
        e["tam"] = {p.sx, p.sy, p.sz};
        e["girada"] = p.girada;
        e["pronta"] = p.pronta;
        pecas.push_back(e);
    }
    j["pecas"] = pecas;

    std::error_code ec;
    const auto pasta = std::filesystem::path(caminho).parent_path();
    if (!pasta.empty()) std::filesystem::create_directories(pasta, ec);

    std::ofstream arq(caminho);
    if (!arq) return false;
    arq << j.dump(2);
    return true;
}

bool CarregaProjeto(const std::string& caminho, const Catalogo& cat, Projeto& projeto, Obra& obra) {
    std::ifstream arq(caminho);
    if (!arq) return false;
    nlohmann::json j = nlohmann::json::parse(arq, nullptr, false);
    if (j.is_discarded() || !j.contains("pecas")) return false;

    auto indiceTipo = [&](const std::string& id) {
        for (int i = 0; i < (int)cat.Tipos().size(); ++i) if (cat.Tipos()[i].id == id) return i;
        return -1;
    };
    auto indiceMaterial = [&](const std::string& id) {
        for (int i = 0; i < (int)cat.Materiais().size(); ++i) if (cat.Materiais()[i].id == id) return i;
        return -1;
    };

    obra.Cancela();
    obra.RemoveColisores();
    projeto.Limpa();

    for (const auto& e : j["pecas"]) {
        const int t = indiceTipo(e.value("tipo", std::string()));
        const int m = indiceMaterial(e.value("material", std::string()));
        const auto pos = e.value("pos", std::vector<int>{});
        const auto tam = e.value("tam", std::vector<int>{});
        if (t < 0 || m < 0 || pos.size() < 3 || tam.size() < 3) continue;

        Peca p;
        p.tipo = t;
        p.material = m;
        p.ix = pos[0]; p.iy = pos[1]; p.iz = pos[2];
        p.sx = tam[0]; p.sy = tam[1]; p.sz = tam[2];
        p.girada = e.value("girada", false);
        p.pronta = e.value("pronta", false);
        projeto.Adiciona(p);
    }

    if (j.contains("estoque")) {
        for (int k = 0; k < (int)cat.Materiais().size(); ++k) {
            const std::string& id = cat.Materiais()[k].id;
            if (j["estoque"].contains(id)) obra.DefineEstoque(k, j["estoque"][id].get<float>());
        }
    }

    projeto.Analisa();
    obra.CriaColisores();
    return true;
}