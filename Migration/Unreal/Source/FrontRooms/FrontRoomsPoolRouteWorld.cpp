#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsGlassPane.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPoolRouteGallerySession.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresGalleryWalkerBody.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPoolLook.h"
#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsRoomAmbient.h"
#include "FrontRoomsPoolReflectionBinding.h"
#include "FrontRoomsPoolPlanarRoute.h"
#include "FrontRoomsPoolRouteLive.h"
#include "FrontRoomsPoolRouteStandIns.h"
#include "FrontRoomsPoolFixtureScene.h"
#include "FrontRoomsPoolNicheScene.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsPoolNicheThrow.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "FrontRoomsPoolValanceScene.h"
#include "String/LexFromString.h"
#include "../../../UnrealCore/FrontRoomsMapArch.hpp"
#include "FrontRoomsPoolWallBoxScene.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsMapHash.hpp"
#include "../../../UnrealCore/FrontRoomsPoolRingRuntime.hpp"

namespace
{
    using namespace FrontRoomsPoolRoute;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::MapArchOpening;
    using frontrooms::migration::ModuleLamp;
    using frontrooms::migration::ZoneTheme;
    namespace Pool = frontrooms::migration::pool;
    namespace Finishes = FrontRoomsPoolRouteMaterials;
    namespace Liquids = FrontRoomsPoolRouteWater;
    namespace Rings = frontrooms::migration::pool_rings;
    namespace Dressing = FrontRoomsPoolRouteStandIns;
    using UE::Geometry::FDynamicMesh3;

    constexpr double Metre = 100.;
    constexpr double Cell = Pool::CellMeters * Metre;
    constexpr double Wall = 16.;
    constexpr double FloorSlab = 20.;
    constexpr double CeilingSlab = 16.;
    constexpr double BodyRadius = 30.;
    constexpr double BodyHalfHeight = 87.5;
    constexpr double EyeHeight = 162.;
    constexpr double DoorWidth = 100.;
    constexpr double DoorHeight = 210.;
    // FrontRoomsMapWorld.Bevel.cs and PoolStair: source dimensions converted to centimetres.
    constexpr double PoolTileNoseRadius = .95;
    constexpr double PoolNosingProud = .20;
    constexpr double PoolNosingOnTread = 5.;
    constexpr double PoolNosingDownRiser = 2.5;
    constexpr int32 PoolTileNoseSegments = 6;

    enum ESurface : int32 { Field, Band, Paint, Grid, Carpet, Paper, Glass, Nosing, DoorSkin, Metal, OfficeCarpet, Water,
        CoveBase, Veneer, FireStairBlock, ClassicWall, ClassicFloor, ClassicCeiling, ClassicHousing, ClassicLens };

    const TCHAR* const SurfaceNames[] =
    {
        TEXT("M_Prop_PoolTile_FieldMesh"), TEXT("M_Prop_PoolTile_CourseMesh"),
        TEXT("M_Office_Wall_Fresh"), TEXT("M_L0_Ceiling"), TEXT("M_L0_Carpet"), TEXT("M_L0_Wallpaper"),
        TEXT("M_Glass_Window"), TEXT("M_RoutePoolNosing"), TEXT("M_Door_PoolGelcoat_Map"),
        TEXT("M_Door_PoolAluminium"), TEXT("M_Office_Carpet"), TEXT("M_TitlePoolWater"),
        TEXT("M_Cove_Base"), TEXT("M_Door_Veneer"), TEXT("M_Office_Wall_Fresh"), TEXT("M_ExitWellWall"), TEXT("M_ExitWellFloor"),
        TEXT("M_ExitWellCeiling"), TEXT("M_ExitWellHousing"), TEXT("M_ExitWellLens")
    };

    Rings::Position WaterMetres(FVector Position)
    {
        return {static_cast<float>(Position.Y / Metre), static_cast<float>(Position.Z / Metre),
            static_cast<float>(Position.X / Metre)};
    }

    FVector CellPoint(FIntPoint Coord)
    {
        return FVector(Coord.Y * Cell, Coord.X * Cell, 0.);
    }

    FVector AtHeight(FVector P, double Z)
    {
        P.Z = Z;
        return P;
    }

    bool Occupies(const FCell* C)
    {
        return C && C->Terrain.connector != Pool::Connector::Void;
    }

    struct FRouteMesh
    {
        FDynamicMesh3 Mesh;
        const bool bRendered;

        explicit FRouteMesh(bool bInRendered) : bRendered(bInRendered)
        {
            if (bRendered)
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }
        }

        void Face(TConstArrayView<FVector> Points, FVector Facing, int32 Material, bool bSourceFaceNormal = false)
        {
            FVector Normal = FVector::ZeroVector;
            for (int32 Index = 1; Index + 1 < Points.Num() && Normal.IsNearlyZero(); ++Index)
                Normal = FVector::CrossProduct(Points[Index] - Points[0], Points[Index + 1] - Points[0]).GetSafeNormal();
            if (Normal.IsNearlyZero()) return;

            const bool bReverse = FVector::DotProduct(Normal, Facing) < 0.;
            TArray<int32, TInlineAllocator<12>> Vertices, Texels, Directions;
            for (int32 Index = 0; Index < Points.Num(); ++Index)
            {
                // Preserve the existing Quad order when it has to turn to face its outward normal.
                const FVector P = Points[bReverse && Index > 0 ? Points.Num() - Index : Index];
                Vertices.Add(Mesh.AppendVertex(P));
                if (!bRendered) continue;
                auto& Attributes = *Mesh.Attributes();
                const bool bHorizontal = FMath::Abs(Facing.Z) > .5;
                const bool bAlongY = FMath::Abs(Facing.X) > .5;
                const FVector2f UV = bHorizontal ? FVector2f(P.Y / Metre, P.X / Metre)
                    : FVector2f((bAlongY ? P.Y : P.X) / Metre, P.Z / Metre);
                Texels.Add(Attributes.PrimaryUV()->AppendElement(UV));
                Directions.Add(Attributes.PrimaryNormals()->AppendElement(
                    FVector3f(bSourceFaceNormal ? Facing : bReverse ? -Normal : Normal)));
            }
            for (int32 Index = 1; Index + 1 < Vertices.Num(); ++Index)
            {
                // UE's visible winding is opposite the mathematical cross. Chaos flips these indices when it cooks collision.
                const int32 Id = Mesh.AppendTriangle(Vertices[0], Vertices[Index + 1], Vertices[Index]);
                if (!bRendered || Id < 0) continue;
                auto& Attributes = *Mesh.Attributes();
                Attributes.PrimaryUV()->SetTriangle(Id, {Texels[0], Texels[Index + 1], Texels[Index]});
                Attributes.PrimaryNormals()->SetTriangle(Id, {Directions[0], Directions[Index + 1], Directions[Index]});
                Attributes.GetMaterialID()->SetScalarValue(Id, Material);
            }
        }

        void Quad(FVector A, FVector B, FVector C, FVector D, FVector Facing, int32 Material, bool bSourceFaceNormal = false)
        {
            const FVector Points[] = {A, B, C, D};
            Face(Points, Facing, Material, bSourceFaceNormal);
        }

