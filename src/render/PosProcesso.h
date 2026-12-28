#pragma once
#include <raylib.h>

// Pós-processamento em HDR: a cena vai para uma textura de 16 bits por canal (com textura de
// profundidade), passa pelo Kuwahara, bloom (dispersão de luz) e correção de cor cinematográfica.
class PosProcesso {
public:
    PosProcesso(int largura, int altura);
    ~PosProcesso();
    PosProcesso(const PosProcesso&) = delete;
    PosProcesso& operator=(const PosProcesso&) = delete;

    void Redimensiona(int largura, int altura);
    void Inicio();   // começa a desenhar a cena na textura
    void Fim();      // termina o desenho da cena
    void Desenha();  // aplica os filtros e desenha na tela (entre BeginDrawing e EndDrawing)

    const Texture2D& Profundidade() const { return rtCena_.depth; }   // para AO e desfoque de movimento

    bool ativo = true;        // filtro Kuwahara (pintura)
    int raio = 2;             // 1 = sutil, 2 = equilibrado, 3-4 = bem pintado (mais pesado)
    bool bloomAtivo = true;   // dispersão de luz
    bool gradeAtiva = true;   // tonemap, cor, vinheta, grão
    bool barras = false;      // faixas de cinema 2.39:1
    float exposicao = 1.2f;
    float forcaBloom = 0.55f;
    float limiarBloom = 1.0f;

private:
    void CriaAlvos(int largura, int altura);
    void LiberaAlvos();

    RenderTexture2D rtCena_{}, rtKuwa_{}, rtBrilho_{}, rtBlur_{};
    Shader kuwa_{}, extrai_{}, blur_{}, final_{};
    int locKRes_ = -1, locKRaio_ = -1;
    int locETexel_ = -1, locELimiar_ = -1;
    int locBDir_ = -1;
    int locFBrilho_ = -1, locFRes_ = -1, locFExp_ = -1, locFBloom_ = -1;
    int locFGrade_ = -1, locFBarras_ = -1, locFTempo_ = -1;
    int largura_ = 0, altura_ = 0;
};