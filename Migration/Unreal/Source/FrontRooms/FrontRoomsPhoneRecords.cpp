#include "FrontRoomsPhoneRecords.h"
#include "FrontRoomsPhonePlanText.h"

#include "Algo/Reverse.h"

void FFrontRoomsPhoneFloorRecord::PutCell(const FFrontRoomsPhoneMapCell& Cell)
{
    const auto* Old = Cells.Find(Cell.Cell);
    if (!Old || Old->Room != Cell.Room)
    {
        RemoveCell(Cell.Cell);
        RoomCells.FindOrAdd(Cell.Room).Add(Cell.Cell);
    }
    Cells.Add(Cell.Cell, Cell);
}

void FFrontRoomsPhoneFloorRecord::RemoveCell(FIntPoint Cell)
{
    FFrontRoomsPhoneMapCell Old;
    if (!Cells.RemoveAndCopyValue(Cell, Old)) return;
    auto& Room = RoomCells.FindChecked(Old.Room);
    Room.RemoveSingle(Cell);
    if (Room.IsEmpty()) RoomCells.Remove(Old.Room);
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
    TConstArrayView<FIntPoint> Route, TOptional<FIntPoint> YouAreHere, bool bFileDocument, bool bStored)
{
    if (Floor < 1) return;
    FFrontRoomsPhoneMapPlan Plan;
    Plan.Floor = Floor;
    Plan.Cells.Append(Cells.GetData(), Cells.Num());
    Plan.Route.Append(Route.GetData(), Route.Num());
    Plan.YouAreHere = YouAreHere;
    Plan.bRouteContinues = true;
    Plan.bStored = bStored;
    if (!Cells.IsEmpty()) Plan.StationRoom = Cells[0].Room;
    StoreMapPlan(MoveTemp(Plan));
    if (bFileDocument) FileStationPlan(Floor, bExitLocked);
}

void FFrontRoomsPhoneRecords::FileStationPlan(int32 Floor, bool bExitLocked)
{
    if (Floor < 1) return;
    const FString Id = FString::Printf(TEXT("plan:%d:station"), Floor);
    if (FindDocument(Id)) return;

    // The LOCKED and Phase 0 station transcripts both print LEVEL 0. The record
    // floor and the condition still refer to the actual floor the player read it on.
    using namespace FrontRoomsPhonePlanText;
    const FString Language = FrontRoomsPhoneText::Language();
    const FString Level = TEXT("LEVEL 0");

    TArray<FString> Body;
    for (const auto& Line : StationPrint(bExitLocked))
        if (!Line.bHeading) Body.Add(FrontRoomsPhoneText::Translate(Line.English, Language));
    FFrontRoomsPhoneDocument Document;
    Document.Id = Id;
    Document.Title = Body[0];
    Document.Body = FString::Join(Body, TEXT("\n"));
    Document.Floor = Floor;
    Document.bPlan = true;
    Document.Note = NoteFor(Level, bExitLocked, Language);
    Document.NoteUse = bExitLocked ? StairKeyCondition(Floor) : StairDoorCondition(Floor);
    Document.Illustration = FSoftObjectPath(StationPrintArt(bExitLocked));
    SetRoom(Document, Floors.Find(Floor));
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
        if (!Record.WalkedCells.Contains(Cell.Cell)) Record.PutCell(Cell);
    }
    if (!Plan.Route.IsEmpty())
    {
        Record.Route = MoveTemp(Plan.Route);
        Record.bRouteContinues = Plan.bRouteContinues;
    }
    if (Plan.YouAreHere.IsSet())
    {
        Record.YouAreHere = Plan.YouAreHere;
        Record.bStoredByTerminal = Plan.bStored;
    }
    for (FIntPoint Cell : Plan.Exits) Record.Exits.AddUnique(Cell);
    for (FIntPoint Cell : Plan.Stairs) Record.Stairs.AddUnique(Cell);
    if (Plan.StationRoom.IsSet()) Record.Marks.AddUnique({ EFrontRoomsPhoneMapMark::Station, *Plan.StationRoom });
    ++Revision;
}