        void Box(FVector A, FVector B, int32 Material)
        {
            const FVector Lo(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y), FMath::Min(A.Z, B.Z));
            const FVector Hi(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y), FMath::Max(A.Z, B.Z));
            if ((Hi - Lo).GetMin() < .05) return;
            const FVector V000(Lo.X, Lo.Y, Lo.Z), V010(Lo.X, Hi.Y, Lo.Z);
            const FVector V100(Hi.X, Lo.Y, Lo.Z), V110(Hi.X, Hi.Y, Lo.Z);
            const FVector V001(Lo.X, Lo.Y, Hi.Z), V011(Lo.X, Hi.Y, Hi.Z);
            const FVector V101(Hi.X, Lo.Y, Hi.Z), V111(Hi.X, Hi.Y, Hi.Z);
            Quad(V001, V101, V111, V011, FVector::UpVector, Material);
            Quad(V000, V100, V110, V010, FVector::DownVector, Material);
            Quad(V100, V101, V111, V110, FVector::ForwardVector, Material);
            Quad(V000, V001, V011, V010, FVector::BackwardVector, Material);
            Quad(V010, V011, V111, V110, FVector::RightVector, Material);
            Quad(V000, V001, V101, V100, FVector::LeftVector, Material);
        }
    };

    struct FDoorPlacement
    {
        FFrontRoomsDoorEdgeKey Key;
        FVector Center = FVector::ZeroVector;
        FVector Along = FVector::ZeroVector;
        bool bExit = false;
    };

    struct FPoolFixture
    {
        FVector Position;
        FLinearColor Color;
        float Range, Power;
        float Outer = 0.f, Inner = 0.f;
    };

    struct FPoolBuild
    {
        FRouteMesh Surface{true};
        FRouteMesh WaterSurface{true};
        TOptional<FRouteMesh> PlanarReceivers;
        FRouteMesh Walk{false};
        TArray<FDoorPlacement> Doors;
        TArray<FPoolFixture> Fixtures;
        std::vector<Rings::WaterBody> OpticalWater;

        FPoolBuild(AActor& InOwner, TArray<UMaterialInterface*>& InMaterials, Liquids::FRingFrame* RingFrame,
            const FrontRoomsPoolPlanarRoute::FState* Planar)
            : Owner(InOwner), Materials(InMaterials)
        {
            if (Planar) PlanarReceivers.Emplace(true);
            for (const auto Kind : {Liquids::EKind::Level, Liquids::EKind::Club, Liquids::EKind::Dark})
            {
                const auto Index = static_cast<uint8>(Kind);
                auto* Optical = Planar ? Planar->Surface(Kind) :
                    FrontRoomsSurfaceBinding::PrepareForDraw(Liquids::LoadSurface(Kind));
                if (!Planar && Optical && RingFrame)
                    if (auto* SurfaceInstance = RingFrame->Bind(*Optical, Owner)) Optical = SurfaceInstance;
                WaterSlots[Index] = AddOptional(Optical, Water);
                SheetSlots[Index] = AddOptional(Liquids::LoadSurface(Kind, true), Water);
                CausticSlots[Index] = AddOptional(Liquids::LoadCeilingCaustics(Kind), INDEX_NONE);
            }
            GutterSlot = AddOptional(Liquids::LoadGutter(), Nosing);
        }

        int32 SurfaceWater(ZoneTheme Theme, bool bSheet = false) const
        {
            const auto Index = WaterIndex(Theme);
            return bSheet ? SheetSlots[Index] : WaterSlots[Index];
        }

        FRouteMesh& HorizontalWater(FVector Min, FVector Max, int32 Material)
        {
            if (Material == Water) return WaterSurface;
            // Source Scene 4 registers only flat, unscaled horizontal stand-in quads as real water bodies.
            const FTransform& Transform = Owner.GetActorTransform();
            if (Transform.GetRotation().AngularDistance(FQuat::Identity) > FMath::DegreesToRadians(.01) ||
                !Transform.GetScale3D().Equals(FVector::OneVector, .001)) return WaterSurface;
            const auto A = WaterMetres(Transform.TransformPosition(Min));
            const auto B = WaterMetres(Transform.TransformPosition(Max));
            OpticalWater.push_back({static_cast<int32>(OpticalWater.size()) + 1, A.x, A.z, B.x, B.z, A.y});
            return PlanarReceivers.IsSet() ? PlanarReceivers.GetValue() : WaterSurface;
        }

        int32 CeilingCaustics(ZoneTheme Theme) const { return CausticSlots[WaterIndex(Theme)]; }
        int32 Gutter() const { return GutterSlot; }

        int32 StandInMaterial(Dressing::EFinish Finish)
        {
            if (const int32* Found = StandInSlots.Find(Finish)) return *Found;
            const int32 Slot = AddOptional(Dressing::Load(Finish), Field);
            StandInSlots.Add(Finish, Slot);
            return Slot;
        }

        int32 WetTile(ESurface Dry, const Pool::CellTerrain& Terrain)
        {
            if (!Terrain.HasWater() || (Dry != Field && Dry != Band)) return Dry;
            const auto Finish = Dry == Band ? Finishes::EFinish::Course : Finishes::EFinish::Field;
            const FVector LocalWater(0., 0., Terrain.waterY * Metre);
            const float WaterY = static_cast<float>(Owner.GetActorTransform().TransformPosition(LocalWater).Z / Metre);
            const int32 Slot = Waterlines.FindOrAdd(Finish, WaterY, Owner, Materials);
            return Slot == INDEX_NONE ? Dry : Slot;
        }

        void Solid(FVector A, FVector B, int32 Material)
        {
            Surface.Box(A, B, Material);
            Walk.Box(A, B, Material);
        }

        static uint8 WaterIndex(ZoneTheme Theme)
        {
            if (Theme == ZoneTheme::PoolClub) return static_cast<uint8>(Liquids::EKind::Club);
            if (Theme == ZoneTheme::PoolDark) return static_cast<uint8>(Liquids::EKind::Dark);
            return static_cast<uint8>(Liquids::EKind::Level);
        }

    private:
        int32 AddOptional(UMaterialInterface* Material, int32 Fallback)
        {
            return Material ? Materials.AddUnique(Material) : Fallback;
        }

        AActor& Owner;
        TArray<UMaterialInterface*>& Materials;
        Finishes::FWaterlineSlots Waterlines;
        int32 WaterSlots[3]{};
        int32 SheetSlots[3]{};
        int32 CausticSlots[3]{};
        int32 GutterSlot = INDEX_NONE;
        TMap<Dressing::EFinish, int32> StandInSlots;
    };

    ESurface FloorMaterial(const FRoom& Room)
    {
        if (Room.Theme == ZoneTheme::Level0) return Carpet;
        if (Room.Theme == ZoneTheme::Office) return OfficeCarpet;
        return Field;
    }

    ESurface CeilingMaterial(const FRoom& Room)
    {
        if (Room.Ceiling == Pool::Ceiling::Grid || Room.Ceiling == Pool::Ceiling::GridDeadMissing) return Grid;
        if (Room.Ceiling == Pool::Ceiling::Plain || Room.Ceiling == Pool::Ceiling::Rig) return Paint;
        return Field;
    }

    FVector PoolNoseArc(FVector Edge, FVector Descent, double Proud, int32 Segment)
    {
        const double Angle = UE_DOUBLE_PI * .5 * (1. - static_cast<double>(Segment) / PoolTileNoseSegments);
        const double Radius = PoolTileNoseRadius + Proud;
        return Edge + Descent * (FMath::Cos(Angle) * Radius - PoolTileNoseRadius) +
            FVector::UpVector * (FMath::Sin(Angle) * Radius - PoolTileNoseRadius);
    }

    void AddRoundedPoolTread(FRouteMesh& Mesh, FVector Start, FVector Edge, FVector Descent, FVector Width,
        double Bottom, int32 Material)
    {
        const FVector Up = FVector::UpVector;
        const FVector Side = Width.GetSafeNormal();
        TArray<FVector, TInlineAllocator<12>> Profile{Start};
        for (int32 Segment = 0; Segment <= PoolTileNoseSegments; ++Segment)
            Profile.Add(PoolNoseArc(Edge, Descent, 0., Segment));
        Profile.Add(AtHeight(Edge, Bottom));
        Profile.Add(AtHeight(Start, Bottom));

        for (int32 Index = 0; Index < Profile.Num(); ++Index)
        {
            const FVector A = Profile[Index];
            const FVector B = Profile[(Index + 1) % Profile.Num()];
            FVector Normal;
            if (Index <= PoolTileNoseSegments / 2) Normal = Up;
            else if (Index <= PoolTileNoseSegments + 1) Normal = Descent;
            else if (Index == PoolTileNoseSegments + 2) Normal = -Up;
            else Normal = -Descent;
            Mesh.Quad(A, B, B + Width, A + Width, Normal, Material, true);
        }
        Mesh.Face(Profile, -Side, Material);
        for (FVector& Vertex : Profile) Vertex += Width;
        Mesh.Face(Profile, Side, Material);
    }

    void AddPoolNosing(FRouteMesh& Mesh, FVector Edge, FVector Descent, FVector Width, bool bRounded)
    {
        const FVector Up = FVector::UpVector;
        if (!bRounded)
        {
            // The profile has no backing lip at a cell boundary or a riser too small for the rounded shell.
            Mesh.Box(Edge - Descent * PoolNosingOnTread, Edge + Width + Up * PoolNosingProud, Nosing);
            Mesh.Box(Edge - Up * PoolNosingDownRiser, Edge + Width + (Descent + Up) * PoolNosingProud, Nosing);
            return;
        }

        // Scene4's PoolNosing is swept in place with the same two flat lighting normals as the tile below it.
        // Ribbon and end quads keep FrontRoomsBevel.PlanarUV's absolute metre projection.
        TArray<FVector, TInlineAllocator<PoolTileNoseSegments + 3>> Inner, Outer;
        Inner.Add(Edge - Descent * PoolNosingOnTread);
        Outer.Add(Inner.Last() + Up * PoolNosingProud);
        for (int32 Segment = 0; Segment <= PoolTileNoseSegments; ++Segment)
        {
            Inner.Add(PoolNoseArc(Edge, Descent, 0., Segment));
            Outer.Add(PoolNoseArc(Edge, Descent, PoolNosingProud, Segment));
        }
        Inner.Add(Edge - Up * PoolNosingDownRiser);
        Outer.Add(Inner.Last() + Descent * PoolNosingProud);

        const FVector Side = Width.GetSafeNormal();
        for (int32 Index = 0; Index + 1 < Outer.Num(); ++Index)
        {
            const FVector A = Outer[Index];
            const FVector B = Outer[Index + 1];
            const FVector Normal = Index <= PoolTileNoseSegments / 2 ? Up : Descent;
            Mesh.Quad(A, B, B + Width, A + Width, Normal, Nosing, true);
            Mesh.Quad(Inner[Index], A, B, Inner[Index + 1], -Side, Nosing);
            Mesh.Quad(Inner[Index] + Width, A + Width, B + Width, Inner[Index + 1] + Width, Side, Nosing);
        }
        Mesh.Quad(Inner[0], Outer[0], Outer[0] + Width, Inner[0] + Width, -Descent, Nosing);
        Mesh.Quad(Inner.Last(), Outer.Last(), Outer.Last() + Width, Inner.Last() + Width, -Up, Nosing);
    }

    void AddFlight(FPoolBuild& Out, FVector Corner, const Pool::CellTerrain& T, int32 Material)
    {
        const FVector Down[] = {FVector::ForwardVector, FVector::RightVector, FVector::BackwardVector, FVector::LeftVector};
        const FVector Across[] = {FVector::RightVector, FVector::ForwardVector, FVector::RightVector, FVector::ForwardVector};
        const int32 Direction = T.stairDir & 3;
        const FVector S = Down[Direction];
        const FVector W = Across[Direction] * Cell;
        if (Direction >= 2) Corner -= S * Cell;

        const auto At = [&](float Along, float Height)
        {
            return AtHeight(Corner + S * (Along * Metre), Height * Metre);
        };
        const auto Ramp = Pool::StairRamp(T);
        const double Bottom = Ramp.bottom * Metre - FloorSlab;
        const bool bRound = T.stairRise > .03f && T.stairRun > .06f;
        for (const auto& Tread : Pool::StairTreads(T))
        {
            const FVector P = At(Tread.start, Tread.top);
            const FVector Q = At(Tread.end, Tread.top) + W;
            if (bRound && Tread.nosing)
                AddRoundedPoolTread(Out.Surface, P, Q - W, S, W, Bottom, Material);
            else
                Out.Surface.Box(AtHeight(P, Bottom), Q, Material);
            if (Tread.collides) Out.Walk.Box(AtHeight(P, P.Z - FloorSlab), Q, Material);
        }
        for (int32 Step = 0; Step < T.stairRisers; ++Step)
        {
            const FVector AtNose = At(T.stairFrom + Step * T.stairRun, T.floorY - Step * T.stairRise);
            AddPoolNosing(Out.Surface, AtNose, S, W, bRound && (Step > 0 || T.stairFrom >= .005f));
        }

        const FVector Start = At(Ramp.start, Ramp.top);
        const FVector End = At(Ramp.end, Ramp.bottom);
        Out.Walk.Quad(Start, End, End + W, Start + W, FVector::UpVector, Material);
    }

    FRoom OutsideRoom(const FOutsideCell& Outside)
    {
        FRoom Room;
        Room.Theme = Outside.Theme;
        Room.Ceiling = Pool::Ceiling::Grid;
        Room.CeilingY = MapConstants::CeilingMeters(Outside.Height);
        Room.LampKit = Pool::LampKit::Troffer;
        return Room;
    }

    void BuildCell(FPoolBuild& Out, const FCell& C, const FRoom& Room)
    {
        if (!Occupies(&C)) return;
        const auto& T = C.Terrain;
        const FVector P = CellPoint(C.Coord);
        const FVector X(Cell, 0., 0.);
        const FVector Y(0., Cell, 0.);
        const int32 Material = Out.WetTile(FloorMaterial(Room), T);

        if (T.HasStair()) AddFlight(Out, P, T, Material);
        else if (FMath::Abs(T.slopeX) > 1.e-5f || FMath::Abs(T.slopeZ) > 1.e-5f)
        {
            const FVector A = AtHeight(P, T.FloorAt(0.f, 0.f) * Metre);
            const FVector B = AtHeight(P + X, T.FloorAt(0.f, Pool::CellMeters) * Metre);
            const FVector C1 = AtHeight(P + X + Y, T.FloorAt(Pool::CellMeters, Pool::CellMeters) * Metre);
            const FVector D = AtHeight(P + Y, T.FloorAt(Pool::CellMeters, 0.f) * Metre);
            Out.Surface.Quad(A, B, C1, D, FVector::UpVector, Material);
            Out.Walk.Quad(A, B, C1, D, FVector::UpVector, Material);
        }
        else Out.Solid(AtHeight(P, T.floorY * Metre - FloorSlab), AtHeight(P + X + Y, T.floorY * Metre), Material);

        Out.Solid(AtHeight(P, Room.CeilingY * Metre), AtHeight(P + X + Y, Room.CeilingY * Metre + CeilingSlab),
            CeilingMaterial(Room));
        if (T.HasWater())
        {
            const auto Z = T.waterY * Metre;
            const int32 WaterMaterial = Out.SurfaceWater(Room.Theme);
            const FVector Min = AtHeight(P, Z);
            const FVector Max = AtHeight(P + X + Y, Z);
            Out.HorizontalWater(Min, Max, WaterMaterial).Quad(Min, AtHeight(P + X, Z), Max, AtHeight(P + Y, Z),
                FVector::UpVector, WaterMaterial);
            const int32 Overlay = Out.CeilingCaustics(Room.Theme);
            if (Overlay != INDEX_NONE)
            {
                const double CeilingZ = Room.CeilingY * Metre - Liquids::CausticCeilingOffsetCm;
                Out.WaterSurface.Quad(AtHeight(P, CeilingZ), AtHeight(P + X, CeilingZ),
                    AtHeight(P + X + Y, CeilingZ), AtHeight(P + Y, CeilingZ), FVector::DownVector, Overlay);
            }
        }
    }

    void AddCellFixtures(FPoolBuild& Out, const FCell& CellRecord, const FRoom& Room)
    {
        if (!Occupies(&CellRecord) || CellRecord.Lamp == ModuleLamp::Off || CellRecord.Lamp == ModuleLamp::Dead) return;
        const auto P = AtHeight(CellPoint(CellRecord.Coord) + FVector(Cell * .5, Cell * .5, 0.),
            Room.CeilingY * Metre - 6.);
        switch (Room.LampKit)
        {
        case Pool::LampKit::Troffer:
        {
            // The maze round the pools has its own zones' lamps, and stronger ones under a tall ceiling.
            const bool bOffice = Room.Theme == ZoneTheme::Office, bTall = Room.CeilingY - Room.BaseY > 4.f;
            Out.Fixtures.Add({P, bOffice ? FLinearColor(.90f, .96f, 1.f) : FLinearColor(1.f, .96f, .88f), bTall ? 12.f : 10.f,
                (bOffice ? 6.f : 5.f) * (bTall ? 1.6f : 1.f), 81.f, 48.f});
            break;
        }
        case Pool::LampKit::Flush:
            Out.Fixtures.Add({P, FLinearColor(.86f, .96f, 1.f), 7.5f, 6.1f, 70.f, 40.f});
            break;
        case Pool::LampKit::Strip:
        {
            const FVector Across = Room.Depth >= Room.Width ? FVector::RightVector : FVector::ForwardVector;
            for (const float Offset : {-75.f, 75.f})
                Out.Fixtures.Add({P + Across * Offset, FLinearColor(.93f, .97f, 1.f), 5.f, 2.f, 75.f, 50.f});
            break;
        }
        default:
            break;
        }
    }

    struct FEdgeRun
    {
        FVector Origin;
        FVector Along;
        FVector Across;
        bool bNorth;

        explicit FEdgeRun(const FrontRoomsPoolRoute::FEdge& Edge)
        {
            bNorth = Edge.A.Y != Edge.B.Y;
            const FIntPoint Low(FMath::Min(Edge.A.X, Edge.B.X), FMath::Min(Edge.A.Y, Edge.B.Y));
            Origin = CellPoint(Low + (bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0)));
            Along = bNorth ? FVector::RightVector : FVector::ForwardVector;
            Across = bNorth ? FVector::ForwardVector : FVector::RightVector;
        }

        FVector At(double S, double Z, double Side = 0.) const
        {
            return AtHeight(Origin + Along * S + Across * Side, Z);
        }
    };

    struct FWallSide
    {
        FCell OutsideCell;
        FRoom OutsideSkin;
        const FCell* Cell = nullptr;
        const FRoom* Room = nullptr;
        double Low = 0.;
        double High = 0.;
        double Top = 0.;

        FWallSide(const FPlan& Plan, FIntPoint Coord)
        {
            Cell = Plan.FindCell(Coord);
            if (Occupies(Cell)) Room = Plan.FindRoom(Cell->Room);
            if (!Cell)
                if (const FOutsideCell* Outside = Plan.FindOutsideCell(Coord); Outside && !Outside->bReserved)
                {
                    OutsideCell.Coord = Coord;
                    OutsideSkin = OutsideRoom(*Outside);
                    Cell = &OutsideCell;
                    Room = &OutsideSkin;
                }
            if (!Room) return;
            Low = Cell->Terrain.LowestFloor() * Metre;
            High = Cell->Terrain.HighestFloor() * Metre;
            Top = Room->CeilingY * Metre;
        }

        ESurface Material() const
        {
            if (Room && Room->Theme == ZoneTheme::Level0) return Paper;
            if (Room && Room->Theme == ZoneTheme::Office) return Paint;
            return Field;
        }

        void Face(FPoolBuild& Out, const FEdgeRun& Run, double From, double To, double Bottom, double TopZ, double Side) const
        {
            if (To <= From || TopZ <= Bottom) return;
            const FVector Facing = Run.Across * FMath::Sign(Side);
            const auto Panel = [&](double LowZ, double HighZ, int32 Mat, double PlaneOffset = 0.)
            {
                if (HighZ <= LowZ) return;
                const double Plane = Side + FMath::Sign(Side) * PlaneOffset;
                Out.Surface.Quad(Run.At(From, LowZ, Plane), Run.At(To, LowZ, Plane),
                    Run.At(To, HighZ, Plane), Run.At(From, HighZ, Plane), Facing, Mat);
            };

            if (!Room || !Cell || Room->Theme < ZoneTheme::PoolClub)
            {
                Panel(Bottom, TopZ, Material());
                return;
            }

            const auto& Terrain = Cell->Terrain;
            const double UpperStart = Room->Upper == Pool::Upper::None ? TopZ :
                FMath::Clamp((Room->BaseY + Room->TileTop) * Metre, Bottom, TopZ);
            Panel(Bottom, UpperStart, Out.WetTile(Field, Terrain));
            const ESurface UpperFinish = Room->Upper == Pool::Upper::Block ? FireStairBlock : Paint;
            Panel(UpperStart, TopZ, UpperFinish);

            if (Room->BandHigh <= Room->BandLow) return;
            const auto Along = static_cast<float>((From + To) * .5 / Metre);
            const float Boundary = Side < 0. ? Pool::CellMeters : 0.f;
            const float Floor = Run.bNorth ? Terrain.StepAt(Along, Boundary) : Terrain.StepAt(Boundary, Along);
            const float BandBase = Room->bBandOnFloor ? Floor : Room->BaseY;
            const double BandLow = FMath::Max((BandBase + Room->BandLow) * Metre, Bottom);
            const double BandHigh = FMath::Min((BandBase + Room->BandHigh) * Metre, TopZ);
            // The original colored course protrudes 4 mm beyond the tile skin and adds no collision.
            if (BandHigh - BandLow > .5) Panel(BandLow, BandHigh, Out.WetTile(Band, Terrain), .4);
        }
    };

    void Risers(FPoolBuild& Out, const FEdgeRun& Run, const FWallSide& Low, const FWallSide& High, double From, double To)
    {
        if (!Low.Room || !High.Room || To <= From) return;
        const auto EdgeY = [&](const FWallSide& Side, bool bLow, double S)
        {
            const float Boundary = bLow ? Pool::CellMeters : 0.f;
            const float Along = S / Metre;
            return Metre * (Run.bNorth ? Side.Cell->Terrain.StepAt(Along, Boundary) : Side.Cell->Terrain.StepAt(Boundary, Along));
        };
        TArray<double, TInlineAllocator<16>> Cuts{From, To};
        const auto AddSteps = [&](const FWallSide& Side)
        {
            const auto& T = Side.Cell->Terrain;
            if (!T.HasStair() || Run.bNorth == ((T.stairDir & 1) == 0)) return;
            for (int32 I = 0; I <= T.stairRisers; ++I)
            {
                const double Nose = (T.stairFrom + I * T.stairRun) * Metre;
                const double S = T.stairDir >= 2 ? Cell - Nose : Nose;
                if (S > From && S < To) Cuts.Add(S);
            }
        };
        AddSteps(Low);
        AddSteps(High);
        Cuts.Sort();
        for (int32 I = 1; I < Cuts.Num(); ++I)
        {
            const double A = Cuts[I - 1];
            const double B = Cuts[I];
            if (B <= A + .002) continue;
            const double IA = A + .001;
            const double IB = B - .001;
            const double Z1 = EdgeY(Low, true, IA);
            const double Z2 = EdgeY(Low, true, IB);
            const double Z3 = EdgeY(High, false, IB);
            const double Z4 = EdgeY(High, false, IA);
            if (FMath::Abs(Z1 - Z4) < .01 && FMath::Abs(Z2 - Z3) < .01) continue;
            const bool bFacesHigh = Z1 + Z2 > Z3 + Z4;
            const FVector Facing = bFacesHigh ? Run.Across : -Run.Across;
            const auto& Lower = bFacesHigh ? High : Low;
            Out.Surface.Quad(Run.At(A, Z1), Run.At(B, Z2), Run.At(B, Z3), Run.At(A, Z4), Facing,
                Out.WetTile(Field, Lower.Cell->Terrain));
            // The riser stops horizontal movement at a drop, while the authored walking surfaces and ramp support the capsule.
            if (!Low.Cell->Terrain.HasStair() && !High.Cell->Terrain.HasStair())
                Out.Walk.Quad(Run.At(A, Z1), Run.At(B, Z2), Run.At(B, Z3), Run.At(A, Z4), Facing, Field);
        }
    }


    // Open edges alone receive visual fall sheets and basin coping.
    void WaterEdge(FPoolBuild& Out, const FEdgeRun& Run, const FWallSide& A, const FWallSide& B)
    {
        if (!A.Room || !B.Room || A.Room->Theme < ZoneTheme::PoolClub || B.Room->Theme < ZoneTheme::PoolClub)
            return;
        const auto& TA = A.Cell->Terrain;
        const auto& TB = B.Cell->Terrain;
        const bool bWetA = TA.HasWater(), bWetB = TB.HasWater();
        if (bWetA && bWetB && FMath::Abs(TA.waterY - TB.waterY) > .01f)
        {
            const bool bHigherA = TA.waterY > TB.waterY;
            const auto& High = bHigherA ? A : B;
            const auto& Low = bHigherA ? B : A;
            const auto& HighTerrain = High.Cell->Terrain;
            const double Top = HighTerrain.waterY * Metre;
            const double Bottom = Low.Cell->Terrain.waterY * Metre;
            const double Direction = bHigherA ? 1. : -1.;
            if (Top - High.High > 1.)
                Out.Surface.Box(Run.At(0., High.High - 1., -25. * Direction),
                    Run.At(Cell, Top - 1.), Out.WetTile(Field, HighTerrain));
            const double Offset = 2. * Direction;
            const FVector Facing = Run.Across * Direction;
            Out.WaterSurface.Quad(Run.At(0., Bottom, Offset), Run.At(0., Top, Offset),
                Run.At(Cell, Top, Offset), Run.At(Cell, Bottom, Offset), Facing,
                Out.SurfaceWater(Low.Room->Theme, true));
            return;
        }

        if (bWetA == bWetB || (bWetA ? TA.water : TB.water) != Pool::Water::Wade) return;
        const auto& Dry = bWetA ? B : A;
        const double Away = bWetA ? 1. : -1.;
        Out.Surface.Box(Run.At(0., Dry.High), Run.At(Cell, Dry.High + .4, 30. * Away), Field);
        Out.Surface.Box(Run.At(0., Dry.High + .2, 30. * Away),
            Run.At(Cell, Dry.High + .4, 38. * Away), Out.Gutter());
    }

    void WallPiece(FPoolBuild& Out, const FEdgeRun& Run, const FWallSide& Low, const FWallSide& High,
        double From, double To, double Bottom, double Top)
    {
        if (To - From < .05 || Top - Bottom < .05) return;
        Out.Walk.Box(Run.At(From, Bottom, -Wall * .5), Run.At(To, Top, Wall * .5), Field);

        const double LowTop = Low.Room ? FMath::Min(Top, Low.Top + CeilingSlab) : Top;
        const double HighTop = High.Room ? FMath::Min(Top, High.Top + CeilingSlab) : Top;
        Low.Face(Out, Run, From, To, Bottom, LowTop, -Wall * .5);
        High.Face(Out, Run, From, To, Bottom, HighTop, Wall * .5);

        const auto Return = [&](double S, FVector Facing)
        {
            Out.Surface.Quad(Run.At(S, Bottom, -Wall * .5), Run.At(S, Bottom, Wall * .5),
                Run.At(S, Top, Wall * .5), Run.At(S, Top, -Wall * .5), Facing, Low.Room ? Low.Material() : High.Material());
        };
        Return(From, -Run.Along);
        Return(To, Run.Along);
        Out.Surface.Quad(Run.At(From, Bottom, -Wall * .5), Run.At(To, Bottom, -Wall * .5),
            Run.At(To, Bottom, Wall * .5), Run.At(From, Bottom, Wall * .5), FVector::DownVector,
            Low.Room ? Low.Material() : High.Material());
    }

    void BuildEdge(FPoolBuild& Out, const FPlan& Plan, const FrontRoomsPoolRoute::FEdge& Edge, const FOutsideEdge* Outside = nullptr)
    {
        const FIntPoint LowCoord(FMath::Min(Edge.A.X, Edge.B.X), FMath::Min(Edge.A.Y, Edge.B.Y));
        const FIntPoint HighCoord(FMath::Max(Edge.A.X, Edge.B.X), FMath::Max(Edge.A.Y, Edge.B.Y));
        const FWallSide Low(Plan, LowCoord);
        const FWallSide High(Plan, HighCoord);
        if (!Low.Room && !High.Room) return;
        const FEdgeRun Run(Edge);
        if (Edge.Kind == EdgeKind::Open)
        {
            Risers(Out, Run, Low, High, 0., Cell);
            WaterEdge(Out, Run, Low, High);
            return;
        }

        const double Bottom = FMath::Min(Low.Low, High.Low) - FloorSlab;
        const double Top = FMath::Max3(Low.Top, High.Top, Outside ? Outside->Height * Metre : 0.) + CeilingSlab;
        const double LeastCeiling = FMath::Min(Low.Room ? Low.Top : Top, High.Room ? High.Top : Top);
        const double Base = FMath::Min(Low.Room ? Low.Room->BaseY * Metre : 0., High.Room ? High.Room->BaseY * Metre : 0.);
        const double Floor = FMath::Max(Low.Room ? Low.High : Base, High.Room ? High.High : Base);

        const bool bExit = Edge.Role == TEXT("exit");
        if (Edge.Kind == EdgeKind::Wall && !bExit && Edge.Style != Pool::EdgeStyle::ClearGlass)
        {
            WallPiece(Out, Run, Low, High, 0., Cell, Bottom, Top);
            return;
        }

        const bool bDoor = Edge.Kind == EdgeKind::Door || bExit;
        const bool bWindow = Edge.Kind == EdgeKind::Window || Edge.Style == Pool::EdgeStyle::ClearGlass;
        double Center = Cell * .5;
        double Span = Edge.Width * Metre;
        if (bDoor) Span = DoorWidth;
        else if (bWindow) Span = Cell - 40.;
        else if (Span <= 0.)
        {
            const auto Opening = MapArchOpening(Plan.Seed, {LowCoord.X, LowCoord.Y}, {HighCoord.X, HighCoord.Y});
            Span = Metre * Opening.width;
            Center = Metre * Opening.center;
        }
        if (Outside && Outside->OpeningWidth > 0.f)
        {
            Span = Outside->OpeningWidth * Metre;
            Center = Outside->OpeningCenter * Metre;
        }
        const double From = Center - Span * .5;
        const double To = Center + Span * .5;
        WallPiece(Out, Run, Low, High, 0., From, Bottom, Top);
        WallPiece(Out, Run, Low, High, To, Cell, Bottom, Top);

        if (bDoor)
        {
            WallPiece(Out, Run, Low, High, From, To, DoorHeight, Top);
            WallPiece(Out, Run, Low, High, From, To, Bottom, 0.);
            FDoorPlacement& Door = Out.Doors.AddDefaulted_GetRef();
            Door.Key.Cell = LowCoord;
            Door.Key.bNorth = Run.bNorth;
            Door.Center = Run.At(Center, 0.);
            Door.Along = Run.Along;
            Door.bExit = bExit;
            return;
        }

        if (bWindow)
        {
            const double Curb = Outside && Outside->OpeningWidth > 0.f ? Outside->Sill * Metre : Floor + 20.;
            const double Head = Outside && Outside->OpeningWidth > 0.f ? Outside->OpeningTop * Metre :
                FMath::Min(FMath::Max(Low.Room ? Low.Room->BaseY * Metre : 0.,
                    High.Room ? High.Room->BaseY * Metre : 0.) + 270., Top);
            WallPiece(Out, Run, Low, High, From, To, Bottom, Curb);
            WallPiece(Out, Run, Low, High, From, To, Head, Top);
            if (Head > Curb + 10.)
            {
                Out.WaterSurface.Box(Run.At(From, Curb, -1.5), Run.At(To, Head, 1.5), Glass);
                Out.Walk.Box(Run.At(From, Curb, -1.5), Run.At(To, Head, 1.5), Glass);
            }
            return;
        }

        Risers(Out, Run, Low, High, From, To);
        if (Edge.Style == Pool::EdgeStyle::RoundArch)
        {
            const double Radius = Span * .5;
            double Crown = FMath::Min(Edge.Crown > 0. || Base < -1. ? Edge.Crown * Metre : Base + 230.,
                LeastCeiling - 30.);
            Crown = FMath::Min(FMath::Max(Crown, Floor + Radius + 120.), LeastCeiling - 5.);
            const double Spring = Crown - Radius;
            WallPiece(Out, Run, Low, High, From, To, Crown, Top);
            constexpr int32 Segments = 24;
            for (int32 I = 0; I < Segments; ++I)
            {
                const double A = Span * I / Segments - Radius;
                const double B = Span * (I + 1) / Segments - Radius;
                const double ZA = Spring + FMath::Sqrt(FMath::Max(0., Radius * Radius - A * A));
                const double ZB = Spring + FMath::Sqrt(FMath::Max(0., Radius * Radius - B * B));
                const auto Spandrel = [&](FRouteMesh& Mesh, double Side, ESurface Mat)
                {
                    Mesh.Quad(Run.At(Center + A, ZA, Side), Run.At(Center + B, ZB, Side),
                        Run.At(Center + B, Crown, Side), Run.At(Center + A, Crown, Side),
                        Run.Across * FMath::Sign(Side), Mat);
                };
                Spandrel(Out.Surface, -Wall * .5, Low.Material());
                Spandrel(Out.Surface, Wall * .5, High.Material());
                Spandrel(Out.Walk, -Wall * .5, Field);
                Spandrel(Out.Walk, Wall * .5, Field);
                const FVector Facing = (-Run.Along * ((A + B) * .5) -
                    FVector::UpVector * ((ZA + ZB) * .5 - Spring)).GetSafeNormal();
                const auto Intrados = [&](FRouteMesh& Mesh)
                {
                    Mesh.Quad(Run.At(Center + A, ZA, -Wall * .5), Run.At(Center + B, ZB, -Wall * .5),
                        Run.At(Center + B, ZB, Wall * .5), Run.At(Center + A, ZA, Wall * .5), Facing, Field);
                };
                Intrados(Out.Surface);
                Intrados(Out.Walk);
            }
            return;
        }

        double OpeningTop = Base + FMath::Min(220., LeastCeiling - Base - 20.);
        if (OpeningTop < Floor + 200.) OpeningTop = FMath::Min(Floor + 200., LeastCeiling - 5.);
        if (Outside && Outside->OpeningWidth > 0.f) OpeningTop = Outside->OpeningTop * Metre;
        WallPiece(Out, Run, Low, High, From, To, OpeningTop, Top);
    }

    bool BuildClassicExitWell(FPoolBuild& Out, const FPlan& Plan)
    {
        if (!Plan.Exit || Plan.Exit->Area.Width() != 1 || Plan.Exit->Area.Height() != 1 ||
            Plan.Exit->Area.Min != Plan.ExitCell) return false;

        // FrontRoomsStairwell.Create in Structures district P uses the classic shell.
        // Its south shell leaf is hidden; the map's independent EXIT leaf controls that approach.
        constexpr double Outer = 139.;
        constexpr double Inner = 133.;
        constexpr double Ceiling = 240.;
        constexpr double Trim = 7.;
        constexpr double TrimDepth = 8.;
        constexpr double Header = DoorHeight + Trim;
        const FVector Center = CellPoint(Plan.ExitCell) + FVector(Cell * .5, Cell * .5, 0.);
        const auto Part = [&](FVector Lo, FVector Hi, ESurface Mat, bool bCollision = true)
        {
            if (bCollision) Out.Solid(Center + Lo, Center + Hi, Mat);
            else Out.Surface.Box(Center + Lo, Center + Hi, Mat);
        };
        Part(FVector(-150., -150., -FloorSlab), FVector(150., 150., 0.), ClassicFloor);
        Part(FVector(-Outer, -Outer, Ceiling), FVector(Outer, Outer, Ceiling + CeilingSlab), ClassicCeiling);
        Part(FVector(-Outer, -Outer, 0.), FVector(Outer, -Inner, Ceiling), ClassicWall);
        Part(FVector(-Outer, Inner, 0.), FVector(Outer, Outer, Ceiling), ClassicWall);
        for (const double Side : {-1., 1.})
        {
            const double Half = Side < 0. ? 56. : 50.;
            const double Ext = Half + Trim;
            const double From = Side < 0. ? -Outer : Inner;
            const double To = Side < 0. ? -Inner : Outer;
            Part(FVector(From, -Inner, 0.), FVector(To, -Ext, Ceiling), ClassicWall);
            Part(FVector(From, Ext, 0.), FVector(To, Inner, Ceiling), ClassicWall);
            Part(FVector(From, -Ext, Header), FVector(To, Ext, Ceiling), ClassicWall);
            const double TrimFrom = Side < 0. ? -Outer : Outer - TrimDepth;
            const double TrimTo = Side < 0. ? -Outer + TrimDepth : Outer;
            Part(FVector(TrimFrom, -Ext, 0.), FVector(TrimTo, -Half, Header), CoveBase, false);
            Part(FVector(TrimFrom, Half, 0.), FVector(TrimTo, Ext, Header), CoveBase, false);
            Part(FVector(TrimFrom, -Half, DoorHeight), FVector(TrimTo, Half, Header), CoveBase, false);
        }
        // Scene 4 never joins another floor. The closed north leaf and the three exterior reserved walls both remain.
        Part(FVector(133.5, -49., 0.), FVector(138.5, 49., 208.), Veneer);
        constexpr double OuterMap = 150.;
        constexpr double MapTop = 290. + CeilingSlab;
        Part(FVector(OuterMap - Wall * .5, -OuterMap, -FloorSlab),
            FVector(OuterMap + Wall * .5, OuterMap, MapTop), Field);
        Part(FVector(-OuterMap, -OuterMap - Wall * .5, -FloorSlab),
            FVector(OuterMap, -OuterMap + Wall * .5, MapTop), Field);
        Part(FVector(-OuterMap, OuterMap - Wall * .5, -FloorSlab),
            FVector(OuterMap, OuterMap + Wall * .5, MapTop), Field);
        Part(FVector(-18., -18., 234.), FVector(18., 18., 240.), ClassicHousing, false);
        Part(FVector(-15., -15., 233.), FVector(15., 15., 234.), ClassicLens, false);
        Out.Fixtures.Add({Center + FVector(0., 0., 130.), FLinearColor(1.f, .92f, .78f), 1.5f, 2.5f});
        return true;
    }

    void AddColumns(FPoolBuild& Out, const FRoom& Room)
    {
        for (const FColumn& Column : Room.Columns)
        {
            const FVector Center = CellPoint(Room.Origin + Column.Corner);
            const double HalfWidth = Column.bLarge ? 32.5 : 15.;
            const FVector Extent(HalfWidth, HalfWidth, 0.);
            Out.Solid(AtHeight(Center - Extent, Room.BaseY * Metre),
                AtHeight(Center + Extent, Room.CeilingY * Metre), Field);
        }
    }

    void MountClassicExitCrossbar(AFrontRoomsStreamedDoor& Door)
    {
        constexpr TCHAR Asset[] = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_ExitDevice_Crossbar/Kit_ExitDevice_Crossbar_Kit_ExitDevice_Crossbar_LOD0.Kit_ExitDevice_Crossbar_Kit_ExitDevice_Crossbar_LOD0");
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, Asset, nullptr, LOAD_NoWarn);
        auto* Hinge = FindObjectFast<USceneComponent>(&Door, TEXT("Hinge"));
        if (!Mesh || !Hinge) return;
        auto* Bar = NewObject<UStaticMeshComponent>(&Door, NAME_None, RF_Transient);
        Door.AddInstanceComponent(Bar);
        Bar->SetupAttachment(Hinge);
        Bar->SetMobility(EComponentMobility::Movable);
        Bar->SetRelativeTransform(FTransform(FRotator(0., 90., 0.), FVector(89., 2.5, 100.)));
        Bar->SetStaticMesh(Mesh);
        Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bar->RegisterComponent();
    }

    AFrontRoomsPoolRouteWorld* PlayerRoute(const APlayerController* Controller)
    {
        if (!Controller || !Controller->GetWorld()) return nullptr;
        const auto* Mode = Controller->GetWorld()->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
        return Mode ? Mode->GetRoute() : nullptr;
    }

    UMaterialInterface* LoadSurface(const TCHAR* Name, bool bClassicWell)
    {
        const TCHAR* Folder = bClassicWell ? TEXT("/Game/FrontRooms/PoolRoute/Materials") :
            TEXT("/Game/FrontRooms/UnityImported/Materials");
        const FString Path = FString::Printf(TEXT("%s/%s.%s"), Folder, Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    /** The shell in pieces that Lumen can light, under the component that saved maps know. */
    void PublishArchitecture(UDynamicMeshComponent& Shell, const FDynamicMesh3& Mesh, const TArray<UMaterialInterface*>& Materials)
    {
        AActor& Owner = *Shell.GetOwner();
        TArray<USceneComponent*> Old;
        Shell.GetChildrenComponents(false, Old);
        for (auto* Piece : Old)
        {
            Owner.RemoveInstanceComponent(Piece);
            Piece->DestroyComponent();
        }
        // A saved map carries the whole shell here and would draw it a second time.
        if (Shell.GetMesh()->TriangleCount() > 0) Shell.SetMesh(FDynamicMesh3());
        FrontRoomsLumenShell::Mount(Shell, Mesh, Materials);
    }

    bool SameRouteVariants(const FPlan& A, const FPlan& B)
    {
        return A.Variant == 0 && B.Variant == 1 && A.Seed == B.Seed && A.Floor == B.Floor &&
            A.SourceCommit == B.SourceCommit && A.ArrivalCell == B.ArrivalCell && A.ArrivalDoor == B.ArrivalDoor;
    }
}

AFrontRoomsPoolRouteWorld::AFrontRoomsPoolRouteWorld()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics; // Water contact reads the moved capsule.
    RouteRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PoolRoute"));
    SetRootComponent(RouteRoot);

    SurfaceMesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("RouteArchitecture"));
    SurfaceMesh->SetupAttachment(RouteRoot);
    SurfaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    WaterMesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("RouteWaterAndGlazing"));
    WaterMesh->SetupAttachment(RouteRoot);
    WaterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WaterMesh->SetCastShadow(false);

    CollisionMesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("RouteWalkableCollision"));
    CollisionMesh->SetupAttachment(RouteRoot);
    CollisionMesh->SetVisibility(false);
    CollisionMesh->SetHiddenInGame(true);
    // The saved route has no walk mesh. Build collision at runtime to keep BodySetup off the class archetype.
    CollisionMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

