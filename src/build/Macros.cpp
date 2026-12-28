#include "build/Macros.h"
#include <algorithm>

ParamMacro ParamPadrao(Modo m) {
    switch (m) {
        case Modo::Telhado: return {12, 8};
        case Modo::Porta:   return {8, 2};
        case Modo::Janela:  return {8, 2};
        default:            return {4, 6};
    }
}

void LimitaParam(Modo m, ParamMacro& p) {
    if (m == Modo::Escada) {
        p.a = std::clamp(p.a, 1, 8);
        p.b = std::clamp(p.b, 2, 12);
    } else if (m == Modo::Telhado) {
        p.a = std::clamp(p.a, 2, 24);
        p.b = std::clamp(p.b, 3, 24);
    } else if (m == Modo::Porta || m == Modo::Janela) {
        p.a = std::clamp(p.a, 4, 24);
        p.b = std::clamp(p.b, 1, std::max(1, p.a - 2));   // sobra ao menos 1 célula de cada lado
    }
}

void DimensoesMacro(Modo m, const ParamMacro& p, bool girada, int& sx, int& sy, int& sz) {
    if (m == Modo::Porta || m == Modo::Janela) {
        sy = 6;
        sx = girada ? 1 : p.a;
        sz = girada ? p.a : 1;
        return;
    }
    sy = (m == Modo::Escada) ? p.b : (p.b + 1) / 2;
    sx = girada ? p.b : p.a;
    sz = girada ? p.a : p.b;
}

std::string DescricaoMacro(Modo m, const ParamMacro& p, const char* material) {
    switch (m) {
        case Modo::Escada:
            return TextFormat("ESCADA   Material [M]: %s   Largura: %.1f m   Altura: %.1f m   "
                              "[setas ajustam | R gira | F espelha | K troca modo]",
                              material, p.a * GRADE, p.b * GRADE);
        case Modo::Telhado:
            return TextFormat("TELHADO   Material [M]: %s   Comprimento: %.1f m   Vao: %.1f m   "
                              "[setas ajustam | R gira | K troca modo]",
                              material, p.a * GRADE, p.b * GRADE);
        case Modo::Porta:
            return TextFormat("PORTA   Material [M]: %s   Parede: %.1f m   Abertura: %.1f m   "
                              "[setas ajustam | R gira | K troca modo]",
                              material, p.a * GRADE, p.b * GRADE);
        case Modo::Janela:
            return TextFormat("JANELA   Material [M]: %s   Parede: %.1f m   Abertura: %.1f m   "
                              "[setas ajustam | R gira | K troca modo]",
                              material, p.a * GRADE, p.b * GRADE);
        default:
            return "";
    }
}

std::vector<Peca> GeraMacro(const Projeto& proj, int tipoBloco, int material, Modo m,
                            const ParamMacro& p, int ix, int iy, int iz, bool girada, bool espelhada) {
    std::vector<Peca> r;

    if (m == Modo::Escada) {
        // Degrau k = coluna sólida de (k+1) células de altura, uma célula mais adiante a cada degrau
        for (int k = 0; k < p.b; ++k) {
            const int pos = espelhada ? (p.b - 1 - k) : k;
            if (!girada) r.push_back(proj.Cria(tipoBloco, material, ix, iy, iz + pos, false, p.a, k + 1, 1));
            else         r.push_back(proj.Cria(tipoBloco, material, ix + pos, iy, iz, false, 1, k + 1, p.a));
        }
    } else if (m == Modo::Telhado) {
        // Camadas empilhadas, cada uma 2 células mais estreita que a de baixo
        for (int k = 0; p.b - 2 * k >= 1; ++k) {
            const int w = p.b - 2 * k;
            if (!girada) r.push_back(proj.Cria(tipoBloco, material, ix, iy + k, iz + k, false, p.a, 1, w));
            else         r.push_back(proj.Cria(tipoBloco, material, ix + k, iy + k, iz, false, w, 1, p.a));
        }
    } else if (m == Modo::Porta || m == Modo::Janela) {
        const int L = p.a, w = p.b;
        const int esq = (L - w) / 2, dir = L - w - esq;

        // Trecho da parede: começa em 'inicio' (ao longo do comprimento), 'comp' de comprimento,
        // 'altura' células, a partir da altura 'y' (em células)
        auto trecho = [&](int inicio, int comp, int altura, int y) {
            if (comp <= 0) return;
            if (!girada) r.push_back(proj.Cria(tipoBloco, material, ix + inicio, iy + y, iz, false, comp, altura, 1));
            else         r.push_back(proj.Cria(tipoBloco, material, ix, iy + y, iz + inicio, false, 1, altura, comp));
        };

        if (m == Modo::Porta) {
            trecho(0, esq, 4, 0);          // lado esquerdo até a altura da porta (2 m)
            trecho(esq + w, dir, 4, 0);    // lado direito
            trecho(0, L, 2, 4);            // verga: faixa contínua por cima da abertura
        } else {
            trecho(0, L, 2, 0);            // base abaixo do peitoril (1 m)
            trecho(0, esq, 2, 2);          // lados da janela
            trecho(esq + w, dir, 2, 2);
            trecho(0, L, 2, 4);            // verga
        }
    }
    return r;
}