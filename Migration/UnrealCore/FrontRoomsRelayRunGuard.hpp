#pragma once

#include "FrontRoomsRunRooms.hpp"

namespace frontrooms::migration::relay {

// The Relay never arrives ahead of a runner. A walk toward a Run! room comes by its arch or from behind, never through
// the goal door the player runs for, and no arrival stands in the room or just beyond that door.
class RunGuard final {
public:
    // A target this many cells from one of the room's cells is a call into the room.
    static constexpr int Cells = 2;

    RunGuard() = default;
    RunGuard(const run_rooms::PlainCorridor* room, GridCoord target) {
        if (!room) return;
        for (const auto cell : room->cells)
            if (std::max(std::abs(cell.x - target.x), std::abs(cell.y - target.y)) <= Cells) room_ = room;
    }

    explicit operator bool() const { return room_ != nullptr; }
    bool Shuts(GridCoord a, GridCoord b) const {
        return room_ && ((a == room_->Goal() && b == room_->beyond) || (b == room_->Goal() && a == room_->beyond));
    }
    bool Holds(GridCoord cell) const { return room_ && (cell == room_->beyond || room_->Contains(cell)); }

private:
    const run_rooms::PlainCorridor* room_ = nullptr;
};

} // namespace frontrooms::migration::relay
