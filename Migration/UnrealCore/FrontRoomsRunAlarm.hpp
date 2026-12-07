#pragma once

#include "FrontRoomsRunRooms.hpp"
#include <array>

namespace frontrooms::migration::run_rooms
{
    struct AlarmPoint
    {
        float x = 0.f, y = 0.f, z = 0.f;
    };

    struct PlainRoomFrame
    {
        GridCoord axis;
        AlarmPoint origin;
        int cells = 0;

        explicit PlainRoomFrame(const PlainCorridor& room)
            : axis(room.axis),
              origin{(room.cells.front().x + .5f - axis.x * .5f) * MapConstants::CellSizeMeters, 0.f,
                     (room.cells.front().y + .5f - axis.y * .5f) * MapConstants::CellSizeMeters},
              cells(static_cast<int>(room.cells.size())) {}

        float Length() const { return cells * MapConstants::CellSizeMeters; }

        AlarmPoint ToMap(AlarmPoint local) const
        {
            return {origin.x + axis.x * local.z + axis.y * local.x, local.y,
                    origin.z + axis.y * local.z - axis.x * local.x};
        }

        AlarmPoint ToLocal(AlarmPoint map) const
        {
            const float dx = map.x - origin.x, dz = map.z - origin.z;
            return {dx * axis.y - dz * axis.x, map.y, dx * axis.x + dz * axis.y};
        }

        static GridCoord CellAt(AlarmPoint at)
        {
            return {static_cast<int>(std::floor(at.x / MapConstants::CellSizeMeters)),
                    static_cast<int>(std::floor(at.z / MapConstants::CellSizeMeters))};
        }

        AlarmPoint Device() const { return ToMap({0.f, 0.f, TripDepth}); }
        bool InTripBand(AlarmPoint local) const
        {
            return std::abs(local.x) < MapConstants::CellSizeMeters * .5f &&
                local.z >= TripDepth && local.z <= Length() - TripDepth;
        }

        static constexpr float TripDepth = 1.5f;
    };

    // Map record: kept across the two chunks' drop and rebuild, until the floor changes.
    struct PlainAlarm
    {
        bool tripped = false;
        bool waitForExit = false;
        bool fromGoal = false;
        int trips = 0;
        float trippedAt = -1.f;

        bool Observe(const PlainCorridor& room, const PlainRoomFrame& frame, AlarmPoint player, bool built, float now)
        {
            const bool inside = room.Contains(frame.CellAt(player));
            if (!inside) waitForExit = false;
            if (!inside || !built || tripped || waitForExit) return false;
            const AlarmPoint local = frame.ToLocal(player);
            if (!frame.InTripBand(local)) return false;
            fromGoal = local.z > frame.Length() * .5f;
            tripped = true;
            ++trips;
            trippedAt = now;
            return true;
        }

        bool Rearm(const PlainCorridor& room, std::optional<GridCoord> playerCell)
        {
            if (!tripped) return false;
            tripped = false;
            waitForExit = playerCell && room.Contains(*playerCell);
            return true;
        }
    };

    enum class AlarmCue : std::uint8_t { MainsDrop, TransferRelay, Reset };
    enum class AlarmRigState : std::uint8_t { Armed, Tripping, Tripped, Resetting };

    struct AlarmSound
    {
        AlarmCue cue;
        AlarmPoint local;
        int head = -1;
    };

    // FrontRoomsRunRig's ordinary Corridor lighting layout, AlarmPulse look (default at ba1e6b10).
    // These points are the authored head pivots used by the SoundDirector. The cabinet feed has a different pose.
    struct PlainAlarmLayout
    {
        int cells;
        static constexpr float firstStripZ = 1.8f;
        static constexpr float halfWidth = 1.42f;
        static constexpr float headDelay = .35f;
        static constexpr float reducedDelay = .25f;
        static constexpr float reducedEnvelope = .5f;

        float Length() const { return cells * MapConstants::CellSizeMeters; }
        int HeadCount() const { return ((cells - 1) / 2) * 2; }
        AlarmPoint Centre() const { return {0.f, 1.45f, Length() * .5f}; }
        float StripZ(int cell) const { return firstStripZ + cell * MapConstants::CellSizeMeters; }

        float UnitZ(int head) const
        {
            return (head >= HeadCount() - 2 ? cells - 2 : 2 * (head / 2) + 1) * MapConstants::CellSizeMeters;
        }

        AlarmPoint HeadPivot(int head) const
        {
            const float side = (head / 2) % 2 == 0 ? 1.f : -1.f;
            const float mountX = head % 2 == 0 ? .112f : -.112f;
            return {side * (halfWidth - .05928f), 2.45f - .0955f + .201f + .085f, UnitZ(head) + side * mountX};
        }

