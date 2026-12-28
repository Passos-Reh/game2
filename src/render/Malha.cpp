#include "render/Malha.h"
#include <algorithm>
#include <cmath>

namespace {

float Hash3(Vector3 p) {
    float h = std::sin(p.x * 127.1f + p.y * 311.7f + p.z * 74.7f) * 43758.5453f;
    return h - std::floor(h);
}

Color Escala(Color c, float f) {
    auto ch = [f](unsigned char v) {
        return (unsigned char)Clamp(float(v) * f, 0.f, 255.f);
    };
    return {ch(c.r), ch(c.g), ch(c.b), c.a};
}

} // namespace

void MalhaBuilder::Tri(Vector3 a, Vector3 b, Vector3 c, Color ca, Color cb, Color cc,
                       Mat mat, Vector3 interior) {
    a = Vector3Transform(a, m_);
    b = Vector3Transform(b, m_);
    c = Vector3Transform(c, m_);
    interior = Vector3Transform(interior, m_);

    Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
    float len = Vector3Length(n);
    if (len < 1e-8f) return;  // triângulo degenerado (ex.: ponta do cone)
    n = Vector3Scale(n, 1.f / len);

    Vector3 centro = Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.f / 3.f);
    if (Vector3DotProduct(n, Vector3Subtract(centro, interior)) < 0.f) {
        std::swap(b, c);
        std::swap(cb, cc);
        n = Vector3Negate(n);
    }

    float f = 1.f + (Hash3(centro) - 0.5f) * 2.f * variacao_;
    v_.push_back({a, n, Escala(ca, f), (float)mat});
    v_.push_back({b, n, Escala(cb, f), (float)mat});
    v_.push_back({c, n, Escala(cc, f), (float)mat});
}

void MalhaBuilder::Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cor, Mat mat,
                        Vector3 interior) {
    Tri(a, b, c, cor, cor, cor, mat, interior);
    Tri(a, c, d, cor, cor, cor, mat, interior);
}

void MalhaBuilder::Caixa(Vector3 c, Vector3 t, Color cor, Mat mat) {
    const Vector3 h{t.x * 0.5f, t.y * 0.5f, t.z * 0.5f};
    Vector3 p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = {c.x + ((i & 1) ? h.x : -h.x),
                c.y + ((i & 2) ? h.y : -h.y),
                c.z + ((i & 4) ? h.z : -h.z)};
    static const int f[6][4] = {{1, 3, 7, 5}, {0, 2, 6, 4}, {2, 3, 7, 6},
                                {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 1, 3, 2}};
    for (const auto& q : f) Quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]], cor, mat, c);
}

void MalhaBuilder::Tronco(Vector3 base, float rB, float rT, float alt, int lados,
                          Color cB, Color cT, Mat mat, float giro,
                          bool tampaBase, bool tampaTopo) {
    const Vector3 in{base.x, base.y + alt * 0.5f, base.z};
    const Vector3 topo{base.x, base.y + alt, base.z};
    for (int i = 0; i < lados; ++i) {
        float a0 = giro + 2.f * PI * float(i) / float(lados);
        float a1 = giro + 2.f * PI * float(i + 1) / float(lados);
        Vector3 b0{base.x + rB * std::cos(a0), base.y, base.z + rB * std::sin(a0)};
        Vector3 b1{base.x + rB * std::cos(a1), base.y, base.z + rB * std::sin(a1)};
        Vector3 t0{base.x + rT * std::cos(a0), base.y + alt, base.z + rT * std::sin(a0)};
        Vector3 t1{base.x + rT * std::cos(a1), base.y + alt, base.z + rT * std::sin(a1)};

        Tri(b0, b1, t1, cB, cB, cT, mat, in);
        if (rT > 1e-4f) Tri(b0, t1, t0, cB, cT, cT, mat, in);
        if (tampaBase) Tri(base, b0, b1, cB, cB, cB, mat, in);
        if (tampaTopo && rT > 1e-4f) Tri(topo, t0, t1, cT, cT, cT, mat, in);
    }
}

