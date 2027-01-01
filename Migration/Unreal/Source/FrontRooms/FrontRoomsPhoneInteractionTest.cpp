#include "FrontRoomsPlayerPhone.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneVisuals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneChargerEvidenceTest, "FrontRooms.Phone.Interaction.ChargerCard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneChargerEvidenceTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Phone interaction test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    AActor* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Authoritative host actor"), Host)) return false;

    auto* Target = NewObject<USceneComponent>(Host);
    Host->SetRootComponent(Target);
    Target->RegisterComponent();
    const FVector ShelfPosition(120.0, 0.0, 0.0);
    Target->SetWorldLocation(ShelfPosition);
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Host);
    Phone->RegisterComponent();

    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.0f, 0.0f, true);
    const FIntPoint PickupRoom(12, 23), ReadRoom(13, 23), OtherFloorRoom(6, 7);
    const auto SourceMark = [](FIntPoint Room)
    {
        return FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::DocumentSource, Room};
    };
    Phone->SetRecordFloor(2);
    Phone->EnterMapRoom(2, PickupRoom, PickupRoom, {}, TEXT("PICKUP ROOM"));
    Phone->SetChargerPickup(Target, ShelfPosition);
    int32 Offers = 0;
    Phone->TryPresentCharger.BindLambda([&](const FTransform& Pose)
    {
        ++Offers;
        TestTrue(TEXT("The presenter receives the authored desk transform"), Pose.GetLocation().Equals(ShelfPosition));
        TestTrue(TEXT("The charger belongs to the player before the close-up"), Phone->HasCharger());
        return true;
    });
    TestTrue(TEXT("Taking the set is a real USE action"), Phone->HandleUse(nullptr, FVector::ZeroVector, FVector::ForwardVector));
    TestEqual(TEXT("A single successful presenter hand-off"), Offers, 1);
    TestNull(TEXT("Reading card is not filed until this close-up closes"), Phone->GetRecords().FindDocument(TEXT("paper:charger_card")));
    TestTrue(TEXT("The map has no document source while the card is still being read"),
        Phone->GetRecords().Floor(2)->Marks.IsEmpty());
    Phone->EnterMapRoom(2, ReadRoom, ReadRoom, {}, TEXT("READ ROOM"));
    Phone->SetRecordFloor(3);
    Phone->EnterMapRoom(3, OtherFloorRoom, OtherFloorRoom, {}, TEXT("OTHER FLOOR"));
    Phone->FinalizeChargerCard();
    if (const auto* Card = Phone->GetRecords().FindDocument(TEXT("paper:charger_card")))
    {
        TestEqual(TEXT("Card is filed for the floor of the original take"), Card->Floor, 2);
        TestTrue(TEXT("The original floor's room at filing supplies metadata and one document mark"),
            Card->SourceRoom == ReadRoom && Card->RoomName == TEXT("READ ROOM") &&
            Phone->GetRecords().Floor(2)->Marks == TArray<FFrontRoomsPhoneMapMark>{SourceMark(ReadRoom)} &&
            Phone->GetRecords().Floor(3)->Marks.IsEmpty());
    }
    else AddError(TEXT("Closing the charger shot did not file the card"));
    const uint32 FiledRevision = Phone->GetRecords().GetRevision();
    Phone->FinalizeChargerCard();
    TestTrue(TEXT("A repeated close signal does not file a duplicate"), Phone->GetRecords().GetRevision() == FiledRevision);

    Phone->TryPresentCharger.Unbind();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.0f, 0.0f, true);
    Phone->SetChargerPickup(Target, ShelfPosition);
    Phone->EnterMapRoom(1, PickupRoom, PickupRoom, {}, TEXT("STATION"));
    TestTrue(TEXT("Taking the set works with no presenter"), Phone->HandleUse(nullptr, FVector::ZeroVector, FVector::ForwardVector));
    TestNotNull(TEXT("A plain take files the card immediately"), Phone->GetRecords().FindDocument(TEXT("paper:charger_card")));
    TestTrue(TEXT("A plain take also marks the known room immediately"),
        Phone->GetRecords().Floor(1)->Marks == TArray<FFrontRoomsPhoneMapMark>{SourceMark(PickupRoom)});

    FFrontRoomsPhoneRecords NoRoom;
    NoRoom.FileChargerCard(4);
    const auto* UnlocatedCard = NoRoom.FindDocument(TEXT("paper:charger_card"));
    TestTrue(TEXT("A filed card outside a known room does not invent a map room"),
        UnlocatedCard && !UnlocatedCard->SourceRoom && UnlocatedCard->RoomName.IsEmpty() && !NoRoom.Floor(4));
    NoRoom.EnterMapRoom(4, PickupRoom, PickupRoom, {}, TEXT("STATION"));
    NoRoom.FileChargerCard(4);
    TestTrue(TEXT("Updating an already filed card does not fire another document source event"),
        NoRoom.Floor(4)->Marks.IsEmpty());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneWarningTest, "FrontRooms.Phone.Interaction.Warning",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneWarningTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Phone warning test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    AActor* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Phone warning host"), Host)) return false;
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Host);
    Phone->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.0f, 0.0f, true);
    int32 Warnings = 0;
    Phone->OnLowWarning.AddLambda([&] { ++Warnings; });
    TestTrue(TEXT("The phone can be raised in play"), Phone->HandlePhoneInput(true, true));
    Phone->TickPhone({}, 74.0f, 0.35f, true);
    TestEqual(TEXT("A warning does not occur before the final segment"), Warnings, 0);
    Phone->TickPhone({}, 10.0f, 0.0f, true, true);
    TestEqual(TEXT("The reading pause preserves the world battery clock"), Warnings, 0);
    Phone->TickPhone({}, 2.0f, 0.0f, true);
    TestEqual(TEXT("Crossing thirty seconds remaining emits one warning"), Warnings, 1);
    Phone->TickPhone({}, 5.0f, 0.0f, true);
    TestEqual(TEXT("An already low battery is not repeatedly signaled"), Warnings, 1);
    TestTrue(TEXT("The low status remains visible"), Phone->IsLowBatteryShown());

    const EFrontRoomsPhoneRoomLamp Dark[] = { EFrontRoomsPhoneRoomLamp::Reserved, EFrontRoomsPhoneRoomLamp::Dead, EFrontRoomsPhoneRoomLamp::Off };
    Phone->SetHeldRoomLamps(Dark);
    TestTrue(TEXT("Auto is dark only when counted lights are dead or off"), Phone->IsScreenDark(false));
    const EFrontRoomsPhoneRoomLamp Reserved[] = { EFrontRoomsPhoneRoomLamp::Reserved };
    Phone->SetHeldRoomLamps(Reserved);
    TestFalse(TEXT("A reserved-only stair or start space stays lit"), Phone->IsScreenDark(false));
    const EFrontRoomsPhoneRoomLamp Lit[] = { EFrontRoomsPhoneRoomLamp::Dead, EFrontRoomsPhoneRoomLamp::Lit };
    Phone->SetHeldRoomLamps(Lit);
    TestFalse(TEXT("A surviving dim or lit fixture keeps Auto lit"), Phone->IsScreenDark(false));
    Phone->SetScreenTone(EFrontRoomsPhoneScreenTone::Dark);
    TestTrue(TEXT("Explicit DARK overrides a lit room"), Phone->IsScreenDark(false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneSetAsideTest, "FrontRooms.Phone.Interaction.A79SetAside",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneSetAsideTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Phone set-aside test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    AActor* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Phone set-aside host"), Host)) return false;
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Host);
    Phone->RegisterComponent();

    TArray<int32> LowerEvents;
    Phone->OnLowerStarted.AddLambda([&LowerEvents] { LowerEvents.Add(1); });
    Phone->OnLowered.AddLambda([&LowerEvents] { LowerEvents.Add(2); });
    ON_SCOPE_EXIT { Phone->OnLowerStarted.Clear(); Phone->OnLowered.Clear(); };
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    TestTrue(TEXT("Phone raises through its normal input"), Phone->HandlePhoneInput(true, true));
    Phone->TickPhone({}, 0.f, .35f, true, true);
    TestTrue(TEXT("The active reader holds world controls"), Phone->IsReaderOpen() && Phone->ShouldSlowWorldInput());

    TestFalse(TEXT("RUN in an external inspection is observed without setting the phone aside"),
        Phone->UpdateSprintInput(true, false, false));
    TestFalse(TEXT("The same held RUN does not create an edge on leaving inspection"),
        Phone->UpdateSprintInput(true, false, true));
    Phone->UpdateSprintInput(false, false, true);
    TestTrue(TEXT("A fresh RUN puts the phone away even while the player is winded"),
        Phone->UpdateSprintInput(true, true, true));
    TestFalse(TEXT("Recovering breath with RUN held does not lower the phone twice"),
        Phone->UpdateSprintInput(true, false, true));
    TestTrue(TEXT("The same press releases the reader and slow lock"),
        !Phone->IsRaised() && !Phone->IsReaderOpen() && !Phone->ShouldSlowWorldInput());
    TestTrue(TEXT("One lower posts visual-start then lower"), LowerEvents.Num() == 2 &&
        LowerEvents[0] == 1 && LowerEvents[1] == 2);
    TestEqual(TEXT("The handset is still fully up at the press"), Phone->GetLift(), 1.f);

    Phone->TickPhone({}, 0.f, .05f, true);
    TestTrue(TEXT("After 50ms the LCD is halfway dark and the handset has not moved"),
        FMath::IsNearlyEqual(Phone->GetScreenPower(), .5f) && Phone->GetLift() == 1.f);
    Phone->TickPhone({}, 0.f, .05f, true);
    TestTrue(TEXT("At 100ms the handset remains up with unpowered glass"),
        FMath::IsNearlyZero(Phone->GetScreenPower()) && Phone->GetLift() == 1.f);
    Phone->TickPhone({}, 0.f, .10f, true);
    TestTrue(TEXT("The following fall is physical while the LCD stays off"),
        Phone->GetLift() > 0.f && Phone->GetLift() < 1.f && Phone->GetScreenPower() == 0.f);
    Phone->TickPhone({}, 0.f, .05f, true);
    TestTrue(TEXT("At 150ms of fall the tracked body still has the original OutCubic lift"),
        FMath::IsNearlyEqual(Phone->GetLift(), .998046875f, UE_KINDA_SMALL_NUMBER));
    Phone->TickPhone({}, 0.f, .151f, true);
    TestTrue(TEXT("The handset is gone after its full 300ms fall"), FMath::IsNearlyZero(Phone->GetLift()));
    TestFalse(TEXT("No automatic return after releasing RUN"), Phone->UpdateSprintInput(false, false, true) || Phone->IsRaised());
    Phone->UpdateSprintInput(true, true, true);
    Phone->HandlePhoneInput(true, true);
    TestFalse(TEXT("A winded RUN held through a fresh raise cannot lower the handset"),
        Phone->UpdateSprintInput(true, true, true));
    TestTrue(TEXT("Breath recovery makes that held RUN eligible"),
        Phone->UpdateSprintInput(true, false, true));
    Phone->UpdateSprintInput(false, false, true);

    Phone->HandlePhoneInput(true, true);
    Phone->TickPhone({}, 0.f, .35f, true);
    Phone->HandlePhoneInput(true, true);
    Phone->TickPhone({}, 0.f, .04f, true);
    const float HeldLift = Phone->GetLift();
    Phone->HandlePhoneInput(true, true);
    TestTrue(TEXT("A new raise in the darkening hold continues without a drop"),
        Phone->IsRaised() && Phone->GetLift() == HeldLift);

    Phone->StartPhoneRun(true, true);
    Phone->TickPhone({}, 0.f, 0.f, true);
    Phone->HandlePhoneInput(true, true);
    TestTrue(TEXT("RUN also puts away a HOLD-mode raise"), Phone->UpdateSprintInput(true, false, true));
    Phone->HandlePhoneInput(false, true);
    Phone->HandlePhoneInput(false, false);
    TestFalse(TEXT("Holding or releasing PHONE cannot bring it back"), Phone->IsRaised());
    TestTrue(TEXT("The next fresh PHONE press can bring it back"), Phone->HandlePhoneInput(true, true) && Phone->IsRaised());

    // HOLD asks in every live frame whether the input is held, as the original does, not only when it is let go.
    Phone->TickPhone({}, 0.f, .05f, true, true);
    Phone->HandlePhoneInput(false, false);
    Phone->TickPhone({}, 0.f, .05f, true, true);
    TestTrue(TEXT("Letting go never closes a page that is being read"), Phone->IsRaised());
    Phone->TickPhone({}, 0.f, .05f, true);
    TestFalse(TEXT("With the page closed the phone goes down"), Phone->IsRaised());
    Phone->HandlePhoneInput(true, true);
    Phone->NoteInputReleased();
    TestTrue(TEXT("Let go under the settings it waits for its next frame"), Phone->IsRaised());
    Phone->TickPhone({}, 0.f, .05f, true);
    TestFalse(TEXT("And then goes down"), Phone->IsRaised());
    Phone->RaiseOnMap(1);
    Phone->TickPhone({}, 0.f, .05f, true);
    TestTrue(TEXT("What the game raised stays up with nothing held"), Phone->IsRaised());
    Phone->EndMapCall();
    Phone->TickPhone({}, 0.f, .05f, true);
    TestFalse(TEXT("But not past the settings"), Phone->IsRaised());
    Phone->CommitPhoneTouch(true, 0.f, 0.f);
    Phone->TickPhone({}, 0.f, .05f, true);
    TestTrue(TEXT("A finger that brought it in holds it"), Phone->IsRaised());
    Phone->HandlePhoneInput(false, false);
    TestFalse(TEXT("Until it is lifted"), Phone->IsRaised());
    Phone->HandlePhoneInput(true, true);
    Phone->PutAwayForCatch();
    TestTrue(TEXT("Catch releases the controls with the phone still owned by the run"),
        Phone->IsActive() && !Phone->IsRaised() && !Phone->ShouldSlowWorldInput());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhonePadNavigationTest, "FrontRooms.Phone.Interaction.PadNavigation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhonePadNavigationTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Authoritative phone navigation world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Phone navigation host"), Host)) return false;
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Host);
    auto* Visuals = NewObject<UFrontRoomsPhoneVisualsComponent>(Host);
    Host->AddInstanceComponent(Phone);
    Host->AddInstanceComponent(Visuals);
    Phone->RegisterComponent();
    Visuals->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    Visuals->RefreshPhone(Phone, nullptr, nullptr, true);
    if (!TestTrue(TEXT("The normal handset control starts a raise"), Phone->HandlePhoneInput(true, true))) return false;
    Phone->TickPhone({}, 0.f, .24f, true);
    TestFalse(TEXT("D-pad input waits for the source's 72 percent readable progress"),
        Visuals->TickRecordPad(true, false, 1.));
    TestEqual(TEXT("The still-unreadable map retains its zoom"), Visuals->MapZoom, 1);
    Phone->TickPhone({}, 0.f, .015f, true);
    TestTrue(TEXT("The same hold acts once the phone can be read"), Visuals->TickRecordPad(true, false, 1.02));
    TestEqual(TEXT("D-pad Up zooms the actual map in"), Visuals->MapZoom, 2);
    TestFalse(TEXT("Releasing the direction does not move the map"), Visuals->TickRecordPad(false, false, 1.05));
    TestTrue(TEXT("D-pad Down immediately zooms out"), Visuals->TickRecordPad(false, true, 2.));
    TestFalse(TEXT("No repeat fires before the initial 350 ms"), Visuals->TickRecordPad(false, true, 2.349));
    TestEqual(TEXT("Zoom has only seen the initial down press"), Visuals->MapZoom, 1);
    TestTrue(TEXT("The held direction repeats after 350 ms"), Visuals->TickRecordPad(false, true, 2.351));
    TestEqual(TEXT("The repeat reached the farthest map zoom"), Visuals->MapZoom, 0);

    for (int32 Index = 0; Index < 5; ++Index)
    {
        FFrontRoomsPhoneDocument Record;
        Record.Id = FString::Printf(TEXT("pad-test:%d"), Index);
        Record.Title = TEXT("Route notes");
        Record.Note = FString::Printf(TEXT("Follow the written route to marker %d."), Index + 1);
        for (int32 Line = 0; Line < 24; ++Line)
            Record.Body += TEXT("Follow the marked rooms until the next landing.\n");
        Phone->FilePhoneDocument(MoveTemp(Record));
    }
    Visuals->SetPage(EFrontRoomsPhonePage::Notes);
    if (!TestEqual(TEXT("The phone carries five scrollable notes"), Phone->GetRecords().List(true).Num(), 5)) return false;
    Visuals->TickRecordPad(false, false, 3.);
    Visuals->TickRecordPad(false, true, 4.);
    TestEqual(TEXT("Down moves to the next real note"), Visuals->SelectedNotes, 1);
    Visuals->TickRecordPad(false, true, 4.351);
    TestFalse(TEXT("No subsequent repeat before 120 ms"), Visuals->TickRecordPad(false, true, 4.47));
    Visuals->TickRecordPad(false, true, 4.472);
    TestEqual(TEXT("Held Down has now advanced three records"), Visuals->SelectedNotes, 3);
    Visuals->TickRecordPad(true, true, 4.48);
    TestEqual(TEXT("Changing direction acts immediately, with Up preferred when both are held"),
        Visuals->SelectedNotes, 2);
    Visuals->TickRecordPad(false, false, 4.5);
    if (!TestTrue(TEXT("Use opens the selected real note"), Visuals->HandleRecordUse(true) && Visuals->IsReaderOpen()))
        return false;

    Visuals->TickRecordPad(false, true, 5.);
    TestEqual(TEXT("Reader Down moves three lines away from the top"), Visuals->ReaderLine, 3);
    Visuals->TickRecordPad(false, true, 5.4);
    TestEqual(TEXT("A held D-pad still scrolls the reader using unscaled seconds"), Visuals->ReaderLine, 6);
    Visuals->TickRecordPad(true, false, 5.41);
    TestEqual(TEXT("Reader Up moves three lines back"), Visuals->ReaderLine, 3);
    Phone->TickPhone({}, 0.f, 0.f, false, true);
    TestFalse(TEXT("The navigation input stops during another world inspection"),
        Visuals->TickRecordPad(false, true, 6.));
    TestEqual(TEXT("The open page keeps its last line while input is held"), Visuals->ReaderLine, 3);
    Visuals->HandleRecordBack();
    return true;
}
#endif
