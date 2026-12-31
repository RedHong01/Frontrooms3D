#include "FrontRoomsWalkableStairScene.h"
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

    UStaticMeshComponent* AddVisibleBox(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube, UMaterialInterface* Surface,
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
        return Face;
    }

    /** The far door wall is thickened toward the next floor's corridor. That side belongs to the floor, not to the stair. */
    bool FacesNextFloor(const StairBox& Box)
    {
        return (Box.kind == StairColliderKind::Wall || Box.kind == StairColliderKind::DoorJamb) &&
            Box.center.z < Geometry::Inset;
    }

    FVector Metres(StairPoint P) { return FVector(P.x, P.y, P.z); }

    void AddBlockWall(AActor& Owner, USceneComponent& Root, UMaterialInterface* Block, const StairBox& Box,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        // One component to a wall: Lumen lays its cards round each component's own box.
        FFrontRoomsStairMesh Wall;
        Wall.Box(Metres(Box.center), Metres(Box.size));
        Wall.Mount(Owner, Root, Block, TEXT("FrontRooms.Stair.BlockWall"), EFrontRoomsStairMeshUse::Solid, Parts);
    }

    /** Unity's StairShell.BuildBand: tan semi-gloss to 1.1 m over the walking line, with a dark cut-in line along its top. */
    void AddPaintBand(AActor& Owner, USceneComponent& Root, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        constexpr double Top = 1.1, Proud = .0015, LineProud = .001, LineLow = .008, LineHigh = .004;
        constexpr double Under = .35, FloorUnder = .06, BarrierZ = 3.72;
        constexpr double Door = Geometry::DoorWallZ, Exit = Geometry::ExitEdgeZ, Turn = Geometry::TurnEdgeZ, Far = Geometry::FarWallZ;
        constexpr double Inner = Geometry::InnerX, TurnY = Geometry::TurnY, FarY = Geometry::FarY;
        UMaterialInterface* const Paint = FindFrontRoomsStairSurface(TEXT("Stair_BandWalk"));
        UMaterialInterface* const Line = FindFrontRoomsStairSurface(TEXT("Stair_CutIn"));
        FFrontRoomsStairMesh CutIn;
        const auto Strip = [&](FFrontRoomsStairMesh& Band, FVector From, FVector To, const FVector& Normal, double Below)
        {
            const auto Up = [](const FVector& P, double Height) { return P + FVector(0., Height, 0.); };
            From += Normal * Proud;
            To += Normal * Proud;
            Band.Quad(Up(From, -Below), Up(To, -Below), Up(To, Top), Up(From, Top), Normal);
            // Lumen lays its cards round a mesh's bounds and misses a sheet that is their far side: the band was black in
            // bounced light. A scrap of paint inside the wall gives the sheet its depth.
            const FVector In = (From + To) * .5 - Normal * .01, Along = (To - From).GetSafeNormal() * .004;
            Band.Quad(In, In + Along, Up(In + Along, .004), Up(In, .004), Normal);
            From += Normal * LineProud;
            To += Normal * LineProud;
            CutIn.Quad(Up(From, Top - LineLow), Up(To, Top - LineLow), Up(To, Top + LineHigh), Up(From, Top + LineHigh), Normal);
        };
        const auto Mount = [&](FFrontRoomsStairMesh& Band)
        {
            Band.Mount(Owner, Root, Paint, TEXT("FrontRooms.Stair.Band"), EFrontRoomsStairMeshUse::Paint, Parts);
        };

        for (const double Side : {1., -1.})
        {
            const double X = Side * Inner;
            const FVector Normal(-Side, 0., 0.);
            // Flight 1 falls along the latch side, flight 2 along the hinge side.
            const double AtExit = Side > 0. ? 0. : FarY;
            FFrontRoomsStairMesh Band;
            Strip(Band, {X, 0., Door}, {X, 0., Exit}, Normal, Under);
            Strip(Band, {X, AtExit, Exit}, {X, TurnY, Turn}, Normal, Under);
            Strip(Band, {X, TurnY, Turn}, {X, TurnY, Far}, Normal, Under);
            Strip(Band, {X, FarY, Door}, {X, FarY, Side > 0. ? BarrierZ : Exit}, Normal, FloorUnder);
            Mount(Band);
        }
        FFrontRoomsStairMesh DoorWall;
        for (const double Side : {1., -1.})
        {
            const auto Beside = [&](double Floor, double HalfOpening)
            {
                Strip(DoorWall, {Side * (HalfOpening + Geometry::TrimFace), Floor, Door}, {Side * Inner, Floor, Door},
                    {0., 0., 1.}, FloorUnder);
            };
            Beside(0., Geometry::ExitOpeningWidth * .5);
            Beside(FarY, Geometry::FarOpeningWidth * .5);
        }
        Mount(DoorWall);
        FFrontRoomsStairMesh TurnWall;
        Strip(TurnWall, {-Inner, TurnY, Far}, {Inner, TurnY, Far}, {0., 0., -1.}, FloorUnder);
        Mount(TurnWall);
        CutIn.Mount(Owner, Root, Line, TEXT("FrontRooms.Stair.CutIn"), EFrontRoomsStairMeshUse::ThinTrim, Parts);
    }

    /** The 4 in vinyl cove along the foot of every wall on the shaft floor. */
    void AddCove(AActor& Owner, USceneComponent& Root, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        constexpr double High = .1, Thick = .004, Y = Geometry::FarY + High * .5;
        constexpr double Door = Geometry::DoorWallZ, Far = Geometry::FarWallZ, Inner = Geometry::InnerX;
        constexpr double Jamb = Geometry::FarOpeningWidth * .5 + Geometry::TrimFace;
        FFrontRoomsStairMesh Cove;
        Cove.Box({0., Y, Far - Thick * .5}, {2. * Inner, High, Thick});
        for (const double Side : {1., -1.})
        {
            Cove.Box({Side * (Inner - Thick * .5), Y, (Door + Far) * .5}, {Thick, High, Far - Door});
            Cove.Box({Side * (Jamb + Inner) * .5, Y, Door + Thick * .5}, {Inner - Jamb, High, Thick});
        }
        Cove.Mount(Owner, Root, FindFrontRoomsStairSurface(TEXT("Stair_CutIn")), TEXT("FrontRooms.Stair.Cove"),
            EFrontRoomsStairMeshUse::ThinTrim, Parts);
    }

    /** The 4 in standpipe between its two valves, from the shaft floor to the slab, with the sprinkler head beside it. */
    void AddStandpipe(AActor& Owner, USceneComponent& Root, bool bHasValves, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        constexpr double Radius = .05715, X = Geometry::InnerX - .09, Z = .80;
        constexpr double Floor = Geometry::FarY, Slab = Geometry::SlabY, StubLow = .6, StubHigh = 1.8;
        constexpr int32 Sides = 24;
        FFrontRoomsStairMesh Riser;
        const auto Pipe = [&](double From, double To, double Extra = 0.)
        {
            Riser.Cylinder({X, From, Z}, {X, To, Z}, Radius + Extra, Sides);
        };
        if (bHasValves)
        {
            // Each valve kit brings its own length of pipe.
            Pipe(Floor, Floor + StubLow);
            Pipe(Floor + StubHigh, StubLow);
            Pipe(StubHigh, Slab);
        }
        else Pipe(Floor, Slab);
        // Escutcheons where it passes the shaft floor, the exit landing's fill and pan, and the slab.
        Pipe(Floor, Floor + .008, .016);
        Pipe(0., .008, .016);
        Pipe(-.213, -.205, .016);
        Pipe(Slab - .008, Slab, .016);
        for (const double Height : {-1., 2.5})
        {
            // A band of 8 mm round the pipe, and a flat bar from it to the wall.
            constexpr double Strap = .004, Bar = X + Radius + Strap;
            Pipe(Height - Strap, Height + Strap, Strap * 2.);
            Riser.Box({(Bar + Geometry::InnerX) * .5, Height, Z}, {Geometry::InnerX - Bar, .032, .006});
        }
        Riser.Mount(Owner, Root, FindFrontRoomsStairSurface(TEXT("Stair_RedEnamel")), TEXT("FrontRooms.Stair.Riser"),
            EFrontRoomsStairMeshUse::Solid, Parts);

        FFrontRoomsStairMesh Sprinkler;
        Sprinkler.Cylinder({.9, Slab - .12, 2.2}, {.9, Slab, 2.2}, .013, 10);
        Sprinkler.Cylinder({.9, Slab - .131, 2.2}, {.9, Slab - .125, 2.2}, .028, 14);
        Sprinkler.Mount(Owner, Root, FindFrontRoomsStairSurface(TEXT("Stair_ValveBrass")), TEXT("FrontRooms.Stair.Sprinkler"),
            EFrontRoomsStairMeshUse::Paint, Parts);
    }

    /** The door's reveal through the thickening, in the floor's own trim. It stops where the steel frame's soffit begins. */
    void AddCorridorFrame(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        constexpr float Half = Geometry::FarOpeningWidth * .5f, Trim = Geometry::TrimFace, Head = Geometry::OpeningHeight;
        constexpr float Front = Geometry::CorridorFaceZ - Geometry::TrimProud, Soffit = Geometry::DoorAxisZ - .0381f;
        constexpr float Recess = .0005f;
        UMaterialInterface* const Surface = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Cove_Base.M_Cove_Base"), nullptr, LOAD_NoWarn);
        const auto Frame = [&](float From, float To, float Inside)
        {
            const float Wide = Trim - Inside, Z = (From + To) * .5f, Deep = To - From;
            const auto Add = [&](StairPoint Centre, StairPoint Size)
            {
                AddVisibleBox(Owner, Root, Cube, Surface, {StairColliderKind::DoorJamb, Centre, Size}, Parts)
                    ->SetLightingChannels(true, false, false);
            };
            for (const float Side : {-1.f, 1.f})
                Add({Side * (Half + Inside + Wide * .5f), Geometry::FarY + (Head + Trim) * .5f, Z}, {Wide, Head + Trim, Deep});
            Add({0.f, Geometry::FarY + Head + Inside + Wide * .5f, Z}, {2.f * Half, Wide, Deep});
        };
        Frame(Front, Soffit, 0.f);
        Frame(Soffit, Geometry::Inset, Recess);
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

    void AddAuthoredWallRails(AActor& Owner, USceneComponent& Root, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Props/Kit_StairRail_Wall/"
            "Kit_StairRail_Wall_Kit_StairRail_Wall_LOD0.Kit_StairRail_Wall_Kit_StairRail_Wall_LOD0"), nullptr, LOAD_NoWarn);
        if (!Mesh) return;

        UMaterialInterface* Worn = FindStairMaterial(TEXT("RailWorn"));
        UMaterialInterface* Enamel = FindStairMaterial(TEXT("RailEnamel"));
        for (const StairFlight& Flight : Geometry::Flights)
        {
            auto* Rail = Attach<UStaticMeshComponent>(Owner, Root, Parts);
            Rail->ComponentTags.Add(FName(TEXT("FrontRooms.Stair.WallRail")));
            Rail->SetStaticMesh(Mesh);
            Rail->SetRelativeLocation(Centimetres(Flight.top));
            Rail->SetRelativeRotation(FRotator(0., Flight.direction > 0.f ? 0. : 180., 0.));
            Rail->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Rail->SetCanEverAffectNavigation(false);
            Rail->SetLightingChannels(false, true, false);
            const auto& Slots = Mesh->GetStaticMaterials();
            for (int32 Index = 0; Index < Slots.Num(); ++Index)
            {
                FName Slot = Slots[Index].MaterialSlotName;
#if WITH_EDITORONLY_DATA
                if (!Slots[Index].ImportedMaterialSlotName.IsNone()) Slot = Slots[Index].ImportedMaterialSlotName;
#endif
                if (Worn && Slot == TEXT("Stair_RailWorn")) Rail->SetMaterial(Index, Worn);
                if (Enamel && Slot == TEXT("Stair_RailEnamel")) Rail->SetMaterial(Index, Enamel);
            }
            Rail->RegisterComponent();
        }
    }
    struct FStairSafetyKits
    {
        UStaticMesh* Flight = nullptr;
        UStaticMesh* ExitLanding = nullptr;
        UStaticMesh* TurnWell = nullptr;
        UStaticMesh* Headroom = nullptr;

        bool HasGuards() const { return Flight && ExitLanding && TurnWell; }
    };

    UStaticMesh* FindSafetyKit(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s_LOD0.%s_%s_LOD0"),
            Name, Name, Name, Name, Name);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    void AddSafetyKits(AActor& Owner, USceneComponent& Root, const FStairSafetyKits& Kits,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        struct FFinish
        {
            FName Slot;
            UMaterialInterface* Material;
        };
        const FFinish Finishes[] = {
            {TEXT("Stair_SteelEnamel"), FindStairMaterial(TEXT("SteelEnamel"))},
            {TEXT("Stair_RailWorn"), FindStairMaterial(TEXT("RailWorn"))},
            {TEXT("Stair_RailEnamel"), FindStairMaterial(TEXT("RailEnamel"))},
        };
        const auto Mount = [&](UStaticMesh& Mesh, const TCHAR* Label, StairPoint Point, double Yaw)
        {
            auto* Part = Attach<UStaticMeshComponent>(Owner, Root, Parts);
            Part->ComponentTags.Add(FName(TEXT("FrontRooms.Stair.SafetyKit")));
            Part->ComponentTags.Add(FName(Label));
            Part->SetStaticMesh(&Mesh);
            Part->SetRelativeLocation(Centimetres(Point));
            Part->SetRelativeRotation(FRotator(0., Yaw, 0.));
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetLightingChannels(false, true, false);
            const auto& Slots = Mesh.GetStaticMaterials();
            for (int32 Index = 0; Index < Slots.Num(); ++Index)
            {
                FName Name = Slots[Index].MaterialSlotName;
#if WITH_EDITORONLY_DATA
                if (!Slots[Index].ImportedMaterialSlotName.IsNone()) Name = Slots[Index].ImportedMaterialSlotName;
#endif
                for (const FFinish& Finish : Finishes)
                    if (Finish.Material && Name == Finish.Slot) Part->SetMaterial(Index, Finish.Material);
            }
            Part->RegisterComponent();
        };

        if (Kits.HasGuards())
        {
            Mount(*Kits.Flight, TEXT("FrontRooms.Stair.Guard.Flight1"), Geometry::Flights[0].top, 0.);
            Mount(*Kits.Flight, TEXT("FrontRooms.Stair.Guard.Flight2"), Geometry::Flights[1].top, 180.);
            constexpr float LandingGuardX = -(Geometry::InnerX - (Geometry::FlightX - Geometry::FlightHalf)) * .5f;
            Mount(*Kits.ExitLanding, TEXT("FrontRooms.Stair.Guard.ExitLanding"),
                {LandingGuardX, 0.f, Geometry::ExitEdgeZ - .035f}, 0.);
            Mount(*Kits.TurnWell, TEXT("FrontRooms.Stair.Guard.TurnWell"),
                {0.f, Geometry::TurnY, Geometry::TurnEdgeZ + .035f}, 0.);
        }
        if (Kits.Headroom)
            Mount(*Kits.Headroom, TEXT("FrontRooms.Stair.Guard.Headroom"), {0.f, Geometry::FarY, 3.72f}, 0.);
    }


}

