#include "FrontRoomsProceduralWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneCampaignLightingTest, "FrontRooms.Phone.Interaction.CampaignAutoTone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneCampaignLightingTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a world for the actual campaign map"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Spawn the campaign's map actor"), Runtime)) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the native campaign opening and real fixture data"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation())))
        return false;

    struct FProbe
    {
        FFrontRoomsPhoneSpace Space;
        FVector Point;
    };
    TArray<FProbe, TInlineAllocator<2>> Rooms;
    const auto& Layout = Runtime->Opening->Plan.layout;
    const auto& Stairs = Runtime->Opening->Reservation;
    const auto CellCentre = [Runtime](FIntPoint Cell)
    {
        constexpr float Tile = MapConstants::CellSizeMeters * 100.f;
        return Runtime->GetActorTransform().TransformPosition(FVector((Cell.Y + .5) * Tile, (Cell.X + .5) * Tile, 145.));
    };
    for (const auto& Entry : Runtime->Chunks)
    {
        if (!Entry.Value.Snapshot) continue;
        for (const auto& Fixture : Entry.Value.Lighting.Fixtures)
        {
            const FIntPoint Cell = Fixture.Cell;
            if (Stairs.IsReserved({Cell.X, Cell.Y}) || Layout.InStrip({Cell.X, Cell.Y})) continue;
            auto Space = DescribeFrontRoomsPhoneSpace(*Entry.Value.Snapshot, Cell, &Layout, &Stairs);
            if (!Space || Space->Kind == roomMarkers::SpaceKind::Station || Space->Kind == roomMarkers::SpaceKind::Stair ||
                Rooms.ContainsByPredicate([&](const FProbe& Existing) { return Existing.Space.Id == Space->Id; })) continue;

            const FVector Point = CellCentre(Cell);
            if (World->LineTraceTestByChannel(Point + FVector(58., 0., 0.), Point, ECC_Visibility)) continue;
            Rooms.Add({MoveTemp(*Space), Point});
            if (Rooms.Num() == 2) break;
        }
        if (Rooms.Num() == 2) break;
    }
    if (!TestEqual(TEXT("The campaign provides two real rooms with fixture state and clear outlet aim"), Rooms.Num(), 2))
        return false;

    const auto Mode = [Runtime](const FProbe& Room, ModuleLamp Lamp)
    {
        for (auto& Entry : Runtime->Chunks)
            for (auto& Fixture : Entry.Value.Lighting.Fixtures)
                if (Room.Space.Cells.Contains(Fixture.Cell))
                {
                    Fixture.State.mode = Lamp;
                    Fixture.State.level = 0.f;
                }
    };
    auto* Phone = Runtime->GetPhone();
    const FProbe& Dark = Rooms[0];
    const FProbe& Lit = Rooms[1];
    Mode(Dark, ModuleLamp::Dead);
    Mode(Lit, ModuleLamp::Dim);
    Runtime->TrackPhoneLocation(Lit.Point, 0.f);
    TestFalse(TEXT("A dim logical lamp keeps AUTO light even when its renderer is at zero intensity"),
        Phone->IsScreenDark(false));
    Runtime->TrackPhoneLocation(Dark.Point, 0.f);
    TestTrue(TEXT("Entering another room resolves AUTO immediately from its Dead and Off lamp modes"),
        Phone->IsScreenDark(false));

    Mode(Dark, ModuleLamp::Stutter);
    Runtime->TrackPhoneLocation(Dark.Point, 0.f);
    Runtime->TrackPhoneLocation(Dark.Point, .99f);
    TestTrue(TEXT("The phone does not poll stable rooms during a pause or before one gameplay second"),
        Phone->IsScreenDark(false));
    Runtime->TrackPhoneLocation(Dark.Point, .02f);
    TestFalse(TEXT("A mode change is observed within one gameplay second without movement"), Phone->IsScreenDark(false));
    Mode(Dark, ModuleLamp::Dead);
    Runtime->TrackPhoneLocation(Dark.Point, 1.f);
    TestTrue(TEXT("The held phone returns to the dark rendering selection before it is docked"), Phone->IsScreenDark(false));

    auto* Charger = NewObject<USceneComponent>(Runtime);
    Runtime->AddInstanceComponent(Charger);
    Charger->RegisterComponent();
    Charger->SetWorldLocation(Lit.Point);
    Phone->SetChargerPickup(Charger, Lit.Point);
    Phone->TickPhone({}, 0.f, 0.f, true);
    const FVector Eye = Lit.Point + FVector(58., 0., 0.);
    const FVector Facing = FVector::BackwardVector;
    if (!TestTrue(TEXT("Acquire the charger through normal USE"), Phone->HandleUse(nullptr, Eye, Facing) && Phone->HasCharger()))
        return false;

    Phone->RegisterOutlet(TEXT("PhoneAutoToneTest"), EFrontRoomsPhoneOutletKind::Plate, FTransform(Lit.Point));
    Runtime->LastFocus = Dark.Point; // The streamed map's current player focus before using the adjacent room's outlet.
    if (!TestTrue(TEXT("Dock at the other room's registered outlet through normal USE"),
        Phone->HandleUse(nullptr, Eye, Facing) && Phone->IsDocked())) return false;
    TestFalse(TEXT("The docked AUTO tone follows the outlet room instead of the last held room"), Phone->IsScreenDark(true));
    Mode(Lit, ModuleLamp::Dead);
    Runtime->TrackPhoneLocation(Dark.Point, 1.f);
    TestTrue(TEXT("The docked phone polls its own room when its logical lamps go off"), Phone->IsScreenDark(true));

    Mode(Dark, ModuleLamp::Dim);
    if (!TestTrue(TEXT("Undock through normal USE"), Phone->HandleUse(nullptr, Eye, Facing) && !Phone->IsDocked())) return false;
    TestFalse(TEXT("Undocking refreshes the held room immediately without a cell transition"), Phone->IsScreenDark(false));
    Phone->SetScreenTone(EFrontRoomsPhoneScreenTone::Dark);
    TestTrue(TEXT("The explicit DARK setting still overrides Auto's campaign sample"), Phone->IsScreenDark(false));
    return true;
}

#endif
