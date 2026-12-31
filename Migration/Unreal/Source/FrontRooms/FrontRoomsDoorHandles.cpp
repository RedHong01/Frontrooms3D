#include "FrontRoomsDoorHandles.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "FrontRoomsStreamedDoor.h"
#include "../../../UnrealCore/FrontRoomsReceptionDoor.hpp"

namespace
{
    const FName LatchName(TEXT("BoredLatch"));

    UFrontRoomsDoorHandles* HandlesOf(const AFrontRoomsStreamedDoor& Door)
    {
        const UWorld* World = Door.GetWorld();
        return World && World->IsGameWorld() ? World->GetSubsystem<UFrontRoomsDoorHandles>() : nullptr;
    }
}

void UFrontRoomsDoorHandles::Cue(const AFrontRoomsStreamedDoor& Door, const FFrontRoomsDoorCue& Cue)
{
    const bool bKnown = Cue.Kind == EFrontRoomsDoorCue::Handle || Cue.Kind == EFrontRoomsDoorCue::Locked ||
        Cue.Kind == EFrontRoomsDoorCue::Latched;
    auto* Self = bKnown ? HandlesOf(Door) : nullptr;
    if (!Self) return;
    auto& Motion = Self->Find(Door).Motion;
    if (Cue.Kind == EFrontRoomsDoorCue::Locked) Motion.Rattle();
    else if (Cue.Kind == EFrontRoomsDoorCue::Latched) Motion.Click();
    else if (Cue.bFast) Motion.Burst();
    else Motion.Press();
}

void UFrontRoomsDoorHandles::Crack(const AFrontRoomsStreamedDoor& Door)
{
    auto* Self = HandlesOf(Door);
    if (!Self || FMath::Abs(Door.GetDoorOpenAngle() - frontrooms::door_handle::Motion::CrackDegrees) > .5f) return;
    auto& Part = Self->Find(Door);
    Part.Motion.Crack();
    // Drawn from the frame in the very frame in which the door steps out of it.
    if (const auto* Leaf = Part.Leaf.Get())
        Part.SwingSide = Leaf->GetAttachParent() && Leaf->GetAttachParent()->GetRelativeRotation().Yaw < 0. ? -1.f : 1.f;
    Pose(Part, Part.Motion.Tick(0.f, Door.GetDoorOpenAngle()));
}

void UFrontRoomsDoorHandles::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    for (const TCHAR* Kit : {TEXT("Kit_Lock_Latchbolt_Bored_DA"), TEXT("Kit_Lock_Latchbolt_Bored_Brass_DA")})
        LatchMeshes.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_Kit_Lock_Latchbolt_Bored_DA_LOD0.%s_Kit_Lock_Latchbolt_Bored_DA_LOD0"),
            Kit, Kit, Kit), nullptr, LOAD_NoWarn | LOAD_Quiet));
}

UFrontRoomsDoorHandles::FMoving& UFrontRoomsDoorHandles::Find(const AFrontRoomsStreamedDoor& Door)
{
    if (auto* Known = Moving.FindByPredicate([&Door](const FMoving& Part) { return Part.Door.Get() == &Door; })) return *Known;
    auto& Part = Moving.AddDefaulted_GetRef();
    Part.Door = &Door;
    UStaticMeshComponent* LeafMesh = nullptr;
    TInlineComponentArray<USceneComponent*> All(&Door);
    for (USceneComponent* Component : All)
    {
        const FName Name = Component->GetFName();
        auto* Mesh = Cast<UStaticMeshComponent>(Component);
        if (Name == TEXT("LeverS") || Name == TEXT("LeverP"))
        {
            const int32 Side = Name == TEXT("LeverS") ? 0 : 1;
            Part.Levers[Side] = Mesh;
            Part.LeverRest[Side] = Component->GetRelativeRotation().Quaternion();
        }
        else if (Name == TEXT("LeafMesh")) LeafMesh = Mesh;
        else if (Name == TEXT("VisualLeafMotion")) Part.Leaf = Component;
        else if (Name == TEXT("ReceptionMortiseLatch") || Name == LatchName)
        {
            Part.Latch = Mesh;
            Part.LatchRest = Component->GetRelativeLocation();
            Part.LatchTravel = Name == LatchName ? 1.3f : frontrooms::migration::reception_door::LatchTravelCm;
        }
    }
    if (!Part.Latch.IsValid() && LeafMesh) MountLatch(Door, *LeafMesh, Part);
    return Part;
}

