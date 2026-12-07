#include "FrontRoomsStreamedDoor.h"

#include "../../../UnrealCore/FrontRoomsDoorVision.hpp"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

bool AFrontRoomsStreamedDoor::IsVisionLiteLeaf(const UPrimitiveComponent* Hit) const
{
    if (Hit != LeafCollision.Get() || !LeafMesh || !LeafMesh->GetStaticMesh()) return false;

    if (bSteelDoorAudio)
    {
        // The rated lite belongs to the moving classic EXIT only. The stair's sealed leaf uses a dead lite.
        return LeafMesh->GetAttachChildren().ContainsByPredicate([](const USceneComponent* Child)
        {
            const auto* Mesh = Cast<UStaticMeshComponent>(Child);
            return Mesh && Mesh->GetStaticMesh() &&
                Mesh->GetStaticMesh()->GetFName() == TEXT("Kit_DoorLite_Exit_Kit_DoorLite_Exit_LOD0");
        });
    }
    if (DoorFinish == EFrontRoomsDoorFinish::Reception || IsRunGoal()) return bHasAuthoredAppearance;

    const UStaticMesh* Mesh = LeafMesh->GetStaticMesh();
    return Mesh == VeneerLeafAsset.Get() || Mesh == BackOfHouseLeafAsset.Get();
}

bool AFrontRoomsStreamedDoor::PassesPlayerVisionLite(const UPrimitiveComponent* Hit, FVector WorldPoint) const
{
    namespace Vision = frontrooms::migration::door_vision;
    if (!IsVisionLiteLeaf(Hit)) return false;
    if (DoorFinish == EFrontRoomsDoorFinish::Reception && !bSteelDoorAudio)
        return PassesReceptionPlayerSight(WorldPoint);
    if (IsRunGoal() && (!bRunGoalReady || RunGoalLive < 1.f)) return false;

    const auto* Surface = BrokenBody->IsVisible() && BrokenBody->GetStaticMesh() ? BrokenBody.Get() : LeafMesh.Get();
    const FVector Local = Surface->GetComponentTransform().InverseTransformPosition(WorldPoint);
    const auto Rect = bSteelDoorAudio ? Vision::Exit : IsRunGoal() ? Vision::RunGoal : Vision::Ordinary;
    return Rect.PassesPlayerSight(Local.X, Local.Z);
}

bool AFrontRoomsStreamedDoor::GetOrdinaryPeekLeaf(FTransform& Out) const
{
    if (bSteelDoorAudio || IsRunGoal() || DoorFinish==EFrontRoomsDoorFinish::Reception || !LeafMesh ||
        !IsVisionLiteLeaf(LeafCollision.Get()) || !LeafMesh->IsVisible()) return false;
    Out=LeafMesh->GetComponentTransform();
    return true;
}