bool AFrontRoomsPoolRouteWorld::SetPlans(FString InVariantA, FString InVariantB, FString& Error)
{
    FPlan A;
    FPlan B;
    if (!ParsePlan(InVariantA, A, Error) || !ParsePlan(InVariantB, B, Error)) return false;
    if (!SameRouteVariants(A, B))
    {
        Error = TEXT("Expected two variants of the same Scene 4 pool route.");
        return false;
    }
    VariantA = MoveTemp(InVariantA);
    VariantB = MoveTemp(InVariantB);
    NativeModuleLibrary.Reset();
    NativeMapCatalog.Reset();
    BuiltNativeRequest.Reset();
    NativeVariants[0].Reset();
    NativeVariants[1].Reset();
    return true;
}

bool AFrontRoomsPoolRouteWorld::SetNativeSources(FString InLibrary, FString InCatalog, int32 Requested, FString& Error)
{
    FPlan A, B;
    int32 Attempts = 0;
    if (!BuildNativeScene4(InLibrary, InCatalog, Requested, A, B, Attempts, Error)) return false;
    UE_LOG(LogTemp, Display, TEXT("Native pool requested seed %d accepted %d after %d attempt(s); A %s, B %s."),
        Requested, A.Seed, Attempts, *A.PlanHash, *B.PlanHash);
    NativeModuleLibrary = MoveTemp(InLibrary);
    NativeMapCatalog = MoveTemp(InCatalog);
    DefaultNativeSeed = Requested;
    BuiltNativeRequest = Requested;
    NativeVariants[0] = MakeShared<FPlan>(MoveTemp(A));
    NativeVariants[1] = MakeShared<FPlan>(MoveTemp(B));
    VariantA.Reset();
    VariantB.Reset();
    return true;
}

