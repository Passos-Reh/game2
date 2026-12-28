#pragma once
#include <cstdint>
#include <vector>
#include "render/Malha.h"

struct ConfigCasa {
    float largura = 5.f, profundidade = 4.2f;
    float alturaParede = 2.6f, alturaTelhado = 2.4f;
    Color corParede{232, 218, 190, 255};
    bool ardosia = false;      // false = terracota, true = ardósia azulada
    bool chamine = true;
    uint32_t semente = 1;
};

// A frente da casa aponta para +Z local; 'yaw' gira em torno de Y.
// Se 'chamines' não for nulo, recebe a posição no mundo do topo da chaminé (para a fumaça).
void AdicionaCasa(MalhaBuilder& mb, Vector3 pos, float yaw, const ConfigCasa& cfg,
                  std::vector<Vector3>* chamines = nullptr);

void AdicionaPinheiro(MalhaBuilder& mb, Vector3 pos, float escala, uint32_t semente);
void AdicionaRocha(MalhaBuilder& mb, Vector3 pos, float raio, uint32_t semente);

// Poste com lanterna emissiva. 'luzes' recebe a posição da chama no mundo.
void AdicionaLampiao(MalhaBuilder& mb, Vector3 pos, std::vector<Vector3>* luzes = nullptr);

void AdicionaPoco(MalhaBuilder& mb, Vector3 pos);

// Torre do moinho. 'hubMundo' recebe o centro do eixo das pás, no mundo.
void AdicionaMoinhoCorpo(MalhaBuilder& mb, Vector3 pos, float yaw, Vector3* hubMundo);

// Pás do moinho, modeladas em torno da origem (para girar em tempo de execução).
void AdicionaMoinhoPas(MalhaBuilder& mb);