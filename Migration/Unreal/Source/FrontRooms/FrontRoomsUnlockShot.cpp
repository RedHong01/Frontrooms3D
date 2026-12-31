#include "FrontRoomsUnlockShot.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsCameraJolts.h"
#include "FrontRoomsExitChain.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayRuntime.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace Shot = frontrooms::unlock_shot;

namespace
{
    constexpr int32 PartsPerKey = 3;

    UFrontRoomsUnlockShot* ShotIn(const UWorld* World)
    {
        return World ? World->GetSubsystem<UFrontRoomsUnlockShot>() : nullptr;
    }

    int32 KeyPart(const FString& Asset)
    {
        return Asset.Contains(TEXT("Kit_KeyRing")) ? 1 : Asset.Contains(TEXT("Kit_KeyTag")) ? 2 :
            Asset.Contains(TEXT("Kit_Key_")) ? 0 : INDEX_NONE;
    }

    float CameraMotion()
    {
        static const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        return Motion ? FMath::Clamp(Motion->GetFloat(), 0.f, 1.f) : 1.f;
    }

    // The game keeps the vertical field of view of every screen shape. View.FOV is its width at View.AspectRatio.
    double VerticalTangent(const FMinimalViewInfo& View)
    {
        return FMath::Tan(FMath::DegreesToRadians(View.FOV * .5)) / FMath::Max(.01, static_cast<double>(View.AspectRatio));
    }

    FQuat Facing(FVector Forward, FVector Up)
    {
        return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat();
    }
}

void UFrontRoomsUnlockShot::Remember(const UWorld* World, ELock Lock, const USceneComponent* Key)
{
    auto* Self = ShotIn(World);
    if (!Self || !Key) return;
    Self->KeyParts.SetNum(2 * PartsPerKey);
    for (const USceneComponent* Child : Key->GetAttachChildren())
    {
        const auto* Mesh = Cast<UStaticMeshComponent>(Child);
        const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
        const int32 Index = Asset ? KeyPart(Asset->GetPathName()) : INDEX_NONE;
        if (Index == INDEX_NONE) continue;
        auto& Part = Self->KeyParts[static_cast<int32>(Lock) * PartsPerKey + Index];
        if (!Part)
        {
            Part = NewObject<UStaticMeshComponent>(Self->GetWorld(), NAME_None, RF_Transient);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetVisibility(false);
            Part->RegisterComponentWithWorld(Self->GetWorld());
        }
        Part->SetStaticMesh(Mesh->GetStaticMesh());
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot) Part->SetMaterial(Slot, Mesh->GetMaterial(Slot));
    }
}

void UFrontRoomsUnlockShot::Begin(APlayerController* Player, AFrontRoomsStreamedDoor& InDoor, ELock InLock, FVector InKeyway)
{
    auto* Self = ShotIn(InDoor.GetWorld());
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    const auto* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
    if (!Self || !Camera) return;
    Self->Stop();
    Self->Viewer = Pawn;
    Self->Door = &InDoor;
    Self->Lock = InLock;
    Self->Keyway = InKeyway;
    // In front of the lock, a little below the eye, and turned toward the hinge so that the key is not seen edge on.
    const FTransform& Frame = InDoor.GetActorTransform();
    const FVector Eye = Camera->GetComponentLocation();
    const double Side = Frame.InverseTransformPosition(Eye).Y >= 0. ? 1. : -1.;
    const double Yaw = FMath::DegreesToRadians(Shot::HingeYaw);
    const FVector Out = Frame.TransformVectorNoScale(FVector(-FMath::Sin(Yaw), Side * FMath::Cos(Yaw), 0.));
    Self->DipAt = FVector(InKeyway.X, InKeyway.Y, Eye.Z - Shot::DipCm) + Out * Shot::StandOffCm;
    Self->Travel = Shot::TravelSeconds(FVector::Dist(Eye, Self->DipAt));
    Self->bShown = true;
}

void UFrontRoomsUnlockShot::Advance(const UWorld* World, float Seconds)
{
    auto* Self = ShotIn(World);
    if (!Self || !Self->bShown || Self->ReleasedAt >= 0.) return;
    constexpr float Commit = frontrooms::migration::reception_door::CommitAt;
    if (Self->Clock < Commit && Seconds >= Commit)
        UFrontRoomsCameraJolts::Shake(World, Self->Keyway, UFrontRoomsCameraJolts::DoorRangeCm, .3f, .08f);
    Self->Clock = Seconds;
}

