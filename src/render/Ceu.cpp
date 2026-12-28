#include "render/Ceu.h"
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

// Leitor de imagens Radiance (.hdr, RGBE) com RLE. Devolve floats RGB.
// Também acha o azimute do pixel mais brilhante (o sol) e a cor média logo acima do horizonte.
bool LeRadiance(const std::string& caminho, int& w, int& h, std::vector<float>& rgb,
                float& azimuteSol, Vector3& horizonte) {
    std::ifstream arq(caminho, std::ios::binary);
    if (!arq) return false;

    std::string linha;
    if (!std::getline(arq, linha) || linha.rfind("#?", 0) != 0) return false;
    while (std::getline(arq, linha)) {
        if (linha.empty() || linha == "\r") break;   // fim do cabeçalho
    }
    if (!std::getline(arq, linha)) return false;
    if (std::sscanf(linha.c_str(), "-Y %d +X %d", &h, &w) != 2 || w <= 0 || h <= 0) return false;

    rgb.assign(size_t(w) * h * 3, 0.f);
    std::vector<unsigned char> buf(size_t(w) * 4);
    float maiorLuma = -1.f;
    int xSol = 0;
    double soma[3] = {0, 0, 0};
    long contagem = 0;
    const int yIni = int(h * 0.42f), yFim = int(h * 0.50f);

    for (int y = 0; y < h; ++y) {
        unsigned char cab[4];
        if (!arq.read(reinterpret_cast<char*>(cab), 4)) return false;

        if (w >= 8 && w < 32768 && cab[0] == 2 && cab[1] == 2 && !(cab[2] & 0x80)) {
            if (((cab[2] << 8) | cab[3]) != w) return false;
            for (int c = 0; c < 4; ++c) {
                int x = 0;
                while (x < w) {
                    int n = arq.get();
                    if (n == EOF) return false;
                    if (n > 128) {                       // sequência repetida
                        n -= 128;
                        int v = arq.get();
                        if (v == EOF || x + n > w) return false;
                        for (int k = 0; k < n; ++k) buf[size_t(x++) * 4 + c] = (unsigned char)v;
                    } else {                             // bytes literais
                        if (n == 0 || x + n > w) return false;
                        for (int k = 0; k < n; ++k) {
                            int v = arq.get();
                            if (v == EOF) return false;
                            buf[size_t(x++) * 4 + c] = (unsigned char)v;
                        }
                    }
                }
            }
        } else {                                         // formato plano, sem RLE
            std::memcpy(buf.data(), cab, 4);
            if (w > 1 && !arq.read(reinterpret_cast<char*>(buf.data() + 4), std::streamsize(w - 1) * 4)) return false;
        }

        for (int x = 0; x < w; ++x) {
            const int e = buf[size_t(x) * 4 + 3];
            float r = 0.f, g = 0.f, b = 0.f;
            if (e != 0) {
                const float f = std::ldexp(1.f, e - 136);
                r = buf[size_t(x) * 4 + 0] * f;
                g = buf[size_t(x) * 4 + 1] * f;
                b = buf[size_t(x) * 4 + 2] * f;
            }
            float* p = &rgb[(size_t(y) * w + x) * 3];
            p[0] = r; p[1] = g; p[2] = b;

            const float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            if (luma > maiorLuma) { maiorLuma = luma; xSol = x; }
            if (y >= yIni && y < yFim) {
                soma[0] += std::min(r, 1.f); soma[1] += std::min(g, 1.f); soma[2] += std::min(b, 1.f);
                ++contagem;
            }
        }
    }

    azimuteSol = ((float(xSol) + 0.5f) / float(w) - 0.5f) * 2.f * PI;
    if (contagem > 0)
        horizonte = {float(soma[0] / contagem), float(soma[1] / contagem), float(soma[2] / contagem)};
    return true;
}

// Reamostra a imagem equirretangular para 6 faces de cubemap (uma coluna vertical, na ordem
// +X -X +Y -Y +Z -Z e com a convenção de orientação do OpenGL). Sem polo e sem emenda.
std::vector<float> EquiParaCubemap(const std::vector<float>& rgb, int w, int h, int N) {
    std::vector<float> saida(size_t(N) * N * 6 * 3);

    auto amostra = [&](float u, float v, float* out) {
        const float fx = u * float(w) - 0.5f, fy = v * float(h) - 0.5f;
        const int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
        const float tx = fx - float(x0), ty = fy - float(y0);
        auto px = [&](int x, int y, int c) {
            x = ((x % w) + w) % w;
            y = std::clamp(y, 0, h - 1);
            return rgb[(size_t(y) * w + x) * 3 + c];
        };
        for (int c = 0; c < 3; ++c) {
            const float a = px(x0, y0, c) * (1.f - tx) + px(x0 + 1, y0, c) * tx;
            const float b = px(x0, y0 + 1, c) * (1.f - tx) + px(x0 + 1, y0 + 1, c) * tx;
            out[c] = a * (1.f - ty) + b * ty;
        }
    };

    for (int f = 0; f < 6; ++f) {
        for (int j = 0; j < N; ++j) {
            for (int i = 0; i < N; ++i) {
                const float sc = 2.f * (float(i) + 0.5f) / float(N) - 1.f;
                const float tc = 2.f * (float(j) + 0.5f) / float(N) - 1.f;
                float dx, dy, dz;
                switch (f) {
                    case 0:  dx = 1.f;  dy = -tc;  dz = -sc;  break;   // +X
                    case 1:  dx = -1.f; dy = -tc;  dz = sc;   break;   // -X
                    case 2:  dx = sc;   dy = 1.f;  dz = tc;   break;   // +Y
                    case 3:  dx = sc;   dy = -1.f; dz = -tc;  break;   // -Y
                    case 4:  dx = sc;   dy = -tc;  dz = 1.f;  break;   // +Z
                    default: dx = -sc;  dy = -tc;  dz = -1.f; break;   // -Z
                }
                const float inv = 1.f / std::sqrt(dx * dx + dy * dy + dz * dz);
                dx *= inv; dy *= inv; dz *= inv;
                const float u = std::atan2(dz, dx) / (2.f * PI) + 0.5f;
                const float v = std::acos(std::clamp(dy, -1.f, 1.f)) / PI;
                amostra(u, v, &saida[((size_t(f) * N + j) * N + i) * 3]);
            }
        }
    }
    return saida;
}

} // namespace