        float FrontAt(float localZ) const { return std::max(0.f, localZ - firstStripZ) / 20.f; }

        float HeadStart(int head, bool reduced) const
        {
            if (reduced) return reducedDelay;
            const float z = UnitZ(head);
            const bool goal = head >= HeadCount() - 2 && HeadPivot(head).z > z;
            return headDelay + (goal ? .004f * z : FrontAt(z));
        }

        float TripEnd(bool reduced) const
        {
            if (reduced) return reducedDelay + reducedEnvelope + .1f;
            return std::max(headDelay + .004f * UnitZ(HeadCount() - 1) + .18f + .1f,
                            headDelay + FrontAt(StripZ(cells - 1)) + .40f + .1f);
        }

        float ResetEnd() const { return .45f + .15f * cells + .4f + .2f; }
        float PulseEnd() const { return 3.f + 11.f * 2.5f + FrontAt(StripZ(cells - 1)) + .06f + .10f + .40f + .02f; }

        bool AnimatesReset(const PlainRoomFrame& frame, AlarmPoint viewer) const
        {
            const AlarmPoint point = frame.ToLocal(viewer);
            const float along = point.z - Length() * .5f;
            const float reach = 30.f + (Length() - 27.f) * .5f;
            return point.x * point.x + point.y * point.y + along * along <= reach * reach;
        }
    };

    class PlainAlarmRig
    {
    public:
        bool IsBuilt() const { return built_; }
        AlarmRigState State() const { return state_; }

        bool Reduced() const { return reduced_; }
        bool Restored() const { return restored_; }
        float DisplayTime(const PlainAlarmLayout& layout) const { return restored_ ? layout.TripEnd(reduced_) : clock_; }

        void SetBuilt(bool built, bool alarmTripped, bool reduced = false)
        {
            if (built_ == built) return;
            built_ = built;
            state_ = alarmTripped ? AlarmRigState::Tripped : AlarmRigState::Armed;
            restored_ = alarmTripped;
            reduced_ = reduced;
            clock_ = -1.f;
        }

        template<class Sink>
        void Trip(const PlainAlarmLayout& layout, bool reduced, Sink&& emit)
        {
            if (!built_ || state_ != AlarmRigState::Armed) return;
            state_ = AlarmRigState::Tripping;
            clock_ = 0.f;
            transferred_ = 0;
            reduced_ = reduced;
            restored_ = false;
            emit(AlarmSound{AlarmCue::MainsDrop, layout.Centre()});
        }

        template<class Sink>
        void Rearm(const PlainAlarmLayout& layout, bool animated, Sink&& emit, bool reduced = false)
        {
            if (!built_) return;
            restored_ = false;
            reduced_ = reduced;
            if (!animated)
            {
                state_ = AlarmRigState::Armed;
                clock_ = -1.f;
                return;
            }
            if (state_ == AlarmRigState::Armed || state_ == AlarmRigState::Resetting) return;
            state_ = AlarmRigState::Resetting;
            clock_ = 0.f;
            emit(AlarmSound{AlarmCue::Reset, layout.Centre()});
        }

        template<class Sink>
        void Advance(const PlainAlarmLayout& layout, float dt, Sink&& emit)
        {
            if (!built_) return;
            dt = std::clamp(dt, 0.f, .1f);
            if (state_ == AlarmRigState::Tripping)
            {
                clock_ += dt;
                for (int i = 0; i < layout.HeadCount(); ++i)
                {
                    const unsigned mask = 1u << i;
                    if ((transferred_ & mask) != 0 || clock_ < layout.HeadStart(i, reduced_)) continue;
                    transferred_ |= mask;
                    emit(AlarmSound{AlarmCue::TransferRelay, layout.HeadPivot(i), i});
                }
                if (clock_ >= layout.TripEnd(reduced_)) state_ = AlarmRigState::Tripped;
            }
            else if (state_ == AlarmRigState::Tripped && !reduced_ && !restored_ && clock_ < layout.PulseEnd())
            {
                clock_ = std::min(clock_ + dt, layout.PulseEnd());
            }
            else if (state_ == AlarmRigState::Resetting)
            {
                clock_ += dt;
                if (clock_ >= layout.ResetEnd())
                {
                    state_ = AlarmRigState::Armed;
                    clock_ = -1.f;
                }
            }
        }

    private:
        bool built_ = false, reduced_ = false, restored_ = false;
        AlarmRigState state_ = AlarmRigState::Armed;
        float clock_ = -1.f;
        unsigned transferred_ = 0;
    };
}
