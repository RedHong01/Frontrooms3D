#pragma once

#include "FrontRoomsTitleProgramme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace frontrooms::migration {

struct TitleRoom final {
    std::int32_t sequence = 0;
    float start = 0.0f;
    float doorProgress = 0.0f;
    bool opening = false;
    bool connected = false;
    bool rearSealed = true;
    float swing = 1.0f;
    TitleFamily family = TitleFamily::Level0;
    TitleDoorZone doorZone = TitleDoorZone::Level0;
    bool seam = false;
    bool wake = false;
};

struct TitleHandoff final {
    std::int32_t terminal = 0;
    float doorLine = 0.0f;
    float rearLine = 0.0f;
    float playerPosition = 0.0f;
    bool resetFamily = false;
    bool resetDoor = false;
};

// Room and camera positions use metres along the live title stream.
class TitleStream final {
public:
    static constexpr std::size_t RoomCount = 5;
    static constexpr float Width = 11.5f, Height = 2.9f, Length = 12.0f;
    static constexpr float Speed = 1.15f, DoorTime = .9f, RecycleDistance = 8.0f;
    static constexpr float RebaseDistance = 192.0f, DoorLead = 4.0f;
    static constexpr float LogoDelay = .7f, LogoFade = 4.0f, LogoExit = .55f;

    TitleStream() {
        for (std::size_t i = 0; i < RoomCount; ++i)
            rooms_[i] = {static_cast<std::int32_t>(i), (static_cast<float>(i) - .5f) * Length, 0, false, i == 0, i == 0};
    }

    void ConfigureProgramme(TitleProgrammeOptions options, TitleFamilyMask built, std::int32_t launchTick) {
        programme_ = TitleProgrammeSchedule(options, built, launchTick);
        for (auto& room : rooms_) AssignFamily(room);
    }

    TitleProgramme Programme() const { return programme_.ActiveProgramme(); }
    const auto& Rooms() const { return rooms_; }
    TitleDoorLook DoorLook(const TitleRoom& room) const {
        const auto look = programme_.Door(room.sequence, room.family);
        return look.zone == room.doorZone ? look : TitleDoorLook{room.doorZone, 0};
    }
    float Camera() const { return camera_; }
    float RebaseShift() const { return rebase_; }
    std::int32_t CurrentRoom() const { return current_; }
    std::int32_t Recycles() const { return recycled_; }
    bool InPlay() const { return handoff_.has_value(); }
    float LogoOpacity() const { return logo_; }

    void Tick(float dt) {
        const auto step = std::clamp(dt, 0.0f, .1f);
        if (handoff_) {
            logo_ = std::max(0.0f, logo_ - step / LogoExit);
            return;
        }

        elapsed_ += step;
        logo_ = std::clamp((elapsed_ - LogoDelay) / LogoFade, 0.0f, 1.0f);
        camera_ += Speed * step;
        for (auto& room : rooms_) {
            const auto distance = room.start + Length - camera_;
            if (room.seam) {
                if (distance < DoorLead && room.connected)
                    if (auto* tail = Find(room.sequence + 1)) tail->connected = true;
                continue;
            }
            if (room.doorProgress < 1.0f && distance < DoorLead && distance > -1.0f) room.opening = true;
            if (room.opening) {
                room.doorProgress = std::min(1.0f, room.doorProgress + step / DoorTime);
                if (room.doorProgress >= 1.0f) {
                    room.opening = false;
                    if (auto* next = Find(room.sequence + 1)) {
                        next->connected = true;
                        next->rearSealed = false;
                    }
                }
            }
            if (room.doorProgress >= 1.0f && distance < -DoorLead && room.sequence < current_) room.doorProgress = 0.0f;
        }

        while (auto* room = Find(current_)) {
            if (camera_ < room->start + Length) break;
            const auto* next = Find(current_ + 1);
            if (!next || !next->connected) break;
            current_ = next->sequence;
        }
        Recycle();
        if (camera_ > RebaseDistance && RebaseAllowed()) {
            const auto shift = std::floor(camera_ / RebaseDistance) * RebaseDistance;
            camera_ -= shift;
            for (auto& room : rooms_) room.start -= shift;
            rebase_ += shift;
        }
    }

