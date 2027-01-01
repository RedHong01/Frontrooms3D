#include "FrontRoomsPhoneMapLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/StringConv.h"
#include "FrontRoomsPhonePlanText.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneKnownTrailTest, "FrontRooms.Phone.Map.KnownTrail",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneKnownTrailTest::RunTest(const FString& Parameters)
{
    const FIntPoint RoomA(0, 0), RoomB(2, 0);
    FFrontRoomsPhoneMapCell First;
    First.Cell = RoomA;
    First.Room = RoomA;
    First.East = EFrontRoomsPhoneMapEdge::Open;

    FFrontRoomsPhoneMapCell Threshold;
    Threshold.Cell = FIntPoint(1, 0);
    Threshold.Room = RoomA;
    Threshold.West = EFrontRoomsPhoneMapEdge::Open;
    Threshold.East = EFrontRoomsPhoneMapEdge::Door;

    FFrontRoomsPhoneMapCell Second;
    Second.Cell = RoomB;
    Second.Room = RoomB;
    Second.West = EFrontRoomsPhoneMapEdge::Door;

    FFrontRoomsPhoneRecords Records;
    const FFrontRoomsPhoneMapCell FirstRoom[] = { First, Threshold };
    const FFrontRoomsPhoneMapCell SecondRoom[] = { Second };
    Records.EnterMapRoom(1, RoomA, First.Cell, FirstRoom, TEXT("ROOM"));
    Records.EnterMapRoom(1, RoomA, Threshold.Cell, FirstRoom, TEXT("ROOM"));
    Records.EnterMapRoom(1, RoomB, Second.Cell, SecondRoom, TEXT("HALL"));
    const FFrontRoomsPhoneFloorRecord& Floor = *Records.Floor(1);
    TestEqual(TEXT("Walking inside one room does not add a trail entry"), Floor.Trail.Num(), 2);
    const auto Legs = FFrontRoomsPhoneMapLayout::TrailLegs(Floor);
    if (TestEqual(TEXT("Known door joins both room visits"), Legs.Num(), 1))
        TestTrue(TEXT("Trail stops at the real doorway"), Legs[0].Last().Equals(FVector2D(2.0, 0.5)));

    Second.West = EFrontRoomsPhoneMapEdge::Wall;
    Records.EnterMapRoom(1, RoomB, Second.Cell, MakeArrayView(&Second, 1), TEXT("HALL"));
    TestTrue(TEXT("A conflicting authoritative wall breaks the trail"), FFrontRoomsPhoneMapLayout::TrailLegs(Floor).IsEmpty());
    TestTrue(TEXT("Stamp toggles a known room"), Records.ToggleMapStamp(1, RoomA, EFrontRoomsPhoneMapStamp::Door));
    TestTrue(TEXT("First original stamp uses the Door bit"), Floor.Stamps.FindRef(RoomA) == 1);
    Records.ToggleMapStamp(1, RoomA, EFrontRoomsPhoneMapStamp::Door);
    TestFalse(TEXT("Same stamp removes its previous mark"), Floor.Stamps.Contains(RoomA));
    TestFalse(TEXT("Unknown rooms cannot receive a stamp"), Records.ToggleMapStamp(1, FIntPoint(99, 99), EFrontRoomsPhoneMapStamp::Key));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhonePlanEvidenceTest, "FrontRooms.Phone.Map.PlanEvidence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhonePlanEvidenceTest::RunTest(const FString& Parameters)
{
    const FIntPoint Room(0, 0);
    FFrontRoomsPhoneMapCell Printed;
    Printed.Cell = FIntPoint(1, 0);
    Printed.Room = Room;
    Printed.West = EFrontRoomsPhoneMapEdge::Wall;
    FFrontRoomsPhoneMapCell Walked = Printed;
    Walked.West = EFrontRoomsPhoneMapEdge::Open;
    FFrontRoomsPhoneMapCell Occupied;
    Occupied.Room = Room;

    FFrontRoomsPhoneRecords Records;
    const FFrontRoomsPhoneMapCell OriginalRoom[] = { Occupied, Walked };
    Records.EnterMapRoom(1, Room, Occupied.Cell, OriginalRoom, TEXT("ROOM"));
    FFrontRoomsPhoneMapPlan Plan;
    Plan.Cells.Add(Printed);
    Plan.Route = { Occupied.Cell, Printed.Cell };
    Plan.YouAreHere = Occupied.Cell;
    Plan.bRouteContinues = true;
    Records.StoreMapPlan(MoveTemp(Plan));

    const FFrontRoomsPhoneFloorRecord& Floor = *Records.Floor(1);
    TestTrue(TEXT("Printed geometry never overrides walked geometry"), Floor.Cells.FindChecked(Printed.Cell) == Walked);
    Records.EnterMapRoom(1, Room, Occupied.Cell, MakeArrayView(&Occupied, 1), TEXT("ROOM"));
    TestTrue(TEXT("A cell removed from a real room falls back to the printed evidence"), Floor.Cells.FindChecked(Printed.Cell) == Printed);
    TestFalse(TEXT("Relinquished cell is no longer walked"), Floor.WalkedCells.Contains(Printed.Cell));
    FFrontRoomsPhoneMapPlan Schematic;
    Schematic.Stairs.Add(FIntPoint(-1, 0));
    Records.StoreMapPlan(MoveTemp(Schematic));
    TestTrue(TEXT("A schematic without a route keeps the earlier route"), Floor.Route.Num() == 2 && Floor.bRouteContinues);

    const auto Layout = FFrontRoomsPhoneMapLayout::Make(Floor, 28, 1, true, {});
    const FIntPoint Boundary = Layout.At(FVector2D(1.0, 1.0));
    TestTrue(TEXT("A shared wall dot belongs to the cell right of and below it"), Layout.CellAt(Boundary) == Printed.Cell);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneLocalizedPlanTest, "FrontRooms.Phone.Records.LocalizedPlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneLocalizedPlanTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("The in-memory settings cache is available"), GConfig)) return false;
    constexpr const TCHAR* Section = TEXT("FrontRooms");
    constexpr const TCHAR* Key = TEXT("Language");
    FString PreviousLanguage;
    const bool bHadLanguage = GConfig->GetString(Section, Key, PreviousLanguage, GGameUserSettingsIni);
    const auto* PreviousConfig = GConfig->FindConfigFile(GGameUserSettingsIni);
    const bool bWasDirty = PreviousConfig && PreviousConfig->Dirty;
    ON_SCOPE_EXIT
    {
        if (bHadLanguage) GConfig->SetString(Section, Key, *PreviousLanguage, GGameUserSettingsIni);
        else GConfig->RemoveKey(Section, Key, GGameUserSettingsIni);
        if (auto* File = GConfig->FindConfigFile(GGameUserSettingsIni)) File->Dirty = bWasDirty;
    };
    GConfig->SetString(Section, Key, TEXT("zh-Hans"), GGameUserSettingsIni);
    if (!TestEqual(TEXT("The fixture uses Simplified Chinese"), FrontRoomsPhoneText::Language(), FString(TEXT("zh-Hans"))))
        return false;

    // Original Unity station transcripts at c6fbf18f after DocumentBody strips heads and glow markup.
    struct FCase
    {
        bool bLocked;
        const TCHAR* BodyHash;
        const TCHAR* Note;
        const TCHAR* CappedNote;
        const TCHAR* Condition;
    };
    const FCase Cases[] = {
        {true, TEXT("D720964AA6A292F4BD15F9E670197777D16B404A"),
            TEXT("第 0 层 · 楼梯门已上锁。钥匙在保安台。"), TEXT("第 B10+ 层 · 楼梯门已上锁。钥匙在保安台。"), TEXT("key:stair:1")},
        {false, TEXT("2FA73BEB0232104D5FB8D91512BE477E8AABB002"),
            TEXT("第 0 层 · 走楼梯撤离，下一层。"), TEXT("第 B10+ 层 · 走楼梯撤离，下一层。"), TEXT("stairdoor:1")}
    };
    const FIntPoint Room(5, -3);
    const FIntPoint Route[] = {Room, Room + FIntPoint(1, 0)};
    FFrontRoomsPhoneMapCell Cell;
    Cell.Cell = Cell.Room = Room;

    for (const FCase& Case : Cases)
    {
        FFrontRoomsPhoneRecords Records;
        Records.EnterMapRoom(1, Room, Room, MakeArrayView(&Cell, 1), TEXT("SECURITY DESK"));
        Records.StoreStationPlan(1, Case.bLocked, MakeArrayView(&Cell, 1), Route, Room, false);
        Records.FileStationPlan(1, Case.bLocked);
        const auto* Document = Records.FindDocument(TEXT("plan:1:station"));
        if (!TestNotNull(TEXT("Station filing uses the original document ID"), Document)) return false;
        TestTrue(TEXT("Filing retains the actual floor and room on the plan"),
            Document->bPlan && Document->Floor == 1 && Document->SourceRoom == Room &&
            Document->RoomName == TEXT("SECURITY DESK"));
        TestEqual(TEXT("The filing uses the authored title"), Document->Title, FString(TEXT("疏散平面图 · 第 0 层")));
        TestEqual(TEXT("The note uses the authored instruction without its number"), Document->Note, FString(Case.Note));
        const FTCHARToUTF8 Body(*Document->Body);
        uint8 Hash[20];
        FSHA1::HashBuffer(Body.Get(), Body.Length(), Hash);
        TestEqual(TEXT("The complete filed body matches Unity's transcript"), BytesToHex(Hash, UE_ARRAY_COUNT(Hash)), FString(Case.BodyHash));
        TestEqual(TEXT("The original state-specific note condition remains"), Document->NoteUse, FName(Case.Condition));
        TestFalse(TEXT("The note remains unstruck before its condition happens"), Records.IsNoteUsed(*Document));
        Records.Happened(FName(Case.Condition));
        TestTrue(TEXT("The original condition strikes the note"), Records.IsNoteUsed(*Document));

        const auto* Map = Records.Floor(1);
        const FFrontRoomsPhoneMapMark StationMark{EFrontRoomsPhoneMapMark::Station, Room};
        TestTrue(TEXT("Filing preserves the stored route and station marker"),
            Map && Map->bHasPlan && Map->bRouteContinues && Map->YouAreHere == Room && Map->Route.Num() == 2 &&
            Map->Route[0] == Route[0] && Map->Route[1] == Route[1] && Map->Marks.Num() == 1 && Map->Marks[0] == StationMark);
        TestEqual(TEXT("Lost-help uses the authored capped floor and current instruction"),
            FrontRoomsPhonePlanText::NoteFor(TEXT("LEVEL B10+"), Case.bLocked, TEXT("zh-Hans")), FString(Case.CappedNote));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneSpotRowsTest, "FrontRooms.Phone.Map.SpotMarkRows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneSpotRowsTest::RunTest(const FString&)
{
    const FIntPoint Cell(-2, 1);
    FFrontRoomsPhoneFloorRecord Record;
    Record.Marks = {{EFrontRoomsPhoneMapMark::Exit, Cell},
        {EFrontRoomsPhoneMapMark::LockedDoor, Cell},
        {EFrontRoomsPhoneMapMark::Exit, Cell},
        {EFrontRoomsPhoneMapMark::StairDoor, Cell},
        {EFrontRoomsPhoneMapMark::DocumentSource, Cell}};
    const FIntPoint Sizes[] = {{5, 7}, {7, 5}, {5, 5}};
    FFrontRoomsPhoneMapLayout Layout;
    Layout.Origin = FIntPoint(48, 45);
    Layout.CellDots = 11;
    const auto Rows = Layout.SpotMarkTiles(Record, Sizes);
    if (!TestEqual(TEXT("Only one of each spot mark appears in the original order"), Rows.Num(), 3)) return false;
    TestTrue(TEXT("Exit, lock and stair glyphs share the cell with the source dot positions"),
        Rows[0].Kind == EFrontRoomsPhoneMapMark::Exit && Rows[0].Bounds.Min == FIntPoint(20, 26) &&
        Rows[1].Kind == EFrontRoomsPhoneMapMark::LockedDoor && Rows[1].Bounds.Min == FIntPoint(30, 25) &&
        Rows[2].Kind == EFrontRoomsPhoneMapMark::StairDoor && Rows[2].Bounds.Min == FIntPoint(38, 26));
    TestTrue(TEXT("Three clear dots separate each pair of glyphs"),
        Rows[1].Bounds.Min.X - Rows[0].Bounds.Max.X == 3 &&
        Rows[2].Bounds.Min.X - Rows[1].Bounds.Max.X == 3);

    const FIntPoint West = Cell + FIntPoint(-1, 0);
    const FIntPoint East = Cell + FIntPoint(1, 0);
    Record.Cells.Add(West, FFrontRoomsPhoneMapCell{West, West});
    Record.Cells.Add(Cell, FFrontRoomsPhoneMapCell{Cell, Cell});
    Record.Cells.Add(East, FFrontRoomsPhoneMapCell{East, East});
    const auto OwnerAt = [&](FIntPoint Dot)
    {
        return Record.Cells.FindChecked(Layout.CellAt(Dot)).Room;
    };
    const FIntPoint LeftGlyphCentre = Rows[0].Bounds.Min + Rows[0].Bounds.Size() / 2;
    const FIntPoint RightGlyphCentre = Rows[2].Bounds.Min + Rows[2].Bounds.Size() / 2;
    TestTrue(TEXT("Outer glyphs actually extend into separately owned neighbouring cells"),
        Layout.CellAt(LeftGlyphCentre) == West && Layout.CellAt(RightGlyphCentre) == East &&
        OwnerAt(LeftGlyphCentre) != OwnerAt(RightGlyphCentre));
    for (const auto& Tile : Rows)
        TestTrue(TEXT("Every member of the row uses its source cell ownership and ink"),
            Tile.InkAnchor == Layout.At(Layout.CellCentre(Cell)) && OwnerAt(Tile.InkAnchor) == Cell);

    Record.Exits.Add(Cell + FIntPoint(0, 1));
    Record.Stairs.Add(Cell);
    const auto WithPlan = Layout.SpotMarkTiles(Record, Sizes);
    TestTrue(TEXT("A nearby plan glyph covers that observation while the lock remains independently visible"),
        WithPlan.Num() == 1 && WithPlan[0].Kind == EFrontRoomsPhoneMapMark::LockedDoor &&
        WithPlan[0].Bounds.Min == FIntPoint(29, 25));
    return !HasAnyErrors();
}

#endif