void FFrontRoomsPhoneRecords::FileChargerCard(int32 Floor)
{
    // FrontRooms3DGame.PhoneFileChargerCard files the four translated transcript lines at read time.
    const FString Language = FrontRoomsPhoneText::Language();
    const TCHAR* Transcript[] = {
        TEXT("1 Charge in the cradle at any wall outlet."),
        TEXT("2 Red lamp: fast, to about three quarters. Green lamp: slow, to full."),
        TEXT("3 Lift the VISITOR out at any time. It cannot be used in the cradle."),
        TEXT("4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10\u00a0ft (3\u00a0m), ")
        TEXT("the low-battery tone about 20\u00a0ft (6\u00a0m). Nothing else on the VISITOR carries.")
    };
    TArray<FString> Lines;
    Lines.Reserve(UE_ARRAY_COUNT(Transcript));
    for (const TCHAR* Line : Transcript) Lines.Add(FrontRoomsPhoneText::Translate(Line, Language));

    FFrontRoomsPhoneDocument Document;
    Document.Id = TEXT("paper:charger_card");
    Document.Title = FrontRoomsPhoneText::Translate(TEXT("HALVERSON VISITOR · CHARGER"), Language);
    Document.Body = FString::Join(Lines, TEXT("\n"));
    Document.Illustration = FSoftObjectPath(
        TEXT("/Game/FrontRooms/UnityImported/Textures/Print/PhoneCard/phone_card_print.phone_card_print"));
    const FString& Item = Lines[0];
    int32 NoteStart = 0;
    while (NoteStart < Item.Len() && FChar::IsDigit(Item[NoteStart])) ++NoteStart;
    if (NoteStart > 0)
        while (NoteStart < Item.Len() && FChar::IsWhitespace(Item[NoteStart])) ++NoteStart;
    Document.Note = Item.Mid(NoteStart);
    Document.NoteUse = TEXT("dock");
    const int32 FiledFloor = FMath::Max(1, Floor);
    Document.Floor = FiledFloor;
    if (const auto* Record = this->Floor(FiledFloor); Record && Record->CurrentRoom)
    {
        Document.SourceRoom = Record->CurrentRoom;
        if (const auto* RoomName = Record->RoomNames.Find(*Document.SourceRoom)) Document.RoomName = *RoomName;
    }
    const bool bFirstFiling = !FindDocument(Document.Id);
    const auto SourceRoom = Document.SourceRoom;
    File(MoveTemp(Document));
    if (bFirstFiling && SourceRoom) AddMapMark(FiledFloor, EFrontRoomsPhoneMapMark::DocumentSource, *SourceRoom);
}

void FFrontRoomsPhoneRecords::WalkMapCell(int32 Number, const FFrontRoomsPhoneMapCell& Cell, FString RoomName)
{
    if (Number < 1) return;
    FFrontRoomsPhoneFloorRecord& Record = Floors.FindOrAdd(Number);
    const FFrontRoomsPhoneMapCell* Old = Record.Cells.Find(Cell.Cell);
    bool bChanged = RememberRoom(Record, Cell.Room, Cell.Cell, RoomName);
    if (!Old || *Old != Cell || !Record.WalkedCells.Contains(Cell.Cell))
    {
        Record.PutCell(Cell);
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
    Record.WalkedRooms.Add(Room);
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
        // A changed room reveals only its new geometry. Restore paper evidence for cells it relinquished.
        TSet<FIntPoint> Here;
        for (const FFrontRoomsPhoneMapCell& Cell : Cells) Here.Add(Cell.Cell);
        for (const FIntPoint Cell : TArray<FIntPoint>(Record.RoomCells.FindRef(Room)))
        {
            if (Here.Contains(Cell) || Record.WalkedCells.Remove(Cell) == 0) continue;
            if (const auto* Plan = Record.PlanCells.Find(Cell)) Record.PutCell(*Plan);
            else Record.RemoveCell(Cell);
            bChanged = true;
        }
        for (FFrontRoomsPhoneMapCell Cell : Cells)
        {
            Cell.Room = Room;
            const FFrontRoomsPhoneMapCell* Previous = Record.Cells.Find(Cell.Cell);
            if (Previous && *Previous == Cell && Record.WalkedCells.Contains(Cell.Cell)) continue;
            Record.WalkedCells.Add(Cell.Cell);
            Record.PutCell(Cell);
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
    if (!Record->RoomCells.Contains(Room)) return false;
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

void FFrontRoomsPhoneRecords::Refile(FFrontRoomsPhoneDocument Document, bool bOnTop)
{
    const int32 Index = Documents.IndexOfByPredicate([&](const auto& Entry) { return Entry.Id == Document.Id; });
    if (Index != INDEX_NONE) Documents.RemoveAt(Index);
    Documents.Insert(MoveTemp(Document), bOnTop ? Documents.Num() : FMath::Max(Index, 0));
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

bool FFrontRoomsPhoneRecords::HasOtherShownFloor(int32 LiveFloor) const
{
    for (const auto& Entry : Floors)
        if (Entry.Key != LiveFloor && !Entry.Value.Cells.IsEmpty()) return true;
    return false;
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
