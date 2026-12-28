#include "world/Construtor.h"
#include <cmath>

namespace {

Color C(int r, int g, int b, int a = 255) {
    return {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a};
}

Color Mistura(Color a, Color b, float t) {
    auto l = [t](unsigned char x, unsigned char y) { return (unsigned char)(x + (y - x) * t); };
    return {l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), a.a};
}

// Alpha menor que 255 marca superfície emissiva (o shader lê isso)
Color Emissivo(Color c, float e) {
    c.a = (unsigned char)(255.f * (1.f - e));
    return c;
}

// Versão mais escura da cor (alterna as fileiras de telha)
Color Escala3(Color c) {
    return {(unsigned char)(c.r * 0.86f), (unsigned char)(c.g * 0.86f),
            (unsigned char)(c.b * 0.88f), c.a};
}

} // namespace

void AdicionaCasa(MalhaBuilder& mb, Vector3 pos, float yaw, const ConfigCasa& c,
                  std::vector<Vector3>* chamines) {
    const Matrix M = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(pos.x, pos.y, pos.z));
    mb.DefineTransformacao(M);
    Rng rng(c.semente);

    const float W = c.largura, D = c.profundidade, H = c.alturaParede;
    const float yb = 0.15f;

    const Color pedra = C(140, 134, 128), pedraEsc = C(104, 100, 98);
    const Color mad = C(94, 64, 42), madEsc = C(66, 44, 30);
    const Color vidro = Emissivo(C(255, 214, 140), 0.45f);

    mb.Caixa({0, -0.30f, 0}, {W + 0.35f, 0.90f, D + 0.35f}, pedra, Mat::Muro);
    mb.Caixa({0, yb + H * 0.5f, 0}, {W, H, D}, c.corParede, Mat::Reboco);

    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            mb.Caixa({sx * W * 0.5f, yb + H * 0.5f, sz * D * 0.5f}, {0.24f, H + 0.05f, 0.24f}, mad, Mat::Madeira);
    const float ys[2] = {yb + H * 0.55f, yb + H - 0.10f};
    for (float y : ys) {
        for (int s = -1; s <= 1; s += 2) {
            mb.Caixa({0, y, s * D * 0.5f}, {W + 0.24f, 0.16f, 0.22f}, mad, Mat::Madeira);
            mb.Caixa({s * W * 0.5f, y, 0}, {0.22f, 0.16f, D + 0.24f}, mad, Mat::Madeira);
        }
    }

    const float dx = -W * 0.2f;
    mb.Caixa({dx, yb + 0.95f, D * 0.5f + 0.02f}, {0.95f, 1.9f, 0.14f}, madEsc, Mat::Madeira);
    mb.Caixa({dx, 0.00f, D * 0.5f + 0.30f}, {1.4f, 0.30f, 0.50f}, pedra, Mat::Muro);
    mb.Caixa({dx, -0.06f, D * 0.5f + 0.75f}, {1.4f, 0.18f, 0.50f}, pedraEsc, Mat::Muro);

    auto janela = [&](Vector3 p, bool lateral) {
        Vector3 moldura = lateral ? Vector3{0.12f, 0.9f, 0.9f} : Vector3{0.9f, 0.9f, 0.12f};
        Vector3 pane = lateral ? Vector3{0.16f, 0.66f, 0.66f} : Vector3{0.66f, 0.66f, 0.16f};
        mb.Caixa(p, moldura, madEsc, Mat::Madeira);
        mb.Caixa(p, pane, vidro, Mat::Neutro);
    };
    const float yj = yb + H * 0.58f;
    janela({W * 0.27f, yj, D * 0.5f}, false);
    janela({0.f, yj, -D * 0.5f}, false);
    janela({W * 0.5f, yj, 0.f}, true);
    janela({-W * 0.5f, yj, 0.f}, true);

    Color telA;
    if (c.ardosia) telA = Mistura(C(108, 112, 182), C(120, 118, 190), rng.F());
    else           telA = Mistura(C(214, 106, 60), C(224, 120, 70), rng.F());
    const Color telB = Escala3(telA);
    mb.Telhado({0, yb + H, 0}, W, D, c.alturaTelhado, 0.45f, telA, telB, c.corParede);

    if (c.chamine) {
        const float hd = D * 0.5f + 0.45f;
        const float cx = W * 0.28f, cz = -D * 0.12f;
        const float hTelhado = c.alturaTelhado * (1.f - std::fabs(cz) / hd);
        const float y0 = yb + H - 0.2f;
        const float y1 = yb + H + hTelhado + 0.9f;
        mb.Caixa({cx, (y0 + y1) * 0.5f, cz}, {0.7f, y1 - y0, 0.7f}, pedraEsc, Mat::Muro);
        mb.Caixa({cx, y1 + 0.06f, cz}, {0.92f, 0.14f, 0.92f}, pedra, Mat::Muro);
        if (chamines) chamines->push_back(Vector3Transform({cx, y1 + 0.25f, cz}, M));
    }

    mb.DefineTransformacao(MatrixIdentity());
}

