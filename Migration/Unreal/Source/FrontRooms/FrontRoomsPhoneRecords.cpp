#include "FrontRoomsPhoneRecords.h"

#include "Algo/Reverse.h"

namespace
{
    FString FloorTitle(int32 Floor)
    {
        return Floor <= 1 ? FString(TEXT("LEVEL 0")) : FString::Printf(TEXT("LEVEL B%d"), Floor - 1);
    }
}

void FFrontRoomsPhoneRecords::Clear()
{
    Floors.Reset();
    Documents.Reset();
    Conditions.Reset();
    ++Revision;
}

FName FFrontRoomsPhoneRecords::StairKeyCondition(int32 Floor)
{
    return FName(*FString::Printf(TEXT("key:stair:%d"), Floor));
}

FName FFrontRoomsPhoneRecords::StairDoorCondition(int32 Floor)
{
    return FName(*FString::Printf(TEXT("stairdoor:%d"), Floor));
}

void FFrontRoomsPhoneRecords::StoreStationPlan(int32 Floor, bool bExitLocked, TConstArrayView<FFrontRoomsPhoneMapCell> Cells,
    TConstArrayView<FIntPoint> Route, TOptional<FIntPoint> YouAreHere, bool bFileDocument)
{
    if (Floor < 1) return;
    FFrontRoomsPhoneMapPlan Plan;
    Plan.Floor = Floor;
    Plan.Cells.Append(Cells.GetData(), Cells.Num());
    Plan.Route.Append(Route.GetData(), Route.Num());
    Plan.YouAreHere = YouAreHere;
    Plan.bRouteContinues = true;
    if (!Cells.IsEmpty()) Plan.StationRoom = Cells[0].Room;
    StoreMapPlan(MoveTemp(Plan));
    if (bFileDocument) FileStationPlan(Floor, bExitLocked);
}