bool AFrontRoomsPoolRouteWorld::VerifyNativeFixtures(const FPlan& A, const FPlan& B, FString& Error) const
{
    if (!NativeVariants[0] || !NativeVariants[1])
    {
        Error = TEXT("The native pool has not generated both variants.");
        return false;
    }
    return VerifyNativeScene4(A, *NativeVariants[0], Error) && VerifyNativeScene4(B, *NativeVariants[1], Error);
}

bool AFrontRoomsPoolRouteWorld::PrepareNativeSeed(TOptional<int32> Requested, FString& Error)
{
    if (NativeModuleLibrary.IsEmpty())
    {
        if (!Requested.IsSet()) return true;
        Error = TEXT("PoolSeed requires a Scene 4 map saved with its native module library and map catalog.");
        return false;
    }
    const int32 Match = Requested.Get(DefaultNativeSeed);
    if (BuiltNativeRequest.IsSet() && BuiltNativeRequest.GetValue() == Match && NativeVariants[0] && NativeVariants[1])
        return true;
    FPlan A, B;
    int32 Attempts = 0;
    if (!BuildNativeScene4(NativeModuleLibrary, NativeMapCatalog, Match, A, B, Attempts, Error)) return false;
    UE_LOG(LogTemp, Display, TEXT("Runtime native pool requested seed %d accepted %d after %d attempt(s); A %s, B %s."),
        Match, A.Seed, Attempts, *A.PlanHash, *B.PlanHash);
    BuiltNativeRequest = Match;
    NativeVariants[0] = MakeShared<FPlan>(MoveTemp(A));
    NativeVariants[1] = MakeShared<FPlan>(MoveTemp(B));
    return true;
}

