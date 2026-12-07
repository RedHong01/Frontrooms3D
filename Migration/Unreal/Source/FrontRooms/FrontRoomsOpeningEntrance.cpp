#include "FrontRoomsOpeningEntrance.h"
#include "FrontRoomsAudioBridge.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    template <class Component>
    Component* Attach(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        Component* Result = NewObject<Component>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Result);
        Result->SetupAttachment(&Parent);
        Result->SetMobility(EComponentMobility::Movable);
        Parts.Add(Result);
        return Result;
    }
}

bool FFrontRoomsOpeningEntrance::Build(AActor& Owner, USceneComponent& Root, FVector InCentre, bool bTerminal)
{
    Centre = InCentre;
    bTerminalDoor = bTerminal;
    UStaticMesh* Slab = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_Veneer_DA/Kit_DoorLeaf_Veneer_DA_Kit_DoorLeaf_Veneer_DA_LOD0.Kit_DoorLeaf_Veneer_DA_Kit_DoorLeaf_Veneer_DA_LOD0"),
        nullptr, LOAD_NoWarn);
    UStaticMesh* Frame = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorCasing_StationPair/Kit_DoorCasing_StationPair_Kit_DoorCasing_StationPair_LOD0.Kit_DoorCasing_StationPair_Kit_DoorCasing_StationPair_LOD0"),
        nullptr, LOAD_NoWarn);
    if (!Slab || !Frame) return false;

    UStaticMeshComponent* Casing = Attach<UStaticMeshComponent>(Owner, Root, Parts);
    Casing->SetStaticMesh(Frame);
    Casing->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Casing->SetRelativeLocation(Centre);
    Casing->RegisterComponent();

    UStaticMesh* GuardMesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorGuard_Casing38/Kit_DoorGuard_Casing38_Kit_DoorGuard_Casing38_LOD0.Kit_DoorGuard_Casing38_Kit_DoorGuard_Casing38_LOD0"),
        nullptr, LOAD_NoWarn);
    if (GuardMesh)
    {
        // StationGuardPose on the +Z casing face. Unity (x,y,z) becomes Unreal (z,x,y).
        constexpr double GuardJambCm = Width * .5 + 1.2;
        constexpr double GuardHeightCm = 71.;
        constexpr double GuardFaceCm = 3.31;
        for (const double Side : {-1., 1.})
        {
            auto* Guard = Attach<UStaticMeshComponent>(Owner, *Casing, Parts);
            Guard->SetStaticMesh(GuardMesh);
            Guard->SetRelativeLocationAndRotation(FVector(GuardFaceCm, Side * GuardJambCm, GuardHeightCm),
                Side < 0. ? FQuat(FVector::ForwardVector, UE_PI) : FQuat::Identity);
            Guard->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Guard->SetCanEverAffectNavigation(false);
            Guard->SetCastShadow(false);
            Guard->ComponentTags.Add(TEXT("FrontRooms.OpeningStationGuard"));
            Guard->RegisterComponent();
            ++ExpectedMeshCount;
        }
    }

    constexpr double LeafLength = Width * 0.5 - 1.0;
    constexpr double LeafHeight = Head - 3.0;

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const bool bLeft = Side == 0;
        USceneComponent* Pivot = Attach<USceneComponent>(Owner, Root, Parts);
        Pivot->SetRelativeLocation(Centre + FVector(0, bLeft ? -Width * 0.5 : Width * 0.5, 0));
        Pivot->SetRelativeRotation(FRotator(0, bLeft ? 90 : -90, 0));
        Pivot->RegisterComponent();
        Hinge[Side] = Pivot;

        UBoxComponent* Collision = Attach<UBoxComponent>(Owner, *Pivot, Parts);
        Collision->InitBoxExtent(FVector(LeafLength * 0.5, 2.5, LeafHeight * 0.5));
        Collision->SetRelativeLocation(FVector(LeafLength * 0.5, 0, LeafHeight * 0.5));
        Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
        Collision->SetCanEverAffectNavigation(false);
        Collision->RegisterComponent();

        UStaticMeshComponent* Leaf = Attach<UStaticMeshComponent>(Owner, *Pivot, Parts);
        Leaf->SetStaticMesh(Slab);
        Leaf->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        const FBox Bounds = Slab->GetBoundingBox();
        const FVector Scale(LeafLength / Bounds.GetSize().X, 1.0, LeafHeight / Bounds.GetSize().Z);
        Leaf->SetRelativeScale3D(Scale);
        Leaf->SetRelativeLocation(FVector(-Bounds.Min.X * Scale.X, -Bounds.GetCenter().Y, -Bounds.Min.Z * Scale.Z));
        Leaf->RegisterComponent();
        LeafMeshes[Side] = Leaf;
    }

    if (!bTerminal) return true;
    UTextRenderComponent* Sign = Attach<UTextRenderComponent>(Owner, Root, Parts);
    Sign->SetText(FText::FromString(TEXT("NO REENTRY")));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(11);
    Sign->SetTextRenderColor(FColor(242, 232, 202));
    Sign->SetRelativeLocation(Centre + FVector(13, 0, Head + 11));
    Sign->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Sign->RegisterComponent();
    return true;
}