    std::optional<TitleHandoff> TryHandoff() const {
        if (handoff_) return {};
        std::array<TitleProgrammeSlot, RoomCount> slots;
        for (std::size_t i = 0; i < RoomCount; ++i) {
            const auto& room = rooms_[i];
            slots[i] = {room.sequence, room.family, room.doorZone, room.connected,
                room.opening, room.seam || room.doorProgress >= 1.0f, false, room.doorProgress};
        }
        const auto selected = programme_.Terminal(slots, current_);
        if (!selected) return {};
        const auto* room = Find(selected->sequence);
        const auto oldest = std::min_element(rooms_.begin(), rooms_.end(), Order);
        return TitleHandoff{room->sequence, room->start + Length, oldest->start, camera_,
            selected->turnIntoLevel0, selected->replaceWithLevel0Door};
    }

    std::optional<TitleHandoff> BeginPlay() {
        if (const auto candidate = TryHandoff()) {
            handoff_ = candidate;
            if (auto* terminal = Find(candidate->terminal)) {
                if (candidate->resetFamily) {
                    terminal->family = TitleFamily::Level0;
                    terminal->seam = terminal->wake = false;
                }
                if (candidate->resetDoor) terminal->doorZone = TitleDoorZone::Level0;
            }
            return candidate;
        }
        return {};
    }

    void TickRetainedRooms(float playerNorth, float dt) {
        if (!handoff_) return;
        for (auto& room : rooms_) {
            if (room.sequence >= handoff_->terminal || room.seam || room.doorProgress >= 1.0f) continue;
            const float distance = room.start + Length - playerNorth;
            if (!room.opening && distance > -DoorLead && distance < DoorLead) {
                room.swing = distance < 0 ? -1.0f : 1.0f;
                room.opening = true;
            }
            if (!room.opening) continue;
            room.doorProgress = std::min(1.0f, room.doorProgress + std::max(dt, 0.0f) / DoorTime);
            if (room.doorProgress >= 1.0f) {
                room.opening = false;
                if (auto* next = Find(room.sequence + 1)) next->rearSealed = false;
            }
        }
    }

private:
    static bool Order(const TitleRoom& a, const TitleRoom& b) { return a.sequence < b.sequence; }
    const TitleRoom* Find(std::int32_t sequence) const {
        const auto it = std::find_if(rooms_.begin(), rooms_.end(),
            [sequence](const TitleRoom& room) { return room.sequence == sequence; });
        return it == rooms_.end() ? nullptr : &*it;
    }
    TitleRoom* Find(std::int32_t sequence) {
        return const_cast<TitleRoom*>(static_cast<const TitleStream&>(*this).Find(sequence));
    }

    void AssignFamily(TitleRoom& room) {
        TitleFamilyMask occupied = 0;
        for (const auto& other : rooms_)
            if (&other != &room) occupied |= TitleBit(other.family);
        const auto* head = Find(room.sequence - 1);
        const bool hasSeam = head && head->seam;
        room.family = programme_.Attached(room.sequence, occupied, hasSeam, hasSeam);
        room.doorZone = programme_.Door(room.sequence, room.family).zone;
        room.wake = programme_.Wake(room.sequence);
        room.seam = room.family == TitleFamily::Run;
        if (hasSeam) room.rearSealed = false;
        if (room.seam)
            if (auto* tail = Find(room.sequence + 1)) tail->rearSealed = false;
    }

    bool RebaseAllowed() const {
        if (!programme_.ActiveFamilies()) return true;
        const auto* room = Find(current_);
        if (!room) return true;
        if (room->family != TitleFamily::Level0 || room->doorProgress > 0.f || room->opening) return false;
        const auto* previous = Find(current_ - 1);
        return !previous || previous->family == TitleFamily::Level0 ||
            (!previous->seam && previous->doorProgress <= 0.f && !previous->opening);
    }

    void Recycle() {
        const auto oldest = std::min_element(rooms_.begin(), rooms_.end(), Order);
        if (oldest->sequence >= current_ - 1 || camera_ - (oldest->start + Length) < RecycleDistance) return;
        auto* behind = Find(oldest->sequence + 1);
        if (behind && behind->doorProgress >= 1.0f) return;
        const auto newest = std::max_element(rooms_.begin(), rooms_.end(), Order);
        *oldest = {newest->sequence + 1, newest->start + Length, 0, false, false};
        AssignFamily(*oldest);
        if (behind) behind->rearSealed = true;
        ++recycled_;
    }

    std::array<TitleRoom, RoomCount> rooms_{};
    TitleProgrammeSchedule programme_;
    std::optional<TitleHandoff> handoff_;
    float camera_ = 0.0f, elapsed_ = 0.0f, rebase_ = 0.0f, logo_ = 0.0f;
    std::int32_t current_ = 0, recycled_ = 0;
};

}  // namespace frontrooms::migration
