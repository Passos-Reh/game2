#include "render/PosProcesso.h"
#include <rlgl.h>
#include <algorithm>

namespace {

// Framebuffer em ponto flutuante de 16 bits, com ou sem textura de profundidade amostrável
RenderTexture2D CriaRtHdr(int w, int h, bool comProfundidade) {
    RenderTexture2D rt{};
    rt.id = rlLoadFramebuffer();
    if (rt.id == 0) {
        TraceLog(LOG_ERROR, "PosProcesso: falha ao criar o framebuffer");
        return rt;
    }
    rlEnableFramebuffer(rt.id);

    rt.texture.id = rlLoadTexture(nullptr, w, h, RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, 1);
    rt.texture.width = w;
    rt.texture.height = h;
    rt.texture.mipmaps = 1;
    rt.texture.format = RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
    rlFramebufferAttach(rt.id, rt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);

    if (comProfundidade) {
        rt.depth.id = rlLoadTextureDepth(w, h, false);   // textura, não renderbuffer
        rt.depth.width = w;
        rt.depth.height = h;
        rt.depth.mipmaps = 1;
        rt.depth.format = 19;                            // DEPTH_COMPONENT_24BIT (convenção do raylib)
        rlFramebufferAttach(rt.id, rt.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (!rlFramebufferComplete(rt.id)) TraceLog(LOG_WARNING, "PosProcesso: framebuffer incompleto");
    rlDisableFramebuffer();

    SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(rt.texture, TEXTURE_WRAP_CLAMP);
    return rt;
}

void LiberaRt(RenderTexture2D& rt) {
    if (rt.id > 0) UnloadRenderTexture(rt);
    rt = RenderTexture2D{};
}

} // namespace

PosProcesso::PosProcesso(int largura, int altura) {
    kuwa_ = LoadShader(nullptr, "assets/shaders/kuwahara.fs");
    locKRes_ = GetShaderLocation(kuwa_, "resolucao");
    locKRaio_ = GetShaderLocation(kuwa_, "raio");

    extrai_ = LoadShader(nullptr, "assets/shaders/bloom_extrai.fs");
    locETexel_ = GetShaderLocation(extrai_, "texel");
    locELimiar_ = GetShaderLocation(extrai_, "limiar");

    blur_ = LoadShader(nullptr, "assets/shaders/bloom_blur.fs");
    locBDir_ = GetShaderLocation(blur_, "direcao");

    final_ = LoadShader(nullptr, "assets/shaders/final.fs");
    locFBrilho_ = GetShaderLocation(final_, "brilho");
    locFRes_ = GetShaderLocation(final_, "resolucao");
    locFExp_ = GetShaderLocation(final_, "exposicao");
    locFBloom_ = GetShaderLocation(final_, "forcaBloom");
    locFGrade_ = GetShaderLocation(final_, "gradeAtiva");
    locFBarras_ = GetShaderLocation(final_, "barras");
    locFTempo_ = GetShaderLocation(final_, "tempo");

    CriaAlvos(largura, altura);
}

PosProcesso::~PosProcesso() {
    LiberaAlvos();
    UnloadShader(kuwa_);
    UnloadShader(extrai_);
    UnloadShader(blur_);
    UnloadShader(final_);
}

void PosProcesso::CriaAlvos(int largura, int altura) {
    largura_ = largura;
    altura_ = altura;
    rtCena_ = CriaRtHdr(largura, altura, true);
    rtKuwa_ = CriaRtHdr(largura, altura, false);
    const int bw = std::max(1, largura / 4), bh = std::max(1, altura / 4);   // bloom em 1/4 da resolução
    rtBrilho_ = CriaRtHdr(bw, bh, false);
    rtBlur_ = CriaRtHdr(bw, bh, false);
}

void PosProcesso::LiberaAlvos() {
    LiberaRt(rtCena_);
    LiberaRt(rtKuwa_);
    LiberaRt(rtBrilho_);
    LiberaRt(rtBlur_);
}

void PosProcesso::Redimensiona(int largura, int altura) {
    if (largura <= 0 || altura <= 0) return;
    if (largura == largura_ && altura == altura_) return;
    LiberaAlvos();
    CriaAlvos(largura, altura);
}

void PosProcesso::Inicio() { BeginTextureMode(rtCena_); }
void PosProcesso::Fim() { EndTextureMode(); }

void PosProcesso::Desenha() {
    const float W = (float)largura_, H = (float)altura_;
    // Altura negativa em todas as passadas: texturas de framebuffer ficam invertidas no eixo Y
    const Rectangle origem{0.f, 0.f, W, -H};
    const Rectangle destino{0.f, 0.f, W, H};
    const Texture2D* cor = &rtCena_.texture;

    // 1) Kuwahara (pintura)
    if (ativo) {
        const float res[2] = {W, H};
        SetShaderValue(kuwa_, locKRes_, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(kuwa_, locKRaio_, &raio, SHADER_UNIFORM_INT);
        BeginTextureMode(rtKuwa_);
            BeginShaderMode(kuwa_);
                DrawTexturePro(*cor, origem, destino, {0.f, 0.f}, 0.f, WHITE);
            EndShaderMode();
        EndTextureMode();
        cor = &rtKuwa_.texture;
    }

    // 2) Bloom / dispersão de luz: extrai o brilho em 1/4 de resolução e borra duas vezes
    if (bloomAtivo) {
        const float bw = (float)rtBrilho_.texture.width, bh = (float)rtBrilho_.texture.height;
        const Rectangle origemB{0.f, 0.f, bw, -bh};
        const Rectangle destinoB{0.f, 0.f, bw, bh};

        const float texel[2] = {1.f / W, 1.f / H};
        SetShaderValue(extrai_, locETexel_, texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(extrai_, locELimiar_, &limiarBloom, SHADER_UNIFORM_FLOAT);
        BeginTextureMode(rtBrilho_);
            BeginShaderMode(extrai_);
                DrawTexturePro(*cor, origem, destinoB, {0.f, 0.f}, 0.f, WHITE);
            EndShaderMode();
        EndTextureMode();

        for (int r = 0; r < 2; ++r) {
            const float espalha = (r == 0) ? 1.0f : 2.2f;
            const float dirH[2] = {espalha / bw, 0.f};
            const float dirV[2] = {0.f, espalha / bh};

            SetShaderValue(blur_, locBDir_, dirH, SHADER_UNIFORM_VEC2);
            BeginTextureMode(rtBlur_);
                BeginShaderMode(blur_);
                    DrawTexturePro(rtBrilho_.texture, origemB, destinoB, {0.f, 0.f}, 0.f, WHITE);
                EndShaderMode();
            EndTextureMode();

            SetShaderValue(blur_, locBDir_, dirV, SHADER_UNIFORM_VEC2);
            BeginTextureMode(rtBrilho_);
                BeginShaderMode(blur_);
                    DrawTexturePro(rtBlur_.texture, origemB, destinoB, {0.f, 0.f}, 0.f, WHITE);
                EndShaderMode();
            EndTextureMode();
        }
    }

    // 3) Composição final: bloom + tonemap + correção de cor
    const float res[2] = {W, H};
    const float forca = bloomAtivo ? forcaBloom : 0.f;
    const int grade = gradeAtiva ? 1 : 0;
    const float fBarras = barras ? 1.f : 0.f;
    const float tempo = (float)GetTime();
    SetShaderValue(final_, locFRes_, res, SHADER_UNIFORM_VEC2);
    SetShaderValue(final_, locFExp_, &exposicao, SHADER_UNIFORM_FLOAT);
    SetShaderValue(final_, locFBloom_, &forca, SHADER_UNIFORM_FLOAT);
    SetShaderValue(final_, locFGrade_, &grade, SHADER_UNIFORM_INT);
    SetShaderValue(final_, locFBarras_, &fBarras, SHADER_UNIFORM_FLOAT);
    SetShaderValue(final_, locFTempo_, &tempo, SHADER_UNIFORM_FLOAT);

    BeginShaderMode(final_);
        SetShaderValueTexture(final_, locFBrilho_, rtBrilho_.texture);
        DrawTexturePro(*cor, origem, destino, {0.f, 0.f}, 0.f, WHITE);
    EndShaderMode();
}