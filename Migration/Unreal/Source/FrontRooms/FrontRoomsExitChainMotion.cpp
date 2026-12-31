#include "FrontRoomsExitChainMotion.h"

#include "../../../UnrealCore/FrontRoomsExitChainFall.hpp"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsProceduralWorld.h"
#include "GameFramework/Actor.h"

namespace
{
    namespace Authored = frontrooms::migration::exitChain;
    namespace Curves = Authored::fallMath;

    constexpr float InsertStart = .55f, InsertEnd = .68f, Commit = .86f;
    constexpr float SwivelStart = .87f, SwivelEnd = .925f;
    constexpr float PlugBackStart = .88f, PlugBackEnd = .92f;
    constexpr float CancelSeconds = .15f;
    constexpr float PinTicks[]{.57f, .59f, .61f, .63f, .65f};

    FVector3f Axes(Authored::Vector V)
    {
        return {V.z, V.x, V.y};
    }

    FTransform ToNative(const Authored::Pose& Pose)
    {
        const auto R = Pose.rotation;
        const FVector3f Axis = Axes(R.xyz);
        return {FQuat(Axis.X, Axis.Y, Axis.Z, R.w).GetNormalized(), FVector(Axes(Pose.position)) * 100.f};
    }

    Authored::Pose FromNative(const FTransform& Pose)
    {
        const FVector P = Pose.GetLocation() * .01;
        const FQuat R = Pose.GetRotation();
        return {{static_cast<float>(P.Y), static_cast<float>(P.Z), static_cast<float>(P.X)},
            {{static_cast<float>(R.Y), static_cast<float>(R.Z), static_cast<float>(R.X)}, static_cast<float>(R.W)}};
    }

    float Lift(float Time)
    {
        if (Time < InsertStart) return 0.f;
        if (Time < InsertEnd)
        {
            float Result = .0015f * Curves::Smooth((Time - InsertStart) / (InsertEnd - InsertStart));
            for (float Tick : PinTicks) Result += .0003f * FMath::Max(0.f, 1.f - FMath::Abs(Time - Tick) / .008f);
            return Result;
        }
        if (Time < Commit) return .0015f * (.55f + .45f * FMath::Exp(-(Time - InsertEnd) / .04f));
        return .0015f * .55f;
    }

    float Twist(float Time)
    {
        return Time > InsertEnd && Time < Commit ? 4.f * FMath::Sin(UE_PI * (Time - InsertEnd) / (Commit - InsertEnd)) : 0.f;
    }

    float PlugDegrees(float Time)
    {
        if (Time <= InsertEnd) return 0.f;
        if (Time < Commit)
        {
            const float U = (Time - InsertEnd) / (Commit - InsertEnd);
            if (U < .35f) return 10.f * FMath::Square(U / .35f);
            return 10.f + 80.f * (1.f - FMath::Square(1.f - (U - .35f) / .65f));
        }
        if (Time < PlugBackStart) return 90.f;
        return 90.f * (1.f - Curves::Smooth((Time - PlugBackStart) / (PlugBackEnd - PlugBackStart)));
    }

    const TCHAR* ContactEvent(Authored::FallCue Cue)
    {
        switch (Cue)
        {
        case Authored::FallCue::HaulThroughStaple: return TEXT("event:/Mechanism/Door/ExitChainHaul");
        case Authored::FallCue::PadlockTap: return TEXT("event:/Mechanism/Lock/PadlockTap");
        case Authored::FallCue::PadlockKnock: return TEXT("event:/Mechanism/Lock/PadlockKnock");
        case Authored::FallCue::ChainSway: return TEXT("event:/Mechanism/Door/ExitChainSway");
        case Authored::FallCue::ChainFloor: return TEXT("event:/Mechanism/Door/ExitChainFloor");
        case Authored::FallCue::ChainClink: return TEXT("event:/Mechanism/Door/ExitChainClink");
        case Authored::FallCue::RunFromBar: return nullptr; // The key-shot cue track already emits this beat.
        }
        return nullptr;
    }