void AdicionaPinheiro(MalhaBuilder& mb, Vector3 pos, float s, uint32_t semente) {
    Rng rng(semente);
    const Matrix rot = MatrixRotateXYZ({rng.R(-0.05f, 0.05f), rng.R(0.f, 6.28f), rng.R(-0.05f, 0.05f)});
    const Matrix M = MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), rot),
                                    MatrixTranslate(pos.x, pos.y, pos.z));
    mb.DefineTransformacao(M);

    mb.Tronco({0, 0, 0}, 0.20f, 0.12f, 1.4f, 6, C(84, 58, 40), C(70, 48, 34), Mat::Madeira, 0.f, false, false);

    const float t = rng.F();
    const Color verdeEsc = Mistura(C(30, 82, 70), C(38, 96, 60), t);
    const Color verdeCl = Mistura(C(70, 140, 80), C(98, 152, 70), t);
    for (int i = 0; i < 4; ++i) {
        float y0 = 0.9f + i * 0.95f;
        float r = 1.55f - 0.30f * i;
        float h = 1.9f - 0.12f * i;
        float f = float(i) / 3.f;
        mb.Tronco({0, y0, 0}, r, 0.f, h, 7, Mistura(verdeEsc, verdeCl, f * 0.6f),
                  Mistura(verdeEsc, verdeCl, 0.5f + f * 0.5f), Mat::Folhagem,
                  rng.R(0.f, 1.f), false, false);
    }
    mb.DefineTransformacao(MatrixIdentity());
}

void AdicionaRocha(MalhaBuilder& mb, Vector3 pos, float raio, uint32_t semente) {
    Rng rng(semente);
    const float g = rng.R(0.55f, 0.8f);
    const Color cor = C(int(150 * g + 40), int(146 * g + 38), int(140 * g + 36));
    mb.Rocha({pos.x, pos.y + raio * 0.25f, pos.z},
             {raio, raio * rng.R(0.55f, 0.85f), raio * rng.R(0.8f, 1.1f)},
             7, 3, 0.22f, semente, cor, Mat::Rocha);
}

void AdicionaLampiao(MalhaBuilder& mb, Vector3 pos, std::vector<Vector3>* luzes) {
    mb.DefineTransformacao(MatrixTranslate(pos.x, pos.y, pos.z));
    const Color ferro = C(48, 46, 52), mad = C(70, 48, 34);

    mb.Tronco({0, -0.2f, 0}, 0.11f, 0.07f, 2.5f, 6, mad, ferro, Mat::Madeira, 0.f, false, true);
    mb.Caixa({0, 2.28f, 0}, {0.30f, 0.08f, 0.30f}, ferro, Mat::Neutro);
    mb.Caixa({0, 2.55f, 0}, {0.34f, 0.46f, 0.34f}, Emissivo(C(255, 196, 110), 0.9f), Mat::Neutro);
    mb.Tronco({0, 2.78f, 0}, 0.30f, 0.f, 0.26f, 4, ferro, ferro, Mat::Neutro, PI / 4.f, false, false);

    if (luzes) luzes->push_back({pos.x, pos.y + 2.55f, pos.z});
    mb.DefineTransformacao(MatrixIdentity());
}