void UFrontRoomsUnlockShot::Finish(const UWorld* World)
{
    auto* Self = ShotIn(World);
    if (!Self || !Self->bShown || Self->ReleasedAt >= 0.) return;
    if (Self->Clock >= Shot::ReturnTo - UE_KINDA_SMALL_NUMBER) Self->Stop();
    else Self->ReleasedAt = World->GetTimeSeconds();
}

bool UFrontRoomsUnlockShot::IsThreatened(const AActor* Map)
{
    const auto* Runtime = Cast<AFrontRoomsProceduralWorld>(Map);
    const auto* Relay = Runtime ? Runtime->GetRelay() : nullptr;
    return Relay && Relay->IsReleased() && (Relay->ReadRigFrame().bLockedOn || Relay->ReadRigFrame().Spotting >= .5f);
}

void UFrontRoomsUnlockShot::Stop()
{
    for (auto& Part : KeyParts)
        if (Part) Part->SetVisibility(false);
    Viewer.Reset();
    Door.Reset();
    PulledFrom.Reset();
    Clock = 0.f;
    ReleasedAt = -1.;
    bShown = false;
}

void UFrontRoomsUnlockShot::Apply(const APawn& InViewer, FMinimalViewInfo& View)
{
    auto* Self = ShotIn(InViewer.GetWorld());
    if (!Self || !Self->bShown || Self->Viewer.Get() != &InViewer) return;

    const float Released = Self->ReleasedAt < 0. ? 0.f : static_cast<float>(Self->GetWorld()->GetTimeSeconds() - Self->ReleasedAt);
    const float Back = Self->Clock >= frontrooms::migration::reception_door::CommitAt ? Shot::FreeSnap : Shot::CancelBack;
    if (Released >= Shot::FovBack || !Self->Door.IsValid())
    {
        Self->Stop();
        return;
    }

    const float Motion = CameraMotion();
    const float Lean = Shot::Lean(Self->Clock, Self->Travel) * Motion * (1.f - Shot::Ease(Released / Back));
    if (Lean > 0.f)
    {
        // Never through a leaf, a wall or the pursuer.
        const FVector Eye = View.Location;
        const FVector To = FMath::Lerp(Eye, Self->DipAt, static_cast<double>(Lean));
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsUnlockShot), false, &InViewer);
        FHitResult Hit;
        const bool bHeld = Self->GetWorld()->SweepSingleByChannel(Hit, Eye, To, FQuat::Identity, ECC_Pawn,
            FCollisionShape::MakeSphere(10.f), Query);
        View.Location = bHeld ? FMath::Lerp(Eye, To, static_cast<double>(Hit.Time)) : To;
        const FQuat Look = (Self->Keyway - Self->DipAt).ToOrientationQuat() * FRotator(0., 0., Shot::Roll(Self->Clock)).Quaternion();
        View.Rotation = FQuat::Slerp(View.Rotation.Quaternion(), Look, Lean).Rotator();

        // The lock is sharp, and what is far behind it a little less.
        auto& Post = View.PostProcessSettings;
        Post.bOverride_DepthOfFieldFocalDistance = Post.bOverride_DepthOfFieldFstop = true;
        Post.DepthOfFieldFocalDistance = FMath::Max(10., FVector::Dist(View.Location, Self->Keyway));
        Post.DepthOfFieldFstop = 32.f * FMath::Pow(2.f / 32.f, Lean);
    }
    const float Narrow = Shot::Narrow(Self->Clock, Self->Travel) * Motion * (1.f - Shot::Ease(Released / Shot::FovBack));
    if (Narrow > 0.f)
    {
        const double Half = FMath::Atan(VerticalTangent(View)) + FMath::DegreesToRadians(Shot::FovDelta * Narrow * .5);
        View.FOV = FMath::RadiansToDegrees(2. * FMath::Atan(FMath::Tan(Half) * FMath::Max(.01f, View.AspectRatio)));
    }
    Self->PlaceKey(View, Released);
}

TOptional<UFrontRoomsUnlockShot::FLock> UFrontRoomsUnlockShot::ReadLock()
{
    if (PulledFrom) return PulledFrom;
    TOptional<FLock> Read;
    FTransform Plug;
    if (Lock == ELock::Padlock)
    {
        if (const auto* Part = FrontRoomsExitChain::Plug(*Door))
        {
            Plug = Part->GetComponentTransform();
            Read = FLock{Plug.GetLocation(), Plug.GetUnitAxis(EAxis::Z), Plug.GetUnitAxis(EAxis::Y)};
        }
    }
    else if (Door->GetReceptionKeyhole(Plug))
        Read = FLock{Plug.GetLocation(), -Plug.GetUnitAxis(EAxis::X), Plug.GetUnitAxis(EAxis::Z)};
    // The open padlock falls away from the hand. A key in a door leaves with the leaf.
    if (Lock == ELock::Padlock && Clock >= Shot::PullFrom(Lock)) PulledFrom = Read;
    return Read;
}