    void ChangeChainMesh(UDynamicMeshComponent& Component, std::span<const Authored::Link> Links)
    {
        using namespace UE::Geometry;
        if (Component.GetMesh()->VertexCount() == 0)
        {
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto* Normals = Mesh.Attributes()->PrimaryNormals();
            auto* UVs = Mesh.Attributes()->PrimaryUV();
            Authored::Mesh(Links, Authored::Details[0],
                [&](const Authored::Vertex& Vertex)
                {
                    Mesh.AppendVertex(FVector(Axes(Vertex.position)) * 100.);
                    Normals->AppendElement(Axes(Vertex.normal));
                    UVs->AppendElement(FVector2f(Vertex.u, 1.f - Vertex.v));
                },
                [&](int32 A, int32 B, int32 C)
                {
                    const FIndex3i Indices(A, C, B);
                    const int32 Triangle = Mesh.AppendTriangle(Indices);
                    if (Triangle < 0) return;
                    Normals->SetTriangle(Triangle, Indices);
                    UVs->SetTriangle(Triangle, Indices);
                });
            Component.SetMesh(MoveTemp(Mesh));
            return;
        }
        Component.EditMesh([&](FDynamicMesh3& Mesh)
        {
            auto* Normals = Mesh.Attributes()->PrimaryNormals();
            int32 Id = 0;
            Authored::Mesh(Links, Authored::Details[0],
                [&](const Authored::Vertex& Vertex)
                {
                    Mesh.SetVertex(Id, FVector(Axes(Vertex.position)) * 100.);
                    Normals->SetElement(Id, Axes(Vertex.normal));
                    ++Id;
                }, [](int, int, int) {});
        }, EDynamicMeshComponentRenderUpdateMode::NoUpdate);
        Component.FastNotifyPositionsUpdated(true);
    }
}

struct UFrontRoomsExitChainMotion::FState
{
    USceneComponent* Frame = nullptr;
    USceneComponent* Leaf = nullptr;
    USceneComponent* Locked = nullptr;
    USceneComponent* Released = nullptr;
    UStaticMeshComponent* StaticChain = nullptr;
    USceneComponent* Padlock = nullptr;
    USceneComponent* Shackle = nullptr;
    USceneComponent* Plug = nullptr;
    UDynamicMeshComponent* Dynamic = nullptr;

    Authored::LockedLine Line = Authored::MakeLockedLine();
    std::array<Authored::Vector, 64> ClosedPath;
    std::vector<Authored::Link> Links = Authored::LockedLinks(Line);
    TOptional<Authored::Fall> Fall;
    Authored::FallPicture Picture;
    float Clock = 0.f, CancelClock = -1.f;
    bool bLocked = false, bPlaying = false, bFollowsShot = false;
    uint64 ShotFrame = 0;

    FState()
    {
        for (std::size_t i = 0; i < ClosedPath.size(); ++i)
            ClosedPath[i] = Authored::PointAt(Line.raw, Line.length * static_cast<float>(i) /
                static_cast<float>(ClosedPath.size() - 1));
    }
};

void UFrontRoomsExitChainMotion::FStateDeleter::operator()(FState* Value) const
{
    delete Value;
}

UFrontRoomsExitChainMotion::UFrontRoomsExitChainMotion()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UFrontRoomsExitChainMotion::~UFrontRoomsExitChainMotion() = default;

void UFrontRoomsExitChainMotion::Bind(USceneComponent& ShutFrame, USceneComponent& MovingLeaf,
    USceneComponent& Locked, USceneComponent& Released, UStaticMeshComponent& StaticChain, USceneComponent& Padlock,
    USceneComponent& Shackle, USceneComponent& Plug, bool bLocked)
{
    State.Reset(new FState());
    State->Frame = &ShutFrame;
    State->Leaf = &MovingLeaf;
    State->Locked = &Locked;
    State->Released = &Released;
    State->StaticChain = &StaticChain;
    State->Padlock = &Padlock;
    State->Shackle = &Shackle;
    State->Plug = &Plug;
    State->bLocked = bLocked;
}

void UFrontRoomsExitChainMotion::SetLocked(bool bLocked)
{
    if (!State || State->bLocked == bLocked) return;
    State->bLocked = bLocked;
    if (!State->bPlaying) ApplyRest();
}

bool UFrontRoomsExitChainMotion::IsPlaying() const
{
    return State && State->bPlaying;
}

const USceneComponent* UFrontRoomsExitChainMotion::GetPlug() const
{
    return State ? State->Plug : nullptr;
}

