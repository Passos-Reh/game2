#pragma once
#include <raylib.h>
#include <raymath.h>
#include <cstdint>
#include <vector>
#include "core/Rng.h"

// Material lógico de cada vértice (usado pelo shader na etapa 3, via texcoord.x)
enum class Mat : int { Grama = 0, Madeira = 1, Muro = 2, Telhado = 3,
                       Reboco = 4, Folhagem = 5, Rocha = 6, Neutro = 7 };

// Constrói malhas "flat shaded" (vértices duplicados por face) com cor por vértice.
// Cada triângulo é orientado para fora a partir de um ponto interior informado.
class MalhaBuilder {
public:
    void DefineTransformacao(const Matrix& m) { m_ = m; }
    void DefineVariacao(float j) { variacao_ = j; }

    void Tri(Vector3 a, Vector3 b, Vector3 c, Color ca, Color cb, Color cc,
             Mat mat, Vector3 interior);
    void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cor, Mat mat, Vector3 interior);

    void Caixa(Vector3 centro, Vector3 tam, Color cor, Mat mat);

    // Tronco de cone ao longo do eixo Y (cilindro, cone, torre...). rTopo = 0 vira cone.
    void Tronco(Vector3 base, float rBase, float rTopo, float altura, int lados,
                Color corBase, Color corTopo, Mat mat, float giro = 0.f,
                bool tampaBase = true, bool tampaTopo = true);

    // Telhado de duas águas com cumeeira ao longo de X, dividido em fileiras de telhas
    void Telhado(Vector3 origem, float largura, float profundidade, float altura,
                 float beiral, Color corA, Color corB, Color corEmpena);

    // Esferoide irregular de poucos polígonos (rochas)
    void Rocha(Vector3 centro, Vector3 raios, int lados, int aneis, float irregularidade,
               uint32_t semente, Color cor, Mat mat);

    Model Gera();  // envia para a GPU (chamar após InitWindow)
    size_t NumVertices() const { return v_.size(); }

private:
    struct V { Vector3 p, n; Color c; float mat; };
    std::vector<V> v_;
    Matrix m_ = MatrixIdentity();
    float variacao_ = 0.06f;
};

void LiberaModelo(Model& m);