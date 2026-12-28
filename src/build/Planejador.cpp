#include "build/Planejador.h"
#include <algorithm>
#include <cmath>
#include <raymath.h>
#include "render/Malha.h"
#include "world/Layout.h"

namespace {

BoundingBox CaixaDe(const Peca& p) {
    const Vector3 mn{p.ix * GRADE, BASE_Y + p.iy * GRADE, p.iz * GRADE};
    return {mn, {mn.x + p.sx * GRADE, mn.y + p.sy * GRADE, mn.z + p.sz * GRADE}};
}

Color CorEstado(Estado e) {
    switch (e) {
        case Estado::Ok:        return {90, 200, 110, 255};
        case Estado::Atencao:   return {240, 190, 60, 255};
        case Estado::Falha:     return {230, 70, 60, 255};
        case Estado::Flutuante: return {170, 80, 210, 255};
    }
    return WHITE;
}

int Arredonda(float v) { return (int)std::lround(v); }

} // namespace

Planejador::Planejador(const Shader& toon, const Catalogo& cat, Projeto& projeto, Obra& obra, Fisica& fisica)
    : cat_(cat), projeto_(projeto), obra_(obra), toon_(toon), teste_(fisica, projeto, obra) {
    camera_.up = {0.f, 1.f, 0.f};
    camera_.fovy = 55.f;
    camera_.projection = CAMERA_PERSPECTIVE;
    AtualizaCamera();

    for (const auto& m : cat_.Materiais()) cubos_.push_back(CriaCubo(m.cor, m.visual));
    cuboNeutro_ = CriaCubo({255, 255, 255, 255}, (int)Mat::Neutro);
    cuboPedra_ = CriaCubo({132, 126, 120, 255}, (int)Mat::Muro);
    for (const auto& t : cat_.Tipos()) cortes_.push_back({t.sx, t.sy, t.sz});

    for (int i = 0; i < (int)cat_.Tipos().size(); ++i)
        if (cat_.Tipos()[i].id == "bloco") tipoBloco_ = i;
        for (int m = 0; m < NUM_MODOS; ++m) param_[m] = ParamPadrao(static_cast<Modo>(m));
}

Planejador::~Planejador() {
    teste_.Encerra();
    for (auto& c : cubos_) LiberaModelo(c);
    LiberaModelo(cuboNeutro_);
    LiberaModelo(cuboPedra_);
}

// Cubo de 1 m com o canto mínimo na origem; a escala vem do desenho
Model Planejador::CriaCubo(Color cor, int materialVisual) const {
    MalhaBuilder mb;
    mb.DefineVariacao(0.02f);
    mb.Caixa({0.5f, 0.5f, 0.5f}, {1.f, 1.f, 1.f}, cor, static_cast<Mat>(materialVisual));
    Model m = mb.Gera();
    m.materials[0].shader = toon_;
    return m;
}

void Planejador::DesenhaPeca(Model& modelo, const Peca& p, Color tint, float escalaY) const {
    const Vector3 pos{p.ix * GRADE, BASE_Y + p.iy * GRADE, p.iz * GRADE};
    const Vector3 esc{p.sx * GRADE, p.sy * GRADE * escalaY, p.sz * GRADE};
    DrawModelEx(modelo, pos, {0.f, 1.f, 0.f}, 0.f, esc, tint);
}

void Planejador::AtualizaCamera() {
    const float cp = std::cos(pitch_);
    const Vector3 f{cp * std::sin(yaw_), std::sin(pitch_), cp * std::cos(yaw_)};
    camera_.position = pos_;
    camera_.target = Vector3Add(pos_, f);
}

void Planejador::Alterna() {
    if (ativo_) {
        teste_.Encerra();   // sai do modo projeto restaurando tudo
    } else {
        obra_.Cancela();    // a obra em andamento é interrompida (material devolvido)
        projeto_.Analisa();
    }
    historico_.clear();
    ativo_ = !ativo_;
}

