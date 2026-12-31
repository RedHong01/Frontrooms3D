#include "FrontRoomsVestibuleScene.h"
#include "FrontRoomsRoomMarkerArt.h"
#include "FrontRoomsStairDoorHardware.h"
#include "FrontRoomsStairExitPlateVisual.h"
#include "FrontRoomsStairRescueSign.h"
#include "FrontRoomsStairShellMesh.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "../../../UnrealCore/FrontRoomsWalkableStair.hpp"

namespace
{
    using Geometry = frontrooms::migration::WalkableStairGeometry;
    constexpr double Half = Geometry::Half * 100;
    constexpr double WallHalf = Geometry::WallHalf * 100;
    constexpr double Outer = Half - Geometry::Inset * 100;
    constexpr double VestibuleWallCm = Geometry::ShellThickness * 100;
    constexpr double Inner = Outer - VestibuleWallCm;
    constexpr double TrimFace = Geometry::TrimFace * 100;
    constexpr double TrimProud = Geometry::TrimProud * 100;
    constexpr double Head = Geometry::OpeningHeight * 100;
    constexpr double NorthWidth = Geometry::DoorWidth * 100;
    constexpr double SouthWidth = Geometry::ExitOpeningWidth * 100;
    constexpr double Ceiling = 240;
    constexpr double CeilingSlab = 16;
    constexpr double FloorSlab = 20;
    constexpr double NorthLeaf = (Outer + Inner) * .5;

    UMaterialInterface* SourceSurface(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    template <typename T>
    T* Add(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        T* Piece = NewObject<T>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Piece);
        Piece->SetupAttachment(&Parent);
        Piece->SetMobility(EComponentMobility::Movable);
        Parts.Add(Piece);
        return Piece;
    }

    struct FShellBuilder
    {
        AActor& Owner;
        USceneComponent& Root;
        UStaticMesh& Cube;
        TArray<TWeakObjectPtr<USceneComponent>>& Parts;
        bool bOwnLights = true;

        UBoxComponent* Collider(FVector Location, FVector Size)
        {
            auto* Collision = Add<UBoxComponent>(Owner, Root, Parts);
            Collision->SetRelativeLocation(Location);
            Collision->InitBoxExtent(Size * .5);
            Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Collision->SetCanEverAffectNavigation(false);
            Collision->RegisterComponent();
            return Collision;
        }

        UStaticMeshComponent* Box(FVector Location, FVector Size, UMaterialInterface* Surface, bool bSolid)
        {
            auto* Piece = Add<UStaticMeshComponent>(Owner, Root, Parts);
            Piece->SetStaticMesh(&Cube);
            if (Surface) Piece->SetMaterial(0, Surface);
            Piece->SetRelativeLocation(Location);
            Piece->SetRelativeScale3D(Size / 100);
            Piece->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Piece->SetCanEverAffectNavigation(false);
            if (bOwnLights) Piece->SetLightingChannels(false, true, false);
            Piece->RegisterComponent();
            if (bSolid) Collider(Location, Size);
            return Piece;
        }

        void Opening(double Axis, double Span, double OpeningWidth, double Height, double Depth, double TrimAxis,
            UMaterialInterface* Wall, UMaterialInterface* Trim)
        {
            const double HalfWidth = OpeningWidth * .5;
            const double Sides = Span - HalfWidth - TrimFace;
            const double Header = Head + TrimFace;
            for (double Sign : {-1., 1.})
            {
                Box({Axis, Sign * (Span - Sides * .5), Height * .5}, {Depth, Sides, Height}, Wall, true);
                if (Trim) Box({TrimAxis, Sign * (HalfWidth + TrimFace * .5), Header * .5},
                    {Depth + TrimProud, TrimFace, Header}, Trim, false);
            }
            Box({Axis, 0, (Header + Height) * .5}, {Depth, 2 * (HalfWidth + TrimFace), Height - Header}, Wall, true);
            if (Trim) Box({TrimAxis, 0, Head + TrimFace * .5}, {Depth + TrimProud, OpeningWidth, TrimFace}, Trim, false);
        }

        /** Unity's band to 1.1 m and the dark cut-in line along its top, round all four walls up to the steel door frames. */
        void PaintBand()
        {
            constexpr double SteelFace = 5.08;
            const auto Strip = [&](UMaterialInterface* Surface, double Proud, double Low, double High)
            {
                const double Z = (Low + High) * .5, Tall = High - Low, Face = Inner - Proud * .5;
                const auto Paint = [&](FVector Location, FVector Size) { Box(Location, Size, Surface, false)->SetCastShadow(false); };
                for (double Side : {-1., 1.})
                {
                    Paint({0., Side * Face, Z}, {2. * Inner, Proud, Tall});
                    const double Gap = (Side < 0. ? SouthWidth : NorthWidth) * .5 + SteelFace;
                    for (double Hand : {-1., 1.})
                        Paint({Side * Face, Hand * (Gap + Inner) * .5, Z}, {Proud, Inner - Gap, Tall});
                }
            };
            Strip(SourceSurface(TEXT("Stair_Band")), .15, 0., 110.);
            Strip(SourceSurface(TEXT("Stair_CutIn")), .2, 109.4, 110.6);
        }
    };
}