bool FFrontRoomsWalkableStairScene::Build(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube,
    const FTransform& Threshold, float FarCeiling, int32 DepartingFloor)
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
    const FRotator TurnedBack(0., 180., 0.);
    const auto MountKit = [&](const TCHAR* Name, StairPoint Point, FRotator Turn, FName Tag)
    {
        return MountFrontRoomsStairKit(Owner, *Root, Name, FTransform(Turn, Centimetres(Point)), Tag, Parts);
    };
    const FName FlightTag(TEXT("FrontRooms.Stair.Flight")), LandingTag(TEXT("FrontRooms.Stair.Landing"));
    const auto* ExitPan = MountKit(TEXT("Kit_StairLanding_SteelPan"), {0.f, 0.f, Geometry::ExitEdgeZ}, FRotator::ZeroRotator, LandingTag);
    if (ExitPan) MountKit(TEXT("Kit_StairLanding_SteelPan"), {0.f, Geometry::TurnY, Geometry::TurnEdgeZ}, TurnedBack, LandingTag);
    const FStairSafetyKits Safety{
        FindSafetyKit(TEXT("Kit_StairGuard_Flight")), FindSafetyKit(TEXT("Kit_StairGuard_Landing_1540")),
        FindSafetyKit(TEXT("Kit_StairGuard_Landing_420")), FindSafetyKit(TEXT("Kit_StairBarrier_2660")),
    };
    CorridorSide.Reset();
    for (const StairBox& Box : Geometry::Colliders(FarCeiling))
    {
        AddCollider(Owner, *Root, Box, Parts);
        if (FacesNextFloor(Box))
        {
            CorridorSide.Add(AddVisibleBox(Owner, *Root, Cube, Walls, Box, Parts));
            continue;
        }
        switch (Box.kind)
        {
        case StairColliderKind::Ramp:
        case StairColliderKind::HoseStation:
        case StairColliderKind::Riser:
            break;
        case StairColliderKind::Guard:
        {
            if (Safety.HasGuards()) break;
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
            if (ExitPan && FMath::IsNearlyEqual(Box.center.y, Geometry::TurnY - .125f)) break;
            if (ExitPan && FMath::IsNearlyZero(Box.center.y + .125f))
            {
                // The authored pan is what shows. The invisible gameplay collision keeps the original step support.
                // The doorway floor runs past the visible pan to the cell line, where the map's own floor ends.
                const StairBox Sill{StairColliderKind::Landing, {0.f, -.025f, Geometry::DoorWallZ * .5f},
                    {Box.size.x, .05f, Geometry::DoorWallZ}};
                AddVisibleBox(Owner, *Root, Cube, Concrete, Sill, Parts);
            }
            else
            {
                // The far landing comes to lie level with the next floor, so it is drawn from the cell line too.
                const float Front = FMath::Max(0.f, Box.center.z - Box.size.z * .5f), Back = Box.center.z + Box.size.z * .5f;
                StairBox Landing = Box;
                Landing.center.z = (Front + Back) * .5f;
                Landing.size.z = Back - Front;
                AddVisibleBox(Owner, *Root, Cube, Concrete, Landing, Parts);
            }
            break;
        case StairColliderKind::Headroom:
            if (!Safety.Headroom) AddVisibleBox(Owner, *Root, Cube, Rails, Box, Parts);
            break;
        default:
            AddBlockWall(Owner, *Root, Walls, Box, Parts);
            break;
        }
    }
    for (const StairFlight& Flight : Geometry::Flights)
    {
        if (MountKit(TEXT("Kit_StairFlight_SteelPan"), Flight.top, Flight.direction > 0.f ? FRotator::ZeroRotator : TurnedBack, FlightTag))
            continue;
        for (int32 Tread = 1; Tread <= Geometry::Treads; ++Tread)
            AddVisibleBox(Owner, *Root, Cube, Concrete, Geometry::VisualTread(Flight, Tread), Parts);
    }
    bool bValves = true;
    for (const float Floor : {0.f, Geometry::FarY})
        bValves &= MountKit(TEXT("Kit_StandpipeHoseValve"), {Geometry::InnerX - .09f, Floor, .80f}, FRotator(0., -90., 0.),
            TEXT("FrontRooms.Stair.HoseValve")) != nullptr;
    AddStandpipe(Owner, *Root, bValves, Parts);
    AddPaintBand(Owner, *Root, Parts);
    AddCove(Owner, *Root, Parts);
    AddCorridorFrame(Owner, *Root, Cube, Parts);

    AddAuthoredWallRails(Owner, *Root, Parts);
    AddSafetyKits(Owner, *Root, Safety, Parts);
    const FVector RescueWallBases[]{Centimetres({.88f, 0.f, Geometry::DoorWallZ}),
                                   Centimetres({-.88f, Geometry::FarY, Geometry::DoorWallZ})};
    FrontRoomsStairRescueSign::Mount(Owner, *Root, Cube, RescueWallBases, Parts);
    FrontRoomsStairExitPlateVisual::MountLandingSigns(Owner, *Root,
        frontrooms::migration::stair_plates::Shell::Walkable, DepartingFloor, Parts);
    Lighting.Build(Owner, *Root, Parts);
    AddStairRoomMarkers(Owner, *Root, ExitPan != nullptr, Parts);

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
    // The sealed leaf is mirrored as a whole, and what hangs on it with it.
    FrontRoomsStairDoorHardware::MountHinges(Owner, *UpperLeafMesh, false, Parts);
    FrontRoomsStairDoorHardware::MountCloser(Owner, *UpperLeafMesh, *UpperLeafMesh, false,
        FrontRoomsStairDoorHardware::ShellShoeCm, Parts);
    UpperLeafMesh->SetVisibility(false, true);
    UpperSealedLeaf = UpperLeafMesh;
    const FTransform ExitPlatePose(FRotator(0., -90., 0.), FVector(50., -2.6, 152.4));
    if (auto* Plate = FrontRoomsStairExitPlateVisual::Mount(Owner, *UpperPivot, ExitPlatePose, DepartingFloor, false))
    {
        UpperExitPlate = Plate;
        Parts.Add(Plate);
    }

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
    Door->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
    FarDoor = Door;
    if (!Door->UseFarStairAppearance(PortArt))
    {
        Destroy(Owner);
        return false;
    }
    TInlineComponentArray<UStaticMeshComponent*> DoorMeshes(Door);
    for (auto* Mesh : DoorMeshes) Mesh->SetLightingChannels(false, true, false);
    FrontRoomsStairDoorHardware::MountHinges(*Door, *Door->GetLeafHinge(), false, Parts);
    FrontRoomsStairDoorHardware::MountCloser(*Door, *Door->GetLeafHinge(), *Door->GetRootComponent(), false,
        FrontRoomsStairDoorHardware::ShellShoeCm, Parts);
    Door->AttachAuthoredStairDoorPlates(true);
    const FVector OutletAt = Centimetres({Geometry::InnerX, Geometry::FarY, 1.35f}) +
        FVector(0., 0., FFrontRoomsStairReceptacle::CentreHeightCm);
    Receptacle.Build(Owner, *Root, OutletAt, -5.3, false, Parts);
    return true;
}

