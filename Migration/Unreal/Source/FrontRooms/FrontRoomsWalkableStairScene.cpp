#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsRoomMarkerArt.h"
#include "../../../UnrealCore/FrontRoomsRoomMarkerPlan.hpp"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    using namespace frontrooms::migration;
    using Geometry = WalkableStairGeometry;

    FVector Axes(StairPoint P) { return FVector(P.z, P.x, P.y); }
    FVector Centimetres(StairPoint P) { return Axes(P) * 100; }

    FTransform Place(const StairBox& Box)
    {
        return FTransform(FRotationMatrix::MakeFromXZ(Axes(Box.forward), Axes(Box.up)).ToQuat(), Centimetres(Box.center));
    }

    template <typename Component>
    Component* Attach(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        Component* Part = NewObject<Component>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Parts.Add(Part);
        return Part;
    }

    UBoxComponent* AddCollider(AActor& Owner, USceneComponent& Root, const StairBox& Box,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        UBoxComponent* Collision = Attach<UBoxComponent>(Owner, Root, Parts);
        Collision->InitBoxExtent(Centimetres(Box.size) * 0.5);
        Collision->SetRelativeTransform(Place(Box));
        Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
        Collision->SetCanEverAffectNavigation(false);
        Collision->RegisterComponent();
        return Collision;
    }

    void AddVisibleBox(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube, UMaterialInterface* Surface,
        const StairBox& Box, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        UStaticMeshComponent* Face = Attach<UStaticMeshComponent>(Owner, Root, Parts);
        Face->SetStaticMesh(&Cube);
        if (Surface) Face->SetMaterial(0, Surface);
        FTransform Transform = Place(Box);
        Transform.SetScale3D(Axes(Box.size));
        Face->SetRelativeTransform(Transform);
        Face->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Face->SetCanEverAffectNavigation(false);
        Face->SetLightingChannels(false, true, false);
        Face->RegisterComponent();
    }

    UStaticMesh* FindUpperLandingPan()
    {
        return LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Props/Kit_StairLanding_SteelPan/"
            "Kit_StairLanding_SteelPan_Kit_StairLanding_SteelPan_LOD0.Kit_StairLanding_SteelPan_Kit_StairLanding_SteelPan_LOD0"),
            nullptr, LOAD_NoWarn);
    }

    void AddStairRoomMarkers(AActor& Owner, USceneComponent& Root, bool bHasPan, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        const FVector World = Root.GetComponentLocation() * .01;
        const GridCoord Cell{FMath::FloorToInt32(World.Y / MapConstants::CellSizeMeters),
            FMath::FloorToInt32((World.X + Geometry::Half) / MapConstants::CellSizeMeters)};
        // The source shell uses its cell and seed 0, with independently salted lamp ends.
        const bool bUpper = FrontRoomsRoomMarkerArt::Spawn(Owner, Root, Centimetres({0.f, Geometry::SlabY, 1.45f}),
            roomMarkers::YawFor(false, 0, Cell), true, Parts);
        const bool bLower = FrontRoomsRoomMarkerArt::Spawn(Owner, Root, Centimetres({-.45f, bHasPan ? -.053f : -.25f, .80f}),
            roomMarkers::YawFor(false, 0, Cell, roomMarkers::OrientationSalt + 1), true, Parts);
        if (!bUpper || !bLower)
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms stair: HALVERSON room marker mesh was not found."));
    }

    UMaterialInterface* FindStairMaterial(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Stair_%s.M_Stair_%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }
}

