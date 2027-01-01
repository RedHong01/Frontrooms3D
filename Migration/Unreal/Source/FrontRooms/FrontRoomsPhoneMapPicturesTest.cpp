#include "FrontRoomsPhoneHeldLcd.h"
#include "FrontRoomsPhoneLcdOptics.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsRuleGoldens.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

// The phone's Map page against Unity's, every dot from the floor switcher to the soft keys (Goldens/phone-map.txt): real floors from the
// reception on and made-up ones, the legend's rows, both sizes of type and ten languages. The phone here files the same rooms, plans,
// marks and stamps in the same order, so its records are compared too.
namespace
{
    /** A line of the comparison file, read from left to right. */
    struct FMapLine
    {
        TArray<FString> Parts;
        int32 At = 1;

        FString Word() { return Parts.IsValidIndex(At) ? Parts[At++] : FString(); }
        int32 Number() { return FCString::Atoi(*Word()); }
        bool Flag() { return Number() != 0; }
        FIntPoint Cell() { const int32 X = Number(); return {X, Number()}; }
        TArray<FIntPoint> Cells() { TArray<FIntPoint> Result; for (int32 Left = Number(); Left > 0; --Left) Result.Add(Cell()); return Result; }
        void Edges(FFrontRoomsPhoneMapCell& Into)
        {
            const int32 Value = Number();
            const auto Edge = [Value](int32 Place) { return static_cast<EFrontRoomsPhoneMapEdge>(Value / Place % 10); };
            Into.East = Edge(1000);
            Into.North = Edge(100);
            Into.West = Edge(10);
            Into.South = Edge(1);
        }
    };

    void Enter(FFrontRoomsPhoneRecords& Records, FMapLine& Line)
    {
        const FIntPoint Room = Line.Cell();
        const FString Name = Line.Word().Replace(TEXT("_"), TEXT(" "));
        TArray<FFrontRoomsPhoneMapCell> Cells;
        for (int32 Left = Line.Number(); Left > 0; --Left)
        {
            auto& Cell = Cells.AddDefaulted_GetRef();
            Cell.Cell = Line.Cell();
            Cell.Room = Room;
            Line.Edges(Cell);
        }
        Records.EnterMapRoom(1, Room, Room, Cells, Name);
    }

    void StorePlan(FFrontRoomsPhoneRecords& Records, FMapLine& Line)
    {
        FFrontRoomsPhoneMapPlan Plan;
        Plan.bStored = Line.Flag();
        Plan.bRouteContinues = Line.Flag();
        const bool bReader = Line.Flag();
        const FIntPoint Reader = Line.Cell();
        if (bReader) Plan.YouAreHere = Reader;
        for (int32 Left = Line.Number(); Left > 0; --Left)
        {
            auto& Cell = Plan.Cells.AddDefaulted_GetRef();
            Cell.Cell = Line.Cell();
            Cell.Room = Line.Cell();
            Line.Edges(Cell);
        }
        Plan.Route = Line.Cells();
        Plan.Exits = Line.Cells();
        Plan.Stairs = Line.Cells();
        Records.StoreMapPlan(MoveTemp(Plan));
    }