void FFrontRoomsOpeningEntrance::Update(FVector LocalFeet, float DeltaSeconds)
{
    if (!Hinge[0].IsValid() || !Hinge[1].IsValid() || DeltaSeconds <= 0) return;
    const FVector FromDoor = LocalFeet - Centre;
    const bool bForward = bHasPrevious && LocalFeet.X - PreviousFeet.X > DeltaSeconds * 50.0;
    bHasPrevious = true;
    PreviousFeet = LocalFeet;
    if (!bOpening && !bSealing && bForward && FromDoor.X >= -120 && FromDoor.X <= 0 &&
        FMath::Abs(FromDoor.Y) < Width * 0.5)
        bOpening = true;
    if (bOpening && FromDoor.X > 0 && FromDoor.SizeSquared2D() >= FMath::Square(400.0))
        bSealing = true;
    const float Target = bOpening && !bSealing ? 1.0f : 0.0f;
    Progress = FMath::FInterpConstantTo(Progress, Target, DeltaSeconds, 1.0f / 0.9f);
    const float Angle = 95.0f * FMath::Sin(UE_HALF_PI * Progress);
    Hinge[0]->SetRelativeRotation(FRotator(0, 90 - Angle, 0));
    Hinge[1]->SetRelativeRotation(FRotator(0, -90 + Angle, 0));
    if (bTerminalDoor) UpdateTerminalAudio(DeltaSeconds);
}

#if WITH_DEV_AUTOMATION_TESTS
FFrontRoomsOpeningEntrance::FOnTerminalPlayback& FFrontRoomsOpeningEntrance::TerminalPlaybackForTest()
{
    static FOnTerminalPlayback Playback;
    return Playback;
}
#endif