bool FFrontRoomsWalkableStairScene::Build(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube,
    const FTransform& Threshold, float FarCeiling)
{
    Destroy(Owner);
    USceneComponent* Root = Attach<USceneComponent>(Owner, Parent, Parts);
    Root->SetRelativeTransform(Threshold.GetRelativeTransform(Parent.GetComponentTransform()));
    Root->RegisterComponent();
    Shell = Root;

    UMaterialInterface* Walls = FindStairMaterial(TEXT("BlockWalk"));
    UMaterialInterface* Slab = FindStairMaterial(TEXT("Slab"));
    UMaterialInterface* Concrete = FindStairMaterial(TEXT("Fill"));
    UMaterialInterface* Rails = FindStairMaterial(TEXT("SteelEnamel"));
    UStaticMesh* UpperPan = FindUpperLandingPan();
    for (const StairBox& Box : Geometry::Colliders(FarCeiling))
    {
        AddCollider(Owner, *Root, Box, Parts);
        switch (Box.kind)
        {
        case StairColliderKind::Ramp:
        case StairColliderKind::HoseStation:
        case StairColliderKind::Riser:
            break;
        case StairColliderKind::Guard:
        {
            // The thin collision sheet remains invisible. Display rails along its upper and lower edges.
            StairBox Rail = Box;
            Rail.size.y = 0.04f;
            Rail.center = Box.center + Box.up * (Box.size.y * 0.48f);
            AddVisibleBox(Owner, *Root, Cube, Rails, Rail, Parts);
            Rail.center = Box.center - Box.up * (Box.size.y * 0.20f);
            AddVisibleBox(Owner, *Root, Cube, Rails, Rail, Parts);
            break;
        }
        case StairColliderKind::Slab:
            AddVisibleBox(Owner, *Root, Cube, Slab, Box, Parts);
            break;
        case StairColliderKind::Landing:
            if (UpperPan && FMath::IsNearlyZero(Box.center.y + .125f))
            {
                // Use the authored pan here. The invisible gameplay collision keeps the original step support.
                auto* Pan = Attach<UStaticMeshComponent>(Owner, *Root, Parts);
                Pan->SetStaticMesh(UpperPan);
                Pan->SetLightingChannels(false, true, false);
                Pan->SetRelativeLocation(Centimetres({0.f, 0.f, Geometry::ExitEdgeZ}));
                Pan->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Pan->SetCanEverAffectNavigation(false);
                Pan->RegisterComponent();
                // The doorway floor extends past the visible pan to meet the map's walk surface.
                const StairBox Sill{StairColliderKind::Landing,
                    {0.f, -.025f, (Geometry::CorridorFaceZ + Geometry::DoorWallZ) * .5f},
                    {Box.size.x, .05f, Geometry::DoorWallZ - Geometry::CorridorFaceZ}};
                AddVisibleBox(Owner, *Root, Cube, Concrete, Sill, Parts);
            }
            else AddVisibleBox(Owner, *Root, Cube, Concrete, Box, Parts);
            break;
        case StairColliderKind::Headroom:
            AddVisibleBox(Owner, *Root, Cube, Rails, Box, Parts);
            break;
        default:
            AddVisibleBox(Owner, *Root, Cube, Walls, Box, Parts);
            break;
        }
    }
    for (const StairFlight& Flight : Geometry::Flights)
        for (int32 Tread = 1; Tread <= Geometry::Treads; ++Tread)
            AddVisibleBox(Owner, *Root, Cube, Concrete, Geometry::VisualTread(Flight, Tread), Parts);

    Lighting.Build(Owner, *Root, Parts);
    AddStairRoomMarkers(Owner, *Root, UpperPan != nullptr, Parts);

    constexpr float DoorAxisZ = (Geometry::Inset + Geometry::DoorWallZ) * 0.5f;
    USceneComponent* UpperPivot = Attach<USceneComponent>(Owner, *Root, Parts);
    UpperPivot->SetRelativeTransform(FTransform(FRotator(0, 90, 0),
        Centimetres({-Geometry::ExitOpeningWidth * 0.5f, 0, DoorAxisZ})));
    UpperPivot->RegisterComponent();
    UStaticMeshComponent* UpperFrameMesh = Attach<UStaticMeshComponent>(Owner, *UpperPivot, Parts);
    UStaticMeshComponent* UpperLeafMesh = Attach<UStaticMeshComponent>(Owner, *UpperPivot, Parts);
    UpperFrameMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    UpperLeafMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    UpperFrameMesh->SetLightingChannels(false, true, false);
    UpperLeafMesh->SetLightingChannels(false, true, false);
    UpperFrameMesh->RegisterComponent();
    UpperLeafMesh->RegisterComponent();
    if (!DressFrontRoomsWalkableStairDoor(*UpperFrameMesh, *UpperLeafMesh, EFrontRoomsWalkableStairDoor::UpperSealed, &PortArt))
    {
        Destroy(Owner);
        return false;
    }
    UpperLeafMesh->SetVisibility(false, true);
    UpperSealedLeaf = UpperLeafMesh;

    const FVector FarHinge = Centimetres({Geometry::FarOpeningWidth * 0.5f, Geometry::FarY, DoorAxisZ});
    const FTransform LeafPose(FRotator(0, -90, 0), FarHinge);
    FActorSpawnParameters Spawn;
    Spawn.Owner = &Owner;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = Owner.GetWorld()->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
        LeafPose * Root->GetComponentTransform(), Spawn);
    if (!Door)
    {
        Destroy(Owner);
        return false;
    }
    Door->InitializeDoor({}, nullptr, {});
    Door->SetOpeningLock(true);
    Door->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
    FarDoor = Door;
    if (!Door->UseFarStairAppearance(PortArt))
    {
        Destroy(Owner);
        return false;
    }
    TInlineComponentArray<UStaticMeshComponent*> DoorMeshes(Door);
    for (auto* Mesh : DoorMeshes) Mesh->SetLightingChannels(false, true, false);
    return true;
}