// Descobre onde a fantasma fica: no chão, em cima, embaixo ou ao lado da peça apontada
bool Planejador::CalculaAlvo() {
    temAlvo_ = false;
    alvoValido_ = false;
    hover_ = -1;
    grupo_.clear();

    const Ray ray = GetMouseRay(GetMousePosition(), camera_);
    float melhor = 1e9f;
    Vector3 pt{0.f, 0.f, 0.f}, nrm{0.f, 1.f, 0.f};
    bool achou = false;

    if (ray.direction.y < -1e-5f) {
        float t = (BASE_Y - ray.position.y) / ray.direction.y;
        if (t > 0.f && t < 120.f) {
            melhor = t;
            pt = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
            nrm = {0.f, 1.f, 0.f};
            achou = true;
        }
    }

    const auto& ps = projeto_.Pecas();
    for (int i = 0; i < (int)ps.size(); ++i) {
        RayCollision c = GetRayCollisionBox(ray, CaixaDe(ps[i]));
        if (c.hit && c.distance < melhor) {
            melhor = c.distance;
            pt = c.point;
            nrm = c.normal;
            achou = true;
            hover_ = i;
        }
    }
    if (!achou) return false;

    // Dimensões do que será colocado (peça com corte e giro, ou a caixa do conjunto)
    Peca ref;
    if (modo_ == Modo::Peca) {
        const auto& c = cortes_[tipo_];
        ref = projeto_.Cria(tipo_, material_, 0, 0, 0, girada_, c[0], c[1], c[2]);
    } else {
        DimensoesMacro(modo_, param_[(int)modo_], girada_, ref.sx, ref.sy, ref.sz);
    }

    const float cy = (pt.y - BASE_Y) / GRADE;
    int ix, iy, iz;

    if (nrm.y > 0.5f) {                       // chão ou topo de peça
        iy = Arredonda(cy);
        ix = Arredonda(pt.x / GRADE - ref.sx * 0.5f);
        iz = Arredonda(pt.z / GRADE - ref.sz * 0.5f);
    } else if (nrm.y < -0.5f) {               // por baixo de uma peça
        iy = Arredonda(cy) - ref.sy;
        ix = Arredonda(pt.x / GRADE - ref.sx * 0.5f);
        iz = Arredonda(pt.z / GRADE - ref.sz * 0.5f);
    } else if (std::fabs(nrm.x) > 0.5f) {     // lateral em X
        ix = (nrm.x > 0.f) ? Arredonda(pt.x / GRADE) : Arredonda(pt.x / GRADE) - ref.sx;
        iy = Arredonda(cy - ref.sy * 0.5f);
        iz = Arredonda(pt.z / GRADE - ref.sz * 0.5f);
    } else {                                  // lateral em Z
        iz = (nrm.z > 0.f) ? Arredonda(pt.z / GRADE) : Arredonda(pt.z / GRADE) - ref.sz;
        iy = Arredonda(cy - ref.sy * 0.5f);
        ix = Arredonda(pt.x / GRADE - ref.sx * 0.5f);
    }
    iy += offset_;

    // Imã de emenda: mesma peça e material, topo a topo -> alinha com a peça apontada
    if (modo_ == Modo::Peca && hover_ >= 0) {
        const Peca& t = projeto_.Pecas()[hover_];
        if (t.tipo == tipo_ && t.material == material_) {
            if (std::fabs(nrm.x) > 0.5f && ref.sy == t.sy && ref.sz == t.sz) {
                iy = t.iy; iz = t.iz;
            } else if (std::fabs(nrm.z) > 0.5f && ref.sy == t.sy && ref.sx == t.sx) {
                iy = t.iy; ix = t.ix;
            } else if (nrm.y > 0.5f && ref.sx == t.sx && ref.sz == t.sz) {
                ix = t.ix; iz = t.iz; iy = t.iy + t.sy;
            }
        }
    }

    if (modo_ == Modo::Peca) {
        const auto& c = cortes_[tipo_];
        grupo_.push_back(projeto_.Cria(tipo_, material_, ix, iy, iz, girada_, c[0], c[1], c[2]));
    } else if (tipoBloco_ >= 0) {
        grupo_ = GeraMacro(projeto_, tipoBloco_, material_, modo_, param_[(int)modo_],
                           ix, iy, iz, girada_, espelhada_);
    }

    temAlvo_ = !grupo_.empty();
    alvoValido_ = temAlvo_;
    for (const Peca& g : grupo_)
        if (!projeto_.PodeColocar(g)) alvoValido_ = false;
    return true;
}

