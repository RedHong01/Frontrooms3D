#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

// Numeric order matches FrontRooms.Map.EdgeKind and the portable generator.
enum class EFrontRoomsPhoneMapEdge : uint8 { Open, Arch, Wall, Door, Window };

enum class EFrontRoomsPhoneMapStamp : uint8 { Door, Key, Note, Question };
enum class EFrontRoomsPhoneMapMark : uint8 { LockedDoor, Exit, StairDoor, Station, DocumentSource };

struct FFrontRoomsPhoneMapMark
{
    EFrontRoomsPhoneMapMark Kind;
    FIntPoint Address;
    bool operator==(const FFrontRoomsPhoneMapMark&) const = default;
};

struct FFrontRoomsPhoneMapCell
{
    FIntPoint Cell = FIntPoint::ZeroValue;
    FIntPoint Room = FIntPoint::ZeroValue;
    EFrontRoomsPhoneMapEdge East = EFrontRoomsPhoneMapEdge::Wall;
    EFrontRoomsPhoneMapEdge North = EFrontRoomsPhoneMapEdge::Wall;
    EFrontRoomsPhoneMapEdge West = EFrontRoomsPhoneMapEdge::Wall;
    EFrontRoomsPhoneMapEdge South = EFrontRoomsPhoneMapEdge::Wall;

    bool operator==(const FFrontRoomsPhoneMapCell&) const = default;
};

struct FFrontRoomsPhoneMapPlan
{
    int32 Floor = 1;
    TArray<FFrontRoomsPhoneMapCell> Cells;
    TArray<FIntPoint> Route;
    TArray<FIntPoint> Exits;
    TArray<FIntPoint> Stairs;
    TOptional<FIntPoint> YouAreHere;
    TOptional<FIntPoint> StationRoom;
    bool bRouteContinues = false;
    /** A terminal stored it: the player read no paper. */
    bool bStored = false;
};

struct FFrontRoomsPhoneFloorRecord
{
    /** PutCell and RemoveCell change these two together. A room keeps its cells in the order the phone learned them. */
    TMap<FIntPoint, FFrontRoomsPhoneMapCell> Cells;
    TMap<FIntPoint, TArray<FIntPoint>> RoomCells;
    TMap<FIntPoint, FFrontRoomsPhoneMapCell> PlanCells;
    TSet<FIntPoint> WalkedCells;
    TSet<FIntPoint> WalkedRooms;
    TArray<FIntPoint> Trail;
    TMap<FIntPoint, uint8> Stamps;
    TArray<FFrontRoomsPhoneMapMark> Marks;
    TArray<FIntPoint> Exits;
    TArray<FIntPoint> Stairs;
    TMap<FIntPoint, FString> RoomNames;
    TArray<FIntPoint> Route;
    TOptional<FIntPoint> YouAreHere;
    TOptional<FIntPoint> Current;
    TOptional<FIntPoint> CurrentRoom;
    bool bHasPlan = false;
    bool bRouteContinues = false;
    /** Of the plan that marks YouAreHere. */
    bool bStoredByTerminal = false;

    FRONTROOMS_API void PutCell(const FFrontRoomsPhoneMapCell& Cell);
    FRONTROOMS_API void RemoveCell(FIntPoint Cell);
};

struct FFrontRoomsPhoneDocument
{
    FString Id;
    FString Title;
    FString Body;
    FString Note;
    FName NoteUse;
    FSoftObjectPath Illustration;
    int32 Floor = 1;
    bool bOpened = false;
    bool bPlan = false;
    TOptional<FIntPoint> SourceRoom;
    FString RoomName;
    /** Said under the title in place of the floor and the room. */
    FString Place;
};

/** Actual evidence filed by the gameplay host. Reading a plan never overwrites a cell already walked. */
class FRONTROOMS_API FFrontRoomsPhoneRecords
{
public:
    void Clear();
    void StoreStationPlan(int32 Floor, bool bExitLocked, TConstArrayView<FFrontRoomsPhoneMapCell> Cells = {},
        TConstArrayView<FIntPoint> Route = {}, TOptional<FIntPoint> YouAreHere = {}, bool bFileDocument = true, bool bStored = false);
    void FileStationPlan(int32 Floor, bool bExitLocked);
    void StoreMapPlan(FFrontRoomsPhoneMapPlan Plan);
    void File(FFrontRoomsPhoneDocument Document);
    /** Files a page whose words change over the run as it is given: over every page so far, or where it stood (under them all at first). */
    void Refile(FFrontRoomsPhoneDocument Document, bool bOnTop);
    void FileChargerCard(int32 Floor);
    void EnterMapRoom(int32 Floor, FIntPoint Room, FIntPoint At, TConstArrayView<FFrontRoomsPhoneMapCell> Cells, FString Name);
    bool ToggleMapStamp(int32 Floor, FIntPoint Room, EFrontRoomsPhoneMapStamp Stamp);
    void AddMapMark(int32 Floor, EFrontRoomsPhoneMapMark Kind, FIntPoint Address);
    void WalkMapCell(int32 Floor, const FFrontRoomsPhoneMapCell& Cell, FString RoomName = {});
    void Happened(FName Condition);
    void OpenDocument(FStringView Id);

    uint32 GetRevision() const { return Revision; }
    const FFrontRoomsPhoneFloorRecord* Floor(int32 Number) const { return Floors.Find(Number); }
    bool HasStoredPlan() const
    {
        for (const auto& Entry : Floors)
            if (Entry.Value.bHasPlan) return true;
        return false;
    }
    const FFrontRoomsPhoneDocument* FindDocument(FStringView Id) const;
    TArray<const FFrontRoomsPhoneDocument*> List(bool bNotes) const;
    bool IsNoteUsed(const FFrontRoomsPhoneDocument& Document) const;
    bool HasOtherShownFloor(int32 LiveFloor) const;
    int32 StepFloor(int32 From, int32 Direction, int32 VisitedFloor) const;

    static FName StairKeyCondition(int32 Floor);
    static FName StairDoorCondition(int32 Floor);

private:
    TMap<int32, FFrontRoomsPhoneFloorRecord> Floors;
    TArray<FFrontRoomsPhoneDocument> Documents;
    TSet<FName> Conditions;
    uint32 Revision = 0;

    static bool RememberRoom(FFrontRoomsPhoneFloorRecord& Record, FIntPoint Room, FIntPoint At, const FString& Name);
};