bool AFrontRoomsPoolRouteWorld::BuildVariant(int32 Variant, FString& Error, TOptional<int32> RequiredSeed)
{
    if (Variant != 0 && Variant != 1)
    {
        Error = TEXT("Structures pool route variant must be A or B.");
        return false;
    }
    auto Next = NativeVariants[Variant];
    if (NativeModuleLibrary.IsEmpty())
    {
        Next = MakeShared<FPlan>();
        if (!ParsePlan(Variant == 0 ? VariantA : VariantB, *Next, Error)) return false;
    }
    if (!Next || Next->Variant != Variant || Next->Focus.IsEmpty())
    {
        Error = TEXT("The embedded plan has the wrong variant or no authored focus.");
        return false;
    }
    if (RequiredSeed.IsSet() && Next->Seed != *RequiredSeed)
    {
        Error = TEXT("The rebuilt Structures pool route did not preserve its accepted gallery seed.");
        return false;
    }

    TArray<UMaterialInterface*> Materials;
    for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(SurfaceNames); ++Slot)
    {
        const TCHAR* Name = SurfaceNames[Slot];
        UMaterialInterface* Material = nullptr;
        switch (Slot)
        {
        case Field: Material = Finishes::Load(Finishes::EFinish::Field); break;
        case Band: Material = Finishes::Load(Finishes::EFinish::Course); break;
        case FireStairBlock: Material = Finishes::Load(Finishes::EFinish::FireStairBlock); break;
        case Nosing: Material = Finishes::Load(Finishes::EFinish::Nosing); break;
        default: break;
        }
        if (!Material && Slot == Nosing)
        {
            Error = TEXT("The pool route requires its original plain nosing finish. Bake RouteMaterialsOnly.");
            return false;
        }
        if (!Material) Material = LoadSurface(Name, Slot >= ClassicWall);
        if (!Material && Slot >= ClassicWall)
        {
            // Older locally generated preview maps can still play before the well's palette is baked.
            Material = Materials[Slot == ClassicFloor ? Field : Paint];
        }
        if (!Material)
        {
            Error = FString::Printf(TEXT("The pool route requires imported material %s."), Name);
            return false;
        }
        Materials.Add(Material);
    }

    TSharedPtr<Liquids::FRingFrame> NewRingFrame;
    if (GetWorld()->IsGameWorld() && FApp::CanEverRender()) NewRingFrame = MakeShared<Liquids::FRingFrame>();
    TSharedPtr<FrontRoomsPoolPlanarRoute::FState> NewPlanar;
    if (NewRingFrame && FrontRoomsPoolPlanarRoute::FState::Requested(GetWorld()))
    {
        NewPlanar = MakeShared<FrontRoomsPoolPlanarRoute::FState>();
        FString PlanarError;
        if (!NewPlanar->Prepare(*this, *NewRingFrame, PlanarError))
        {
            NewPlanar.Reset();
            UE_LOG(LogTemp, Warning, TEXT("Scene4 is using stock water because of %s."), *PlanarError);
        }
    }
    FPoolBuild Build(*this, Materials, NewRingFrame.Get(), NewPlanar.Get());
    for (const FCell& C : Next->Cells)
        if (const FRoom* Room = Next->FindRoom(C.Room))
            BuildCell(Build, C, *Room);
    for (const FOutsideCell& Outside : Next->OutsideCells)
    {
        if (Outside.bReserved || Next->FindCell(Outside.Coord)) continue;
        FCell CellRecord;
        CellRecord.Coord = Outside.Coord;
        CellRecord.Lamp = Outside.Lamp;
        const auto Room = OutsideRoom(Outside);
        BuildCell(Build, CellRecord, Room);
        AddCellFixtures(Build, CellRecord, Room);
    }
    for (const FrontRoomsPoolRoute::FEdge& Edge : Next->Edges) BuildEdge(Build, *Next, Edge);
    for (const FOutsideEdge& Edge : Next->OutsideEdges)
    {
        if (Next->FindEdge(Edge.A, Edge.B)) continue;
        FrontRoomsPoolRoute::FEdge Boundary;
        Boundary.A = Edge.A;
        Boundary.B = Edge.B;
        Boundary.Kind = Edge.Kind;
        Boundary.Role = Edge.Role;
        BuildEdge(Build, *Next, Boundary, &Edge);
    }
    const bool bClassicExit = BuildClassicExitWell(Build, *Next);
    const auto FloorAt = [&](float X, float Z)
    {
        const FIntPoint At(FMath::FloorToInt32(X / Pool::CellMeters), FMath::FloorToInt32(Z / Pool::CellMeters));
        const auto* CellRecord = Next->FindCell(At);
        if (!CellRecord) return 0.f;
        return CellRecord->Terrain.FloorAt(X - At.X * Pool::CellMeters, Z - At.Y * Pool::CellMeters);
    };
    const auto MaterialSlot = [&](Dressing::EFinish Finish) { return Build.StandInMaterial(Finish); };
    TArray<FBox> PropCollision;
    for (const FRoom& Room : Next->Rooms)
    {
        AddColumns(Build, Room);
        Dressing::AppendRoom(Room, FloorAt, Build.Surface.Mesh, Build.WaterSurface.Mesh, PropCollision, MaterialSlot);
    }
    for (const FBox& Bounds : PropCollision)
        Build.Walk.Box(Bounds.Min, Bounds.Max, Field);
    if (Build.Walk.Mesh.TriangleCount() == 0)
    {
        Error = TEXT("The pool plan produced no walkable collision.");
        return false;
    }

    auto NewValances = MakeShared<FrontRoomsPoolValanceScene::FState>();
    if (!NewValances->Build(*RouteRoot, *Next))
    {
        Error = TEXT("Could not create the pool valances. Bake the route materials before playing.");
        return false;
    }

    auto NewFixtures = MakeShared<FrontRoomsPoolFixtureScene::FState>();
    if (!NewFixtures->Build(*RouteRoot, *Next))
    {
        Error = TEXT("Could not build the original pool light fixtures.");
        return false;
    }

    auto NewNiches = MakeShared<FrontRoomsPoolNicheScene::FState>();
    if (!NewNiches->Build(*RouteRoot, *Next, 1))
    {
        Error = TEXT("Could not mount the authored underwater pool fixtures.");
        return false;
    }

    TSharedPtr<FrontRoomsPoolNicheThrow::FState> NewThrow;
    if (FApp::CanEverRender())
    {
        NewThrow = MakeShared<FrontRoomsPoolNicheThrow::FState>();
        if (!NewThrow->Build(*RouteRoot, *Next))
        {
            Error = TEXT("Could not prepare the submerged pool fixtures' above-water optical pass.");
            return false;
        }
    }

    TArray<TWeakObjectPtr<AActor>> NewActors;
    for (const FDoorPlacement& Entry : Build.Doors)
    {
        const FVector Location = Entry.Center - Entry.Along * (DoorWidth * .5);
        const FTransform Transform(Entry.Along.Rotation(), Location);
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Door = GetWorld()->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
            Transform * GetActorTransform(), Params);
        if (!Door)
        {
            for (const auto& Actor : NewActors)
                if (auto* Spawned = Actor.Get()) Spawned->Destroy();
            Error = TEXT("Could not spawn an authored pool-route door.");
            return false;
        }
        Door->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
        Door->InitializeDoor(Entry.Key, Materials[Entry.bExit ? Veneer : DoorSkin], {});
        Door->SetOpeningLock(Entry.bExit && !bClassicExit);
        if (Entry.bExit && bClassicExit)
        {
            const FTransform Threshold(FVector::ForwardVector.Rotation(), Entry.Center);
            FFrontRoomsExitEnvironment SignArt;
            BuildFrontRoomsExitEnvironment(*Door, *Door->GetRootComponent(), {},
                Threshold * GetActorTransform(), false, SignArt);
            MountClassicExitCrossbar(*Door);
        }
        NewActors.Add(Door);
    }

    for (const auto& Actor : RouteActors)
        if (auto* Old = Actor.Get()) Old->Destroy();
    RouteActors = MoveTemp(NewActors);
    for (const auto& Entry : RouteLights)
        if (auto* Light = Entry.Get()) Light->DestroyComponent();
    RouteLights.Reset();
    for (const FPoolFixture& Fixture : Build.Fixtures)
    {
        ULocalLightComponent* Light;
        if (Fixture.Outer > 0.f)
        {
            auto* Spot = NewObject<USpotLightComponent>(this, NAME_None, RF_Transient);
            Spot->SetOuterConeAngle(Fixture.Outer);
            Spot->SetInnerConeAngle(Fixture.Inner);
            Spot->SetRelativeRotation(FVector::DownVector.Rotation());
            Light = Spot;
        }
        else Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Light);
        Light->SetupAttachment(RouteRoot);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation(Fixture.Position);
        Light->SetLightColor(Fixture.Color, false);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(Fixture.Range * Metre);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Fixture.Power * FrontRoomsPhotometry::CandelaPerUnityIntensity);
        Light->RegisterComponent();
        RouteLights.Add(Light);
    }
    PlanarRoute.Reset();
    PublishArchitecture(*SurfaceMesh, Build.Surface.Mesh, Materials);
    FrontRoomsPoolLook::HangRoute(*this, *RouteRoot, *Next);
    WaterMesh->ConfigureMaterialSet(Materials);
    FrontRoomsGlassPane::Frame(Build.WaterSurface.Mesh, Glass);
    WaterMesh->SetMesh(MoveTemp(Build.WaterSurface.Mesh));
    if (Build.PlanarReceivers.IsSet() && (PlanarReceiverMesh || Build.PlanarReceivers->Mesh.TriangleCount() > 0))
    {
        if (!PlanarReceiverMesh)
        {
            PlanarReceiverMesh = NewObject<UDynamicMeshComponent>(this, TEXT("RoutePlanarReceivers"), RF_Transient);
            AddInstanceComponent(PlanarReceiverMesh);
            PlanarReceiverMesh->SetupAttachment(RouteRoot);
            PlanarReceiverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            PlanarReceiverMesh->SetCastShadow(false);
        }
        PlanarReceiverMesh->ConfigureMaterialSet(Materials);
        PlanarReceiverMesh->SetMesh(MoveTemp(Build.PlanarReceivers->Mesh));
        if (!PlanarReceiverMesh->IsRegistered()) PlanarReceiverMesh->RegisterComponent();
    }
    else if (PlanarReceiverMesh)
    {
        RemoveInstanceComponent(PlanarReceiverMesh);
        PlanarReceiverMesh->DestroyComponent();
        PlanarReceiverMesh = nullptr;
    }
    CollisionMesh->SetComplexAsSimpleCollisionEnabled(true, false);
    CollisionMesh->SetMesh(MoveTemp(Build.Walk.Mesh));
    CollisionMesh->UpdateCollision(false);
    if (CollisionMesh->GetCollisionProfileName() != UCollisionProfile::BlockAll_ProfileName)
        CollisionMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    ClearWallBoxes();
    BuildWallBoxes(*Next);
    Valances = MoveTemp(NewValances);
    Fixtures = MoveTemp(NewFixtures);
    Niches = MoveTemp(NewNiches);
    NicheThrow = MoveTemp(NewThrow);
    if (!WaterRipples) WaterRipples = MakeShared<Rings::RouteState>();
    if (WaterRingFrame)
        WaterRingFrame->Update({}, {}, static_cast<float>(WaterRipples->ClockSeconds()));
    WaterRingFrame = MoveTemp(NewRingFrame);
    WaterRipples->ReplaceWater(std::move(Build.OpticalWater));
    if (FrontRoomsPoolPlanarRoute::SupportsScene4Reflections(GetWorld()) || (NewPlanar && PlanarReceiverMesh) ||
        (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolAuthoredProbes")) &&
         GetWorld()->IsGameWorld() && FApp::CanEverRender()))
    {
        TSet<int32> WetRooms;
        for (const FCell& CellData : Next->Cells)
            if (CellData.Terrain.HasWater()) WetRooms.Add(CellData.Room);

        TArray<FrontRoomsPoolReflection::FVolume> Volumes;
        const FTransform Transform = GetActorTransform();
        for (const FRoom& Room : Next->Rooms)
        {
            if (Room.Width * Room.Depth < 8 || !WetRooms.Contains(Room.Index) ||
                Build.SurfaceWater(Room.Theme) == Water) continue;
            const FVector Min = AtHeight(CellPoint(Room.Origin), Room.BaseY * Metre);
            const FVector Max = AtHeight(CellPoint(Room.Origin + FIntPoint(Room.Width, Room.Depth)), Room.CeilingY * Metre);
            const FBox Bounds(Min, Max);
            const auto Kind = static_cast<Liquids::EKind>(FPoolBuild::WaterIndex(Room.Theme));
            Volumes.Add({Bounds.TransformBy(Transform), Transform.TransformPosition(Bounds.GetCenter()), Kind});
        }

        if (!ExperimentalProbes) ExperimentalProbes = MakeShared<FrontRoomsPoolReflection::FBinding>();
        FString ProbeError;
        if (!ExperimentalProbes->Install(*this, Volumes, ProbeError))
        {
            ExperimentalProbes.Reset();
            UE_LOG(LogTemp, Warning, TEXT("Scene4 authored reflection probes could not load (%s)."), *ProbeError);
        }
        else UE_LOG(LogTemp, Display, TEXT("Scene4 installed %d authored route-owned box probes."),
            ExperimentalProbes->Num());
    }
    else ExperimentalProbes.Reset();
    Plan = Next;
    if (PlanarReceiverMesh) PlanarRoute = MoveTemp(NewPlanar);
    if (PlanarRoute && !PlanarTickHandle.IsValid())
        PlanarTickHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &AFrontRoomsPoolRouteWorld::TickPlanarReflections);
    else if (!PlanarRoute && PlanarTickHandle.IsValid())
    {
        FWorldDelegates::OnWorldTickEnd.Remove(PlanarTickHandle);
        PlanarTickHandle.Reset();
    }
    if (!Plan->Focus.IsValidIndex(CurrentFocus)) CurrentFocus = 0;
    if (auto* Session = UFrontRoomsPoolRouteGallerySession::For(GetWorld()))
        Session->Selection = UFrontRoomsPoolRouteGallerySession::FSelection{Plan->Seed, Plan->Variant, !NativeModuleLibrary.IsEmpty()};

    UE_LOG(LogTemp, Display, TEXT("Structures pool route B%d: seed %d, variant %c, hash %s, %d rooms, %d foci."),
        Plan->Floor - 1, Plan->Seed, Variant == 0 ? TEXT('A') : TEXT('B'), *Plan->PlanHash, Plan->Rooms.Num(), Plan->Focus.Num());
    return true;
}