void UFrontRoomsUnlockShot::PlaceKey(const FMinimalViewInfo& View, float Released)
{
    const int32 First = static_cast<int32>(Lock) * PartsPerKey;
    if (KeyParts.Num() < First + PartsPerKey || !KeyParts[First] || !KeyParts[First + 1] || !KeyParts[First + 2]) return;
    const bool bLetGo = ReleasedAt >= 0.;
    const bool bShow = Shot::ShowsKey(Clock, Lock) && Released < Shot::CancelKeyOut;
    const auto At = bShow ? ReadLock() : TOptional<FLock>();
    for (int32 Index = 0; Index < PartsPerKey; ++Index) KeyParts[First + Index]->SetVisibility(At.IsSet());
    if (!At) return;

    int32 Width = 0, Height = 0;
    if (const auto* Player = Cast<APlayerController>(Viewer->GetController())) Player->GetViewportSize(Width, Height);
    const double Up = VerticalTangent(View), Across = Up * (Width > 0 && Height > 0 ? double(Width) / Height : View.AspectRatio);
    const FVector Hand = View.Location + View.Rotation.RotateVector(Shot::HandCm *
        FVector(1., (2. * Shot::HandX - 1.) * Across, (2. * Shot::HandY - 1.) * Up));

    FVector Shoulder;
    if (bLetGo)
        Shoulder = FMath::Lerp(KeyWas, At->At - At->Into * Shot::OutCm, double(Shot::Smooth(Released / Shot::CancelKeyOut)));
    else
    {
        Shoulder = At->At - At->Into * Shot::KeyOut(Clock, Lock);
        if (Clock < Shot::KeyAtLock) Shoulder = FMath::Lerp(Hand, Shoulder, double(Shot::Brought(Clock)));
        if (Clock > Shot::PullTo(Lock)) Shoulder = FMath::Lerp(Shoulder, Hand, double(Shot::Taken(Clock, Lock)));
        KeyWas = Shoulder;
    }

    // FrontRoomsKeyAssembly.PoseInLock: the ring hangs from the key's hole and the tag from the ring. The turn swings both.
    const FQuat Key = Facing(At->Into, At->Cuts);
    const FVector Hole(Lock == ELock::Padlock ? -2.65 : -2.5, 0., .05);
    const FVector Flat = Key.GetRightVector().GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, FVector::RightVector);
    const FVector Outward = (-At->Into).GetSafeNormal2D(.01, -Flat);
    const float SwungFor = Clock - Shot::TurnFrom;
    const double Swing = SwungFor > 0.f
        ? FMath::DegreesToRadians(12.5 * FMath::Exp(-2.5 * SwungFor) * FMath::Sin(2. * UE_PI * 2.2 * SwungFor)) : 0.;
    const FQuat Ring = Facing(FVector::CrossProduct(Flat, FVector::UpVector), FVector::UpVector) * FQuat(FVector::ForwardVector, Swing * .5);
    const FQuat Tag = Facing(Outward, FVector::UpVector) * FQuat(FVector::ForwardVector, Swing);
    const FVector RingAt = Shoulder + Key.RotateVector(Hole);
    KeyParts[First]->SetWorldLocationAndRotation(Shoulder, Key);
    KeyParts[First + 1]->SetWorldLocationAndRotation(RingAt, Ring);
    KeyParts[First + 2]->SetWorldLocationAndRotation(RingAt + Ring.RotateVector(FVector(0., .4, -2.13)), Tag);
}

const UStaticMeshComponent* UFrontRoomsUnlockShot::GetKey() const
{
    const int32 First = static_cast<int32>(Lock) * PartsPerKey;
    return bShown && KeyParts.IsValidIndex(First) && KeyParts[First] && KeyParts[First]->IsVisible() ? KeyParts[First].Get() : nullptr;
}

void UFrontRoomsUnlockShot::Deinitialize()
{
    for (auto& Part : KeyParts)
        if (Part) Part->DestroyComponent();
    KeyParts.Reset();
    Super::Deinitialize();
}

bool UFrontRoomsUnlockShot::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}