void Planejador::Atualiza(float dt) {
    if (!ativo_) return;
    if (avisoT_ > 0.f) avisoT_ -= dt;

    // Câmera livre: botão direito gira, WASD voa, Q/E desce/sobe, SHIFT acelera
    const bool olhando = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (olhando) {
        Vector2 d = GetMouseDelta();
        yaw_ -= d.x * 0.004f;
        pitch_ = Clamp(pitch_ - d.y * 0.004f, -1.5f, 1.5f);
    }
    const float cp = std::cos(pitch_);
    const Vector3 f{cp * std::sin(yaw_), std::sin(pitch_), cp * std::cos(yaw_)};
    const Vector3 direita = Vector3Normalize(Vector3CrossProduct(f, {0.f, 1.f, 0.f}));
    const float vel = IsKeyDown(KEY_LEFT_SHIFT) ? 24.f : 8.f;

    Vector3 mov{0.f, 0.f, 0.f};
    if (IsKeyDown(KEY_W)) mov = Vector3Add(mov, f);
    if (IsKeyDown(KEY_S)) mov = Vector3Subtract(mov, f);
    if (IsKeyDown(KEY_D)) mov = Vector3Add(mov, direita);
    if (IsKeyDown(KEY_A)) mov = Vector3Subtract(mov, direita);
    if (IsKeyDown(KEY_E)) mov.y += 1.f;
    if (IsKeyDown(KEY_Q)) mov.y -= 1.f;
    if (Vector3Length(mov) > 0.f)
        pos_ = Vector3Add(pos_, Vector3Scale(Vector3Normalize(mov), vel * dt));
    pos_.y = std::max(pos_.y, 1.0f);
    AtualizaCamera();

    // Teste de queda (T liga e desliga)
    if (IsKeyPressed(KEY_T)) {
        if (teste_.Ativo()) teste_.Encerra();
        else if (!projeto_.Pecas().empty()) teste_.Inicia();
    }
    teste_.Atualiza(dt);
    if (teste_.Ativo()) {            // sem edição durante o teste
        temAlvo_ = false;
        grupo_.clear();
        hover_ = -1;
        return;
    }

    // Seleção: 1..N peça, K modo (peça/escada/telhado), M material, R girar, F espelhar, V tensão
    const int nTipos = (int)cat_.Tipos().size();
    for (int k = 0; k < nTipos && k < 9; ++k)
        if (IsKeyPressed(KEY_ONE + k)) { tipo_ = k; modo_ = Modo::Peca; }
        if (IsKeyPressed(KEY_K)) modo_ = static_cast<Modo>(((int)modo_ + 1) % NUM_MODOS);
    if (IsKeyPressed(KEY_M)) material_ = (material_ + 1) % (int)cat_.Materiais().size();
    if (IsKeyPressed(KEY_R)) girada_ = !girada_;
    if (IsKeyPressed(KEY_F)) espelhada_ = !espelhada_;
    if (IsKeyPressed(KEY_V)) vistaTensao_ = !vistaTensao_;

    const float roda = GetMouseWheelMove();
    if (roda > 0.5f || IsKeyPressed(KEY_PAGE_UP)) ++offset_;
    if (roda < -0.5f || IsKeyPressed(KEY_PAGE_DOWN)) --offset_;

    if (modo_ == Modo::Peca) {
        // Cortes da peça (em células de 0,5 m): setas = largura e altura, vírgula/ponto = profundidade
        const TipoPeca& tp = cat_.Tipos()[tipo_];
        const int maximo[3] = {tp.sx, tp.sy, tp.sz};
        auto& corte = cortes_[tipo_];
        auto ajusta = [&](int eixo, int delta) { corte[eixo] = std::clamp(corte[eixo] + delta, 1, maximo[eixo]); };
        if (IsKeyPressed(KEY_RIGHT)) ajusta(0, +1);
        if (IsKeyPressed(KEY_LEFT))  ajusta(0, -1);
        if (IsKeyPressed(KEY_UP))    ajusta(1, +1);
        if (IsKeyPressed(KEY_DOWN))  ajusta(1, -1);
        if (IsKeyPressed(KEY_PERIOD)) ajusta(2, +1);
        if (IsKeyPressed(KEY_COMMA))  ajusta(2, -1);
        if (IsKeyPressed(KEY_ZERO)) corte = {maximo[0], maximo[1], maximo[2]};
        if (IsKeyPressed(KEY_H)) {       // metade da maior dimensão (liga/desliga)
            int eixo = 0;
            for (int k = 1; k < 3; ++k) if (maximo[k] > maximo[eixo]) eixo = k;
            corte[eixo] = (corte[eixo] == maximo[eixo]) ? std::max(1, maximo[eixo] / 2) : maximo[eixo];
        }
    } else {
        // Escada e telhado: setas ajustam os parâmetros do conjunto
        ParamMacro& pm = param_[(int)modo_];
        if (IsKeyPressed(KEY_RIGHT)) ++pm.a;
        if (IsKeyPressed(KEY_LEFT))  --pm.a;
        if (IsKeyPressed(KEY_UP))    ++pm.b;
        if (IsKeyPressed(KEY_DOWN))  --pm.b;
        LimitaParam(modo_, pm);
    }

    CalculaAlvo();

    // Colocar (peça avulsa ou o conjunto inteiro)
    if (!olhando && temAlvo_ && alvoValido_ && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (const Peca& g : grupo_) projeto_.Adiciona(g);
        historico_.push_back({true, grupo_});
        projeto_.Analisa();
    }

    // Remover: planta sai direto; peça pronta só se nada pronto se apoiar nela
    if (IsKeyPressed(KEY_X) && hover_ >= 0) {
        const Peca alvoRemocao = projeto_.Pecas()[hover_];
        if (!alvoRemocao.pronta) {
            historico_.push_back({false, {alvoRemocao}});
            projeto_.Remove(hover_);
            projeto_.Analisa();
        } else if (!obra_.Demole(hover_)) {
            aviso_ = "Nao da para demolir: ha pecas prontas apoiadas nela";
            avisoT_ = 3.f;
        }
    }

    // Desfazer
    if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Z) && !historico_.empty()) {
        Op op = historico_.back();
        historico_.pop_back();
        if (op.adicao) {
            for (size_t k = 0; k < op.pecas.size(); ++k) projeto_.RemoveUltima();
        } else {
            for (const Peca& p : op.pecas) projeto_.Adiciona(p);
        }
        projeto_.Analisa();
    }
}