void AFrontRoomsPoolRouteWorld::ClearWallBoxes()
{
    WallBoxes.Reset();
    for (const auto& Entry : WallBoxRoots)
        if (auto* Root = Entry.Get())
        {
            RemoveInstanceComponent(Root);
            Root->DestroyComponent();
        }
    WallBoxRoots.Reset();
}

void AFrontRoomsPoolRouteWorld::BuildWallBoxes(const FPlan& Next)
{
    using namespace FrontRoomsPoolWallBoxScene;
    const int32 Tier = Next.Floor;
    for (const FRoom& Room : Next.Rooms)
    {
        if (Room.LampKit != Pool::LampKit::Rig) continue;
        const Source::Room Setup{{Room.Origin.X, Room.Origin.Y}, Room.Width, Room.Depth, Room.BaseY, Room.CeilingY};
        std::vector<Source::StandIn> StandIns;
        for (const FStandIn& Item : Room.StandIns)
        {
            Source::StandInKind Kind;
            if (Item.Kit == TEXT("Kit_Beam")) Kind = Source::StandInKind::Beam;
            else if (Item.Kit == TEXT("Kit_Soffit")) Kind = Source::StandInKind::Soffit;
            else continue;
            StandIns.push_back({Kind, static_cast<float>(Item.Position.X), static_cast<float>(Item.Position.Z), Item.Yaw, Item.Length});
        }

        auto* Root = NewObject<USceneComponent>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Root);
        Root->SetupAttachment(RouteRoot);
        Root->SetRelativeLocation(CellPoint(Room.Origin));
        Root->RegisterComponent();
        auto Binding = MakeShared<FState>();
        if (Binding->Build(*Root, Setup, StandIns, Next.Seed, Tier, [&](GridCoord Coord)
            {
                if (const FCell* LampCell = Next.FindCell(FIntPoint(Coord.x, Coord.y))) return LampCell->Lamp;
                return ModuleLamp::Auto;
            }))
        {
            WallBoxRoots.Add(Root);
            WallBoxes.Add(MoveTemp(Binding));
        }
        else
        {
            RemoveInstanceComponent(Root);
            Root->DestroyComponent();
        }
    }
}