void FFrontRoomsPhoneRecords::FileStationPlan(int32 Floor, bool bExitLocked)
{
    if (Floor < 1) return;
    const FString Id = FString::Printf(TEXT("plan:%d:station"), Floor);
    if (FindDocument(Id)) return;

    // FrontRoomsInspectCatalog's station placard transcripts. Like PhoneFilePlan,
    // the reader skips transcript markup and keeps the printed prose.
    const TCHAR* Instruction = bExitLocked ? TEXT("STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
        : TEXT("EXIT BY STAIR, ONE FLOOR DOWN.");
    const FString Level = FloorTitle(Floor);
    FFrontRoomsPhoneDocument Document;
    Document.Id = Id;
    Document.Title = TEXT("EVACUATION PLAN · ") + Level;
    Document.Floor = Floor;
    Document.bPlan = true;
    Document.Note = Level + TEXT(" · ") + Instruction;
    Document.NoteUse = bExitLocked ? StairKeyCondition(Floor) : StairDoorCondition(Floor);
    Document.Illustration = FSoftObjectPath(bExitLocked
        ? TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Room.Prop_EvacPlan_A_Room")
        : TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_RoomPhase0.Prop_EvacPlan_A_RoomPhase0"));
    const TCHAR* ExitLabel = bExitLocked ? TEXT("EXIT (over the stair door, padlocked)") : TEXT("EXIT (over the stair door)");
    Document.Body = FString::Printf(
        TEXT("%s\nYOU ARE HERE\nSECURITY DESK\nNO REENTRY (the door into this floor)\n%s\nSTAIR A\n")
        TEXT("LEGEND: YOU ARE HERE · STAIR (EXIT), ONE FLOOR DOWN · %sWALL ARROWS, POINT THE WAY OUT\n")
        TEXT("BEYOND BREAK: NOT TO SCALE\nTHIS FLOOR MAY DIFFER FROM PLAN\n")
        TEXT("IN CASE OF ALARM\nON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.\n")
        TEXT("1 WALK, DO NOT RUN.\n2 CLOSE DOORS BEHIND YOU.\n3 IF THE LIGHTS DIM, LEAVE THE AREA.\n4 %s\n")
        TEXT("%s · SHEET A-2 OF 4 · PRINTED 11/89"),
        *Document.Title, ExitLabel, bExitLocked ? TEXT("SECURITY DESK (KEY) · ") : TEXT(""), Instruction, *Level);
    File(MoveTemp(Document));
}

void FFrontRoomsPhoneRecords::StoreMapPlan(FFrontRoomsPhoneMapPlan Plan)
{
    if (Plan.Floor < 1) return;
    FFrontRoomsPhoneFloorRecord& Record = Floors.FindOrAdd(Plan.Floor);
    Record.bHasPlan = true;
    for (const FFrontRoomsPhoneMapCell& Cell : Plan.Cells)
    {
        Record.PlanCells.Add(Cell.Cell, Cell);
        if (!Record.WalkedCells.Contains(Cell.Cell)) Record.Cells.Add(Cell.Cell, Cell);
    }
    if (!Plan.Route.IsEmpty())
    {
        Record.Route = MoveTemp(Plan.Route);
        Record.bRouteContinues = Plan.bRouteContinues;
    }
    if (Plan.YouAreHere.IsSet()) Record.YouAreHere = Plan.YouAreHere;
    for (FIntPoint Cell : Plan.Exits) Record.Exits.AddUnique(Cell);
    for (FIntPoint Cell : Plan.Stairs) Record.Stairs.AddUnique(Cell);
    if (Plan.StationRoom.IsSet()) Record.Marks.AddUnique({ EFrontRoomsPhoneMapMark::Station, *Plan.StationRoom });
    ++Revision;
}

void FFrontRoomsPhoneRecords::FileChargerCard(int32 Floor)
{
    // Text from the authored paper_charger_card transcript.
    FFrontRoomsPhoneDocument Document;
    Document.Id = TEXT("paper:charger_card");
    Document.Title = TEXT("HALVERSON VISITOR · CHARGER");
    Document.Body =
        TEXT("1 Charge in the cradle at any wall outlet.\n")
        TEXT("2 Red lamp: fast, to about three quarters. Green lamp: slow, to full.\n")
        TEXT("3 Lift the VISITOR out at any time. It cannot be used in the cradle.\n")
        TEXT("4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10\u00a0ft (3\u00a0m), ")
        TEXT("the low-battery tone about 20\u00a0ft (6\u00a0m). Nothing else on the VISITOR carries.");
    Document.Illustration = FSoftObjectPath(
        TEXT("/Game/FrontRooms/UnityImported/Textures/Print/PhoneCard/phone_card_print.phone_card_print"));
    Document.Note = TEXT("Charge in the cradle at any wall outlet.");
    Document.NoteUse = TEXT("dock");
    Document.Floor = FMath::Max(1, Floor);
    File(MoveTemp(Document));
}

void FFrontRoomsPhoneRecords::WalkMapCell(int32 Number, const FFrontRoomsPhoneMapCell& Cell, FString RoomName)
{
    if (Number < 1) return;
    FFrontRoomsPhoneFloorRecord& Record = Floors.FindOrAdd(Number);
    const FFrontRoomsPhoneMapCell* Old = Record.Cells.Find(Cell.Cell);
    bool bChanged = RememberRoom(Record, Cell.Room, Cell.Cell, RoomName);
    if (!Old || *Old != Cell || !Record.WalkedCells.Contains(Cell.Cell))
    {
        Record.Cells.Add(Cell.Cell, Cell);
        Record.WalkedCells.Add(Cell.Cell);
        bChanged = true;
    }
    if (bChanged) ++Revision;
}

bool FFrontRoomsPhoneRecords::RememberRoom(FFrontRoomsPhoneFloorRecord& Record, FIntPoint Room, FIntPoint At, const FString& Name)
{
    bool bChanged = !Record.Current.IsSet() || *Record.Current != At || !Record.CurrentRoom.IsSet() || *Record.CurrentRoom != Room;
    Record.Current = At;
    Record.CurrentRoom = Room;
    if (const FString* Previous = Record.RoomNames.Find(Room); !Name.IsEmpty() && (!Previous || *Previous != Name))
    {
        Record.RoomNames.Add(Room, Name);
        bChanged = true;
    }
    if (Record.Trail.IsEmpty() || Record.Trail.Last() != Room)
    {
        Record.Trail.Add(Room);
        constexpr int32 TrailCap = 24;
        if (Record.Trail.Num() > TrailCap) Record.Trail.RemoveAt(0, 1, EAllowShrinking::No);
        bChanged = true;
    }
    return bChanged;
}

void FFrontRoomsPhoneRecords::EnterMapRoom(int32 Floor, FIntPoint Room, FIntPoint At,
    TConstArrayView<FFrontRoomsPhoneMapCell> Cells, FString Name)
{
    if (Floor < 1) return;
    FFrontRoomsPhoneFloorRecord& Record = Floors.FindOrAdd(Floor);
    bool bChanged = RememberRoom(Record, Room, At, Name);
    if (!Cells.IsEmpty())
    {
        TSet<FIntPoint> Here;
        for (FFrontRoomsPhoneMapCell Cell : Cells)
        {
            Cell.Room = Room;
            Here.Add(Cell.Cell);
            const FFrontRoomsPhoneMapCell* Previous = Record.Cells.Find(Cell.Cell);
            if (!Previous || *Previous != Cell || !Record.WalkedCells.Contains(Cell.Cell))
            {
                Record.WalkedCells.Add(Cell.Cell);
                Record.Cells.Add(Cell.Cell, Cell);
                bChanged = true;
            }
        }

        // A changed room reveals only its new geometry. Restore paper evidence for cells it relinquished.
        for (auto It = Record.WalkedCells.CreateIterator(); It; ++It)
        {
            const FIntPoint Cell = *It;
            const auto* Visible = Record.Cells.Find(Cell);
            if (!Visible || Visible->Room != Room || Here.Contains(Cell)) continue;
            It.RemoveCurrent();
            if (const auto* Plan = Record.PlanCells.Find(Cell)) Record.Cells.Add(Cell, *Plan);
            else Record.Cells.Remove(Cell);
            bChanged = true;
        }
    }
    if (bChanged) ++Revision;
}

bool FFrontRoomsPhoneRecords::ToggleMapStamp(int32 Floor, FIntPoint Room, EFrontRoomsPhoneMapStamp Stamp)
{
    FFrontRoomsPhoneFloorRecord* Record = Floors.Find(Floor);
    const uint8 Index = static_cast<uint8>(Stamp);
    if (!Record || Index > static_cast<uint8>(EFrontRoomsPhoneMapStamp::Question)) return false;
    bool bKnown = false;
    for (const auto& Pair : Record->Cells)
    {
        if (Pair.Value.Room == Room)
        {
            bKnown = true;
            break;
        }
    }
    if (!bKnown) return false;
    uint8& Mask = Record->Stamps.FindOrAdd(Room);
    Mask ^= static_cast<uint8>(1 << Index);
    if (Mask == 0) Record->Stamps.Remove(Room);
    ++Revision;
    return true;
}

void FFrontRoomsPhoneRecords::AddMapMark(int32 Floor, EFrontRoomsPhoneMapMark Kind, FIntPoint Address)
{
    if (Floor < 1) return;
    FFrontRoomsPhoneFloorRecord& Record = Floors.FindOrAdd(Floor);
    const FFrontRoomsPhoneMapMark Mark{ Kind, Address };
    if (Record.Marks.Contains(Mark)) return;
    Record.Marks.Add(Mark);
    ++Revision;
}

void FFrontRoomsPhoneRecords::File(FFrontRoomsPhoneDocument Document)
{
    if (const int32 Index = Documents.IndexOfByPredicate([&](const auto& Entry) { return Entry.Id == Document.Id; });
        Index != INDEX_NONE)
    {
        Document.bOpened = Documents[Index].bOpened;
        Documents[Index] = MoveTemp(Document);
    }
    else
    {
        Documents.Add(MoveTemp(Document));
    }
    ++Revision;
}

void FFrontRoomsPhoneRecords::Happened(FName Condition)
{
    if (Condition.IsNone() || Conditions.Contains(Condition)) return;
    Conditions.Add(Condition);
    ++Revision;
}

void FFrontRoomsPhoneRecords::OpenDocument(FStringView Id)
{
    if (auto* Document = Documents.FindByPredicate([Id](const auto& Entry) { return FStringView(Entry.Id) == Id; });
        Document && !Document->bOpened)
    {
        Document->bOpened = true;
        ++Revision;
    }
}

const FFrontRoomsPhoneDocument* FFrontRoomsPhoneRecords::FindDocument(FStringView Id) const
{
    return Documents.FindByPredicate([Id](const auto& Entry) { return FStringView(Entry.Id) == Id; });
}

TArray<const FFrontRoomsPhoneDocument*> FFrontRoomsPhoneRecords::List(bool bNotes) const
{
    TArray<const FFrontRoomsPhoneDocument*> View;
    TSet<FString> EarlierNotes;
    for (const auto& Document : Documents)
    {
        if (bNotes)
        {
            if (Document.Note.IsEmpty()) continue;
            const FString Key = FString::Printf(TEXT("%d\n%s"), Document.Floor, *Document.Note.TrimStartAndEnd());
            if (EarlierNotes.Contains(Key)) continue;
            EarlierNotes.Add(Key);
        }
        View.Add(&Document);
    }
    Algo::Reverse(View);
    return View;
}

bool FFrontRoomsPhoneRecords::IsNoteUsed(const FFrontRoomsPhoneDocument& Document) const
{
    const FString Note = Document.Note.TrimStartAndEnd();
    return !Note.IsEmpty() && Documents.ContainsByPredicate([&](const auto& Entry)
    {
        return Entry.Floor == Document.Floor && Entry.Note.TrimStartAndEnd() == Note && Conditions.Contains(Entry.NoteUse);
    });
}

int32 FFrontRoomsPhoneRecords::StepFloor(int32 From, int32 Direction, int32 VisitedFloor) const
{
    TArray<int32> Shown{ FMath::Max(1, VisitedFloor) };
    for (const auto& Entry : Floors)
        if (!Entry.Value.Cells.IsEmpty()) Shown.AddUnique(Entry.Key);
    Shown.Sort();
    const int32 At = FMath::Max(0, Shown.IndexOfByKey(From));
    return Shown[FMath::Clamp(At + FMath::Sign(Direction), 0, Shown.Num() - 1)];
}
