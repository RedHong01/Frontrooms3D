#include "FrontRoomsPhoneMapLayout.h"

frontrooms::migration::phone_map::Floor FrontRoomsPhoneMap::Read(const FFrontRoomsPhoneFloorRecord& Record)
{
    using namespace frontrooms::migration;
    static_assert(int32(EFrontRoomsPhoneMapEdge::Window) == int32(EdgeKind::Window) && int32(EFrontRoomsPhoneMapEdge::Door) == int32(EdgeKind::Door) &&
        int32(EFrontRoomsPhoneMapMark::DocumentSource) == int32(phone_map::Mark::DocumentSource));
    const auto At = [](FIntPoint Cell) { return GridCoord{Cell.X, Cell.Y}; };
    const auto Maybe = [&At](const TOptional<FIntPoint>& Cell) { return Cell ? std::optional(At(*Cell)) : std::nullopt; };
    const auto Copy = [&At](const auto& From, std::vector<GridCoord>& Into) { for (const FIntPoint Cell : From) Into.push_back(At(Cell)); };
    const auto Edge = [](EFrontRoomsPhoneMapEdge Kind) { return static_cast<EdgeKind>(Kind); };

    phone_map::Floor Floor;
    Floor.cells.reserve(Record.Cells.Num());
    for (const auto& [Room, Cells] : Record.RoomCells)
        for (const FIntPoint Cell : Cells)
        {
            const auto& Known = Record.Cells.FindChecked(Cell);
            Floor.cells.push_back({At(Cell), At(Room), {Edge(Known.East), Edge(Known.North), Edge(Known.West), Edge(Known.South)}});
        }
    Copy(Record.WalkedRooms, Floor.walkedRooms);
    Copy(Record.Trail, Floor.trail);
    Copy(Record.Route, Floor.route);
    Copy(Record.Exits, Floor.exits);
    Copy(Record.Stairs, Floor.stairs);
    for (const auto& Mark : Record.Marks) Floor.marks.push_back({static_cast<phone_map::Mark>(Mark.Kind), At(Mark.Address)});
    for (const auto& [Room, Stamps] : Record.Stamps) Floor.stamps.push_back({At(Room), Stamps});
    Floor.currentRoom = Maybe(Record.CurrentRoom);
    Floor.youAreHere = Maybe(Record.YouAreHere);
    Floor.hasPlan = Record.bHasPlan;
    Floor.routeContinues = Record.bRouteContinues;
    return Floor;
}
