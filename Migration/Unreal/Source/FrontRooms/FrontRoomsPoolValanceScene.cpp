#include "FrontRoomsPoolValanceScene.h"

#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsTracedLight.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "../../../UnrealCore/FrontRoomsMapArch.hpp"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolValanceScene
{
    namespace
    {
        using FrontRoomsPoolRoute::FPlan;
        using FrontRoomsPoolRoute::FRoom;
        using FrontRoomsPoolRoute::ToWorld;
        using frontrooms::migration::EdgeKind;
        using frontrooms::migration::ModuleLamp;
        namespace Lamps = frontrooms::migration::lamps;
        namespace Pool = frontrooms::migration::pool;

        constexpr float Clearance = .10f;
        constexpr float Inset = .30f;
        constexpr float Foot = .78f;
        constexpr float Metre = 100.f;
        constexpr float LightRadius = 16.f * Metre;
        const FLinearColor LightColor(.86f, .96f, 1.f);
        const FLinearColor HousingColor(.93f, .94f, .93f);
        const FLinearColor StripColor(1.10f, 1.18f, 1.20f);
        constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        constexpr TCHAR HousingName[] = TEXT("M_RoutePoolValanceHousing");
        constexpr TCHAR StripName[] = TEXT("M_RoutePoolValanceStrip");

        TOptional<FVector2f> OpeningSpanAt(const FPlan& Source, FIntPoint A, FIntPoint B, float Height)
        {
            if (B.X < A.X || B.Y < A.Y) Swap(A, B);
            if (A == Source.FrontCell && B == Source.ExitCell)
                return FVector2f(1.5f - .59f, 1.5f + .59f);

            const auto* Edge = Source.FindEdge(A, B);
            if (!Edge) return {};
            const auto* CellA = Source.FindCell(A);
            const auto* CellB = Source.FindCell(B);
            const auto* RoomA = CellA ? Source.FindRoom(CellA->Room) : nullptr;
            const auto* RoomB = CellB ? Source.FindRoom(CellB->Room) : nullptr;
            const float BaseA = RoomA ? RoomA->BaseY : 0.f;
            const float BaseB = RoomB ? RoomB->BaseY : 0.f;
            if (Edge->Kind == EdgeKind::Wall)
            {
                if (Edge->Style == Pool::EdgeStyle::ClearGlass && Height < FMath::Max(BaseA, BaseB) + 2.7f)
                    return FVector2f(.2f, Pool::CellMeters - .2f);
                return {};
            }
            if (Edge->Kind != EdgeKind::Arch && Edge->Kind != EdgeKind::Door) return {};
            if (Edge->Kind == EdgeKind::Door)
            {
                if (Height < 2.1f) return FVector2f(.2f, Pool::CellMeters - .2f);
                return {};
            }

            const auto Opening = frontrooms::migration::MapArchOpening(Source.Seed, {A.X, A.Y}, {B.X, B.Y}, Edge->Width);
            const float Half = Opening.width * .5f;
            const float Ceiling = FMath::Min(RoomA ? RoomA->CeilingY : 99.f, RoomB ? RoomB->CeilingY : 99.f);
            const float Base = FMath::Min(BaseA, BaseB);
            const float Floor = FMath::Max(CellA ? CellA->Terrain.floorY : 0.f, CellB ? CellB->Terrain.floorY : 0.f);
            const bool bRound = Edge->Style == Pool::EdgeStyle::RoundArch;
            float Top;
            if (bRound)
            {
                const float Crown = Edge->Crown > 0.f || Base < -.01f ? Edge->Crown : Base + 2.3f;
                Top = FMath::Min(FMath::Max(FMath::Min(Crown, Ceiling - .3f), Floor + Half + 1.2f), Ceiling - .05f);
            }
            else
            {
                Top = Base + FMath::Min(2.2f, Ceiling - Base - .2f);
                if (Top < Floor + 2.f) Top = FMath::Min(Floor + 2.f, Ceiling - .05f);
            }
            if (Height >= Top) return {};
            const float Rise = Height - (Top - Half);
            const float Span = bRound && Rise > 0.f ? FMath::Sqrt(FMath::Max(0.f, Half * Half - Rise * Rise)) : Half;
            return FVector2f(Opening.center - Span, Opening.center + Span);
        }

        bool Fit(TConstArrayView<FVector2f> Openings, float Intended, float Run, float& Center, float& Length)
        {
            Center = Intended;
            Length = 0.f;
            for (const float Size : {2.4f, 1.8f, 1.2f})
            {
                const float Half = Size * .5f;
                const float Min = FMath::Max(Intended - 3.f + Half, Half + Inset);
                const float Max = FMath::Min(Intended + 3.f - Half, Run - Half - Inset);
                const auto Free = [&](float Site)
                {
                    if (Site < Min - 1.e-4f || Site > Max + 1.e-4f) return false;
                    return !Openings.ContainsByPredicate([&](FVector2f Opening)
                    {
                        return Site + Half + Clearance > Opening.X && Site - Half - Clearance < Opening.Y;
                    });
                };
                if (Free(Intended))
                {
                    Length = Size;
                    return true;
                }
                float Best = TNumericLimits<float>::Max();
                for (const FVector2f Opening : Openings)
                    for (const float Candidate : {Opening.X - Clearance - Half, Opening.Y + Clearance + Half})
                        if (Free(Candidate) && FMath::Abs(Candidate - Intended) < FMath::Abs(Best - Intended))
                            Best = Candidate;
                if (Best < TNumericLimits<float>::Max())
                {
                    Center = Best;
                    Length = Size;
                    return true;
                }
            }
            return false;
        }

        FIntPoint CellAt(const FRoom& Room, float X, float Z)
        {
            return Room.Origin + FIntPoint(
                FMath::Clamp(static_cast<int32>(X / Pool::CellMeters), 0, Room.Width - 1),
                FMath::Clamp(static_cast<int32>(Z / Pool::CellMeters), 0, Room.Depth - 1));
        }

        FIntPoint ChunkOf(FIntPoint Cell)
        {
            constexpr int32 Width = frontrooms::migration::MapConstants::ChunkCells;
            return FIntPoint(FMath::FloorToInt(Cell.X / static_cast<double>(Width)),
                FMath::FloorToInt(Cell.Y / static_cast<double>(Width)));
        }

        UMaterialInterface* LoadMaterial(const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), MaterialFolder, Name, Name);
            return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        template <typename T>
        T* MakePart(USceneComponent& Root, const FVector& Position)
        {
            AActor& Owner = *Root.GetOwner();
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Root);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetRelativeLocation(Position);
            return Part;
        }

        UStaticMeshComponent* MakeBox(USceneComponent& Root, UStaticMesh& Mesh, UMaterialInterface& Material,
            const FVector& Position, const FVector& Size)
        {
            auto* Part = MakePart<UStaticMeshComponent>(Root, Position);
            Part->SetStaticMesh(&Mesh);
            Part->SetMaterial(0, &Material);
            Part->SetRelativeScale3D(Size / Metre);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetAffectDistanceFieldLighting(false);
            Part->RegisterComponent();
            return Part;
        }

        USpotLightComponent* MakeSpot(USceneComponent& Root, const FVector& Position, const FVector& Direction,
            float Outer, float Inner, float Range, const FBox& Lens = FBox(ForceInit))
        {
            auto* Light = MakePart<UFrontRoomsPanelLightComponent>(Root, Position);
            Light->SetRelativeRotation(Direction.Rotation());
            Light->SetOuterConeAngle(Outer * .5f);
            Light->SetInnerConeAngle(Inner * .5f);
            Light->SetAttenuationRadius(Range * Metre);
            Light->SetLightColor(LightColor, false);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetUseInverseSquaredFalloff(true);
            Light->SetCastShadows(false);
            Light->SetIndirectLightingIntensity(0.f);
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->SetVisibility(false);
            Light->SetLens(Lens);
            Light->RegisterComponent();
            return Light;
        }

        void Destroy(USceneComponent* Part)
        {
            if (!Part) return;
            if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }

        Lamps::State Roll(int32 Seed, FIntPoint Cell, int32 Salt, int32 Tier, ModuleLamp Lamp)
        {
            const int32 SaltedX = std::bit_cast<int32>(static_cast<uint32>(Cell.X) * 8u + static_cast<uint32>(Salt));
            return Lamps::Roll(Seed, {SaltedX, Cell.Y}, Tier, Lamp);
        }

        void TickSpot(USpotLightComponent* Light, Lamps::State& Drive, float DeltaSeconds, bool bReduceFlashing,
            float SourcePower, const TOptional<FVector>& Listener, bool bTraced)
        {
            const float Level = Lamps::Advance(Drive, DeltaSeconds, bReduceFlashing);
            if (!Light) return;
            const float Distance = Listener.IsSet() ? static_cast<float>(FVector::Dist2D(Light->GetComponentLocation(), Listener.GetValue())) : 0.f;
            const float Fade = FMath::Clamp((LightRadius - FrontRoomsPanelLight::FadeDistance(Distance, bTraced)) / 300.f, 0.f, 1.f);
            const bool bOn = SourcePower * Fade > 0.f && Level > .01f;
            Light->SetIntensity(bOn ? FrontRoomsPhotometry::CandelaPerUnityIntensity * SourcePower * Level * Fade : 0.f);
            Light->SetVisibility(bOn);
        }
    }

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Source)
    {
        TArray<FPlacement> Out;
        for (const auto& Room : Source.Rooms)
        {
            if (Room.LampKit != Pool::LampKit::Valance || Room.Width <= 0 || Room.Depth <= 0) continue;
            const float Width = Room.Width * Pool::CellMeters;
            const float Depth = Room.Depth * Pool::CellMeters;
            const bool bAlongX = Width >= Depth;
            const int32 Cells = bAlongX ? Room.Width : Room.Depth;
            const float Run = Cells * Pool::CellMeters;
            const auto OwnerChunk = ChunkOf(Room.Origin);

            for (int32 Wall = 0; Wall < 2; ++Wall)
            {
                TArray<FVector2f> Openings;
                for (int32 Index = 0; Index < Cells; ++Index)
                {
                    const auto Inside = Room.Origin + (bAlongX ?
                        FIntPoint(Index, Wall == 0 ? 0 : Room.Depth - 1) :
                        FIntPoint(Wall == 0 ? 0 : Room.Width - 1, Index));
                    const auto Outside = Inside + (bAlongX ? FIntPoint(0, Wall == 0 ? -1 : 1) :
                        FIntPoint(Wall == 0 ? -1 : 1, 0));
                    if (const auto Span = OpeningSpanAt(Source, Inside, Outside, Room.CeilingY - Foot))
                    {
                        const float Offset = Index * Pool::CellMeters;
                        Openings.Add(Span.GetValue() + FVector2f(Offset, Offset));
                    }
                }

                for (float Intended = 3.f; Intended < Run; Intended += 6.f)
                {
                    auto& Placement = Out.AddDefaulted_GetRef();
                    Placement.RoomIndex = Room.Index;
                    Placement.Wall = Wall;
                    Placement.bAlongX = bAlongX;
                    Placement.Intended = Intended;
                    Placement.bHung = Fit(Openings, Intended, Run, Placement.Fitted, Placement.Length);
                    const float X = bAlongX ? Placement.Fitted : (Wall == 0 ? Inset : Width - Inset);
                    const float Z = bAlongX ? (Wall == 0 ? Inset : Depth - Inset) : Placement.Fitted;
                    const FIntPoint IntendedCell = CellAt(Room, bAlongX ? Intended : X, bAlongX ? Z : Intended);
                    Placement.LampCell = IntendedCell == Source.FrontCell ? IntendedCell : CellAt(Room, X, Z);
                    if (const auto* Cell = Source.FindCell(Placement.LampCell);
                        Cell && ChunkOf(Placement.LampCell) == OwnerChunk) Placement.Lamp = Cell->Lamp;
                    Placement.Center = ToWorld(FVector(Room.Origin.X * Pool::CellMeters + X, Room.CeilingY - .72f,
                        Room.Origin.Y * Pool::CellMeters + Z));
                    Placement.Size = ToWorld(FVector(bAlongX ? Placement.Length : .12f, .12f,
                        bAlongX ? .12f : Placement.Length));
                }
            }
        }
        return Out;
    }

    FState::~FState()
    {
        Reset();
    }

    bool FState::Build(USceneComponent& RouteRoot, const FrontRoomsPoolRoute::FPlan& Source, int32 Tier)
    {
        Reset();
        if (!RouteRoot.IsRegistered() || !RouteRoot.GetOwner()) return false;

        const auto Planned = Plan(Source);
        if (!Planned.ContainsByPredicate([](const FPlacement& Entry) { return Entry.bHung && Entry.Lamp != ModuleLamp::Off; }))
            return true;
        auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        auto* Housing = LoadMaterial(HousingName);
        auto* Strip = LoadMaterial(StripName);
        if (!Cube || !Housing || !Strip) return false;

        for (const auto& Entry : Planned)
        {
            if (!Entry.bHung || Entry.Lamp == ModuleLamp::Off) continue;
            auto& Fixture = Fixtures.AddDefaulted_GetRef();
            Fixture.Placement = Entry;
            Fixture.Housing = MakeBox(RouteRoot, *Cube, *Housing, Entry.Center, Entry.Size);
            const auto StripSize = FVector(Entry.Size.X * .96, Entry.Size.Y * .96, 1.);
            Fixture.Strip = MakeBox(RouteRoot, *Cube, *Strip, Entry.Center + FVector::UpVector * 6.5, StripSize);
            Fixture.UpDrive = Roll(Source.Seed, Entry.LampCell, 1 + Entry.Wall, Tier, Entry.Lamp);
            Fixture.BounceDrive = Roll(Source.Seed, Entry.LampCell, 3 + Entry.Wall, Tier, Entry.Lamp);
            Fixture.Up = MakeSpot(RouteRoot, Entry.Center + FVector::UpVector * 10., FVector::UpVector, 150.f, 100.f, 3.6f,
                FBox::BuildAABB(Entry.Center + FVector::UpVector * 6.5, StripSize * .5));
            Fixture.Bounce = MakeSpot(RouteRoot, Entry.Center + FVector::DownVector * 10., FVector::DownVector, 170.f, 130.f, 4.2f);
        }
        Tick(0.f);
        return true;
    }

    void FState::Tick(float DeltaSeconds, TOptional<FVector> Listener)
    {
        const bool bReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (auto& Fixture : Fixtures)
        {
            TickSpot(Fixture.Up.Get(), Fixture.UpDrive, DeltaSeconds, bReduceFlashing, 3.06f, Listener, bTraced);
            // The spot below stands in for what the ceiling throws back.
            TickSpot(Fixture.Bounce.Get(), Fixture.BounceDrive, DeltaSeconds, bReduceFlashing, bTraced ? 0.f : 1.63f, Listener, bTraced);
        }
    }

    void FState::Reset()
    {
        for (auto& Fixture : Fixtures)
        {
            Destroy(Fixture.Housing.Get());
            Destroy(Fixture.Strip.Get());
            Destroy(Fixture.Up.Get());
            Destroy(Fixture.Bounce.Get());
        }
        Fixtures.Reset();
    }