void UFrontRoomsDoorHandles::MountLatch(const AFrontRoomsStreamedDoor& Door, UStaticMeshComponent& Leaf, FMoving& Into) const
{
    const auto* Lever = Into.Levers[0].Get();
    const UStaticMesh* LeverMesh = Lever && Lever->IsVisible() ? Lever->GetStaticMesh() : nullptr;
    if (!LeverMesh || !Leaf.IsVisible() || LatchMeshes.Num() < 2) return;
    UStaticMesh* Asset = LatchMeshes[LeverMesh->GetPathName().Contains(TEXT("Brass")) ? 1 : 0];
    if (!Asset) return;
    const auto* Socket = Leaf.GetStaticMesh() ? Leaf.GetStaticMesh()->FindSocket(TEXT("latchbolt")) : nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(const_cast<AFrontRoomsStreamedDoor*>(&Door), LatchName, RF_Transient);
    Part->SetupAttachment(&Leaf);
    Part->SetStaticMesh(Asset);
    Into.LatchRest = Socket ? Socket->RelativeLocation : FVector(99.5, 0., 100.);
    Into.LatchTravel = 1.3f;
    Part->SetRelativeLocation(Into.LatchRest);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetCullDistance(500.f);
    // The finish of the lever it belongs to.
    const auto& Slots = Asset->GetStaticMaterials();
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
        if (const int32 Same = Lever->GetMaterialIndex(Slots[Slot].MaterialSlotName); Same != INDEX_NONE)
            Part->SetMaterial(Slot, Lever->GetMaterial(Same));
    Part->RegisterComponent();
    Into.Latch = Part;
}

void UFrontRoomsDoorHandles::Pose(FMoving& Part, const frontrooms::door_handle::Pose& To)
{
    for (int32 Side = 0; Side < 2; ++Side)
        if (auto* Lever = Part.Levers[Side].Get())
        {
            // The far side's lever is the near one's mirror image, on the same spindle.
            const float Turn = Side == 0 ? To.lever : -To.lever;
            Lever->SetRelativeRotation(Part.LeverRest[Side] * FQuat(-FVector::ForwardVector, FMath::DegreesToRadians(Turn)));
        }
    if (auto* Latch = Part.Latch.Get())
        Latch->SetRelativeLocation(Part.LatchRest - FVector(Part.LatchTravel * To.latch, 0., 0.));
    const bool bBehind = To.behind != 0.f;
    if (auto* Leaf = Part.Leaf.Get(); Leaf && (bBehind || Part.bLeafBehind))
        Leaf->SetRelativeRotation(FRotator(0., -Part.SwingSide * To.behind, 0.));
    Part.bLeafBehind = bBehind;
}

void UFrontRoomsDoorHandles::Tick(float DeltaSeconds)
{
    for (int32 Index = Moving.Num() - 1; Index >= 0; --Index)
    {
        auto& Part = Moving[Index];
        const auto* Door = Part.Door.Get();
        if (Door)
        {
            const auto To = Part.Motion.Tick(DeltaSeconds, Door->GetDoorOpenAngle());
            // A leaf that is pushed on while it still springs is drawn where the door has it.
            const bool bSprings = To.behind != 0.f &&
                FMath::Abs(Door->GetDoorOpenAngle() - frontrooms::door_handle::Motion::CrackDegrees) <= .5f;
            auto Drawn = To;
            if (!bSprings) Drawn.behind = 0.f;
            Pose(Part, Drawn);
            if (!Part.Motion.IsStill()) continue;
        }
        Moving.RemoveAtSwap(Index);
    }
}

TStatId UFrontRoomsDoorHandles::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsDoorHandles, STATGROUP_Tickables);
}

bool UFrontRoomsDoorHandles::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}
