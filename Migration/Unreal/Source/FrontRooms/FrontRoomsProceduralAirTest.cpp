#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "Misc/ScopeExit.h"
#include "Engine/Texture2D.h"
#include "RenderingThread.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsProceduralOpening.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/SpotLightComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOccupiedAirTest, "FrontRooms.Air.OccupiedCells",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOccupiedAirTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsProceduralAir;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Air test world"), World)) return false;
    auto* Owner = World->SpawnActor<AActor>();
    auto* OriginalFog = World->SpawnActor<AExponentialHeightFog>();
    if (!TestNotNull(TEXT("Map owner"), Owner) || !TestNotNull(TEXT("Original scene fog"), OriginalFog))
    {
        World->DestroyWorld(false);
        return false;
    }
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Owner->AddInstanceComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(-830, 520, 50));
    auto* Existing = OriginalFog->GetComponent();
    Existing->SetFogDensity(.07f);
    Existing->SetVolumetricFog(false);

    const EQuality Previous = GetQuality();
    FState Air;
    const FCell Cells[] = {
        { FIntPoint(-2, 1), 240.f }, { FIntPoint(-1, 1), 540.f }, { FIntPoint(40, 1), 290.f }
    };
    const FVector Focus = Root->GetComponentTransform().TransformPosition(FVector(450, -450, 100));
    SetQuality(EQuality::Low, false);
    const EQuality Low = Air.Refresh(*Owner, *Root, Focus, Cells);
    TestTrue(TEXT("Low uses the analytic scene path"), Low == EQuality::Low);
    TestEqual(TEXT("Only nearby occupied map cells own fog"), Air.GetReport().MapCells, 2);
    TestEqual(TEXT("Tall cell has two bounded bands"), Air.GetReport().LocalVolumes, 3);
    TestTrue(TEXT("No phantom third neighbouring cell is filled"), !Air.Contains(FIntPoint(0, 1)) && !Air.Contains(FIntPoint(40, 1)));
    TestEqual(TEXT("Source scattering density is unchanged"), Air.GetReport().ScatteringPerMetre, .003f);
    TInlineComponentArray<ULocalFogVolumeComponent*> Volumes(Owner);
    TestTrue(TEXT("Registered Unreal render components correspond to every band"), Volumes.Num() == 3 && Volumes.ContainsByPredicate(
        [](const ULocalFogVolumeComponent* Fog)
        {
            return Fog->IsRegistered() && Fog->GetRelativeLocation().Equals(FVector(450, -450, 120), .01) &&
                FMath::IsNearlyEqual(Fog->RadialFogExtinction * Fog->FogAlbedo.R, .003f, .000001f);
        }));

    SetQuality(EQuality::High, false);
    TestTrue(TEXT("Changes are detected without moving the camera"), Air.NeedsRefresh());
    TestTrue(TEXT("High respects a separately authored non-volumetric scene setup"),
        Air.Refresh(*Owner, *Root, Focus, Cells) == EQuality::Low &&
        !Existing->bEnableVolumetricFog && FMath::IsNearlyEqual(Existing->FogDensity, .07f));

    SetQuality(EQuality::Off, false);
    Air.Refresh(*Owner, *Root, Focus, Cells);
    TestTrue(TEXT("Off removes its volumes immediately and leaves the existing fog"),
        Air.GetReport().LocalVolumes == 0 && !Air.Contains(FIntPoint(-2, 1)) &&
        Existing->IsRegistered() && FMath::IsNearlyEqual(Existing->FogDensity, .07f));
    Air.Reset(*Owner);
    SetQuality(Previous, false);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStreamedAirTest, "FrontRooms.Air.StreamedCells",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStreamedAirTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsProceduralAir;
    const FrontRoomsTracedLight::FPaintedForTest Painted; // The shadow budget is the spots' own.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World for streamed fog"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Streamed map"), Map))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }

    const EQuality Previous = GetQuality();
    SetQuality(EQuality::Low, false);
    Map->Seed = 2554;
    Map->bUseAuthoredModules = true;
    Map->bFollowPlayer = false;
    Map->ChunkRadius = 1;
    const FVector Start = Map->GetPreviewSpawnWorldLocation();
    TestTrue(TEXT("Authored chunks build"), Map->RefreshAtWorldLocation(Start));
    TInlineComponentArray<USpotLightComponent*> Lights(Map);
    int32 ShadowCount = 0;
    for (const USpotLightComponent* Light : Lights) ShadowCount += Light->CastShadows ? 1 : 0;
    TestTrue(TEXT("The closest authored lights fit the desktop shadow budget"), ShadowCount > 0 && ShadowCount <= 16);
    const bool bCanUseAnalytic = FApp::CanEverRender() && LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_FrontRoomsAirAnalyticRadiance.M_FrontRoomsAirAnalyticRadiance"),
        nullptr, LOAD_NoWarn);
    int32 ExpectedMotes = 3000;
    FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsMotes="), ExpectedMotes);
    ExpectedMotes = FMath::Clamp(ExpectedMotes, 0, 20000);
    const bool bExpectMotes = FApp::CanEverRender() && World->GetFeatureLevel() >= ERHIFeatureLevel::SM6 && ExpectedMotes > 0;

    auto Initial = Map->GetAirReport();
    for (int32 Pass = 0; Pass < 4 && bCanUseAnalytic &&
        (!Initial.bAnalyticTransport || (bExpectMotes && Initial.WorldMotes < ExpectedMotes)); ++Pass)
    {
        // The transient atlases are published by the render thread; this unstarted world does not tick them.
        FlushRenderingCommands();
        Map->TickActor(0.f, LEVELTICK_All, Map->PrimaryActorTick);
        Initial = Map->GetAirReport();
    }
    AddInfo(FString::Printf(TEXT("Low Air at the gameplay spawn: %d occupied cells, %d analytic fixtures, %d fallback volumes"),
        Initial.MapCells, Initial.AnalyticLamps, Initial.LocalVolumes));
    TestTrue(TEXT("Chunk initialization retains occupied cell fog records"), Initial.MapCells > 0);
    if (bCanUseAnalytic)
    {
        TestTrue(TEXT("A streamed map uses its real selected fixtures and no fallback volumes on Low"),
            Initial.bAnalyticTransport && Initial.AnalyticLamps > 0 && Initial.LocalVolumes == 0);
    }
    else
    {
        TestTrue(TEXT("The local-volume fallback remains available without the renderer or analytic asset"),
            Initial.LocalVolumes >= Initial.MapCells && !Initial.bAnalyticTransport);
    }
    if (FApp::CanEverRender() && World->GetFeatureLevel() >= ERHIFeatureLevel::SM6)
    {
        SetQuality(EQuality::High, false);
        TestTrue(TEXT("Switch to the desktop high entrypoint at the same player spawn"),
            Map->RefreshAtWorldLocation(Start));
        auto High = Map->GetAirReport();
        for (int32 Frame = 0; Frame < 4 && !High.bMarchTransport; ++Frame)
        {
            FlushRenderingCommands();
            Map->RefreshAtWorldLocation(Start);
            High = Map->GetAirReport();
        }
        AddInfo(FString::Printf(TEXT("High Air at the gameplay spawn: %d occupied cells, %d marched fixtures, %d fallback volumes"),
            High.MapCells, High.MarchLamps, High.LocalVolumes));
        TestTrue(TEXT("High replaces Low and its stock volumes with the live per-world march"),
            High.bMarchTransport && High.MarchLamps > 0 && !High.bAnalyticTransport &&
            High.LocalVolumes == 0 && !High.bOwnVolumetricFog);
    }
    SetQuality(EQuality::Off, false);
    TestTrue(TEXT("Refresh at the same location"), Map->RefreshAtWorldLocation(Start));
    TestTrue(TEXT("Off releases both air backends while stationary"),
        Map->GetAirReport().LocalVolumes == 0 && !Map->GetAirReport().bAnalyticTransport && !Map->GetAirReport().bMarchTransport);
    if (bExpectMotes)
    {
        TestEqual(TEXT("Gameplay Low has independent world motes"), Initial.WorldMotes, ExpectedMotes);
        TestEqual(TEXT("No haze keeps independent world motes and their current authored lamps"),
            Map->GetAirReport().WorldMotes, ExpectedMotes);
    }
    SetQuality(EQuality::Low, false);
    TestTrue(TEXT("Refresh after crossing the streaming boundary"),
        Map->RefreshAtWorldLocation(Start + FVector(0.0, 7200.0, 0.0)));
    TestTrue(TEXT("New chunks supply fog after re-enabling it"), Map->GetAirReport().MapCells > 0);
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    SetQuality(Previous, false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStartLampsTest, "FrontRooms.Air.StartLampGates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStartLampsTest::RunTest(const FString& Parameters)
{
    FFrontRoomsOpeningState Opening;
    Opening.Plan.layout.door = {0, 0};
    Opening.Plan.layout.strip = {-2, -4, 5, 4};
    const uint8 Ahead = Opening.StartLampGroup(FIntPoint(0, 0), 1000.f);
    const uint8 Behind = Opening.StartLampGroup(FIntPoint(2, -2), 1000.f);
    const uint8 Far = Opening.StartLampGroup(FIntPoint(0, 5), 1000.f);
    TestTrue(TEXT("Start room nearby lamps classify by the door line"), Ahead == 1 && Behind == 2 && Far == 0);
    Opening.TickStartLamps(.25f, true, false, false);
    TestEqual(TEXT("Both groups stay dark for a closed door"), Opening.StartLampGain(Ahead) + Opening.StartLampGain(Behind), 0.f);
    Opening.TickStartLamps(.30f, true, true, false);
    TestTrue(TEXT("Only the door side rises with the .60-second opening"),
        FMath::IsNearlyEqual(Opening.StartLampGain(Ahead), .5f) && Opening.StartLampGain(Behind) == 0.f);
    Opening.TickStartLamps(.60f, false, true, false);
    TestTrue(TEXT("Lamps behind rise over 1.20 seconds after leaving"),
        Opening.StartLampGain(Ahead) == 1.f && FMath::IsNearlyEqual(Opening.StartLampGain(Behind), .5f));

    FFrontRoomsOpeningState Stair;
    Stair.Floor = 2;
    Stair.Incoming.emplace();
    Stair.Reservation.startArea = {0, 0, 1, 2};
    Stair.Reservation.startDoor = {0, -1};
    const uint8 FarLanding = Stair.StartLampGroup(FIntPoint(0, -1), 1000.f);
    const uint8 Flight = Stair.StartLampGroup(FIntPoint(0, 0), 1000.f);
    TestTrue(TEXT("The descending staircase doorway faces the reverse row"), FarLanding == 1 && Flight == 2);
    Stair.TickStartLamps(.75f, true, true, false);
    TestTrue(TEXT("The far stair lamp rise takes 1.50 seconds"), FMath::IsNearlyEqual(Stair.StartLampGain(FarLanding), .5f));
    Stair.TickStartLamps(.01f, false, true, true);
    TestEqual(TEXT("A latched stair entrance leaves the forward light at full gain"), Stair.StartLampGain(FarLanding), 1.f);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopAirCapacity, "FrontRooms.Air.DesktopCapacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDesktopAirCapacity::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    using namespace FrontRoomsProceduralAir;
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Dense fixture scene"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    const EQuality Previous = GetQuality();
    ON_SCOPE_EXIT
    {
        SetQuality(Previous, false);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    if (World->GetFeatureLevel() < ERHIFeatureLevel::SM6) return true;

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    MapGenerator Generator(2554);
    ChunkSnapshot Chunk = Generator.Generate(GridCoord{0, 0});
    Chunk.lamp.fill(ModuleLamp::Steady);
    Chunk.height.fill(ZoneHeight::Standard);
    FrontRoomsProceduralLighting::FChunk Fixtures;
    FrontRoomsWallRows::FState Walls;
    FState Air;
    ON_SCOPE_EXIT
    {
        Air.Reset(*Owner);
        Walls.Reset();
        FrontRoomsProceduralLighting::DestroyChunk(*Owner, Fixtures);
    };

    TArray<FrontRoomsWallRows::FCell> Cells;
    for (int32 Y = 0; Y < MapConstants::ChunkCells; ++Y)
        for (int32 X = 0; X < MapConstants::ChunkCells; ++X)
        {
            Fixtures.AirCells.Add({FIntPoint(X, Y), 280.f});
            auto& Cell = Cells.AddDefaulted_GetRef();
            Cell.X = X;
            Cell.Y = Y;
            Cell.Built = 1;
        }
    FrontRoomsProceduralLighting::BuildChunk(*Owner, *Root, Chunk, Generator, Fixtures);
    FrontRoomsProceduralLighting::FChunk* VisibleChunks[] = {&Fixtures};
    constexpr double Centre = MapConstants::CellSizeMeters * 100. * MapConstants::ChunkCells * .5;
    const FVector Focus(Centre, Centre, 162.);
    SetQuality(EQuality::High, false);
    FrontRoomsProceduralLighting::RefreshNearLights(*Owner, *Root, Focus, MakeArrayView(VisibleChunks), Air);
    TArray<FrontRoomsWallRows::FLamp> Direct;
    for (const auto& Fixture : Fixtures.Fixtures)
        if (auto* Light = Fixture.Light.Get())
            Direct.Add({Light, Fixture.Cell, Fixture.Range, Fixture.Lumens});
    TArray<FrontRoomsWallRows::FDesktopFixture> Desktop;
    FrontRoomsProceduralLighting::AppendDesktopAirFixtures(Fixtures, *Root, Focus, Desktop);
    TestTrue(TEXT("Native surface spots include more than one bridge batch"),
        Direct.Num() > 32 && Direct.Num() <= FrontRoomsWallRows::PrimaryLampCapacity);
    if (!TestTrue(TEXT("The normal fixture builder supplies more than 32 actual instanced lenses"), Desktop.Num() > 32))
        return false;
    Walls.Refresh(*Root, Cells, Direct);
    Walls.RefreshDesktopAir(*Root, Cells, Desktop);
    TConstArrayView<FrontRoomsWallRows::FDesktopFixture> Slotted;
    auto* Rows = Walls.ReadDesktopAir(Slotted);
    if (!TestTrue(TEXT("The desktop bake publishes all 96 native rows"), Rows && Rows->GetSizeY() == 96 && Slotted.Num() == 96))
        return false;
    TestEqual(TEXT("Every selected spot binds to the surface and ambient wall rows"), Walls.BoundLamps(), Direct.Num());
    TArray<FrontRoomsWallRows::FLamp> LowAir;
    Walls.ReadAirLamps(LowAir);
    TestEqual(TEXT("Low air keeps its 32 compact rows"), LowAir.Num(), 32);
    TestTrue(TEXT("Native row 32 holds a live imported instance"),
        Slotted[32].LensHalfCm.X > 0. && Slotted[32].LensHalfCm.Y > 0. && Slotted[32].Lumens > 0.f);
    for (int32 Frame = 0; Frame < 4 && !Air.GetReport().bMarchTransport; ++Frame)
    {
        FlushRenderingCommands();
        Air.ApplyRoomTone(Walls);
    }
    const auto& Active = Air.GetReport();
    AddInfo(FString::Printf(TEXT("Desktop submitted %d actual fixtures, %d beyond the Low air rows."),
        Active.MarchLamps, Active.MarchLampsBeyondPrimary));
    TestTrue(TEXT("High submits live mesh-backed fixtures beyond row 31 without stock fog"),
        Active.bMarchTransport && Active.MarchLamps > 32 && Active.MarchLampsBeyondPrimary > 0 && Active.LocalVolumes == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsShadowHandoff, "FrontRooms.Lighting.ShadowHandoff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsShadowHandoff::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddInfo(TEXT("The native light-function atlas in this test requires Direct3D 12."));
        return true;
    }

    using namespace FrontRoomsProceduralLighting;
    constexpr float FullPower = 1600.f;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The shadow handoff test world exists"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("The shadow handoff fixture has an owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    using namespace FrontRoomsProceduralAir;
    const EQuality PreviousQuality = GetQuality();
    SetQuality(EQuality::Low, false);
    FChunk Chunk;
    FState Air;
    FDirectState Direct;
    FrontRoomsWallRows::FState Walls;
    ON_SCOPE_EXIT
    {
        Walls.Reset();
        Air.Reset(*Owner);
        DestroyChunk(*Owner, Chunk);
        SetQuality(PreviousQuality, false);
    };

    auto& Fixture = Chunk.Fixtures.AddDefaulted_GetRef();
    Fixture.Cell = FIntPoint(0, 0);
    Fixture.RelativeLightLocation = FVector(150., 150., 250.);
    Fixture.State.level = 1.f;
    Fixture.Range = 1000.f;
    Fixture.Lumens = FullPower;
    Chunk.AirCells.Add({Fixture.Cell, 290.f});
    FChunk* Chunks[] = {&Chunk};

    const FVector Near(150., 150., 100.);
    const FVector Outside = Near + FVector(920., 0., 0.);
    const auto Tick = [&](FVector Focus, float Seconds, TOptional<FIntPoint> Exit = {})
    {
        UpdateDirectLights(*Owner, *Root, Focus, MakeArrayView(Chunks), Air, Direct, Exit, Seconds);
    };
    const auto SpotCount = [&]()
    {
        int32 Count = 0;
        for (const USpotLightComponent* Spot : TInlineComponentArray<USpotLightComponent*>(Owner))
            Count += Spot->IsRegistered() ? 1 : 0;
        return Count;
    };
    RefreshNearLights(*Owner, *Root, Near, MakeArrayView(Chunks), Air);
    Tick(Near, 0.f);
    auto* Primary = Fixture.Light.Get();
    if (!TestNotNull(TEXT("The normal map light has its production spot component"), Primary)) return false;
    TestTrue(TEXT("A settled shadow uses one spot at full power"),
        SpotCount() == 1 && Primary->CastShadows && Primary->Intensity == FullPower);

    FrontRoomsWallRows::FCell Cell;
    Cell.Built = 1;
    Cell.EastKind = FrontRoomsWallRows::EEdge::Wall;
    Cell.NorthKind = FrontRoomsWallRows::EEdge::Wall;
    Cell.Theme = 1;
    const FrontRoomsWallRows::FLamp Lamp{Primary, Fixture.Cell, Fixture.Range, Fixture.Lumens, Fixture.LogicalPower};
    const auto ReadWalls = [&]() { Walls.Refresh(*Root, {&Cell, 1}, {&Lamp, 1}); };
    ReadWalls();
    FlushRenderingCommands();
    auto* Atlas = Walls.AirWallRows();
    auto* Function = Primary->LightFunctionMaterial.Get();
    if (!TestTrue(TEXT("The fixture binds one actual wall row and 256 atlas slots"),
        Atlas && Atlas->GetResource() && Atlas->GetSizeY() == 256 && Walls.BoundLamps() == 1 && Function))
        return false;
    const auto InitialTone = Walls.GetRoomTone(Fixture.Cell);
    if (!TestTrue(TEXT("The one live native row contributes room tone"), InitialTone && InitialTone->B > .5f))
        return false;

    const auto CheckMidpoint = [&]()
    {
        auto* Companion = Fixture.SoftFill.Get();
        if (!TestNotNull(TEXT("The transition owns a second spot only while both contributions are positive"), Companion))
            return;
        TestTrue(TEXT("The two spots share one transform, colour, range and cone"), SpotCount() == 2 &&
            Primary->CastShadows && !Companion->CastShadows &&
            Companion->GetComponentTransform().Equals(Primary->GetComponentTransform()) &&
            Companion->GetLightColor().Equals(Primary->GetLightColor()) &&
            Companion->AttenuationRadius == Primary->AttenuationRadius &&
            Companion->InnerConeAngle == Primary->InnerConeAngle && Companion->OuterConeAngle == Primary->OuterConeAngle);
        TestTrue(TEXT("Half strength sends exactly half the direct power through each spot"),
            Primary->Intensity == FullPower * .5f && Companion->Intensity == FullPower * .5f &&
            Chunk.CheckEmissionSynchronization().Mismatches == 0);
        TestTrue(TEXT("Both spots use the same existing wall-row material and atlas row"),
            Primary->LightFunctionMaterial.Get() == Function && Companion->LightFunctionMaterial.Get() == Function &&
            Companion->LightFunctionFadeDistance == Primary->LightFunctionFadeDistance &&
            Companion->DisabledBrightness == Primary->DisabledBrightness);

        ReadWalls();
        TArray<FrontRoomsWallRows::FLamp> LowAir;
        Walls.ReadAirLamps(LowAir);
        const auto Tone = Walls.GetRoomTone(Fixture.Cell);
        TestTrue(TEXT("The midpoint keeps full room tone and Low Air power with one unchanged wall row"),
            Walls.AirWallRows() == Atlas && Walls.BoundLamps() == 1 && Tone && Tone->Equals(*InitialTone, .001f) &&
            LowAir.Num() == 1 && LowAir[0].Light == Primary && LowAir[0].ReadDirectPower() == FullPower);
    };

    Tick(Outside, .25f);
    CheckMidpoint();
    Tick(Outside, .25f);
    TestTrue(TEXT("The completed fade keeps the original registered spot at full power without shadows"),
        SpotCount() == 1 && Fixture.Light.Get() == Primary && !Fixture.SoftFill.IsValid() &&
        !Primary->CastShadows && Primary->Intensity == FullPower);

    Tick(Near, .25f);
    CheckMidpoint();
    Tick(Near, .25f);
    TestTrue(TEXT("The reverse fade settles to one original shadowed spot"),
        SpotCount() == 1 && Fixture.Light.Get() == Primary && Primary->CastShadows && Primary->Intensity == FullPower);

    Tick(Outside, .5f, FIntPoint(1, 0));
    TestTrue(TEXT("The nearby EXIT keeps its forced spot across the ordinary distance limit"),
        SpotCount() == 1 && Fixture.bForcedShadow && Primary->CastShadows && Primary->Intensity == FullPower);
    Tick(Outside, .25f);
    CheckMidpoint();
    Tick(Outside, .25f);
    TestTrue(TEXT("The EXIT handback ends on the same single unshadowed spot"),
        SpotCount() == 1 && Fixture.Light.Get() == Primary && !Fixture.bForcedShadow &&
        !Primary->CastShadows && Primary->Intensity == FullPower);
    return true;
}
#endif