void AFrontRoomsPoolRouteWorld::TickWaterRipples(const APlayerController& Controller, const ACharacter& Character,
    float DeltaSeconds, bool bReduceMotion)
{
    if (!WaterRipples) return;
    const FVector Feet = Character.GetActorLocation() - FVector::UpVector *
        Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector Eye;
    FRotator View;
    Controller.GetPlayerViewPoint(Eye, View);
    const auto* Quality = UGameUserSettings::GetGameUserSettings();
    const int32 Preset = Quality ? Quality->GetOverallScalabilityLevel() : INDEX_NONE;
    const std::size_t Budget = Preset >= 0 && Preset < 3 ? 8 : Rings::SlotLimit;
    WaterRipples->Tick(WaterMetres(Feet), WaterMetres(Eye), DeltaSeconds, GetWorld()->GetRealTimeSeconds(),
        bReduceMotion, Budget);
    if (!WaterRingFrame || WaterRipples->SelectedBodies().empty()) return;

    TArray<Liquids::FRingSlot, TFixedAllocator<Rings::SlotLimit>> Slots;
    for (const auto& Ring : WaterRipples->Slots())
        Slots.Add({FVector4f(Ring.x, Ring.z, Ring.age, Ring.volume),
            FVector4f(Ring.radius, Ring.splashRadius, Ring.splashShare, Ring.agitation),
            FVector4f(0.f, 0.f, 0.f, static_cast<float>(Ring.waterId))});
    TArray<Liquids::FRingSheet, TFixedAllocator<Rings::BodyLimit>> Sheets;
    for (const auto& WaterBody : WaterRipples->SelectedBodies())
        Sheets.Add({FVector4f(WaterBody.minX, WaterBody.minZ, WaterBody.maxX, WaterBody.maxZ), WaterBody.surfaceY, WaterBody.id});
    WaterRingFrame->Update(Slots, Sheets, static_cast<float>(WaterRipples->ClockSeconds()));
}

void AFrontRoomsPoolRouteWorld::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Controller = GetWorld()->GetFirstPlayerController();
    const APawn* Pawn = Controller ? Controller->GetPawn<APawn>() : nullptr;
    // Keep the listener at the same reference point when C raises the actor center above fixed feet.
    TOptional<FVector> Listener;
    if (Pawn)
        Listener=Pawn->GetActorLocation()-FVector::UpVector*(Pawn->GetSimpleCollisionHalfHeight()-BodyHalfHeight);
    static const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const bool bReduceMotion = Motion && Motion->GetFloat() <= 0.f;
    if (const auto* Walker = Cast<AFrontRoomsPoolRouteWalker>(Pawn))
        TickWaterRipples(*Controller, *Walker, DeltaSeconds, bReduceMotion);
    for (const auto& Entry : RouteLights)
        FrontRoomsPanelLight::Trace(Cast<ULocalLightComponent>(Entry.Get()), FrontRoomsTracedLight::IsLive());
    if (Valances) Valances->Tick(DeltaSeconds, Listener);
    if (Fixtures) Fixtures->Tick(DeltaSeconds, Listener);
    if (Niches)
    {
        Niches->Tick(DeltaSeconds, Listener);
        if (NicheThrow)
            NicheThrow->Tick(DeltaSeconds, bReduceMotion, Listener, Niches->GetFixtures());
    }
    for (const auto& Binding : WallBoxes)
        Binding->Tick(DeltaSeconds, [](frontrooms::migration::GridCoord)
        {
            return FrontRoomsPoolWallBoxScene::FDrive{};
        }, Listener);
}

void AFrontRoomsPoolRouteWorld::TickPlanarReflections(UWorld* World, ELevelTick TickType, float)
{
    if (World == GetWorld() && TickType == LEVELTICK_All && PlanarRoute && PlanarReceiverMesh && WaterRipples)
        PlanarRoute->Update(*this, World->GetFirstPlayerController(), *WaterRipples, *PlanarReceiverMesh);
}

void AFrontRoomsPoolRouteWorld::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FWorldDelegates::OnWorldTickEnd.Remove(PlanarTickHandle);
    PlanarTickHandle.Reset();
    PlanarRoute.Reset();
    Valances.Reset();
    Fixtures.Reset();
    NicheThrow.Reset();
    Niches.Reset();
    ExperimentalProbes.Reset();
    WaterRingFrame.Reset();
    WaterRipples.Reset();
    ClearWallBoxes();
    Super::EndPlay(EndPlayReason);
}

FTransform AFrontRoomsPoolRouteWorld::FocusTransform() const
{
    if (!Plan) return GetActorTransform();
    FVector Foot;
    FVector View;
    if (Plan->Focus.IsValidIndex(CurrentFocus))
    {
        const FFocus& Focus = Plan->Focus[CurrentFocus];
        Foot = FrontRoomsPoolRoute::ToWorld(Focus.Position);
        View = FrontRoomsPoolRoute::ToWorld(Focus.Look) - (Foot + FVector::UpVector * EyeHeight);
    }
    else
    {
        Foot = CellPoint(Plan->ArrivalDoor) + FVector(Cell * .5, Cell * .5, 0.);
        View = Plan->ApproachRoute.Num() > 1 ? CellPoint(Plan->ApproachRoute[1]) - CellPoint(Plan->ArrivalDoor)
            : FVector::ForwardVector;
    }
    return FTransform(View.Rotation(), Foot + FVector::UpVector * (BodyHalfHeight + 2.)) * GetActorTransform();
}

