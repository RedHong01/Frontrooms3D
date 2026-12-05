#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace frontrooms::migration::phoneEvents {

enum class Cue : std::uint8_t { FirstDockDate, B2Plan, B3ForeignNote, B5Date, B7ForeignNote };
enum class Effect : std::uint8_t { DateWrong, PlanGarbled, ForeignNote };
enum class Page : std::uint8_t { Map, Notes, Documents };

struct Room {
    int x = 0, y = 0;
    constexpr bool operator==(const Room&) const = default;
};

struct Request {
    Cue cue;
    Effect effect;
    float seconds;
};

inline constexpr std::array Requests {
    Request{Cue::FirstDockDate, Effect::DateWrong, 3.f},
    Request{Cue::B2Plan, Effect::PlanGarbled, 2.f},
    Request{Cue::B3ForeignNote, Effect::ForeignNote, 5.f},
    Request{Cue::B5Date, Effect::DateWrong, 3.f},
    Request{Cue::B7ForeignNote, Effect::ForeignNote, 5.f}
};

struct Eligibility {
    bool hasCharger = false, up = false, dead = false, reader = false;
    Page page = Page::Map;
};

// FrontRooms3DGame.Phone A73. Floor numbers are the game's 1-based index (LEVEL 0 = 1).
class Scheduler {
public:
    void BeginFloor(int floor) {
        if (firstDock_ && firstDock_->floor != floor && !fired_[0]) firstDockGone_ = true;
        floor_ = floor;
        room_.reset();
        entryRoom_.reset();
        memoRoom_.reset();
        exitFrontRoom_ = floorFired_ = false;
    }

    void EnterRoom(Room room, bool containsExitFront = false) {
        room_ = room;
        if (!entryRoom_) entryRoom_ = room;
        exitFrontRoom_ = containsExitFront;
    }

    void Docked() {
        if (!firstDock_ && room_) firstDock_ = DockRoom{floor_, *room_};
    }

    void Undocked() {
        if (firstDock_ && !firstDockGone_) firstDockArmed_ = true;
    }

    void Filed(std::string_view id) {
        if (floor_ == 4 && room_ && !memoRoom_ && id.starts_with("memo:")) memoRoom_ = room_;
    }

    std::optional<Request> Step(const Eligibility& view) {
        if (floorFired_ || !room_ || !view.hasCharger || !view.up || view.dead || view.reader)
            return std::nullopt;
        if (!fired_[0] && firstDock_ && firstDockArmed_ && !firstDockGone_ &&
            floor_ == firstDock_->floor && room_ == firstDock_->room)
            return Fire(0);
        if (!fired_[1] && floor_ == 3 && entryRoom_ == room_ && view.page == Page::Map)
            return Fire(1);
        if (!fired_[2] && floor_ == 4 && memoRoom_ == room_ && view.page == Page::Notes)
            return Fire(2);
        if (!fired_[3] && floor_ == 6 && exitFrontRoom_)
            return Fire(3);
        if (!fired_[4] && floor_ == 8 && entryRoom_ == room_ && view.page == Page::Notes)
            return Fire(4);
        return std::nullopt;
    }

private:
    struct DockRoom { int floor; Room room; };
    int floor_ = 1;
    std::optional<Room> room_, entryRoom_, memoRoom_;
    std::optional<DockRoom> firstDock_;
    std::array<bool, Requests.size()> fired_{};
    bool firstDockArmed_ = false, firstDockGone_ = false, exitFrontRoom_ = false, floorFired_ = false;

    Request Fire(std::size_t index) {
        fired_[index] = floorFired_ = true;
        return Requests[index];
    }
};

struct View {
    Page page = Page::Map;
    bool up = false, live = false, raised = false, dead = false, reader = false;
};

struct Frame {
    std::optional<Cue> active;
    bool resetNotesSelection = false;
};

// FrontRoomsPhoneView.TickEvents. The clock is unscaled so pausing gameplay cannot extend a cue.
class Presentation {
public:
    void Queue(Request request, double now) { pending_ = Pending{request, now}; }

    Frame Step(double now, const View& view) {
        if (pending_ && now - pending_->at > WaitSeconds) pending_.reset();
        bool resetNotes = false;
        if (pending_ && view.up && view.live && !view.dead && !view.reader && PageShown(pending_->request.effect, view.page)) {
            const auto request = pending_->request;
            pending_.reset();
            active_ = Active{request, request.seconds > 0.f ? now + request.seconds : std::numeric_limits<double>::infinity()};
            resetNotes = request.effect == Effect::ForeignNote;
        }
        if (active_ && (now >= active_->until || !view.raised || view.dead || view.reader || !PageShown(active_->request.effect, view.page)))
            active_.reset();
        return {active_ ? std::optional{active_->request.cue} : std::nullopt, resetNotes};
    }

private:
    static constexpr double WaitSeconds = 20.;
    struct Pending { Request request; double at; };
    struct Active { Request request; double until; };
    std::optional<Pending> pending_;
    std::optional<Active> active_;

    static bool PageShown(Effect effect, Page page) {
        return effect == Effect::DateWrong || (effect == Effect::PlanGarbled && page == Page::Map) ||
            (effect == Effect::ForeignNote && page == Page::Notes);
    }
};

struct Date {
    int month = 0, day = 0, year = 0;
    constexpr bool operator==(const Date&) const = default;
};

// FrontRoomsStationPaper.NightOf and FrontRooms3DGame.Phone.YearBack.
inline Date PaperNight(int month, int day, int localHour) {
    using namespace std::chrono;
    if (month == 2 && day == 29) day = 28;
    const auto today = year{1990} / std::chrono::month{static_cast<unsigned>(month)} /
        std::chrono::day{static_cast<unsigned>(day)};
    if (!today.ok()) return {};
    const year_month_day night{sys_days{today} - days{localHour >= 7 ? 1 : 2}};
    return {static_cast<int>(static_cast<unsigned>(night.month())), static_cast<int>(static_cast<unsigned>(night.day())),
        static_cast<int>(night.year()) % 100};
}

inline constexpr Date YearBack(Date stamp) {
    stamp.year = (stamp.year + 99) % 100;
    return stamp;
}

} // namespace frontrooms::migration::phoneEvents