    /** What the phone holds differently from Unity's, in a few words. */
    FString Compare(const FFrontRoomsPhoneFloorRecord& Held, FMapLine& Line)
    {
        FString Wrong;
        const auto Same = [&Wrong](bool bSame, const TCHAR* What) { if (!bSame) Wrong += FString(TEXT(" ")) + What; };
        Same(Held.bHasPlan == Line.Flag(), TEXT("plan"));
        Same(Held.bRouteContinues == Line.Flag(), TEXT("continues"));
        const bool bCurrent = Line.Flag();
        const FIntPoint Current = Line.Cell();
        Same(bCurrent == Held.CurrentRoom.IsSet() && (!bCurrent || *Held.CurrentRoom == Current), TEXT("room"));
        const bool bReader = Line.Flag();
        const FIntPoint Reader = Line.Cell();
        Same(bReader == Held.YouAreHere.IsSet() && (!bReader || *Held.YouAreHere == Reader), TEXT("reader"));
        Same(Held.bStoredByTerminal == Line.Flag(), TEXT("stored"));
        const int32 Cells = Line.Number();
        Same(Held.Cells.Num() == Cells, TEXT("cells"));
        bool bCells = true;
        for (int32 Left = Cells; Left > 0; --Left)
        {
            FFrontRoomsPhoneMapCell Cell;
            Cell.Cell = Line.Cell();
            Cell.Room = Line.Cell();
            Line.Edges(Cell);
            const auto* Known = Held.Cells.Find(Cell.Cell);
            bCells &= Known && *Known == Cell && Held.WalkedCells.Contains(Cell.Cell) == Line.Flag();
        }
        Same(bCells, TEXT("edges"));
        const auto Rooms = Line.Cells();
        Same(Held.WalkedRooms.Num() == Rooms.Num() && Held.WalkedRooms.Includes(TSet<FIntPoint>(Rooms)), TEXT("walked"));
        Same(Held.Trail == Line.Cells(), TEXT("trail"));
        Same(Held.Route == Line.Cells(), TEXT("route"));
        Same(Held.Exits == Line.Cells(), TEXT("exits"));
        Same(Held.Stairs == Line.Cells(), TEXT("stairs"));
        TArray<FFrontRoomsPhoneMapMark> Marks;
        for (int32 Left = Line.Number(); Left > 0; --Left)
        {
            const auto Kind = static_cast<EFrontRoomsPhoneMapMark>(Line.Number());
            Marks.Add({Kind, Line.Cell()});
        }
        Same(Held.Marks == Marks, TEXT("marks"));
        const int32 Stamped = Line.Number();
        bool bStamps = Held.Stamps.Num() == Stamped;
        for (int32 Left = Stamped; Left > 0; --Left)
        {
            const FIntPoint Room = Line.Cell();
            bStamps &= Held.Stamps.FindRef(Room) == Line.Number();
        }
        Same(bStamps, TEXT("stamps"));
        return Wrong;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneMapPicturesTest, "FrontRooms.Phone.Map.Pictures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneMapPicturesTest::RunTest(const FString&)
{
    TArray<FString> Lines;
    if (!TestTrue(TEXT("Unity's pictures of the map"), FFileHelper::LoadFileToStringArray(Lines, *(FrontRoomsRuleGoldens::DefaultFolder() / TEXT("phone-map.txt")))))
        return false;
    // -PhoneMapPictures=<file> keeps every picture, as the exporter's -frontRoomsPhonePictures does: width, height, then a byte a dot.
    FString Keep;
    FParse::Value(FCommandLine::Get(), TEXT("PhoneMapPictures="), Keep);
    const TUniquePtr<FArchive> Kept(Keep.IsEmpty() ? nullptr : IFileManager::Get().CreateFileWriter(*Keep));

    FFrontRoomsPhoneRecords Records;
    int32 Record = INDEX_NONE, States = 0, Pictures = 0;
    TMap<FString, int32> Wrong;
    const TCHAR* const Bands[] = {TEXT("switcher"), TEXT("legend"), TEXT("map"), TEXT("foot")};
    for (const FString& Text : Lines)
    {
        FMapLine Line;
        if (Text.IsEmpty() || Text.StartsWith(TEXT("#"))) continue;
        Text.ParseIntoArray(Line.Parts, TEXT(" "));
        switch (Text[0])
        {
        case TEXT('N'): Records.Clear(); Record = Line.Number(); break;
        case TEXT('E'): Enter(Records, Line); break;
        case TEXT('P'): StorePlan(Records, Line); break;
        case TEXT('M'):
        {
            const auto Kind = static_cast<EFrontRoomsPhoneMapMark>(Line.Number());
            Records.AddMapMark(1, Kind, Line.Cell());
            break;
        }
        case TEXT('S'):
        {
            const FIntPoint Room = Line.Cell();
            Records.ToggleMapStamp(1, Room, static_cast<EFrontRoomsPhoneMapStamp>(Line.Number()));
            break;
        }
        case TEXT('F'):
        {
            ++States;
            const auto* Held = Records.Floor(1);
            const FString Differs = Held ? Compare(*Held, Line) : FString(TEXT(" nothing"));
            if (!Differs.IsEmpty()) AddError(FString::Printf(TEXT("Record %d, state %d, is held differently:%s"), Record, States, *Differs));
            break;
        }
        case TEXT('D'):
        {
            FFrontRoomsPhoneLcdFrame Frame;
            Frame.RecordRevision = Records.GetRevision();
            Frame.TypeScale = Line.Number();
            Frame.Language = Line.Word();
            Frame.DotDensity = Frame.Language == TEXT("ja") || Frame.Language == TEXT("ko") || Frame.Language.StartsWith(TEXT("zh")) ? 2 : 1;
            Frame.MapLegend = Line.Number();
            Frame.MapZoom = Line.Number();
            const bool bFollow = Line.Flag();
            const FIntPoint Centre = Line.Cell();
            if (!bFollow) Frame.MapPan = FVector2D(Centre) / 8.;
            Frame.bShowCurrent = Line.Flag();
            Frame.bGarbleMap = Line.Flag();
            Frame.MapBearing = Line.Number();
            Frame.bMapArrowOff = Line.Flag();
            Frame.bLegendArrow = Line.Flag();
            Frame.bTouchPalette = Line.Flag();
            Frame.ArmedStamp = Line.Number();
            const int32 Warning = Line.Number();
            Frame.bLow = Warning == 1;
            Frame.bRecharge = Warning == 2;
            Line.Word();
            const int32 Under = Line.Number(), Top = Line.Number(), Name = Line.Number();
            TArray<uint8> Dots = FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
            const int32 Row = FrontRoomsPhoneLcdOptics::Width * Frame.DotDensity * Frame.DotDensity;
            if (!TestEqual(TEXT("The size of the picture"), Dots.Num(), Row * FrontRoomsPhoneLcdOptics::Height)) return false;
            for (uint8& Dot : Dots) Dot = Dot == 0 ? 0 : Dot == FrontRoomsPhoneHeldLcd::PatternDot ? 2 : 1;
            if (Kept)
            {
                int32 Size[] = {FrontRoomsPhoneLcdOptics::Width * Frame.DotDensity, FrontRoomsPhoneLcdOptics::Height * Frame.DotDensity};
                Kept->Serialize(Size, sizeof(Size));
                Kept->Serialize(Dots.GetData(), Dots.Num());
            }
            ++Pictures;
            const int32 Edges[] = {FrontRoomsPhoneLcdOptics::MatrixTop, Under, Top, Name - 1, FrontRoomsPhoneLcdOptics::Height};
            for (int32 Band = 0; Band < UE_ARRAY_COUNT(Bands); ++Band)
            {
                uint64 Hash = 14695981039346656037ull;
                for (int32 Index = Edges[Band] * Row; Index < Edges[Band + 1] * Row; ++Index) Hash = (Hash ^ Dots[Index]) * 1099511628211ull;
                const FString& Unity = Line.Parts[Line.Parts.Num() - UE_ARRAY_COUNT(Bands) + Band];
                if (FString::Printf(TEXT("%016llx"), Hash) == Unity) continue;
                int32& Count = Wrong.FindOrAdd(FString::Printf(TEXT("%s in %s, type %d"), Bands[Band], *Frame.Language, Frame.TypeScale));
                if (Count++ == 0) AddInfo(FString::Printf(TEXT("Record %d, picture %d differs in its %s: %s"), Record, Pictures, Bands[Band], *Text.Left(180)));
            }
            break;
        }
        default: break;
        }
    }
    for (const auto& [What, Count] : Wrong) AddError(FString::Printf(TEXT("%d pictures differ in the %s"), Count, *What));
    AddInfo(FString::Printf(TEXT("%d pictures of the map after %d states of the phone's records"), Pictures, States));
    return TestTrue(TEXT("All of Unity's pictures were compared"), Pictures > 1000 && States > 150) && !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneMapFingerTest, "FrontRooms.Phone.Map.Finger",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneMapFingerTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world for the phone"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Host = World->SpawnActor<AActor>();
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Host);
    auto* Visuals = NewObject<UFrontRoomsPhoneVisualsComponent>(Host);
    Phone->RegisterComponent();
    Visuals->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    // A hall of 20 by 16 cells, which fits the glass only at the widest zoom, and a cupboard at its east side.
    TArray<FFrontRoomsPhoneMapCell> Hall;
    for (int32 Y = 0; Y < 16; ++Y)
        for (int32 X = 0; X < 20; ++X) Hall.AddDefaulted_GetRef().Cell = {X, Y};
    FFrontRoomsPhoneMapCell Cupboard;
    Cupboard.Cell = {20, 0};
    const FIntPoint HallRoom(0, 0), CupboardRoom(20, 0);
    Phone->SetRecordFloor(1);
    Phone->EnterMapRoom(1, CupboardRoom, CupboardRoom, MakeArrayView(&Cupboard, 1), TEXT("ROOM"));
    Phone->EnterMapRoom(1, HallRoom, HallRoom, Hall, TEXT("HALL"));
    const auto Frame = [&]
    {
        Visuals->RefreshPhone(Phone, nullptr, nullptr, true);
        Visuals->bWasRaised = Phone->IsRaised();   // As the drawing leaves it, for which there is no camera here.
    };
    const auto Raise = [&]
    {
        Phone->HandlePhoneInput(true, true);
        Phone->HandlePhoneInput(false, true);
        Phone->TickPhone({}, 0.f, 1.f, true);
        Frame();
        return Phone->IsRaised();
    };
    if (!TestTrue(TEXT("The phone comes up"), Raise())) return false;

    // Where a cell's middle stands on the glass.
    const auto Dot = [&](FIntPoint Cell)
    {
        const auto View = Visuals->MapOnGlass();
        return FIntPoint(View->originX + Cell.X * View->cell + View->cell / 2, View->originY - Cell.Y * View->cell - View->cell / 2);
    };
    const auto Stamps = [&](FIntPoint Room) { return int32(Phone->GetRecords().Floor(1)->Stamps.FindRef(Room)); };
    Visuals->MapZoom = 0;
    const int32 Key = int32(EFrontRoomsPhoneMapStamp::Key);
    for (const int32 Legend : {int32(INDEX_NONE), 3})
    {
        const FString How = Legend == INDEX_NONE ? TEXT("without the legend") : TEXT("under the legend");
        Visuals->LastRaisedLcd = FFrontRoomsPhoneLcdFrame{};
        Visuals->LastRaisedLcd->MapLegend = Legend;
        const auto View = Visuals->MapOnGlass();
        TestEqual(TEXT("The map begins under the switcher, or under the legend's three rows, ") + How, View->area.y, Legend == INDEX_NONE ? 28 : 71);
        TestTrue(TEXT("A finger above it is not on the map, one below is, ") + How,
            (Visuals->HitPhonePointer(FVector2D(72., View->area.y - 2.)).Target == UFrontRoomsPhoneVisualsComponent::EPointerTarget::None) == (Legend != INDEX_NONE) &&
            Visuals->HitPhonePointer(FVector2D(72., View->area.y + 1.)).Target == UFrontRoomsPhoneVisualsComponent::EPointerTarget::Map);
        Visuals->ArmedStamp = Key;
        TestTrue(TEXT("The picked stamp goes onto the room under the finger, ") + How,
            Visuals->TapPhoneMap(Dot(CupboardRoom)) && Stamps(CupboardRoom) == 1 << Key && Stamps(HallRoom) == 0 && Visuals->ArmedStamp == INDEX_NONE);
        // Its tile is wider than the cupboard, so this dot lies over the hall.
        TestTrue(TEXT("A tap on any part of its tile takes it off again, ") + How, Visuals->TapPhoneMap(Dot(CupboardRoom) - FIntPoint(5, 0)) && Stamps(CupboardRoom) == 0);
    }

    // Dragged to a corner, out to where the whole floor shows and in again: the map comes up where the wide view stood.
    Visuals->LastRaisedLcd.Reset();
    Visuals->MapZoom = 2;
    Visuals->MapPan = FVector2D(0., 0.);
    for (const int32 Step : {-1, -1, 1, 1}) Visuals->HandleRecordStep(Step);
    TestTrue(TEXT("Zooming out and in leaves the map in the middle"), Visuals->MapPan && Visuals->MapPan->Equals(FVector2D(10.5, 8.), .01));

    // What was dragged and picked lasts until the phone goes down.
    Visuals->MapPan = FVector2D(0., 0.);
    Visuals->ArmedStamp = Key;
    Frame();
    TestTrue(TEXT("While the phone is up the map stays where it was dragged to"), Visuals->MapPan && Visuals->ArmedStamp == Key);
    Phone->HandlePhoneInput(true, true);
    Phone->HandlePhoneInput(false, true);
    Phone->TickPhone({}, 0.f, 1.f, true);
    Frame();
    TestTrue(TEXT("The phone goes down and comes up"), !Phone->IsRaised() && Raise());
    TestTrue(TEXT("The next raise shows the player's own room, with no stamp picked"), !Visuals->MapPan && Visuals->ArmedStamp == INDEX_NONE);
    return !HasAnyErrors();
}

#endif
