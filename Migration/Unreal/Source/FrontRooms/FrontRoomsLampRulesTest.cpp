#if WITH_DEV_AUTOMATION_TESTS

#include "Async/ParallelFor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRuleGoldens.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsLampGoldens.hpp"

namespace
{
    using namespace frontrooms::migration;

    /** What the port's lamp rules give against Unity's export of that name. */
    bool CheckLamps(FAutomationTestBase& Test, const TCHAR* Name, const std::vector<std::string>& Lines)
    {
        const auto File = FrontRoomsRuleGoldens::CompareFile(FrontRoomsRuleGoldens::DefaultFolder(), Name, Lines);
        for (const FString& Line : File.First) Test.AddInfo(File.Name + TEXT(": ") + Line);
        if (!File.Error.IsEmpty()) Test.AddError(File.Error);
        Test.AddInfo(FString::Printf(TEXT("%s: %d records, %d different"), *File.Name, File.Records, File.Different));
        return Test.TestTrue(File.Name + TEXT(" equals Unity's export, record for record"), File.Passed());
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampKindsGoldensTest, "FrontRooms.Rules.Goldens.LampsKinds",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampKindsGoldensTest::RunTest(const FString&)
{
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))
    {
        AddError(Error);
        return false;
    }
    const auto Seeds = rule_goldens::OfficialSeeds(100);
    std::vector<std::vector<std::string>> Dealt(Seeds.size());
    ParallelFor(static_cast<int32>(Seeds.size()), [&](int32 Number)
    {
        Dealt[Number] = lamp_goldens::Kinds(Catalog.Settings(0), Catalog.Modules, Seeds[Number]);
    });
    std::vector<std::string> Kinds;
    for (const auto& Floor : Dealt) Kinds.insert(Kinds.end(), Floor.begin(), Floor.end());
    const bool bOdds = CheckLamps(*this, TEXT("lamps-odds.txt"), lamp_goldens::Odds());
    const bool bKinds = CheckLamps(*this, TEXT("lamps-kinds.txt"), Kinds);
    return CheckLamps(*this, TEXT("lamps-bands.txt"), lamp_goldens::Bands()) && bOdds && bKinds;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampLevelsGoldensTest, "FrontRooms.Rules.Goldens.LampsLevels",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampLevelsGoldensTest::RunTest(const FString&)
{
    return CheckLamps(*this, TEXT("lamps-level.txt"), lamp_goldens::Levels());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampNearRelayGoldensTest, "FrontRooms.Rules.Goldens.LampsNearRelay",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampNearRelayGoldensTest::RunTest(const FString&)
{
    // The map the warnings run on is read from Unity's own lines.
    FString Text;
    FFileHelper::LoadFileToString(Text, *(FrontRoomsRuleGoldens::DefaultFolder() / TEXT("lamps-bursts.txt")));
    std::istringstream Map(TCHAR_TO_UTF8(*Text));
    const bool bNear = CheckLamps(*this, TEXT("lamps-near.txt"), lamp_goldens::Near());
    return CheckLamps(*this, TEXT("lamps-bursts.txt"), lamp_goldens::Bursts(Map)) && bNear;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampsOfAWorldTest, "FrontRooms.Rules.Lamps.World",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampsOfAWorldTest::RunTest(const FString&)
{
    FFrontRoomsModuleCatalog Catalog;
    FString Error;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error))
    {
        AddError(Error);
        return false;
    }
    constexpr int32 Seed = 20261001, Tier = 5, Cells = MapConstants::ChunkCells;
    for (const bool bSteady : {false, true})
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        if (!TestNotNull(TEXT("World for the lamps"), World)) return false;
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        };
        auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
        if (!TestNotNull(TEXT("Streamed map"), Map)) return false;
        Map->Seed = Seed;
        Map->Tier = Tier;
        Map->ChunkRadius = 1;
        Map->bUseAuthoredModules = true;
        Map->bFollowPlayer = false;
        Map->Rules.bSteadyLamps = bSteady;
        if (!TestTrue(TEXT("Authored chunks build"), Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;

        TMap<FIntPoint, lamps::LampNow> Lamps;
        MapGenerator Generator(Catalog.Settings(Seed), Catalog.Modules);
        int32 Misdealt = 0, Misread = 0;
        for (int32 Y = -1; Y <= 1; ++Y)
        for (int32 X = -1; X <= 1; ++X)
        {
            const GridCoord Coord{Map->GetActiveChunk().X + X, Map->GetActiveChunk().Y + Y};
            const auto Chunk = Generator.Generate(Coord, 0, Tier);
            for (int32 Index = 0; Index < Cells * Cells; ++Index)
            {
                const GridCoord Cell = MapGenerator::Cell(Coord, Index % Cells, Index / Cells);
                const auto Now = Map->GetLampNow({Cell.x, Cell.y});
                if (Now.meaning == lamps::LampMeaning::None) continue;
                Lamps.Add({Cell.x, Cell.y}, Now);
                // A decayed lamp beside another burns, and a decayed square pair burns dim (two dark ones are the Relay's sign);
                // every other one is what the seed rolls or its room asks for.
                const auto Rolled = lamps::Roll(Seed, Cell, Tier, Chunk.lamp[Index], bSteady).mode;
                const auto Dealt = FrontRoomsProceduralLighting::BurningMode(Rolled, Generator, {Cell.x, Cell.y}, &Chunk);
                const bool bBesideDead = bSteady && Rolled == ModuleLamp::Dead && Now.kind == ModuleLamp::Steady;
                Misdealt += Now.kind != Dealt && !bBesideDead;
                const bool bCalm = Now.meaning == lamps::LampMeaning::Steady || Now.meaning == lamps::LampMeaning::Dim;
                Misread += bSteady && (!bCalm || Now.level != lamps::SteadyLevel(Now.kind));
            }
        }
        TestTrue(TEXT("The query finds every lamp the map hung"), Lamps.Num() > 100 && Lamps.Num() == Map->GetLoadedLighting().Fixtures);
        TestEqual(TEXT("Lamps that are not of the kind their seed deals"), Misdealt, 0);
        TestEqual(TEXT("Steady lamps that do not burn at their level"), Misread, 0);

        TSet<FIntPoint> Flickered;
        for (int32 Step = 0; Step < 120; ++Step)
        {
            Map->TickActor(.25f, LEVELTICK_All, Map->PrimaryActorTick);
            for (const auto& Lamp : Lamps)
                if (FMath::Abs(Map->GetLampNow(Lamp.Key).level - Lamp.Value.level) > .1f) Flickered.Add(Lamp.Key);
        }
        AddInfo(FString::Printf(TEXT("%s: %d lamps, %d flickered by themselves in 30 s"),
            bSteady ? TEXT("Steady lamps") : TEXT("Older rule"), Lamps.Num(), Flickered.Num()));
        TestTrue(TEXT("With the Relay away a lamp flickers only by the older rule"), Flickered.IsEmpty() == bSteady);
    }
    return !HasAnyErrors();
}

#endif
