#include "physics/Fisica.h"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <raymath.h>
#include <algorithm>
#include <thread>
#include <vector>

using namespace JPH;
using namespace JPH::literals;

namespace {
namespace Camadas {
constexpr ObjectLayer ESTATICO = 0, DINAMICO = 1, TOTAL = 2;
}
namespace CamadasBP {
constexpr BroadPhaseLayer ESTATICO(0), DINAMICO(1);
constexpr uint TOTAL = 2;
}
}

struct Fisica::Impl {
    std::unique_ptr<TempAllocatorImpl> alocador;
    std::unique_ptr<JobSystemThreadPool> jobs;
    ObjectLayerPairFilterTable filtroPar{Camadas::TOTAL};
    BroadPhaseLayerInterfaceTable bpInterface{Camadas::TOTAL, CamadasBP::TOTAL};
    std::unique_ptr<ObjectVsBroadPhaseLayerFilterTable> filtroOvBP;
    PhysicsSystem sistema;
    std::vector<BodyID> corpos;        // corpos com handle (obra e teste de queda)
    Ref<CharacterVirtual> personagem;  // declarado depois do sistema: é destruído antes dele
};

Fisica::Fisica() {
    // O alocador do Jolt precisa existir ANTES de qualquer objeto Jolt ser construído
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory();
    RegisterTypes();

    p_ = std::make_unique<Impl>();

    p_->filtroPar.EnableCollision(Camadas::DINAMICO, Camadas::ESTATICO);
    p_->filtroPar.EnableCollision(Camadas::DINAMICO, Camadas::DINAMICO);
    p_->bpInterface.MapObjectToBroadPhaseLayer(Camadas::ESTATICO, CamadasBP::ESTATICO);
    p_->bpInterface.MapObjectToBroadPhaseLayer(Camadas::DINAMICO, CamadasBP::DINAMICO);
    p_->filtroOvBP = std::make_unique<ObjectVsBroadPhaseLayerFilterTable>(
        p_->bpInterface, CamadasBP::TOTAL, p_->filtroPar, Camadas::TOTAL);

    p_->alocador = std::make_unique<TempAllocatorImpl>(16 * 1024 * 1024);
    p_->jobs = std::make_unique<JobSystemThreadPool>(
        cMaxPhysicsJobs, cMaxPhysicsBarriers,
        std::max(1u, std::thread::hardware_concurrency() - 1));

    p_->sistema.Init(8192, 0, 8192, 8192, p_->bpInterface, *p_->filtroOvBP, p_->filtroPar);
    p_->sistema.SetGravity(Vec3(0, -9.81f, 0));
}

Fisica::~Fisica() {
    p_.reset();
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance = nullptr;
}

void Fisica::CriaTerreno(const float* alturas, int res, float tamanho) {
    const float passo = tamanho / float(res - 1);
    HeightFieldShapeSettings cfg(alturas,
                                 Vec3(-tamanho * 0.5f, 0, -tamanho * 0.5f),
                                 Vec3(passo, 1.0f, passo), (uint32)res);
    auto r = cfg.Create();
    if (r.HasError()) {
        TraceLog(LOG_ERROR, "Jolt HeightField: %s", r.GetError().c_str());
        return;
    }
    BodyCreationSettings corpo(r.Get(), RVec3::sZero(), Quat::sIdentity(),
                               EMotionType::Static, Camadas::ESTATICO);
    p_->sistema.GetBodyInterface().CreateAndAddBody(corpo, EActivation::DontActivate);
}

void Fisica::CriaCaixaEstatica(Vector3 c, Vector3 meias, float yaw) {
    BodyCreationSettings cfg(new BoxShape(Vec3(meias.x, meias.y, meias.z), 0.02f),
                             RVec3(c.x, c.y, c.z), Quat::sRotation(Vec3::sAxisY(), yaw),
                             EMotionType::Static, Camadas::ESTATICO);
    p_->sistema.GetBodyInterface().CreateAndAddBody(cfg, EActivation::DontActivate);
}

void Fisica::CriaCilindroEstatico(Vector3 base, float altura, float raio) {
    const float meia = std::max(0.03f, altura * 0.5f);
    BodyCreationSettings cfg(new CylinderShape(meia, std::max(0.03f, raio), 0.02f),
                             RVec3(base.x, base.y + meia, base.z), Quat::sIdentity(),
                             EMotionType::Static, Camadas::ESTATICO);
    p_->sistema.GetBodyInterface().CreateAndAddBody(cfg, EActivation::DontActivate);
}

void Fisica::OtimizaBroadPhase() { p_->sistema.OptimizeBroadPhase(); }

int Fisica::CriaCorpoCaixa(Vector3 c, Vector3 meias, float massaKg, bool convertivel) {
    BodyCreationSettings cfg(new BoxShape(Vec3(meias.x, meias.y, meias.z), 0.02f),
                             RVec3(c.x, c.y, c.z), Quat::sIdentity(),
                             EMotionType::Static, Camadas::ESTATICO);
    if (convertivel) {
        // Pode virar dinâmico depois (teste de queda), com a massa vinda do projeto
        cfg.mAllowDynamicOrKinematic = true;
        cfg.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
        cfg.mMassPropertiesOverride.mMass = std::max(massaKg, 1.0f);
    }
    cfg.mFriction = 0.7f;
    cfg.mRestitution = 0.05f;
    BodyID id = p_->sistema.GetBodyInterface().CreateAndAddBody(cfg, EActivation::DontActivate);
    p_->corpos.push_back(id);
    return (int)p_->corpos.size() - 1;
}