void Planejador::DesenhaMundo() {
    const auto& ps = projeto_.Pecas();
    const auto& rs = projeto_.Resultados();
    const bool teste = teste_.Ativo();
    const int emObra = obra_.EmConstrucao();
    const Color azul{110, 170, 255, 255};

    // 1) Peças sólidas (prontas, em obra e, no modo projeto, as plantas)
    for (int i = 0; i < (int)ps.size(); ++i) {
        const Peca& p = ps[i];

        if (teste) {   // posições vêm do Jolt
            Model& m = cubos_[p.material];
            m.transform = teste_.Matriz(i);
            DrawModel(m, {0.f, 0.f, 0.f}, 1.f, WHITE);
            m.transform = MatrixIdentity();
            continue;
        }

        const bool solida = p.pronta || i == emObra || ativo_;
        if (!solida) continue;

        const bool tensao = ativo_ && vistaTensao_ && i < (int)rs.size();
        Model* modelo = tensao ? &cuboNeutro_ : &cubos_[p.material];
        const Color tint = tensao ? CorEstado(rs[i].estado) : WHITE;
        const float esc = (i == emObra) ? Clamp(obra_.Progresso(), 0.03f, 1.f) : 1.f;

        DesenhaPeca(*modelo, p, tint, esc);
        if (p.iy == 0) {   // fundação de pedra gerada sob peças do nível 0
            DrawModelEx(cuboPedra_, {p.ix * GRADE - 0.1f, -0.5f, p.iz * GRADE - 0.1f},
                        {0.f, 1.f, 0.f}, 0.f,
                        {p.sx * GRADE + 0.2f, 0.5f + BASE_Y, p.sz * GRADE + 0.2f}, WHITE);
        }
        if (!p.pronta && ativo_) DrawBoundingBox(CaixaDe(p), azul);
    }

    if (!teste) DesenhaEmendas();
    if (!teste) DesenhaLigacoes();

    // 2) Plantas (ainda não construídas) como fantasmas azuis, fora do modo projeto
    if (!teste && !ativo_) {
        for (int i = 0; i < (int)ps.size(); ++i) {
            const Peca& p = ps[i];
            if (p.pronta || i == emObra) continue;
            DesenhaPeca(cuboNeutro_, p, {110, 170, 255, 70});
            DrawBoundingBox(CaixaDe(p), {110, 170, 255, 200});
        }
    }

    if (!ativo_) return;

    // Lote do jogador: grade de 1 m e marcos nos cantos
    const Color grade{255, 255, 255, 60};
    for (float x = Layout::PLOT_X0; x <= Layout::PLOT_X1 + 0.01f; x += 1.f)
        DrawLine3D({x, 0.03f, Layout::PLOT_Z0}, {x, 0.03f, Layout::PLOT_Z1}, grade);
    for (float z = Layout::PLOT_Z0; z <= Layout::PLOT_Z1 + 0.01f; z += 1.f)
        DrawLine3D({Layout::PLOT_X0, 0.03f, z}, {Layout::PLOT_X1, 0.03f, z}, grade);

    const Color borda{255, 214, 90, 255};
    const float xs[2] = {Layout::PLOT_X0, Layout::PLOT_X1};
    const float zs[2] = {Layout::PLOT_Z0, Layout::PLOT_Z1};
    for (float x : xs)
        for (float z : zs) DrawCube({x, 0.5f, z}, 0.14f, 1.0f, 0.14f, borda);
    DrawLine3D({xs[0], 0.06f, zs[0]}, {xs[1], 0.06f, zs[0]}, borda);
    DrawLine3D({xs[1], 0.06f, zs[0]}, {xs[1], 0.06f, zs[1]}, borda);
    DrawLine3D({xs[1], 0.06f, zs[1]}, {xs[0], 0.06f, zs[1]}, borda);
    DrawLine3D({xs[0], 0.06f, zs[1]}, {xs[0], 0.06f, zs[0]}, borda);

    if (teste) return;

    // Fantasma (verde = pode, vermelho = não pode); no conjunto, desenha todas as peças
    if (temAlvo_) {
        const Color fill = alvoValido_ ? Color{90, 220, 120, 130} : Color{230, 70, 60, 130};
        const Color fio = alvoValido_ ? Color{90, 220, 120, 255} : Color{230, 70, 60, 255};
        for (const Peca& g : grupo_) {
            DesenhaPeca(cuboNeutro_, g, fill);
            DrawBoundingBox(CaixaDe(g), fio);
        }
    }
    if (hover_ >= 0 && hover_ < (int)ps.size()) DrawBoundingBox(CaixaDe(ps[hover_]), WHITE);
}

