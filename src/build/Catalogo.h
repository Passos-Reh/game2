#pragma once
#include <raylib.h>
#include <string>
#include <vector>

constexpr float GRADE = 0.5f;     // lado da célula da grade (m)
constexpr float BASE_Y = 0.12f;   // topo da fundação: altura da face inferior das peças do nível 0
constexpr int ALTURA_MAX = 40;    // altura máxima do projeto, em células

struct MaterialConstr {
    std::string id, nome;
    float densidade = 500.f;      // kg/m³
    float compressao = 10000.f;   // kg suportados por m² de contato
    float vaoMaximo = 3.f;        // m
    float custoM3 = 50.f;         // moedas por m³
    float estoqueInicial = 0.f;   // m³ disponíveis no começo do jogo
    Color cor{150, 150, 150, 255};
    int visual = 1;               // 1 = madeira, 2 = pedra (ids de Mat em render/Malha.h)
};

struct TipoPeca {
    std::string id, nome;
    int sx = 1, sy = 1, sz = 1;   // tamanho máximo em células (cortes vão de 1 até aqui)
    float fatorVao = 1.f;         // 0 = sem verificação de flexão
    float cargaUtil = 0.f;        // kg/m² sobre a face superior
};

class Catalogo {
public:
    bool Carrega(const std::string& caminho);
    const std::vector<MaterialConstr>& Materiais() const { return materiais_; }
    const std::vector<TipoPeca>& Tipos() const { return tipos_; }

private:
    std::vector<MaterialConstr> materiais_;
    std::vector<TipoPeca> tipos_;
};