void FFrontRoomsOpeningEntrance::UpdateTerminalAudio(float DeltaSeconds)
{
    const auto& Lead = *Hinge[0].Get();
    const auto& Follow = *Hinge[1].Get();
    const auto& Owner = *Lead.GetOwner();
    auto* World = Owner.GetWorld();
    if (!World || !World->IsGameWorld() || World->IsPaused()) return;

    constexpr float MoveStart = 6.f, MoveStop = 2.f, ShutAngle = 1.5f, RestSeconds = .05f;
    constexpr double LockHeight = 105.;
    const auto Emit = [&](const TCHAR* Path, int32 Leaf, FVector Position)
    {
        const FrontRoomsAudioBridge::FParameter Role{FName(TEXT("Leaf")), static_cast<float>(Leaf)};
        const TConstArrayView<FrontRoomsAudioBridge::FParameter> Parameters =
            Leaf == INDEX_NONE ? TConstArrayView<FrontRoomsAudioBridge::FParameter>{} : MakeArrayView(&Role, 1);
        const bool bStarted = FrontRoomsAudioBridge::EmitAt(World, Path, Position, Parameters);
#if WITH_DEV_AUTOMATION_TESTS
        if (bStarted) TerminalPlaybackForTest().Broadcast(Owner, Path, Leaf, Position, IsSealed());
#else
        (void)bStarted;
#endif
    };

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const auto& Pivot = Side == 0 ? Lead : Follow;
        auto& Motion = LeafMotion[Side];
        const float Closed = Side == 0 ? 90.f : -90.f;
        const float Angle = FMath::Abs(FMath::FindDeltaAngleDegrees(Closed,
            static_cast<float>(Pivot.GetRelativeRotation().Yaw)));
        const float Difference = Angle - Motion.PreviousAngle;
        Motion.PreviousAngle = Angle;
        if (FMath::Abs(Difference) > 45.f)
        {
            // A snapped/recycled leaf is silent in FrontRoomsDoorSound.
            Motion.bMoving = false;
            Motion.StillSeconds = 0.f;
            continue;
        }

        const float Speed = FMath::Abs(Difference) / DeltaSeconds;
        if (!Motion.bMoving && Speed > MoveStart)
        {
            Motion.bMoving = true;
            Motion.StillSeconds = 0.f;
            Motion.bClosing = Difference < 0.f;
            if (const auto* Mesh = LeafMeshes[Side].Get(); Mesh && Mesh->GetStaticMesh())
                Emit(Motion.bClosing ? TEXT("event:/Mechanism/Door/StreamClose") : TEXT("event:/Mechanism/Door/StreamOpen"),
                    Side, Mesh->GetComponentTransform().TransformPosition(Mesh->GetStaticMesh()->GetBoundingBox().GetCenter()));
        }
        if (!Motion.bMoving) continue;

        Motion.StillSeconds = Speed > MoveStop ? 0.f : Motion.StillSeconds + DeltaSeconds;
        if (Motion.StillSeconds <= RestSeconds) continue;
        Motion.bMoving = false;
        if (Side == 0 && Motion.bClosing && Angle <= ShutAngle && IsSealed() && !bLockPlayed)
        {
            bLockPlayed = true;
            // FMOD carries the held silence and the deadbolt at +0.55 seconds.
            Emit(TEXT("event:/Mechanism/Door/StreamLock"), INDEX_NONE,
                (Lead.GetComponentLocation() + Follow.GetComponentLocation()) * .5 + FVector::UpVector * LockHeight);
        }
    }
}

void FFrontRoomsOpeningEntrance::PoseStreamDoor(float InProgress, float Swing)
{
    if (!Hinge[0].IsValid() || !Hinge[1].IsValid()) return;
    const float P = FMath::Clamp(InProgress, 0.f, 1.f);
    const float Angle = Swing * 88.0f * P * P * (3.0f - 2.0f * P);
    Hinge[0]->SetRelativeRotation(FRotator(0, 90 - Angle, 0));
    Hinge[1]->SetRelativeRotation(FRotator(0, -90 + Angle, 0));
}

bool FFrontRoomsOpeningEntrance::AreMeshProxiesReady() const
{
    int32 Meshes = 0;
    for (const auto& Part : Parts)
        if (auto* Mesh = Cast<UStaticMeshComponent>(Part.Get()))
        {
            ++Meshes;
            if (Mesh->CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest) ||
                !Mesh->GetSceneProxy()) return false;
        }
    return Meshes == ExpectedMeshCount;
}

void FFrontRoomsOpeningEntrance::Destroy(AActor& Owner)
{
    for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
    {
        if (USceneComponent* Part = Parts[Index].Get())
        {
            Owner.RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    }
    *this = {};
}