void Planejador::DesenhaHud(const EstadoObra& eo) const {
    const auto& mats = cat_.Materiais();
    const auto& tipos = cat_.Tipos();
    if (mats.empty() || tipos.empty()) return;

    // Estoque e andamento da obra (sempre visíveis)
    std::string linha = "Estoque:";
    for (int k = 0; k < (int)mats.size(); ++k)
        linha += TextFormat("  %s %.1f m3", mats[k].nome.c_str(), obra_.Estoque(k));
    linha += TextFormat("   |   Obra: %d/%d pecas prontas", obra_.NumProntas(), obra_.NumPlanejadas());
    DrawText(linha.c_str(), 12, 84, 18, DARKBROWN);

    int y = 112;

    if (!ativo_) {
        if (eo.construindo) {
            DrawText("Construindo...", 12, y, 20, DARKBLUE);
            DrawRectangle(12, y + 26, 220, 14, LIGHTGRAY);
            DrawRectangle(12, y + 26, (int)(220 * obra_.Progresso()), 14, ORANGE);
        } else if (eo.semMaterial) {
            DrawText("Material insuficiente (F5 reabastece, so para teste)", 12, y, 20, MAROON);
        } else if (eo.longe) {
            DrawText("Aproxime-se da peca (ate 10 m) e segure F", 12, y, 20, MAROON);
        } else if (eo.proxima >= 0) {
            DrawText("Segure F para construir a proxima peca da planta", 12, y, 20, DARKBLUE);
        } else if (obra_.NumPlanejadas() == 0) {
            DrawText("Aperte B para projetar uma estrutura no lote (sul da vila)", 12, y, 20, DARKGRAY);
        } else if (obra_.NumProntas() < obra_.NumPlanejadas()) {
            DrawText("Ha pecas sem apoio construivel (flutuando ou aguardando as de baixo)", 12, y, 20, MAROON);
        }
        return;
    }

    // Modo projeto
    DrawText("MODO PROJETO  (B para sair)", 12, y, 20, DARKBLUE);
    y += 26;

    if (teste_.Ativo()) {
        DrawText(TextFormat("TESTE DE QUEDA em andamento: %d pecas cairam  (T para voltar ao projeto)",
                            teste_.NumQuedas()), 12, y, 20, MAROON);
        return;
    }

    if (modo_ == Modo::Peca) {
        const auto& c = cortes_[tipo_];
        DrawText(TextFormat("Peca [1-%d]: %s   Material [M]: %s   Giro [R]: %s   Altura [scroll]: %+d",
                            (int)tipos.size(), tipos[tipo_].nome.c_str(), mats[material_].nome.c_str(),
                            girada_ ? "90" : "0", offset_),
                 12, y, 18, DARKGRAY);
        y += 22;
        DrawText(TextFormat("Tamanho (largura x altura x profundidade): %.1f x %.1f x %.1f m   "
                            "[setas e , . ajustam | H: metade | 0: cheio]",
                            c[0] * GRADE, c[1] * GRADE, c[2] * GRADE), 12, y, 18, DARKGRAY);
        y += 22;
        } else {
        if (tipoBloco_ < 0) {
            DrawText("Falta o tipo \"bloco\" no materiais.json", 12, y, 18, MAROON);
        } else {
            DrawText(DescricaoMacro(modo_, param_[(int)modo_], mats[material_].nome.c_str()).c_str(),
                     12, y, 18, DARKGRAY);
        }
        y += 22;
    }
    DrawText("Esq: colocar | X: remover/demolir | Ctrl+Z: desfazer | V: tensao | T: teste | K: peca/escada/telhado",
             12, y, 18, DARKGRAY);
    y += 22;
    DrawText("Dir + mouse: olhar | WASD: voar | Q/E: descer/subir | SHIFT: rapido", 12, y, 18, DARKGRAY);
    y += 26;

    DrawText(TextFormat("Pecas: %d   Massa: %.0f kg   Custo: %.0f moedas",
                        (int)projeto_.Pecas().size(), projeto_.MassaTotal(), projeto_.CustoTotal()),
             12, y, 18, DARKGRAY);
    y += 24;

    if (projeto_.NumEmendas() > 0) {
        DrawText(TextFormat("Emendas: %d (%d fracas: no meio do vao, sem transferir esforco)",
                            projeto_.NumEmendas(), projeto_.NumEmendasFracas()),
                 12, y, 18, projeto_.NumEmendasFracas() > 0 ? ORANGE : DARKGRAY);
        y += 24;
    }
    if (projeto_.NumLigacoes() > 0) {
        DrawText(TextFormat("Ligacoes pilar-peca: %d", projeto_.NumLigacoes()), 12, y, 18, DARKGRAY);
        y += 24;
    }

    if (projeto_.NumFalhas() > 0 || projeto_.NumFlutuantes() > 0) {
        DrawText(TextFormat("ATENCAO: a estrutura vai ruir (%d pecas no limite, %d flutuando)",
                            projeto_.NumFalhas(), projeto_.NumFlutuantes()), 12, y, 20, MAROON);
    } else if (projeto_.NumAtencao() > 0) {
        DrawText(TextFormat("Estavel, mas %d pecas estao perto do limite", projeto_.NumAtencao()),
                 12, y, 20, ORANGE);
    } else if (!projeto_.Pecas().empty()) {
        DrawText("Estrutura estavel", 12, y, 20, DARKGREEN);
    }

    if (avisoT_ > 0.f) DrawText(aviso_.c_str(), 12, y + 28, 20, MAROON);
}