void AdicionaPoco(MalhaBuilder& mb, Vector3 pos) {
    mb.DefineTransformacao(MatrixTranslate(pos.x, pos.y, pos.z));
    const Color pedra = C(140, 134, 128), pedraEsc = C(104, 100, 98);
    const Color mad = C(94, 64, 42), agua = C(74, 120, 160);

    // Parede circular e água no topo
    mb.Tronco({0, -0.3f, 0}, 0.95f, 0.90f, 1.0f, 8, pedraEsc, pedra, Mat::Muro, PI / 8.f, true, true);
    mb.Tronco({0, 0.69f, 0}, 0.72f, 0.72f, 0.03f, 8, agua, agua, Mat::Neutro, 0.f, true, true);

    // Blocos da borda, cada um girado para ficar tangente ao círculo
    for (int i = 0; i < 8; ++i) {
        float a = 2.f * PI * float(i) / 8.f + PI / 8.f;
        mb.DefineTransformacao(MatrixMultiply(MatrixRotateY(-a), MatrixTranslate(pos.x, pos.y, pos.z)));
        mb.Caixa({0.86f, 0.78f, 0.f}, {0.22f, 0.16f, 0.42f}, pedra, Mat::Muro);
    }

    // Postes, travessa e telhadinho
    mb.DefineTransformacao(MatrixTranslate(pos.x, pos.y, pos.z));
    mb.Caixa({0, 0.95f, -1.1f}, {0.14f, 1.9f, 0.14f}, mad, Mat::Madeira);
    mb.Caixa({0, 0.95f, 1.1f}, {0.14f, 1.9f, 0.14f}, mad, Mat::Madeira);
    mb.Caixa({0, 1.82f, 0}, {0.14f, 0.14f, 2.3f}, mad, Mat::Madeira);
    mb.Telhado({0, 1.9f, 0}, 1.5f, 2.2f, 0.8f, 0.25f, C(214, 106, 60), C(186, 88, 50), C(220, 205, 175));

    mb.DefineTransformacao(MatrixIdentity());
}

void AdicionaMoinhoCorpo(MalhaBuilder& mb, Vector3 pos, float yaw, Vector3* hubMundo) {
    const Matrix M = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(pos.x, pos.y, pos.z));
    mb.DefineTransformacao(M);

    const float oct = PI / 8.f;  // alinha uma face do octógono com o eixo +Z
    const Color pedra = C(140, 134, 128), pedraEsc = C(104, 100, 98);
    const Color reboco = C(228, 214, 186), rebocoCl = C(240, 228, 204);
    const Color mad = C(94, 64, 42), madEsc = C(66, 44, 30);
    const Color ard = C(96, 100, 170), ardCl = C(120, 118, 192);

    mb.Tronco({0, -0.7f, 0}, 2.55f, 2.35f, 1.5f, 8, pedraEsc, pedra, Mat::Muro, oct, true, false);
    mb.Tronco({0, 0.8f, 0}, 2.35f, 1.65f, 4.4f, 8, reboco, rebocoCl, Mat::Reboco, oct, false, false);
    mb.Tronco({0, 4.95f, 0}, 1.78f, 1.74f, 0.25f, 8, madEsc, mad, Mat::Madeira, oct, false, false);
    mb.Tronco({0, 5.2f, 0}, 2.1f, 0.f, 2.4f, 8, ard, ardCl, Mat::Telhado, oct, true, false);

    // Porta, degrau e janela
    mb.Caixa({0, 0.95f, 2.17f}, {0.95f, 1.9f, 0.22f}, madEsc, Mat::Madeira);
    mb.Caixa({0, -0.05f, 2.70f}, {1.5f, 0.30f, 0.60f}, pedra, Mat::Muro);
    mb.Caixa({0, 3.1f, 1.83f}, {0.70f, 0.90f, 0.16f}, madEsc, Mat::Madeira);
    mb.Caixa({0, 3.1f, 1.85f}, {0.50f, 0.70f, 0.20f}, Emissivo(C(255, 214, 140), 0.45f), Mat::Neutro);

    // Eixo que sai da torre
    mb.Caixa({0, 4.6f, 1.65f}, {0.36f, 0.36f, 1.0f}, madEsc, Mat::Madeira);

    if (hubMundo) *hubMundo = Vector3Transform({0, 4.6f, 2.05f}, M);
    mb.DefineTransformacao(MatrixIdentity());
}

void AdicionaMoinhoPas(MalhaBuilder& mb) {
    const Color madEsc = C(66, 44, 30), vela = C(236, 226, 200);

    mb.DefineTransformacao(MatrixIdentity());
    mb.Caixa({0, 0, 0}, {0.5f, 0.5f, 0.45f}, madEsc, Mat::Madeira);

    for (int k = 0; k < 4; ++k) {
        float a = float(k) * PI * 0.5f + PI / 8.f;
        mb.DefineTransformacao(MatrixRotateZ(a));
        mb.Caixa({0, 2.1f, 0}, {0.20f, 4.2f, 0.14f}, madEsc, Mat::Madeira);
        mb.Caixa({0.55f, 2.3f, 0.02f}, {0.9f, 2.8f, 0.05f}, vela, Mat::Reboco);
    }
    mb.DefineTransformacao(MatrixIdentity());
}