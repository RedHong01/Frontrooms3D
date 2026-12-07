#include "FrontRoomsStructuresWellDeckDrains.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsStructuresWellDeckDrainSource.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresWellDeckDrains
{
namespace
{
    constexpr const TCHAR* Materials[] = {
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_ChromeSatin.M_Prop_ChromeSatin"),
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Plenum_Dark.M_Plenum_Dark")
    };
    const FName Slots[] = {TEXT("Prop_ChromeSatin"), TEXT("Plenum_Dark")};
    constexpr double DistanceCm[] = {200., 1094., 2400.};
    static_assert(UE_ARRAY_COUNT(DistanceCm) == DetailLevels);
    static_assert(UE_ARRAY_COUNT(SourceFloorCm) == Count);

    FString MeshPath(int32 Lod)
    {
        const FString Name = FString::Printf(TEXT("Kit_FloorDrain_Kit_FloorDrain_LOD%d"), Lod);
        return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Kit_FloorDrain/%s.%s"), *Name, *Name);
    }

    int32 DetailAt(double DistanceSquared)
    {
        for (int32 Level = 0; Level < DetailLevels; ++Level)
            if (DistanceSquared < FMath::Square(DistanceCm[Level])) return Level;
        return INDEX_NONE;
    }

    void Show(FFixture& Drain, int32 Detail)
    {
        if (Drain.ActiveDetail == Detail) return;
        if (Drain.ActiveDetail != INDEX_NONE)
            if (auto* Draw = Drain.Draws[Drain.ActiveDetail].Get()) Draw->SetVisibility(false);
        if (Detail != INDEX_NONE)
            if (auto* Draw = Drain.Draws[Detail].Get()) Draw->SetVisibility(true);
        Drain.ActiveDetail = Detail;
    }
}

bool FState::Build(AActor& Owner, USceneComponent& Root, bool bToday)
{
    if (!Root.IsRegistered() || Root.GetOwner() != &Owner || !Drains.IsEmpty()) return false;
    UMaterialInterface* Bound[UE_ARRAY_COUNT(Materials)]{};
    for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(Materials); ++Slot)
    {
        Bound[Slot] = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, Materials[Slot]));
        if (!Bound[Slot]) return false;
    }

    TStaticArray<UStaticMesh*, DetailLevels> Meshes;
    int32 MaterialIndices[DetailLevels][UE_ARRAY_COUNT(Materials)]{};
    for (int32 Level = 0; Level < DetailLevels; ++Level)
    {
        Meshes[Level] = FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *MeshPath(Level)));
        if (!Meshes[Level] || Meshes[Level]->GetStaticMaterials().Num() != UE_ARRAY_COUNT(Materials)) return false;
        for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(Materials); ++Slot)
        {
            MaterialIndices[Level][Slot] = Meshes[Level]->GetMaterialIndex(Slots[Slot]);
            if (MaterialIndices[Level][Slot] == INDEX_NONE) return false;
        }
    }

    for (const FVector& At : SourceFloorCm)
    {
        auto& Drain = Drains.AddDefaulted_GetRef();
        Drain.LocalFloor = At;
        Drain.RenderCentre = Root.GetComponentTransform().TransformPosition(At + Meshes[0]->GetBounds().Origin);
        for (int32 Level = 0; Level < DetailLevels; ++Level)
        {
            auto* Draw = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Draw);
            Draw->SetupAttachment(&Root);
            Draw->SetRelativeLocation(At);
            Draw->SetMobility(EComponentMobility::Movable);
            Draw->SetStaticMesh(Meshes[Level]);
            for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(Materials); ++Slot)
                Draw->SetMaterial(MaterialIndices[Level][Slot], Bound[Slot]);
            Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw->SetCanEverAffectNavigation(false);
            Draw->SetCastShadow(false);
            Draw->SetVisibility(false);
            Draw->RegisterComponent();
            Drain.Draws[Level] = Draw;
        }
    }
    SetToday(bToday);
    return Drains.Num() == Count;
}

void FState::SetToday(bool bToday)
{
    bShow = !bToday;
    if (!bShow)
        for (auto& Drain : Drains) Show(Drain, INDEX_NONE);
}

void FState::Update(const FVector& Eye)
{
    if (!bShow) return;
    // SP2 locks the vertical view to the source kit's 76 degree reference.
    for (auto& Drain : Drains) Show(Drain, DetailAt(FVector::DistSquared(Eye, Drain.RenderCentre)));
}
}