// Cinta com parafusos (madeira) ou faixa de argamassa (pedra) em cada emenda
void Planejador::DesenhaEmendas() const {
    const auto& ps = projeto_.Pecas();
    const int emObra = obra_.EmConstrucao();

    auto caixa = [&](float cx, float cy, float cz, float sx, float sy, float sz, Color cor) {
        DrawModelEx(cuboNeutro_, {cx - sx * 0.5f, cy - sy * 0.5f, cz - sz * 0.5f},
                    {0.f, 1.f, 0.f}, 0.f, {sx, sy, sz}, cor);
    };

    for (const Emenda& e : projeto_.Emendas()) {
        const Peca& A = ps[e.a];
        const Peca& B = ps[e.b];
        if (!ativo_ && !(A.pronta && B.pronta)) continue;
        if (e.a == emObra || e.b == emObra) continue;

        const bool pedra = cat_.Materiais()[A.material].visual == 2;
        Color cinta = pedra ? Color{205, 200, 190, 255} : Color{72, 68, 66, 255};
        if (ativo_ && !e.valida) cinta = {235, 120, 50, 255};   // emenda fraca (meio do vão)
        const Color parafuso{30, 28, 28, 255};

        const float c[3] = {e.centro.x, e.centro.y, e.centro.z};
        const float f[3] = {e.face.x, e.face.y, e.face.z};
        float s[3];
        for (int o = 0; o < 3; ++o) s[o] = (o == e.eixo) ? 0.26f : f[o] + 0.07f;
        caixa(c[0], c[1], c[2], s[0], s[1], s[2], cinta);
        if (pedra) continue;

        auto parafusa = [&](const float p[3]) { caixa(p[0], p[1], p[2], 0.07f, 0.07f, 0.07f, parafuso); };

        if (e.eixo == 1) {                       // pilar: 4 parafusos ao redor
            for (int h : {0, 2}) {
                for (float lado : {-1.f, 1.f}) {
                    float p[3] = {c[0], c[1], c[2]};
                    p[h] += lado * (f[h] * 0.5f + 0.055f);
                    parafusa(p);
                }
            }
        } else {                                  // horizontal: 2 em cada lado + 2 no topo
            const int h = (e.eixo == 0) ? 2 : 0;
            for (float dk : {-0.08f, 0.08f}) {
                for (float lado : {-1.f, 1.f}) {
                    float p[3] = {c[0], c[1], c[2]};
                    p[e.eixo] += dk;
                    p[h] += lado * (f[h] * 0.5f + 0.055f);
                    parafusa(p);
                }
                float t[3] = {c[0], c[1], c[2]};
                t[e.eixo] += dk;
                t[1] += f[1] * 0.5f + 0.055f;
                parafusa(t);
            }
        }
    }
}

