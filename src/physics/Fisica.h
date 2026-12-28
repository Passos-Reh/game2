#pragma once
#include <raylib.h>
#include <memory>

class Fisica {
public:
    Fisica();
    ~Fisica();
    Fisica(const Fisica&) = delete;
    Fisica& operator=(const Fisica&) = delete;

    // Terreno estático a partir da grade de alturas
    void CriaTerreno(const float* alturas, int res, float tamanho);

    // Colisores estáticos do cenário
    void CriaCaixaEstatica(Vector3 centro, Vector3 meiasDimensoes, float yaw);
    void CriaCilindroEstatico(Vector3 base, float altura, float raio);
    void OtimizaBroadPhase();

    // Corpos de caixa com "handle" (colisores da obra e peças do teste de queda).
    // Nascem estáticos; se 'convertivel', podem virar dinâmicos com SoltaCorpo.
    int CriaCorpoCaixa(Vector3 centro, Vector3 meias, float massaKg, bool convertivel);
    void SoltaCorpo(int handle);
    void RemoveCorpo(int handle);
    // Matriz que leva um cubo [0,1]³ para a posição/rotação atual do corpo, com o tamanho dado
    Matrix MatrizCorpo(int handle, Vector3 tamanho) const;

    // Personagem controlável (cápsula); 'pos' é a posição dos pés
    void CriaPersonagem(Vector3 pos, float altura = 1.8f, float raio = 0.3f);
    void AtualizaPersonagem(Vector3 velocidadeHorizontal, float dt);
    Vector3 PosicaoPersonagem() const;
    bool PersonagemNoChao() const;

    void Atualiza(float dt);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};