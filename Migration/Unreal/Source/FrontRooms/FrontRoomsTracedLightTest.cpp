#include "FrontRoomsTracedLight.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhotometry.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsSquareLamps.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"

#include "Algo/Count.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/TextureLightProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTracedLamps, "FrontRooms.Lighting.TracedLamps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTracedLamps::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    using namespace FrontRoomsProceduralLighting;
    if (!FrontRoomsTracedLight::IsLive())
    {
        AddInfo(TEXT("This machine does not trace light, so its lamps stay painted."));
        return true;
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Lamp test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    const auto Check = [&](bool bSquare)
    {
        const FrontRoomsSquareLamps::FForTest Lamps(bSquare);
        MapGenerator Generator(2554);
        ChunkSnapshot Snapshot = Generator.Generate(GridCoord{0, 0});
        Snapshot.lamp.fill(ModuleLamp::Steady);
        Snapshot.height.fill(ZoneHeight::Standard);
        FChunk Chunk;
        FrontRoomsProceduralAir::FState Air;
        FDirectState Direct;
        ON_SCOPE_EXIT
        {
            Air.Reset(*Owner);
            DestroyChunk(*Owner, Chunk);
        };
        BuildChunk(*Owner, *Root, Snapshot, Generator, Chunk);
        if (!TestTrue(TEXT("The chunk has lamps"), Chunk.Fixtures.Num() > 1)) return false;
        for (FFixture& Fixture : Chunk.Fixtures) Fixture.State.level = 1.f;

        FChunk* Chunks[] = {&Chunk};
        const auto Update = [&](FVector Focus)
        {
            RefreshNearLights(*Owner, *Root, Focus, MakeArrayView(Chunks), Air);
            UpdateDirectLights(*Owner, *Root, Focus, MakeArrayView(Chunks), Air, Direct, {}, 1.f);
        };
        const auto Count = [&](auto Is) { return int32(Algo::CountIf(Chunk.Fixtures, Is)); };
        const auto IsTraced = [](const FFixture& Fixture)
        {
            const auto* Spot = Fixture.Light.Get();
            if (!Fixture.Area.IsValid() || !Spot || Fixture.SoftFill.IsValid() || Fixture.NorthArea.IsValid() != Fixture.IsPair()) return false;
            // Straight down, both forms of the lamp have the same candela. A pair's lenses fall faster, so together they start higher.
            const float Candela = *Fixture.LogicalPower / FrontRoomsPhotometry::SpotSolidAngle(Spot->OuterConeAngle) *
                (Fixture.IsPair() ? .5f * FrontRoomsSquareLamps::TracedGain : 1.f);
            if (Spot->Intensity != 0.f || Spot->OuterConeAngle != FrontRoomsSquareLamps::OuterDegrees || Candela <= 0.f) return false;
            for (const auto* Area : {Fixture.Area.Get(), Fixture.NorthArea.Get()})
            {
                if (!Area) continue;
                const bool bSize = Fixture.IsPair() ? FMath::IsNearlyEqual(Area->SourceWidth, 51.f, .1f) && FMath::IsNearlyEqual(Area->SourceHeight, 52.4f, .1f)
                    : Area->SourceWidth > 20.f && Area->SourceHeight > 20.f;
                if (!FMath::IsNearlyEqual(Area->Intensity / UE_HALF_PI, Candela, .001f) || !Area->CastShadows || !Area->bAllowMegaLights ||
                    Area->LightFunctionMaterial || !Area->IESTexture || !bSize) return false;
            }
            if (!Fixture.IsPair()) return true;
            const FVector Apart = Fixture.NorthArea->GetRelativeLocation() - Fixture.Area->GetRelativeLocation();
            const FVector Middle = (Fixture.NorthArea->GetRelativeLocation() + Fixture.Area->GetRelativeLocation()) * .5;
            return Apart.Equals(FVector(120., 0., 0.), .05) && FVector::Dist2D(Middle, Fixture.RelativeLightLocation) < .05;
        };
        const auto IsPainted = [](const FFixture& Fixture)
        {
            const auto* Spot = Fixture.Light.Get();
            return Spot && Spot->Intensity > 0.f && !Fixture.Area.IsValid() && !Fixture.NorthArea.IsValid();
        };

        constexpr double Edge = MapConstants::CellSizeMeters * MapConstants::ChunkCells * 100.;
        const FVector Middle(Edge * .5, Edge * .5, 162.);
        Update(Middle);
        TestTrue(TEXT("The chunk hangs the lamp under test"), Count([](const FFixture& Fixture) { return Fixture.IsPair(); }) > 0 == bSquare);
        TestEqual(TEXT("Each lens is one shadowed light of its size"), Count(IsTraced), Chunk.Fixtures.Num());
        TestEqual(TEXT("Lens and light agree"), Chunk.CheckEmissionSynchronization().Mismatches, 0);

        Update(Middle + FVector(Edge * .5 + 1500., 0., 0.));
        TestTrue(TEXT("Lamps stay lit past the painted reach"), Count(IsTraced) > 0);
        Update(Middle + FVector(Edge * .5 + 3300., 0., 0.));
        TestEqual(TEXT("Lamps out of reach hold no light"), Count([](const FFixture& Fixture)
            { return Fixture.Area.IsValid() || Fixture.NorthArea.IsValid() || Fixture.Light.IsValid(); }), 0);

        {
            const FrontRoomsTracedLight::FPaintedForTest Painted;
            Update(Middle);
            TestTrue(TEXT("Without tracing the same lamps are the source's spots"),
                Count(IsPainted) > 0 && Count([](const FFixture& Fixture) { return Fixture.Area.IsValid() || Fixture.NorthArea.IsValid(); }) == 0);
        }
        Update(Middle);
        TestEqual(TEXT("Tracing takes the lamps back"), Count(IsTraced), Chunk.Fixtures.Num());

        const auto* Lamp = Chunk.Fixtures.FindByPredicate([bSquare](const FFixture& Fixture) { return Fixture.IsPair() == bSquare; });
        const auto* Beam = Lamp ? Cast<UTextureLightProfile>(Lamp->Area->IESTexture) : nullptr;
        const FTexturePlatformData* Data = Beam ? Beam->GetPlatformData() : nullptr;
        if (Data && Data->Mips.Num() == 1 && Data->Mips[0].BulkData.IsBulkDataLoaded())
        {
            const auto& Bulk = Data->Mips[0].BulkData;
            const auto* Profile = static_cast<const FFloat16*>(Bulk.LockReadOnly());
            const auto Lit = [&](float Degrees)
            {
                const float Cosine = FMath::Cos(FMath::DegreesToRadians(Degrees));
                return float(Profile[FMath::FloorToInt32(Degrees / 180.f * Data->SizeX)]) * FMath::Max(Cosine, 0.f);
            };
            if (bSquare)
                TestTrue(TEXT("A square lens falls from the middle to the ceiling"),
                    FMath::IsNearlyEqual(Lit(5.f), .994f, .02f) && FMath::IsNearlyEqual(Lit(45.f), .595f, .02f) &&
                    FMath::IsNearlyEqual(Lit(59.f), .370f, .02f) && FMath::IsNearlyEqual(Lit(82.f), .052f, .01f) && Lit(100.f) == 0.f && Lit(170.f) == 0.f);
            else
                TestTrue(TEXT("The beam is full to 48 degrees, about half at 59 and dark past 81"),
                    FMath::IsNearlyEqual(Lit(5.f), 1.f, .02f) && FMath::IsNearlyEqual(Lit(45.f), 1.f, .02f) &&
                    FMath::IsNearlyEqual(Lit(59.f), .487f, .03f) && Lit(82.f) == 0.f && Lit(170.f) == 0.f);
            Bulk.Unlock();
        }
        return true;
    };
    return Check(true) && Check(false);
}

#endif
