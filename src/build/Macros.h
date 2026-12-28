#pragma once
#include <string>
#include <vector>
#include "build/Projeto.h"

// Modos de colocação: uma peça avulsa ou um conjunto de peças
enum class Modo { Peca = 0, Escada = 1, Telhado = 2, Porta = 3, Janela = 4 };
constexpr int NUM_MODOS = 5;

// Escada: a = largura, b = altura. Telhado: a = comprimento, b = vão.
// Porta e janela: a = comprimento da parede, b = largura da abertura (em células).
struct ParamMacro { int a = 4, b = 6; };

ParamMacro ParamPadrao(Modo m);
void LimitaParam(Modo m, ParamMacro& p);
void DimensoesMacro(Modo m, const ParamMacro& p, bool girada, int& sx, int& sy, int& sz);
std::string DescricaoMacro(Modo m, const ParamMacro& p, const char* material);

// Gera as peças do conjunto. (ix, iy, iz) = canto mínimo da caixa que contém tudo.
std::vector<Peca> GeraMacro(const Projeto& proj, int tipoBloco, int material, Modo m,
                            const ParamMacro& p, int ix, int iy, int iz, bool girada, bool espelhada);