void FFrontRoomsWalkableStairScene::JoinNextFloor(float CeilingMetres, UMaterialInterface* Paper)
{
    // Only what shows is fitted to the new ceiling. The colliders keep the height they were planned with.
    int32 Index = 0;
    for (const StairBox& Box : Geometry::Colliders(CeilingMetres))
    {
        if (!FacesNextFloor(Box) || !CorridorSide.IsValidIndex(Index)) continue;
        if (UStaticMeshComponent* Face = CorridorSide[Index++].Get())
        {
            FTransform Pose = Place(Box);
            Pose.SetScale3D(Axes(Box.size));
            Face->SetRelativeTransform(Pose);
            if (Paper) Face->SetMaterial(0, Paper);
            Face->SetLightingChannels(true, false, false);
        }
    }
    // The door stands between the two: the stair's lamps light one face of it and the corridor's the other.
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get())
    {
        TInlineComponentArray<UMeshComponent*> Meshes(Door);
        for (auto* Mesh : Meshes) Mesh->SetLightingChannels(true, true, false);
    }
}

void FFrontRoomsWalkableStairScene::Destroy(AActor& Owner)
{
    Receptacle.SetDocking(false);
    Receptacle = {};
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
    UpperExitPlate.Reset();
    CorridorSide.Reset();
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
        FrontRoomsStairExitPlateVisual::SetShown(UpperExitPlate.Get(), true);
        const FVector Delta = Root->GetComponentTransform().TransformVectorNoScale(Centimetres(Geometry::RebaseDelta));
        Root->AddWorldOffset(Delta, false, nullptr, ETeleportType::TeleportPhysics);
        Receptacle.SetDocking(true);
        return Delta;
    }
    return FVector::ZeroVector;
}

void FFrontRoomsWalkableStairScene::HoldFarDoor()
{
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get()) Door->HoldWalkableStairFarDoor();
}

void FFrontRoomsWalkableStairScene::OpenFarDoor()
{
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get()) Door->OpenWalkableStairFarDoor();
}

void FFrontRoomsWalkableStairScene::CloseFarDoor()
{
    if (AFrontRoomsStreamedDoor* Door = FarDoor.Get()) Door->CloseWalkableStairFarDoor();
}

bool FFrontRoomsWalkableStairScene::FarDoorLatched() const
{
    const AFrontRoomsStreamedDoor* Door = FarDoor.Get();
    return Door && Door->IsWalkableStairFarDoorLatched();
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
