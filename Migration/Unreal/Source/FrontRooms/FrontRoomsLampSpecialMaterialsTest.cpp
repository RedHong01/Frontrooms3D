#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsSquareLamps.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampSpecialMaterialsTest, "FrontRooms.Air.LampSpecialMaterials",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampSpecialMaterialsTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsLampSpecialMaterials;
    using namespace FrontRoomsProceduralLighting;
    using namespace frontrooms::migration;
    TestEqual(TEXT("Pendant's authored peak gain"), GlowWeight(EPart::PendantGlow, FVector2D(.5, .5)), .42f, .00001f);
    TestEqual(TEXT("Wall box peaks at source v=.30 after FBX UV inversion"),
        GlowWeight(EPart::WallBoxGlow, FVector2D(.5, .70)), .30f, .00001f);
    TestEqual(TEXT("UV boundary fades completely"), GlowWeight(EPart::WallBoxGlow, FVector2D(0., .70)), 0.f);
    TestTrue(TEXT("Wall box material tint is not applied twice to per-fixture RGB"),
        RelativeGlowDrive(EPart::WallBoxGlow, FLinearColor(1.5f, 1.62f, 1.68f)).Equals(FLinearColor::White));

    for (const auto Part : {EPart::PendantGlow, EPart::WallBoxGlow, EPart::TrofferSoil, EPart::SquareSoil})
    {
        auto* Mesh = LoadMesh(Part);
        auto* Material = LoadMaterial(Part);
        if (!TestTrue(TEXT("The native lamp material and actual imported mesh both exist"), Mesh && Material)) return false;
        const int32 Slot = FindSlot(*Mesh, Part);
        TestTrue(TEXT("The original named FBX slot keeps the bound material"), Slot != INDEX_NONE && Mesh->GetMaterial(Slot) == Material);
        const auto Expected = Part == EPart::TrofferSoil || Part == EPart::SquareSoil ? BLEND_Modulate : BLEND_Additive;
        TestEqual(TEXT("The native material uses the authored compositing operation"), Material->GetBlendMode(), Expected);
    }

    MapGenerator Generator(2554);
    TOptional<GridCoord> TestChunk;
    FIntPoint PendantCell = FIntPoint::ZeroValue;
    FIntPoint TrofferCell = FIntPoint::ZeroValue;
    for (int32 Y = -12; Y <= 12 && !TestChunk; ++Y)
        for (int32 X = -12; X <= 12 && !TestChunk; ++X)
        {
            const GridCoord Coord{X, Y};
            TOptional<FIntPoint> Office;
            TOptional<FIntPoint> Other;
            for (int32 DY = 0; DY < MapConstants::ChunkCells; ++DY)
                for (int32 DX = 0; DX < MapConstants::ChunkCells; ++DX)
                {
                    const ZoneInfo Zone = Generator.ZoneOf(MapGenerator::Cell(Coord, DX, DY));
                    if (Zone.height != ZoneHeight::Standard) continue;
                    if (Zone.theme == ZoneTheme::Office)
                        Office = FIntPoint(DX, DY);
                    else
                        Other = FIntPoint(DX, DY);
                }
            if (Office && Other)
            {
                TestChunk = Coord;
                PendantCell = *Office;
                TrofferCell = *Other;
            }
        }
    if (!TestTrue(TEXT("Locate a real seed's Office and non-Office fixtures"), TestChunk.IsSet())) return false;
    auto Chunk = Generator.Generate(*TestChunk);
    Chunk.lamp.fill(ModuleLamp::Off);
    Chunk.height.fill(ZoneHeight::Standard);
    Chunk.lamp[LocalIndex(PendantCell.X, PendantCell.Y)] = ModuleLamp::Steady;
    Chunk.lamp[LocalIndex(TrofferCell.X, TrofferCell.Y)] = ModuleLamp::Steady;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Lamp optics fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Lamp optics fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FChunk Built;
    ON_SCOPE_EXIT { DestroyChunk(*Owner, Built); };
    TOptional<FrontRoomsSquareLamps::FForTest> Lamps(InPlace, true);
    BuildChunk(*Owner, *Root, Chunk, Generator, Built);
    auto* Pendant = Built.Fixtures.FindByPredicate([](const FFixture& Fixture) { return Fixture.ModelKind == EModelKind::Pendant; });
    if (!TestTrue(TEXT("Normal Office placement builds the imported ceiling glow"), Pendant && Pendant->Glow.IsValid()))
        return false;
    auto* Glow = Pendant->Glow.Get();
    TestTrue(TEXT("The Office uses the original additive glow mesh"), Glow->GetStaticMesh() == LoadMesh(EPart::PendantGlow));
    TestEqual(TEXT("The Office glow precedes standard transparent effects"), Glow->TranslucencySortPriority, int16(-10));
    Pendant->State.level = .50f;
    FChunk* Chunks[] = {&Built};
    FrontRoomsProceduralAir::FState Air;
    ON_SCOPE_EXIT { Air.Reset(*Owner); };
    const auto LampPosition = Pendant->RelativeLightLocation;
    RefreshNearLights(*Owner, *Root, LampPosition, MakeArrayView(Chunks), Air);
    const auto AuthoredDrive = RelativeGlowDrive(EPart::PendantGlow,
        FrontRoomsLampLens::LinearPropertyBlockEmission(Pendant->LensPeak * .50f));
    const int32 Start = Pendant->GlowInstance * 3;
    const auto& Channels = Glow->PerInstanceSMCustomData;
    TestTrue(TEXT("The Office glow follows the absolute RGB that drives the lens"),
        Channels.IsValidIndex(Start + 2) && FMath::IsNearlyEqual(Channels[Start], AuthoredDrive.R) &&
        FMath::IsNearlyEqual(Channels[Start + 1], AuthoredDrive.G) && FMath::IsNearlyEqual(Channels[Start + 2], AuthoredDrive.B));

    // The other lamp is a square pair with two stains, then the long troffer with one.
    constexpr double Cell = MapConstants::CellSizeMeters * 100.;
    const GridCoord At = MapGenerator::Cell(*TestChunk, TrofferCell.X, TrofferCell.Y);
    const FVector Middle((At.y + .5) * Cell, (At.x + .5) * Cell, MapConstants::CeilingMeters(ZoneHeight::Standard) * 100.);
    for (const bool bSquare : {true, false})
    {
        if (!bSquare)
        {
            Lamps.Reset();
            Lamps.Emplace(false);
            BuildChunk(*Owner, *Root, Chunk, Generator, Built);
        }
        const auto Part = bSquare ? EPart::SquareSoil : EPart::TrofferSoil;
        const auto* SoilMesh = LoadMesh(Part);
        UInstancedStaticMeshComponent* SoilPart = nullptr;
        for (const auto& Component : Built.Models)
            if (Component.IsValid() && Component->GetStaticMesh() == SoilMesh) SoilPart = Component.Get();
        if (!TestNotNull(TEXT("The standard troffer builds its actual standalone soil mesh"), SoilPart)) return false;
        int32 StartCull, EndCull;
        SoilPart->GetCullDistances(StartCull, EndCull);
        const TArray<double> Norths = bSquare ? TArray<double>{-60., 60.} : TArray<double>{30.};
        TestEqual(TEXT("Every lens has one stain"), SoilPart->GetInstanceCount(), Norths.Num());
        for (int32 Index = 0; Index < SoilPart->GetInstanceCount(); ++Index)
        {
            FTransform Transform;
            TestTrue(TEXT("Soil sits on the ceiling plane over its lens and follows the source 12m cull"),
                SoilPart->GetInstanceTransform(Index, Transform) && Norths.IsValidIndex(Index) &&
                Transform.GetLocation().Equals(Middle + FVector(Norths[Index], 0., 0.), .01) && EndCull == TrofferSoilCullCm);
        }
    }
    return true;
}

#endif