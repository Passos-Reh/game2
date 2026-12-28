#pragma once
#include <string>
#include "build/Catalogo.h"
#include "build/Obra.h"
#include "build/Projeto.h"

// Salva/carrega as peças do projeto (prontas e planejadas) e o estoque, em JSON
bool SalvaProjeto(const std::string& caminho, const Catalogo& cat, const Projeto& projeto, const Obra& obra);
bool CarregaProjeto(const std::string& caminho, const Catalogo& cat, Projeto& projeto, Obra& obra);