bool AFrontRoomsPoolRouteWorld::StandAt(APlayerController& Controller, int32 FocusIndex)
{
    APawn* Pawn = Controller.GetPawn();
    if (!Pawn || !Plan) return false;
    const bool bArrival = FocusIndex == INDEX_NONE && Plan->FindOutsideCell(Plan->ArrivalDoor);
    if (!bArrival && !Plan->Focus.IsValidIndex(FocusIndex)) return false;
    const int32 Previous = CurrentFocus;
    CurrentFocus = FocusIndex;
    const FTransform Destination = FocusTransform();
    const FRotator View = Destination.Rotator();
    // FocusTransform supplies an ordinary standing spawn. Recover the authored feet for the current capsule.
    const FVector Center=Destination.GetLocation()+FVector::UpVector*(Pawn->GetSimpleCollisionHalfHeight()-BodyHalfHeight);
    if (!Pawn->TeleportTo(Center, FRotator(0., View.Yaw, 0.)))
    {
        CurrentFocus = Previous;
        return false;
    }
    if (auto* Character = Cast<ACharacter>(Pawn)) Character->GetCharacterMovement()->StopMovementImmediately();
    Controller.SetControlRotation(View);
    Controller.ClientMessage(bArrival ? TEXT("B2 approach") : Plan->Focus[CurrentFocus].Name);
    return true;
}

void AFrontRoomsPoolRouteWorld::ChangeStop(APlayerController& Controller, int32 Delta)
{
    if (!Plan || Plan->Focus.IsEmpty()) return;
    const int32 From = CurrentFocus == INDEX_NONE && Delta < 0 ? 0 : CurrentFocus;
    StandAt(Controller, (From + Delta + Plan->Focus.Num()) % Plan->Focus.Num());
}

void AFrontRoomsPoolRouteWorld::ChangeVariant(APlayerController& Controller)
{
    if (!Plan) return;
    FString Error;
    if (!BuildVariant(1 - Plan->Variant, Error))
    {
        Controller.ClientMessage(Error);
        UE_LOG(LogTemp, Error, TEXT("Could not change Structures pool route variant: %s"), *Error);
        return;
    }
    StandAt(Controller, CurrentFocus);
}

void AFrontRoomsPoolRouteWorld::UseDoor(APlayerController& Controller) const
{
    const APawn* Pawn = Controller.GetPawn();
    if (!Pawn) return;
    FVector Eye;
    FRotator View;
    Controller.GetPlayerViewPoint(Eye, View);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(StructuresPoolDoor), true, Pawn);
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * AFrontRoomsStreamedDoor::Reach, ECC_Visibility, Query)) return;
    if (auto* Door = Cast<AFrontRoomsStreamedDoor>(Hit.GetActor()))
    {
        if (Door->GetOwner() != this) return;
        const FVector Feet = Pawn->GetActorLocation() - FVector::UpVector * Pawn->GetSimpleCollisionHalfHeight();
        Door->TryLegacyUse(Feet, false);
    }
}

AFrontRoomsPoolRouteWalker::AFrontRoomsPoolRouteWalker(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    EnableAuthoredMovement();
    GetCapsuleComponent()->SetCapsuleSize(BodyRadius, BodyHalfHeight);
    FrontRoomsCamera->SetRelativeLocation(FVector(0., 0., EyeHeight - BodyHalfHeight));
    // Unity expresses the lens vertically. UE keeps the complementary angle at the camera's reference aspect.
    constexpr float CameraAspect = 16.f / 9.f;
    const float HalfVertical = FMath::DegreesToRadians(38.f);
    FrontRoomsCamera->SetAspectRatio(CameraAspect);
    FrontRoomsCamera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(HalfVertical) * CameraAspect)));
    FrontRoomsCamera->bOverrideAspectRatioAxisConstraint = true;
    FrontRoomsCamera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
    bUseControllerRotationYaw = true;
    auto* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->MaxStepHeight = static_cast<float>(Pool::StepUpMeters * Metre);
    Movement->SetWalkableFloorAngle(45.f);
}

void AFrontRoomsPoolRouteWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    FrontRoomsStructuresGallery::BindTravelInput(*Input,*this);
    FrontRoomsStructuresGalleryWalkerBody::Bind(*Input,*this);
    Input->BindAxisKey(EKeys::MouseX, this, &AFrontRoomsPoolRouteWalker::TurnRoute);
    Input->BindAxisKey(EKeys::MouseY, this, &AFrontRoomsPoolRouteWalker::LookRoute);
    for (int32 Index = Input->GetNumActionBindings() - 1; Index >= 0; --Index)
        if (Input->GetActionBinding(Index).GetActionName() == TEXT("Interact"))
            Input->RemoveActionBinding(Index);
    Input->BindKey(EKeys::RightBracket, IE_Pressed, this, &AFrontRoomsPoolRouteWalker::NextStop);
    Input->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AFrontRoomsPoolRouteWalker::PreviousStop);
    Input->BindKey(EKeys::V, IE_Pressed, this, &AFrontRoomsPoolRouteWalker::ToggleVariant);
    Input->BindAction(TEXT("Interact"), IE_Pressed, this, &AFrontRoomsPoolRouteWalker::InteractRoute);
    Input->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AFrontRoomsPoolRouteWalker::InteractRoute);
}

void AFrontRoomsPoolRouteWalker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Player = Cast<APlayerController>(GetController());
    AdvanceAuthoredMovement(DeltaSeconds, false, Player && Player->IsMoveInputIgnored(), false);
    if (const auto* Route = PlayerRoute(Player); Route && Route->CurrentPlan())
    {
        using FrontRoomsGrade::EZone;
        using FrontRoomsRoomAmbient::ESet;
        const EZone Look = FrontRoomsPoolLook::OwnLook(*Route->CurrentPlan(),
            Route->GetActorTransform().InverseTransformPosition(GetActorLocation() - FVector::UpVector * GetSimpleCollisionHalfHeight()));
        BaseLook->SetLook(Look);
        FrontRoomsRoomAmbient::Want(GetWorld(),
            Look == EZone::DisplayPool ? ESet::DisplayPool : Look == EZone::DisplayPoolDark ? ESet::DisplayPoolDark : ESet::Level0);
    }
    if (!Player || !Player->IsLocalController() || Player->IsLookInputIgnored()) return;

    const FVector2D Look(Player->GetInputAnalogKeyState(EKeys::Gamepad_RightX),
        Player->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
    if (Look.IsNearlyZero()) return;
    const double Rate = DeltaSeconds * Look.Length();
    auto View = Player->GetControlRotation();
    View.Yaw += Look.X * 160. * Rate;
    View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + Look.Y * 110. * Rate, -75., 75.);
    GetController()->SetControlRotation(View);
}

void AFrontRoomsPoolRouteWalker::TurnRoute(float Amount)
{
    AddControllerYawInput(Amount);
}

void AFrontRoomsPoolRouteWalker::LookRoute(float Amount)
{
    AddControllerPitchInput(-Amount);
}

void AFrontRoomsPoolRouteWalker::NextStop()
{
    auto* PC = Cast<APlayerController>(GetController());
    if (auto* Route = PlayerRoute(PC)) Route->ChangeStop(*PC, 1);
}

void AFrontRoomsPoolRouteWalker::PreviousStop()
{
    auto* PC = Cast<APlayerController>(GetController());
    if (auto* Route = PlayerRoute(PC)) Route->ChangeStop(*PC, -1);
}

void AFrontRoomsPoolRouteWalker::ToggleVariant()
{
    auto* PC = Cast<APlayerController>(GetController());
    if (PC && FrontRoomsStructuresGallery::NumberedTravelRequested(*PC)) return;
    if (auto* Route = PlayerRoute(PC)) Route->ChangeVariant(*PC);
}

void AFrontRoomsPoolRouteWalker::InteractRoute()
{
    auto* PC = Cast<APlayerController>(GetController());
    if (auto* Route = PlayerRoute(PC)) Route->UseDoor(*PC);
}

AFrontRoomsPoolRouteGameMode::AFrontRoomsPoolRouteGameMode()
{
    DefaultPawnClass = AFrontRoomsPoolRouteWalker::StaticClass();
}

void AFrontRoomsPoolRouteGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    for (TActorIterator<AFrontRoomsPoolRouteWorld> It(GetWorld()); It; ++It)
    {
        Route = *It;
        break;
    }
    if (!Route.IsValid())
    {
        ErrorMessage = TEXT("The standalone map has no embedded Structures pool route.");
        return;
    }
    TOptional<int32> Requested;
    if (UGameplayStatics::HasOption(Options, TEXT("PoolSeed")))
    {
        const FString Value = UGameplayStatics::ParseOption(Options, TEXT("PoolSeed"));
        int32 Seed = 0;
        if (Value.IsEmpty() || !LexTryParseString(Seed, *Value))
        {
            ErrorMessage = TEXT("PoolSeed must be a signed 32-bit integer.");
            return;
        }
        Requested = Seed;
    }
    auto* Session = UFrontRoomsPoolRouteGallerySession::For(GetWorld());
    const auto Saved = Session ? Session->Selection : TOptional<UFrontRoomsPoolRouteGallerySession::FSelection>{};
    const bool bRestore = Saved.IsSet() && !Requested.IsSet() && !UGameplayStatics::HasOption(Options, TEXT("PoolVariant"));
    if (bRestore && Saved->bUsesNativeGenerator) Requested = Saved->Seed;
    const int32 InitialVariant = bRestore ? Saved->Variant :
        UGameplayStatics::ParseOption(Options, TEXT("PoolVariant")).Equals(TEXT("B"), ESearchCase::IgnoreCase) ? 1 : 0;
    const TOptional<int32> RequiredSeed = bRestore ? TOptional<int32>(Saved->Seed) : TOptional<int32>{};
    if (!Route->PrepareNativeSeed(Requested, ErrorMessage) || !Route->BuildVariant(InitialVariant, ErrorMessage, RequiredSeed))
        UE_LOG(LogTemp, Error, TEXT("Pool route startup failed: %s"), *ErrorMessage);
}

void AFrontRoomsPoolRouteGameMode::RestartPlayer(AController* NewPlayer)
{
    if (NewPlayer && Route.IsValid() && Route->CurrentPlan())
    {
        const auto Spawn = Route->FocusTransform();
        RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0., Spawn.Rotator().Yaw, 0.), Spawn.GetLocation()));
        if (auto* Walker=Cast<AFrontRoomsPoolRouteWalker>(NewPlayer->GetPawn()))
            FrontRoomsStructuresGalleryWalkerBody::Restore(*Walker);
        if (auto* PC = Cast<APlayerController>(NewPlayer))
        {
            if (APlayerCameraManager* View = PC->PlayerCameraManager)
            {
                View->ViewPitchMin = -75.f;
                View->ViewPitchMax = 75.f;
            }
            PC->SetControlRotation(Spawn.Rotator());
            PC->ClientMessage(TEXT("Structures pool route   [ / ] stops   V variant   E door"));
        }
    }
}