void Fisica::SoltaCorpo(int h) {
    if (h < 0 || h >= (int)p_->corpos.size() || p_->corpos[h].IsInvalid()) return;
    BodyInterface& bi = p_->sistema.GetBodyInterface();
    bi.SetObjectLayer(p_->corpos[h], Camadas::DINAMICO);
    bi.SetMotionType(p_->corpos[h], EMotionType::Dynamic, EActivation::Activate);
}

void Fisica::RemoveCorpo(int h) {
    if (h < 0 || h >= (int)p_->corpos.size() || p_->corpos[h].IsInvalid()) return;
    BodyInterface& bi = p_->sistema.GetBodyInterface();
    bi.RemoveBody(p_->corpos[h]);
    bi.DestroyBody(p_->corpos[h]);
    p_->corpos[h] = BodyID();
}

::Matrix Fisica::MatrizCorpo(int h, Vector3 tamanho) const {
    if (h < 0 || h >= (int)p_->corpos.size() || p_->corpos[h].IsInvalid()) return MatrixIdentity();
    const BodyInterface& bi = p_->sistema.GetBodyInterface();
    const RVec3 c = bi.GetCenterOfMassPosition(p_->corpos[h]);
    const Quat q = bi.GetRotation(p_->corpos[h]);
    const Quaternion rq{q.GetX(), q.GetY(), q.GetZ(), q.GetW()};

    // Cubo [0,1]³ -> centraliza -> escala -> gira -> leva para a posição do corpo
    ::Matrix m = MatrixTranslate(-0.5f, -0.5f, -0.5f);
    m = MatrixMultiply(m, MatrixScale(tamanho.x, tamanho.y, tamanho.z));
    m = MatrixMultiply(m, QuaternionToMatrix(rq));
    m = MatrixMultiply(m, MatrixTranslate((float)c.GetX(), (float)c.GetY(), (float)c.GetZ()));
    return m;
}

void Fisica::CriaPersonagem(Vector3 pos, float altura, float raio) {
    // Cápsula deslocada para que a origem do personagem fique nos pés
    const float meia = 0.5f * altura - raio;
    RefConst<Shape> capsula = new CapsuleShape(meia, raio);
    RefConst<Shape> forma = RotatedTranslatedShapeSettings(
        Vec3(0, meia + raio, 0), Quat::sIdentity(), capsula).Create().Get();

    Ref<CharacterVirtualSettings> cfg = new CharacterVirtualSettings();
    cfg->mShape = forma;
    cfg->mUp = Vec3::sAxisY();
    cfg->mSupportingVolume = Plane(Vec3::sAxisY(), -raio);  // só a parte de baixo apoia
    cfg->mMaxSlopeAngle = DegreesToRadians(50.0f);
    cfg->mMass = 70.0f;
    cfg->mMaxStrength = 100.0f;

    p_->personagem = new CharacterVirtual(cfg, RVec3(pos.x, pos.y, pos.z),
                                          Quat::sIdentity(), &p_->sistema);
}

void Fisica::AtualizaPersonagem(Vector3 velH, float dt) {
    if (!p_->personagem) return;
    CharacterVirtual& ch = *p_->personagem;
    const Vec3 gravidade = p_->sistema.GetGravity();

    // Velocidade vertical: zera no chão, acumula gravidade no ar
    float vy = ch.GetLinearVelocity().GetY();
    if (ch.GetGroundState() == CharacterVirtual::EGroundState::OnGround && vy <= 0.0f)
        vy = 0.0f;
    else
        vy += gravidade.GetY() * dt;
    ch.SetLinearVelocity(Vec3(velH.x, vy, velH.z));

    CharacterVirtual::ExtendedUpdateSettings ajustes;  // degraus e "grudar no chão" já ativos
    ajustes.mWalkStairsStepUp = Vec3(0, 0.55f, 0);   // degraus de 0,5 m (o padrão do Jolt é 0,4 m)
    ch.ExtendedUpdate(dt, gravidade, ajustes,
                      p_->sistema.GetDefaultBroadPhaseLayerFilter(Camadas::DINAMICO),
                      p_->sistema.GetDefaultLayerFilter(Camadas::DINAMICO),
                      {}, {}, *p_->alocador);
}

Vector3 Fisica::PosicaoPersonagem() const {
    if (!p_->personagem) return {0.f, 0.f, 0.f};
    RVec3 v = p_->personagem->GetPosition();
    return {float(v.GetX()), float(v.GetY()), float(v.GetZ())};
}

bool Fisica::PersonagemNoChao() const {
    return p_->personagem &&
           p_->personagem->GetGroundState() == CharacterVirtual::EGroundState::OnGround;
}

void Fisica::Atualiza(float dt) {
    p_->sistema.Update(dt, 1, p_->alocador.get(), p_->jobs.get());
}