void UFrontRoomsExitChainMotion::BeginTurn()
{
    if (!State || !State->bLocked || State->bPlaying) return;
    auto& S = *State;
    if (!S.Dynamic)
    {
        auto* Door = GetOwner();
        S.Dynamic = NewObject<UDynamicMeshComponent>(Door, NAME_None, RF_Transient);
        Door->AddInstanceComponent(S.Dynamic);
        S.Dynamic->SetupAttachment(S.Released);
        S.Dynamic->SetMobility(EComponentMobility::Movable);
        S.Dynamic->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        S.Dynamic->SetGenerateOverlapEvents(false);
        S.Dynamic->SetCanEverAffectNavigation(false);
        S.Dynamic->SetMaterial(0, S.StaticChain->GetMaterial(0));
        S.Dynamic->RegisterComponent();
    }
    S.bPlaying = S.bFollowsShot = true;
    S.Fall.Reset();
    S.Clock = 0.f;
    S.CancelClock = -1.f;
    S.Locked->SetVisibility(false, true);
    S.Released->SetVisibility(true, true);
    S.StaticChain->SetVisibility(false);
    PoseCut();
    SetComponentTickEnabled(true);
}

void UFrontRoomsExitChainMotion::UpdateTurn(float Clock)
{
    if (!IsPlaying() || !State->bFollowsShot || Clock <= State->Clock) return;
    auto& S = *State;
    S.ShotFrame = GFrameCounter;
    S.Clock = Clock;
    if (Clock >= InsertStart) PoseCut();
}

void UFrontRoomsExitChainMotion::FinishTurn(bool bCommitted, bool bReset)
{
    if (!IsPlaying()) return;
    if (bReset)
    {
        ApplyRest();
        return;
    }
    State->bFollowsShot = false;
    if (!bCommitted) State->CancelClock = 0.f;
}

void UFrontRoomsExitChainMotion::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Delta, TickType, TickFunction);
    if (!IsPlaying() || State->bFollowsShot || State->ShotFrame == GFrameCounter) return;
    auto& S = *State;
    if (S.CancelClock >= 0.f)
    {
        S.CancelClock += Delta;
        PoseCut();
        if (S.CancelClock >= CancelSeconds) ApplyRest();
        return;
    }
    S.Clock += Delta;
    PoseCut();
}

void UFrontRoomsExitChainMotion::ApplyRest()
{
    auto& S = *State;
    S.bFollowsShot = S.bPlaying = false;
    S.Fall.Reset();
    S.Padlock->SetRelativeTransform(ToNative(Authored::ReleasedBody()));
    S.Shackle->SetRelativeTransform(ToNative(Authored::Shackle(Authored::PopTravel, Authored::Swivel)));
    S.Plug->SetRelativeTransform(ToNative({Authored::PlugPoint, {}}));
    S.Locked->SetVisibility(S.bLocked, true);
    S.Released->SetVisibility(!S.bLocked, true);
    if (S.Dynamic) S.Dynamic->SetVisibility(false);
    SetComponentTickEnabled(false);
}