#if WITH_EDITOR
    namespace
    {
        template <typename T>
        T* Expression(UMaterial& Material)
        {
            auto* Node = NewObject<T>(&Material);
            Node->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Node);
            return Node;
        }

        bool SaveMaterial(const TCHAR* Name, const FLinearColor& Color, bool bUnlit)
        {
            const FString PackageName = FString(MaterialFolder) + Name;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(LoadMaterial(Name));
            if (Material) return true;
            Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone);
            Material->SetShadingModel(bUnlit ? MSM_Unlit : MSM_DefaultLit);
            auto* ColorNode = Expression<UMaterialExpressionConstant3Vector>(*Material);
            ColorNode->Constant = Color;
            auto* Editor = Material->GetEditorOnlyData();
            if (bUnlit)
            {
                // Unity's pool Glow creates a URP Unlit base color; its generic _EmissionColor write is unused.
                Editor->EmissiveColor.Connect(0, ColorNode);
            }
            else
            {
                auto* Roughness = Expression<UMaterialExpressionConstant>(*Material);
                Roughness->R = .65f;
                Editor->BaseColor.Connect(0, ColorNode);
                Editor->Roughness.Connect(0, Roughness);
            }
            Material->PostEditChange();
            FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Path = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, Material, *Path, Args);
        }
    }

    bool GenerateMaterials()
    {
        return SaveMaterial(HousingName, HousingColor, false) && SaveMaterial(StripName, StripColor, true);
    }