void MalhaBuilder::Telhado(Vector3 o, float W, float D, float h, float beiral,
                           Color a, Color b, Color empena) {
    const float hw = W * 0.5f + beiral;
    const float hd = D * 0.5f + beiral;
    const Vector3 in{o.x, o.y + h * 0.25f, o.z};
    const int n = std::max(3, int(h / 0.32f));

    // Duas águas, em fileiras de telhas alternando as cores
    for (int lado = -1; lado <= 1; lado += 2) {
        for (int k = 0; k < n; ++k) {
            float t0 = float(k) / n, t1 = float(k + 1) / n;
            float y0 = h * t0, y1 = h * t1;
            float z0 = lado * hd * (1.f - t0), z1 = lado * hd * (1.f - t1);
            Color cor = (k % 2 == 0) ? a : b;
            Quad({o.x - hw, o.y + y0, o.z + z0}, {o.x + hw, o.y + y0, o.z + z0},
                 {o.x + hw, o.y + y1, o.z + z1}, {o.x - hw, o.y + y1, o.z + z1},
                 cor, Mat::Telhado, in);
        }
    }

    // Empenas (triângulos laterais)
    for (int sx = -1; sx <= 1; sx += 2) {
        Tri({o.x + sx * hw, o.y, o.z + hd}, {o.x + sx * hw, o.y, o.z - hd},
            {o.x + sx * hw, o.y + h, o.z}, empena, empena, empena, Mat::Reboco, in);
    }

    // Forro do beiral
    const Color forro{70, 48, 34, 255};
    Quad({o.x - hw, o.y, o.z + hd}, {o.x + hw, o.y, o.z + hd},
         {o.x + hw, o.y, o.z - hd}, {o.x - hw, o.y, o.z - hd}, forro, Mat::Madeira, in);

    // Cumeeira
    Caixa({o.x, o.y + h + 0.03f, o.z}, {2.f * hw + 0.1f, 0.16f, 0.32f}, Escala(a, 0.8f), Mat::Telhado);
}

void MalhaBuilder::Rocha(Vector3 c, Vector3 r, int lados, int aneis, float irr,
                         uint32_t semente, Color cor, Mat mat) {
    Rng rng(semente);
    std::vector<Vector3> pts(size_t(aneis) * lados);
    for (int j = 0; j < aneis; ++j) {
        float th = PI * float(j + 1) / float(aneis + 1);
        for (int i = 0; i < lados; ++i) {
            float ph = 2.f * PI * float(i) / float(lados) + rng.R(-0.15f, 0.15f);
            float k = 1.f + rng.R(-irr, irr);
            pts[size_t(j) * lados + i] = {c.x + r.x * std::sin(th) * std::cos(ph) * k,
                                          c.y + r.y * std::cos(th) * k,
                                          c.z + r.z * std::sin(th) * std::sin(ph) * k};
        }
    }
    const Vector3 topo{c.x, c.y + r.y * (1.f + rng.R(-irr, irr) * 0.5f), c.z};
    const Vector3 fundo{c.x, c.y - r.y * 0.8f, c.z};

    for (int i = 0; i < lados; ++i) {
        int i2 = (i + 1) % lados;
        Color ctopo = Escala(cor, 1.15f);
        Tri(topo, pts[i], pts[i2], ctopo, ctopo, ctopo, mat, c);
        for (int j = 0; j < aneis - 1; ++j) {
            Color cj = Escala(cor, 1.1f - 0.3f * float(j) / float(std::max(1, aneis - 1)));
            Quad(pts[size_t(j) * lados + i], pts[size_t(j) * lados + i2],
                 pts[size_t(j + 1) * lados + i2], pts[size_t(j + 1) * lados + i], cj, mat, c);
        }
        Color cb = Escala(cor, 0.8f);
        Tri(fundo, pts[size_t(aneis - 1) * lados + i], pts[size_t(aneis - 1) * lados + i2],
            cb, cb, cb, mat, c);
    }
}

Model MalhaBuilder::Gera() {
    if (v_.empty()) return Model{};

    Mesh m{};
    m.vertexCount = (int)v_.size();
    m.triangleCount = m.vertexCount / 3;
    m.vertices  = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
    m.normals   = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
    m.texcoords = (float*)MemAlloc(m.vertexCount * 2 * sizeof(float));
    m.colors    = (unsigned char*)MemAlloc(m.vertexCount * 4);

    for (int i = 0; i < m.vertexCount; ++i) {
        const V& v = v_[i];
        m.vertices[i * 3 + 0] = v.p.x; m.vertices[i * 3 + 1] = v.p.y; m.vertices[i * 3 + 2] = v.p.z;
        m.normals[i * 3 + 0]  = v.n.x; m.normals[i * 3 + 1]  = v.n.y; m.normals[i * 3 + 2]  = v.n.z;
        m.texcoords[i * 2 + 0] = v.mat;  // id do material (etapa 3)
        m.texcoords[i * 2 + 1] = 0.f;
        m.colors[i * 4 + 0] = v.c.r; m.colors[i * 4 + 1] = v.c.g;
        m.colors[i * 4 + 2] = v.c.b; m.colors[i * 4 + 3] = v.c.a;
    }
    UploadMesh(&m, false);
    return LoadModelFromMesh(m);
}

void LiberaModelo(Model& m) {
    if (m.meshCount > 0) UnloadModel(m);
    m = Model{};
}