bool FFrontRoomsVestibuleScene::Build(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube,
    const FTransform& SouthThreshold, int32 DepartingFloor)
{
    Destroy(Owner);
    auto* Origin = Add<USceneComponent>(Owner, Parent, Parts);
    FTransform Centre = SouthThreshold;
    Centre.AddToTranslation(SouthThreshold.GetRotation().RotateVector({Half, 0, 0}));
    Origin->SetRelativeTransform(Centre.GetRelativeTransform(Parent.GetComponentTransform()));
    Origin->RegisterComponent();
    Root = Origin;

    // C22's west hinge is on the south wall centre line. Its leaf is mirrored as a whole, with what hangs on it.
    const FTransform SouthHinge(FRotator(0., 90., 0.), FVector(-NorthLeaf, -SouthWidth * .5, 0.));
    auto* SouthPivot = Add<USceneComponent>(Owner, *Origin, Parts);
    SouthPivot->SetRelativeTransform(SouthHinge);
    SouthPivot->RegisterComponent();
    const auto HangSteel = [&]
    {
        auto* Steel = Add<UStaticMeshComponent>(Owner, *SouthPivot, Parts);
        Steel->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Steel->SetCanEverAffectNavigation(false);
        Steel->SetLightingChannels(false, true, false);
        Steel->RegisterComponent();
        return Steel;
    };
    auto* SouthFrame = HangSteel();
    auto* Leaf = HangSteel();
    const bool bSteelDoors = DressFrontRoomsWalkableStairDoor(*SouthFrame, *Leaf, EFrontRoomsWalkableStairDoor::UpperSealed, &PortArt);

    FShellBuilder AddPart{Owner, *Origin, Cube, Parts};
    UMaterialInterface* Wall = SourceSurface(TEXT("Stair_Block"));
    UMaterialInterface* Trim = bSteelDoors ? nullptr : SourceSurface(TEXT("Cove_Base"));
    AddPart.Box({0, 0, -FloorSlab * .5}, {2 * Half, 2 * Half, FloorSlab}, SourceSurface(TEXT("Stair_Fill")), true);
    AddPart.Box({0, 0, Ceiling + CeilingSlab * .5}, {2 * Outer, 2 * Outer, CeilingSlab},
        SourceSurface(TEXT("Stair_Slab")), true);
    for (double Sign : {-1., 1.})
        AddPart.Box({0, Sign * NorthLeaf, Ceiling * .5}, {2 * Outer, VestibuleWallCm, Ceiling}, Wall, true);
    const double FrameAxis = Outer - (VestibuleWallCm + TrimProud) * .5;
    AddPart.Opening(-NorthLeaf, Inner, SouthWidth, Ceiling, VestibuleWallCm, -FrameAxis, Wall, Trim);
    AddPart.Opening(NorthLeaf, Inner, NorthWidth, Ceiling, VestibuleWallCm, FrameAxis, Wall, Trim);
    AddPart.PaintBand();
    const FVector RescueWallBases[]{{-Inner, 88., 0.}};
    FrontRoomsStairRescueSign::Mount(Owner, *Origin, Cube, RescueWallBases, Parts);
    FrontRoomsStairExitPlateVisual::MountLandingSigns(Owner, *Origin,
        frontrooms::migration::stair_plates::Shell::Vestibule, DepartingFloor, Parts);

    if (bSteelDoors)
    {
        FrontRoomsStairDoorHardware::MountHinges(Owner, *Leaf, false, Parts);
        FrontRoomsStairDoorHardware::MountCloser(Owner, *Leaf, *Leaf, false, FrontRoomsStairDoorHardware::ShellShoeCm, Parts);
    }
    else Leaf = AddPart.Box({-NorthLeaf, 0, (Head - 2) * .5}, {5, SouthWidth - 2, Head - 2},
        SourceSurface(TEXT("Door_Veneer")), false);
    Leaf->SetVisibility(false, true);
    SouthLeaf = Leaf;
    const FTransform ExitPlatePose(FRotator(0., -90., 0.), FVector(50., -2.5, 152.4));
    if (auto* Plate = FrontRoomsStairExitPlateVisual::Mount(Owner, *Origin, ExitPlatePose * SouthHinge,
        DepartingFloor, false))
    {
        SouthExitPlate = Plate;
        Parts.Add(Plate);
    }
    auto* SealedLeaf = AddPart.Collider({-NorthLeaf, 0, (Head - 2) * .5}, {5, SouthWidth - 2, Head - 2});
    SealedLeaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SouthCollision = SealedLeaf;
    Lighting.BuildVestibule(Owner, *Origin, static_cast<float>(Ceiling), static_cast<float>(Inner), Parts);

    FActorSpawnParameters Spawn;
    Spawn.Owner = &Owner;
    Spawn.ObjectFlags = RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FTransform Hinge(FRotator(0, 90, 0), FVector(NorthLeaf, -NorthWidth * .5, 0));
    auto* Gate = Owner.GetWorld()->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
        Hinge * Origin->GetComponentTransform(), Spawn);
    if (!Gate)
    {
        Destroy(Owner);
        return false;
    }
    Gate->InitializeDoor({}, SourceSurface(TEXT("Door_Veneer")), {});
    Gate->SetOpeningLock(true, true);
    Gate->UseVestibuleNorthAudio();
    if (bSteelDoors && Gate->UseVestibuleNorthAppearance(PortArt))
        FrontRoomsStairDoorHardware::MountHinges(*Gate, *Gate->GetLeafHinge(), true, Parts);
    TInlineComponentArray<UStaticMeshComponent*> GateMeshes(Gate);
    for (auto* Mesh : GateMeshes) Mesh->SetLightingChannels(false, true, false);
    Gate->AttachAuthoredStairDoorPlates(false);
    Gate->AttachToComponent(Origin, FAttachmentTransformRules::KeepWorldTransform);
    Door = Gate;
    Receptacle.Build(Owner, *Origin, {0., Inner, FFrontRoomsStairReceptacle::CentreHeightCm}, Ceiling, true, Parts);
    // Unity turns the marker by the map's seed. Either way round it reads the same from the floor.
    FrontRoomsRoomMarkerArt::Spawn(Owner, *Origin, {70., 0., Ceiling}, 0.f, true, Parts);
    return true;
}