#endif
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolValancePlanTest, "FrontRooms.Structures.PoolValancePlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolValancePlanTest::RunTest(const FString&)
{
    namespace Scene = FrontRoomsPoolValanceScene;
    using namespace FrontRoomsPoolRoute;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::ModuleLamp;
    namespace Pool = frontrooms::migration::pool;

    FPlan Source;
    Source.Seed = 20261001;
    Source.FrontCell = {3, 0};
    Source.ExitCell = {3, 1};
    auto& Room = Source.Rooms.AddDefaulted_GetRef();
    Room.Index = 0;
    Room.Width = 4;
    Room.Depth = 1;
    Room.CeilingY = 2.9f;
    Room.LampKit = Pool::LampKit::Valance;
    auto& N = Source.Cells.AddDefaulted_GetRef();
    N.Coord = Source.FrontCell;
    N.Room = 0;
    N.Lamp = ModuleLamp::Steady;
    auto& Glass = Source.Edges.AddDefaulted_GetRef();
    Glass.A = {0, -1};
    Glass.B = {0, 0};
    Glass.Kind = EdgeKind::Wall;
    Glass.Style = Pool::EdgeStyle::ClearGlass;

    const auto Lamps = Scene::Plan(Source);
    if (!TestEqual(TEXT("Two 6m bays along each long wall"), Lamps.Num(), 4)) return false;
    TestTrue(TEXT("The south valance slides past the glass pane by ten centimetres"), Lamps[0].bHung &&
        FMath::IsNearlyEqual(Lamps[0].Fitted, 4.1f, .0001f) && FMath::IsNearlyEqual(Lamps[0].Length, 2.4f));
    TestTrue(TEXT("The north valance slides west of the EXIT door and keeps the intended cell's steady lamp"),
        Lamps[3].bHung && FMath::IsNearlyEqual(Lamps[3].Fitted, 8.61f, .0001f) &&
        Lamps[3].LampCell == Source.FrontCell && Lamps[3].Lamp == ModuleLamp::Steady);
    TestTrue(TEXT("Its housing preserves the source axes and ceiling offset"),
        Lamps[3].Center.Equals(FVector(270., 861., 218.), .01) && Lamps[3].Size.Equals(FVector(12., 240., 12.), .01));

    FPlan Negative;
    Negative.Rooms.Add(Room);
    Negative.Rooms[0].Origin = {-9, 10};
    auto& OtherChunk = Negative.Cells.AddDefaulted_GetRef();
    OtherChunk.Coord = {-8, 10};
    OtherChunk.Room = 0;
    OtherChunk.Lamp = ModuleLamp::Off;
    const auto NegativeLamps = Scene::Plan(Negative);
    if (!TestEqual(TEXT("A negative origin preserves both pairs of bays"), NegativeLamps.Num(), 4)) return false;
    TestTrue(TEXT("A lamp in another chunk uses Auto even if that cell is Off"),
        NegativeLamps[0].LampCell == OtherChunk.Coord && NegativeLamps[0].Lamp == ModuleLamp::Auto);
    return true;
}
#endif
