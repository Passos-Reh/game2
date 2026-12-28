#include <raylib.h>
#include <raymath.h>
#include <cmath>
#include <string>
#include "anim/Personagem.h"
#include "build/Catalogo.h"
#include "build/Obra.h"
#include "build/Persistencia.h"
#include "build/Planejador.h"
#include "build/Projeto.h"
#include "physics/Fisica.h"
#include "render/Ceu.h"
#include "render/PosProcesso.h"
#include "world/Terreno.h"
#include "world/Vila.h"

namespace {

struct CameraJogo {
    Camera3D cam{};
    float distancia = 22.f;
    float pitch = 50.f * DEG2RAD;
    float yaw = 45.f * DEG2RAD;
    Vector3 alvo{0.f, 0.f, 0.f};

    CameraJogo() {
        cam.up = {0.f, 1.f, 0.f};
        cam.fovy = 40.f;
        cam.projection = CAMERA_PERSPECTIVE;
        Atualiza({0.f, 0.f, 0.f}, 0.f);
    }

    void Atualiza(Vector3 alvoDesejado, float dt) {
        float k = 1.f - std::exp(-8.f * dt);
        alvo = Vector3Lerp(alvo, alvoDesejado, k);
        distancia = Clamp(distancia - GetMouseWheelMove() * 2.f, 8.f, 55.f);
        if (IsKeyDown(KEY_Q)) yaw -= 1.5f * dt;
        if (IsKeyDown(KEY_E)) yaw += 1.5f * dt;
        Vector3 off = {distancia * std::cos(pitch) * std::sin(yaw),
                       distancia * std::sin(pitch),
                       distancia * std::cos(pitch) * std::cos(yaw)};
        cam.target = alvo;
        cam.position = Vector3Add(alvo, off);
    }
};

void Jogar() {
    Terreno terreno;
    Fisica fisica;
    fisica.CriaTerreno(terreno.Alturas().data(), Terreno::RES, Terreno::TAMANHO);

    PosProcesso pos(GetScreenWidth(), GetScreenHeight());
    pos.raio = 1;

    Shader toon = LoadShader("assets/shaders/toon.vs", "assets/shaders/toon.fs");
    toon.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(toon, "matModel");
    int locSol    = GetShaderLocation(toon, "dirSol");
    int locCam    = GetShaderLocation(toon, "posCamera");
    int locNevoa  = GetShaderLocation(toon, "corNevoa");
    int locLuzes  = GetShaderLocation(toon, "luzes[0]");
    int locNLuzes = GetShaderLocation(toon, "nLuzes");

    Vector3 sol = Vector3Normalize({-0.5f, -0.8f, -0.35f});
    SetShaderValue(toon, locSol, &sol, SHADER_UNIFORM_VEC3);
    const int locForcaNormal = GetShaderLocation(toon, "forcaNormal");
    const int locForcaRug = GetShaderLocation(toon, "forcaRugosidade");
    const int locForcaRuido = GetShaderLocation(toon, "forcaRuido");
    float forcaNormal = 1.f, forcaRug = 1.f, forcaRuido = 1.f;

    // Céu: HDRI em assets/hdri/ceu.hdr, ou procedural se o arquivo não existir
    Ceu ceu;
    ceu.CarregaHdri("assets/hdri/ceu.hdr");
    ceu.DefineSol(sol);

    terreno.GetModelo().materials[0].shader = toon;

    Vila vila(terreno, toon, fisica);
    fisica.OtimizaBroadPhase();

    Personagem personagem(toon);
    const Vector3 inicio = {0.f, terreno.Altura(0.f, -12.f) + 0.3f, -12.f};
    fisica.CriaPersonagem(inicio);

    // Projeto, obra e modo de planejamento
    Catalogo catalogo;
    const bool catalogoOk = catalogo.Carrega("assets/data/materiais.json");
    Projeto projeto(catalogo);
    Obra obra(catalogo, projeto, fisica);
    Planejador planej(toon, catalogo, projeto, obra, fisica);

    CameraJogo camera;
    std::string mensagem;
    float msgT = 0.f;

    // Primeira pessoa
    bool primeira = false;
    float yawOlhar = 0.f, pitchOlhar = 0.f;
    int pularQuadros = 0;   // ignora o salto do mouse logo após travar o cursor
    Camera3D camPP{};
    camPP.up = {0.f, 1.f, 0.f};
    camPP.fovy = 70.f;
    camPP.projection = CAMERA_PERSPECTIVE;
    const float ALTURA_OLHOS = 1.65f;

    const float DT_FIXO = 1.f / 60.f;
    float acumulador = 0.f;

    Vector3 posAnt = inicio, posAtual = inicio;
    Vector3 velH{0.f, 0.f, 0.f};
    float yaw = 0.f;
    float velSuave = 0.f;

    while (!WindowShouldClose()) {
        float dt = std::fmin(GetFrameTime(), 0.1f);

        if (IsWindowResized()) pos.Redimensiona(GetScreenWidth(), GetScreenHeight());
        if (IsKeyPressed(KEY_F1)) pos.ativo = !pos.ativo;
        if (IsKeyPressed(KEY_F2)) pos.raio = (int)Clamp((float)pos.raio - 1.f, 1.f, 5.f);
        if (IsKeyPressed(KEY_F3)) pos.raio = (int)Clamp((float)pos.raio + 1.f, 1.f, 5.f);
        if (catalogoOk && IsKeyPressed(KEY_B)) planej.Alterna();
        if (IsKeyPressed(KEY_F5)) obra.Reabastece(10.f);   // teste: +10 m³ de cada material
        if (IsKeyPressed(KEY_F4)) forcaRuido = (forcaRuido > 0.f) ? 0.f : 1.f;
        if (IsKeyPressed(KEY_F7)) forcaNormal = (forcaNormal > 0.f) ? 0.f : 1.f;
        if (IsKeyPressed(KEY_F8)) forcaRug = (forcaRug > 0.f) ? 0.f : 1.f;
        SetShaderValue(toon, locForcaNormal, &forcaNormal, SHADER_UNIFORM_FLOAT);
        SetShaderValue(toon, locForcaRug, &forcaRug, SHADER_UNIFORM_FLOAT);
        SetShaderValue(toon, locForcaRuido, &forcaRuido, SHADER_UNIFORM_FLOAT);

        const bool planejando = planej.Ativo();

        // Efeitos de cinema (só fora do modo projeto, que usa as teclas numéricas)
        if (!planejando) {
            if (IsKeyPressed(KEY_SIX))   pos.gradeAtiva = !pos.gradeAtiva;
            if (IsKeyPressed(KEY_SEVEN)) pos.bloomAtivo = !pos.bloomAtivo;
            if (IsKeyPressed(KEY_EIGHT)) ceu.AlternaHdri();
            if (IsKeyPressed(KEY_NINE))  pos.barras = !pos.barras;
            if (IsKeyPressed(KEY_MINUS)) pos.exposicao = Clamp(pos.exposicao - 0.1f, 0.4f, 3.0f);
            if (IsKeyPressed(KEY_EQUAL)) pos.exposicao = Clamp(pos.exposicao + 0.1f, 0.4f, 3.0f);
        }
        const Vector3 corNevoa = ceu.CorHorizonte();   // a névoa acompanha a cor do horizonte do céu
        SetShaderValue(toon, locNevoa, &corNevoa, SHADER_UNIFORM_VEC3);

        if (msgT > 0.f) msgT -= dt;
        if (IsKeyPressed(KEY_F6)) {
            mensagem = SalvaProjeto("saves/projeto.json", catalogo, projeto, obra)
                           ? "Projeto salvo em saves/projeto.json" : "Falha ao salvar o projeto";
            msgT = 3.f;
        }
        if (IsKeyPressed(KEY_F9)) {
            if (planej.Ativo()) mensagem = "Saia do modo projeto (B) para carregar";
            else if (CarregaProjeto("saves/projeto.json", catalogo, projeto, obra)) mensagem = "Projeto carregado";
            else mensagem = "Nao foi possivel carregar saves/projeto.json";
            msgT = 3.f;
        }

        const Vector3 posPrev = Vector3Lerp(posAnt, posAtual, acumulador / DT_FIXO);

        // Primeira pessoa: C alterna; o modo projeto sempre sai dela
        if (planejando && primeira) {
            primeira = false;
            EnableCursor();
        }
        if (!planejando && IsKeyPressed(KEY_C)) {
            primeira = !primeira;
            if (primeira) {
                yawOlhar = camera.yaw + PI;   // mantém a direção que a câmera olhava
                pitchOlhar = 0.f;
                pularQuadros = 2;
                DisableCursor();
            } else {
                camera.yaw = yawOlhar + PI;
                camera.alvo = {posPrev.x, posPrev.y + 1.0f, posPrev.z};
                EnableCursor();
            }
        }
        if (primeira) {
            if (pularQuadros > 0) {
                --pularQuadros;
            } else {
                const Vector2 d = GetMouseDelta();
                yawOlhar -= d.x * 0.0025f;
                pitchOlhar = Clamp(pitchOlhar - d.y * 0.0025f, -1.45f, 1.45f);
            }
        }

        // Obra: segurar F constrói a próxima peça da planta, perto do personagem
        EstadoObra eo;
        if (!planejando) eo = obra.Atualiza(dt, posPrev, IsKeyDown(KEY_F));

        // Entrada do personagem (desligada no modo projeto e enquanto martela)
        Vector3 alvoVel{0.f, 0.f, 0.f};
        if (!planejando && !eo.construindo) {
            Vector3 mov{0.f, 0.f, 0.f};
            Vector3 frente;
            if (primeira) {
                frente = {std::sin(yawOlhar), 0.f, std::cos(yawOlhar)};
            } else {
                frente = {camera.alvo.x - camera.cam.position.x, 0.f,
                          camera.alvo.z - camera.cam.position.z};
                frente = Vector3Normalize(frente);
            }
            Vector3 direita = {-frente.z, 0.f, frente.x};
            if (IsKeyDown(KEY_W)) mov = Vector3Add(mov, frente);
            if (IsKeyDown(KEY_S)) mov = Vector3Subtract(mov, frente);
            if (IsKeyDown(KEY_D)) mov = Vector3Add(mov, direita);
            if (IsKeyDown(KEY_A)) mov = Vector3Subtract(mov, direita);
            const float vMax = IsKeyDown(KEY_LEFT_SHIFT) ? 5.0f : 2.4f;
            if (Vector3Length(mov) > 0.f) alvoVel = Vector3Scale(Vector3Normalize(mov), vMax);
        }
        velH = Vector3MoveTowards(velH, alvoVel, 18.f * dt);

        // Direção do corpo: para onde olha (1ª pessoa), para a peça que constrói, ou para onde anda
        if (primeira) {
            yaw = yawOlhar;
        } else {
            float alvoYaw = yaw;
            bool girar = false;
            if (eo.construindo) {
                alvoYaw = std::atan2(eo.alvo.x - posPrev.x, eo.alvo.z - posPrev.z);
                girar = true;
            } else if (Vector3Length(velH) > 0.3f) {
                alvoYaw = std::atan2(velH.x, velH.z);
                girar = true;
            }
            if (girar) {
                float d = alvoYaw - yaw;
                while (d > PI) d -= 2.f * PI;
                while (d < -PI) d += 2.f * PI;
                yaw += d * (1.f - std::exp(-12.f * dt));
            }
        }

        acumulador += dt;
        bool passou = false;
        float velReal = 0.f;
        while (acumulador >= DT_FIXO) {
            posAnt = posAtual;
            fisica.AtualizaPersonagem(velH, DT_FIXO);
            fisica.Atualiza(DT_FIXO);
            posAtual = fisica.PosicaoPersonagem();
            acumulador -= DT_FIXO;

            Vector3 delta = Vector3Subtract(posAtual, posAnt);
            delta.y = 0.f;
            velReal = Vector3Length(delta) / DT_FIXO;
            passou = true;
        }
        if (passou) velSuave += (velReal - velSuave) * (1.f - std::exp(-10.f * dt));

        const Vector3 posRender = Vector3Lerp(posAnt, posAtual, acumulador / DT_FIXO);

        vila.Atualiza(dt);
        personagem.Atualiza(dt, velSuave, eo.construindo);

        planej.Atualiza(dt);
        if (primeira) {
            const float cp = std::cos(pitchOlhar);
            camPP.position = {posRender.x, posRender.y + ALTURA_OLHOS, posRender.z};
            camPP.target = Vector3Add(camPP.position,
                                      {cp * std::sin(yawOlhar), std::sin(pitchOlhar), cp * std::cos(yawOlhar)});
        } else if (!planejando) {
            camera.Atualiza({posRender.x, posRender.y + 1.0f, posRender.z}, dt);
        }
        const Camera3D& camAtiva = planejando ? planej.Camera() : (primeira ? camPP : camera.cam);

        SetShaderValue(toon, locCam, &camAtiva.position, SHADER_UNIFORM_VEC3);
        vila.EnviaLuzes(toon, locLuzes, locNLuzes, posRender);

        pos.Inicio();
            ClearBackground({200, 214, 230, 255});
            BeginMode3D(camAtiva);
                ceu.Desenha(camAtiva.position);
                DrawModel(terreno.GetModelo(), {0.f, 0.f, 0.f}, 1.f, WHITE);
                vila.DesenhaOpaco();
                if (!primeira) {
                    DrawCylinder({posRender.x, posRender.y + 0.04f, posRender.z}, 0.45f, 0.45f, 0.02f, 14,
                                 {20, 20, 40, 80});
                    personagem.Desenha(posRender, yaw);
                }
                planej.DesenhaMundo();
                vila.DesenhaTranslucido(camAtiva);
            EndMode3D();
        pos.Fim();

        BeginDrawing();
            ClearBackground(BLACK);
            pos.Desenha();
            DrawText("WASD mover | SHIFT correr | Q/E girar camera | Scroll zoom | B: projeto | F: construir | C: 1a pessoa",
                     12, 12, 18, DARKGRAY);
            DrawText(TextFormat("F1 filtro: %s | F2/F3 raio: %d | F5: +material (teste) | F6 salvar | F9 carregar | vel: %.1f m/s",
                                pos.ativo ? "ON" : "OFF", pos.raio, velSuave), 12, 36, 18, DARKGRAY);
            DrawFPS(12, 60);
            DrawText(TextFormat("F4 ruido: %s | F7 normais: %s | F8 rugosidade: %s",
                                forcaRuido > 0.f ? "ON" : "OFF", forcaNormal > 0.f ? "ON" : "OFF",
                                forcaRug > 0.f ? "ON" : "OFF"), 100, 60, 18, DARKGRAY);
            DrawText(TextFormat("6 cor: %s | 7 bloom: %s | 8 ceu: %s | 9 barras: %s | -/= exposicao: %.1f",
                                pos.gradeAtiva ? "ON" : "OFF", pos.bloomAtivo ? "ON" : "OFF",
                                ceu.UsaHdri() ? "HDRI" : "procedural", pos.barras ? "ON" : "OFF",
                                                                pos.exposicao), 12, GetScreenHeight() - 56, 18, DARKGRAY);
            planej.DesenhaHud(eo);
            if (msgT > 0.f) DrawText(mensagem.c_str(), 12, GetScreenHeight() - 30, 20, DARKGREEN);
            if (primeira) {   // mira no centro da tela
                const int cx = GetScreenWidth() / 2, cy = GetScreenHeight() / 2;
                DrawCircle(cx, cy, 3.f, {0, 0, 0, 120});
                DrawCircle(cx, cy, 2.f, {255, 255, 255, 220});
            }
        EndDrawing();
    }

    if (primeira) EnableCursor();
    UnloadShader(toon);
}

} // namespace

int main() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Vila Aconchegante - Fase 4");
    SetTargetFPS(144);
    Jogar();
    CloseWindow();
    return 0;
}