void FFrontRoomsVestibuleScene::JoinNextFloor(AActor& Owner, UStaticMesh& Cube, float CeilingMetres, UMaterialInterface* Paper)
{
    if (USceneComponent* Origin = Root.Get())
    {
        const double Face = Half + WallHalf;
        const double Depth = Face - Outer;
        FShellBuilder AddPart{Owner, *Origin, Cube, Parts, false};
        AddPart.Opening(Outer + Depth * .5, Half - WallHalf, SouthWidth,
            FMath::Max(CeilingMetres * 100.0, Ceiling + CeilingSlab), Depth,
            Outer + (Depth + TrimProud) * .5, Paper, SourceSurface(TEXT("Cove_Base")));
    }
    // From here on the corridor's lamps light the door's other face.
    if (auto* Gate = Door.Get())
    {
        TInlineComponentArray<UMeshComponent*> Meshes(Gate);
        for (auto* Mesh : Meshes) Mesh->SetLightingChannels(true, true, false);
    }
}

void FFrontRoomsVestibuleScene::Destroy(AActor& Owner)
{
    Receptacle.SetDocking(false);
    Receptacle = {};
    DestroyFrontRoomsExitEnvironment(Owner, PortArt);
    if (auto* Gate = Door.Get()) Gate->Destroy();
    Door.Reset();
    for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
    {
        if (auto* Piece = Parts[Index].Get())
        {
            Owner.RemoveInstanceComponent(Piece);
            Piece->DestroyComponent();
        }
    }
    Parts.Reset();
    Root.Reset();
    SouthLeaf.Reset();
    SouthExitPlate.Reset();
    SouthCollision.Reset();
    Lighting.Reset();
}

void FFrontRoomsVestibuleScene::SealSouth()
{
    if (auto* Leaf = SouthLeaf.Get()) Leaf->SetVisibility(true, true);
    FrontRoomsStairExitPlateVisual::SetShown(SouthExitPlate.Get(), true);
    if (auto* Collision = SouthCollision.Get()) Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void FFrontRoomsVestibuleScene::SetLampGain(float Gain)
{
    Lighting.SetLevel(Gain);
}

AFrontRoomsStreamedDoor* FFrontRoomsVestibuleScene::NorthDoor() const
{
    return Door.Get();
}

FVector FFrontRoomsVestibuleScene::NorthThreshold() const
{
    return Root.IsValid() ? Root->GetComponentTransform().TransformPosition({Half, 0, 0}) : FVector::ZeroVector;
}

float FFrontRoomsVestibuleScene::SouthDepth(FVector WorldFeet) const
{
    return Root.IsValid() ? (Root->GetComponentTransform().InverseTransformPosition(WorldFeet).X + Half) * .01 : 0.f;
}