void UFrontRoomsExitChainMotion::PoseCut()
{
    auto& S = *State;
    const float Time = S.Clock;
    auto Padlock = Authored::LockedBody();
    float Pop = 0.f, Swivel = 0.f, Plug = PlugDegrees(Time);
    if (S.CancelClock < 0.f && Time >= Authored::Fall::Slip)
    {
        const Authored::Pose LeafInShut = FromNative(S.Leaf->GetComponentTransform().GetRelativeTransform(
            S.Frame->GetComponentTransform()));
        if (!S.Fall) S.Fall.Emplace(LeafInShut);
        S.Fall->Advance(Time, LeafInShut);
        S.Fall->Sample(S.Picture);
        Padlock = S.Picture.padlock;
        Pop = Authored::PopTravel;
        Swivel = Authored::Swivel;
        Plug = 0.f;
        const auto Shackle = Authored::Shackle(Pop, Swivel);
        const Authored::Link Pins[]{Authored::BowPin(Padlock, Shackle, Authored::HeelPin), Authored::StaplePin};
        const float Weights[]{1.f, S.Picture.staplePin};
        auto& Links = S.Links;
        for (std::size_t I = 0; I < Links.size(); ++I)
        {
            const auto Direction = S.Picture.nodes[std::min(I + 1, Links.size() - 1)]
                - S.Picture.nodes[I > 0 ? I - 1 : 0];
            Links[I] = {S.Picture.nodes[I], Authored::Dot(Direction, Direction) > 1.e-12f
                ? Authored::Unit(Direction) : -Authored::Up, {}};
        }
        Authored::LayLinks(Links, S.Picture.barWrap, S.Picture.twist, Pins, Weights);
        const AActor* Door = GetOwner();
        const auto* World = Door ? Cast<AFrontRoomsProceduralWorld>(Door->GetOwner()) : nullptr;
        if (!World || !World->IsRelayCaught())
        {
            for (const auto& Contact : S.Fall->Contacts())
                if (const TCHAR* Event = ContactEvent(Contact.cue))
                    FrontRoomsAudioBridge::EmitAt(GetWorld(), Event,
                        S.Frame->GetComponentTransform().TransformPosition(FVector(Axes(Contact.point)) * 100.));
        }
        S.Fall->ClearContacts();
        if (S.Fall->Done())
        {
            ApplyRest();
            return;
        }
    }
    else
    {
        const float Cancel = S.CancelClock < 0.f ? 0.f : Curves::Smooth(S.CancelClock / CancelSeconds);
        const float Drop = Time <= Commit ? 0.f : FMath::Min(1.f, FMath::Square((Time - Commit) / .033f));
        const float SinceDrop = Time - (Commit + .033f);
        const float Rebound = SinceDrop <= 0.f ? 0.f : .0015f * FMath::Exp(-SinceDrop / .015f)
            * FMath::Abs(FMath::Sin(UE_PI * SinceDrop / .028f));
        const float SwivelShare = Curves::Share((Time - SwivelStart) / (SwivelEnd - SwivelStart));
        const float Back = SwivelShare - 1.f;
        const bool bCancelling = S.CancelClock >= 0.f;
        if (!bCancelling)
        {
            Pop = Authored::PopTravel * Drop - Rebound;
            Swivel = Authored::Swivel * (1.f + 2.2f * Back * Back * Back + 1.2f * Back * Back);
        }
        Padlock.position = Padlock.Point(Authored::Up * (Lift(Time) * (1.f - Cancel) - Pop));
        Padlock.rotation = Authored::Compose(Padlock.rotation, Authored::AngleAxis(Twist(Time) * (1.f - Cancel), Authored::Up));
        Plug *= 1.f - Cancel;

        const auto Shackle = Authored::Shackle(Pop, Swivel);
        const float Toe = std::lerp(Authored::ToePin, -85.f, Curves::Smooth(SwivelShare));
        const Authored::Link Pins[]{Authored::BowPin(Padlock, Shackle, Authored::HeelPin), Authored::StaplePin,
            Authored::BowPin(Padlock, Shackle, Toe)};
        auto Path = S.ClosedPath;
        Curves::Follow(Path, Pins[0].centre, 0, 1, S.Line.length);
        Curves::Follow(Path, Pins[2].centre, static_cast<int>(Path.size()) - 1, -1, S.Line.length);
        const float Length = Authored::PathLength(Path);
        for (std::size_t I = 0; I < S.Links.size(); ++I)
        {
            const float Along = Length * static_cast<float>(I) / static_cast<float>(S.Links.size() - 1);
            const auto Direction = Authored::PointAt(Path, FMath::Min(Length, Along + Authored::LinkLength * .5f))
                - Authored::PointAt(Path, FMath::Max(0.f, Along - Authored::LinkLength * .5f));
            S.Links[I] = {Authored::PointAt(Path, Along), Authored::Dot(Direction, Direction) > 1.e-12f
                ? Authored::Unit(Direction) : Authored::Forward, {}};
        }
        Authored::LayLinks(S.Links, 1.f, 0.f, Pins);
    }
    S.Padlock->SetRelativeTransform(ToNative(Padlock));
    S.Shackle->SetRelativeTransform(ToNative(Authored::Shackle(Pop, Swivel)));
    S.Plug->SetRelativeTransform(ToNative({Authored::PlugPoint, Authored::AngleAxis(Plug, Authored::Up)}));
    ChangeChainMesh(*S.Dynamic, S.Links);
}