// Braçadeira no pilar + chapa de apoio sob a peça horizontal + parafusos
void Planejador::DesenhaLigacoes() const {
    const auto& ps = projeto_.Pecas();
    const int emObra = obra_.EmConstrucao();

    auto caixa = [&](float cx, float cy, float cz, float sx, float sy, float sz, Color cor) {
        DrawModelEx(cuboNeutro_, {cx - sx * 0.5f, cy - sy * 0.5f, cz - sz * 0.5f},
                    {0.f, 1.f, 0.f}, 0.f, {sx, sy, sz}, cor);
    };

    for (const Ligacao& l : projeto_.Ligacoes()) {
        const Peca& P = ps[l.pilar];
        const Peca& O = ps[l.outra];
        if (!ativo_ && !(P.pronta && O.pronta)) continue;
        if (l.pilar == emObra || l.outra == emObra) continue;

        const bool pedra = cat_.Materiais()[P.material].visual == 2;
        const Color braco = pedra ? Color{205, 200, 190, 255} : Color{72, 68, 66, 255};
        const Color chapa = pedra ? Color{185, 180, 170, 255} : Color{96, 92, 90, 255};
        const Color parafuso{30, 28, 28, 255};

        const float yc = l.centro.y;
        const float px = (P.ix + P.sx * 0.5f) * GRADE;
        const float pz = (P.iz + P.sz * 0.5f) * GRADE;
        const float lx = P.sx * GRADE + 0.06f, lz = P.sz * GRADE + 0.06f;
        const float yColar = l.pilarEmbaixo ? yc - 0.08f : yc + 0.08f;

        caixa(px, yColar, pz, lx, 0.16f, lz, braco);
        caixa(l.centro.x, yc, l.centro.z, l.tamanho.x + 0.08f, 0.05f, l.tamanho.z + 0.08f, chapa);
        if (pedra) continue;

        for (float lado : {-1.f, 1.f}) {
            caixa(px + lado * (lx * 0.5f + 0.02f), yColar, pz, 0.07f, 0.07f, 0.07f, parafuso);
            caixa(px, yColar, pz + lado * (lz * 0.5f + 0.02f), 0.07f, 0.07f, 0.07f, parafuso);
        }
    }
}