void FFrontRoomsWalkableStairScene::Destroy(AActor& Owner)
{
    DestroyFrontRoomsExitEnvironment(Owner, PortArt);
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get()) Door->Destroy();
    FarDoor.Reset();
    for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
    {
        if (USceneComponent* Part = Parts[Index].Get())
        {
            Owner.RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    }
    Parts.Reset();
    Lighting.Reset();
    Shell.Reset();
    ReentryBlocker.Reset();
    UpperSealedLeaf.Reset();
}

void FFrontRoomsWalkableStairScene::SealUpperExit(AActor& Owner)
{
    if (USceneComponent* Root = Shell.Get(); Root && !ReentryBlocker.IsValid())
        ReentryBlocker = AddCollider(Owner, *Root, Geometry::ReentryBlocker(), Parts);
}

FVector FFrontRoomsWalkableStairScene::Rebase()
{
    if (USceneComponent* Root = Shell.Get())
    {
            if (UStaticMeshComponent* Leaf = UpperSealedLeaf.Get()) Leaf->SetVisibility(true, true);
        const FVector Delta = Root->GetComponentTransform().TransformVectorNoScale(Centimetres(Geometry::RebaseDelta));
        Root->AddWorldOffset(Delta, false, nullptr, ETeleportType::TeleportPhysics);
        return Delta;
    }
    return FVector::ZeroVector;
}

void FFrontRoomsWalkableStairScene::OpenFarDoor(FVector Feet)
{
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get())
    {
        Door->SetOpeningLock(false);
        Door->CrackAfterKeyTurn(Feet, false);
    }
}

void FFrontRoomsWalkableStairScene::CloseFarDoor()
{
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get()) Door->SealForTransition();
}

bool FFrontRoomsWalkableStairScene::FarDoorLatched() const
{
    const AFrontRoomsStreamedDoor* Door = FarDoor.Get();
    return Door && Door->GetDoorMotion() == EFrontRoomsDoorMotion::Rest && Door->GetDoorOpenAngle() < 0.5f;
}

bool FFrontRoomsWalkableStairScene::FarDoorPassable() const
{
    const AFrontRoomsStreamedDoor* Door = FarDoor.Get();
    return Door && Door->IsPassable();
}

StairPoint FFrontRoomsWalkableStairScene::ToShell(FVector World) const
{
    if (const USceneComponent* Root = Shell.Get())
    {
        const FVector Local = Root->GetComponentTransform().InverseTransformPosition(World) / 100;
        return {static_cast<float>(Local.Y), static_cast<float>(Local.Z), static_cast<float>(Local.X)};
    }
    return {};
}

FVector FFrontRoomsWalkableStairScene::ToWorld(StairPoint Local) const
{
    const USceneComponent* Root = Shell.Get();
    return Root ? Root->GetComponentTransform().TransformPosition(Centimetres(Local)) : FVector::ZeroVector;
}