Ceu::Ceu() {
    shader_ = LoadShader("assets/shaders/ceu.vs", "assets/shaders/ceu.fs");
    locSol_ = GetShaderLocation(shader_, "dirSol");
    locUsa_ = GetShaderLocation(shader_, "usaHdri");
    locGiro_ = GetShaderLocation(shader_, "giroCeu");
    locBrilho_ = GetShaderLocation(shader_, "brilhoCeu");
    locTempo_ = GetShaderLocation(shader_, "tempo");

    // O cubemap fica na unidade de textura MATERIAL_MAP_CUBEMAP (como no exemplo de skybox do raylib)
    const int locEnv = GetShaderLocation(shader_, "environmentMap");
    const int unidade = MATERIAL_MAP_CUBEMAP;
    SetShaderValue(shader_, locEnv, &unidade, SHADER_UNIFORM_INT);

    esfera_ = LoadModelFromMesh(GenMeshSphere(1.0f, 32, 32));
    esfera_.materials[0].shader = shader_;
}

Ceu::~Ceu() {
    if (temHdri_) {
        esfera_.materials[0].maps[MATERIAL_MAP_CUBEMAP].texture = Texture2D{};
        UnloadTexture(hdri_);
    }
    UnloadModel(esfera_);
    UnloadShader(shader_);
}

bool Ceu::CarregaHdri(const char* caminho) {
    int w = 0, h = 0;
    std::vector<float> rgb;
    float azimute = 0.f;
    Vector3 horizonte{0.78f, 0.84f, 0.90f};
    if (!LeRadiance(caminho, w, h, rgb, azimute, horizonte)) {
        TraceLog(LOG_WARNING, "Ceu: sem HDRI em %s, usando o ceu procedural", caminho);
        return false;
    }

    // Converte para cubemap: 512 por face (~19 MB na GPU)
    const int N = 512;
    const std::vector<float> faces = EquiParaCubemap(rgb, w, h, N);

    Image img{};
    img.data = MemAlloc((unsigned int)(faces.size() * sizeof(float)));
    std::memcpy(img.data, faces.data(), faces.size() * sizeof(float));
    img.width = N;
    img.height = N * 6;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R32G32B32;
    hdri_ = LoadTextureCubemap(img, CUBEMAP_LAYOUT_LINE_VERTICAL);
    UnloadImage(img);
    if (hdri_.id == 0) {
        TraceLog(LOG_WARNING, "Ceu: falha ao criar o cubemap, usando o ceu procedural");
        return false;
    }
    esfera_.materials[0].maps[MATERIAL_MAP_CUBEMAP].texture = hdri_;

    azimuteSolHdri_ = azimute;
    horizonteHdri_ = {horizonte.x * brilhoHdri_, horizonte.y * brilhoHdri_, horizonte.z * brilhoHdri_};
    temHdri_ = true;
    usaHdri_ = true;
    TraceLog(LOG_INFO, "Ceu: HDRI %dx%d convertido em cubemap %d", w, h, N);
    return true;
}

void Ceu::Desenha(Vector3 cam) {
    const int usa = UsaHdri() ? 1 : 0;
    const float tempo = (float)GetTime();
    // Gira o céu para o sol da imagem ficar na direção do sol do jogo
    const float giro = azimuteSolHdri_ - std::atan2(-dirLuz_.z, -dirLuz_.x);
    SetShaderValue(shader_, locSol_, &dirLuz_, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locUsa_, &usa, SHADER_UNIFORM_INT);
    SetShaderValue(shader_, locGiro_, &giro, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locBrilho_, &brilhoHdri_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, locTempo_, &tempo, SHADER_UNIFORM_FLOAT);

    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    DrawModelEx(esfera_, cam, {0.f, 1.f, 0.f}, 0.f, {400.f, 400.f, 400.f}, WHITE);
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}