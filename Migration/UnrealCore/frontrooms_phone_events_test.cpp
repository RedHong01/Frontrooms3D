#include "FrontRoomsPhoneEvents.hpp"

#include <iostream>
#include <string_view>

using namespace frontrooms::migration::phoneEvents;

namespace {
int checks = 0, failures = 0;
void Check(bool actual, std::string_view message) {
    ++checks;
    if (!actual) {
        ++failures;
        std::cerr << message << '\n';
    }
}

constexpr Room Entry{-3, 2}, Hall{-2, 2}, Exit{1, 8};
constexpr Eligibility Map{true, true, false, false, Page::Map};
constexpr Eligibility Notes{true, true, false, false, Page::Notes};
constexpr Eligibility Documents{true, true, false, false, Page::Documents};
constexpr View ViewMap{Page::Map, true, true, true, false, false};
constexpr View ViewNotes{Page::Notes, true, true, true, false, false};
constexpr View ViewDocuments{Page::Documents, true, true, true, false, false};

bool Is(std::optional<Request> request, Cue cue, Effect effect, float seconds) {
    return request && request->cue == cue && request->effect == effect && request->seconds == seconds;
}

void CheckScheduler() {
    Scheduler e1;
    e1.Docked();
    e1.Undocked();
    e1.EnterRoom(Entry);
    Check(!e1.Step(Map), "A dock without an attributed room does not arm E1.");
    e1.Docked();
    Check(!e1.Step(Map), "A dock with a room does not arm E1 until actual undock.");
    e1.Undocked();
    e1.EnterRoom(Hall);
    e1.Docked();
    e1.Undocked();
    Check(!e1.Step(Map), "The second dock does not replace the first dock's room.");
    e1.EnterRoom(Entry);
    Check(!e1.Step({false, true, false, false, Page::Map}), "A73 needs the charger set.");
    Check(!e1.Step({true, false, false, false, Page::Map}), "Raising does not count as Up.");
    Check(!e1.Step({true, true, true, false, Page::Map}), "A dead phone cannot show E1.");
    Check(!e1.Step({true, true, false, true, Page::Map}), "An open reader suppresses E1.");
    Check(Is(e1.Step(Documents), Cue::FirstDockDate, Effect::DateWrong, 3.f), "E1 is date wrong for three seconds on any page.");
    Check(!e1.Step(Map), "E1 only fires once.");
    e1.BeginFloor(1);
    e1.EnterRoom(Entry);
    Check(!e1.Step(Map), "A floor reset cannot reset the run latch.");

    Scheduler leave;
    leave.EnterRoom(Entry);
    leave.Docked();
    leave.BeginFloor(2);
    leave.Undocked();
    leave.BeginFloor(1);
    leave.EnterRoom(Entry);
    Check(!leave.Step(Map), "Leaving the first dock's floor permanently disarms E1 for the run.");

    Scheduler priority;
    priority.BeginFloor(3);
    priority.EnterRoom(Entry);
    priority.Docked();
    priority.Undocked();
    Check(Is(priority.Step(Map), Cue::FirstDockDate, Effect::DateWrong, 3.f), "E1 wins when E1 and E2 are both eligible.");
    Check(!priority.Step(Map), "Taking E1 leaves no second event on that floor.");

    Scheduler below;
    below.BeginFloor(3);
    below.EnterRoom(Entry);
    Check(!below.Step(Notes), "E2 requires Map and does not turn the page.");
    below.EnterRoom(Hall);
    Check(!below.Step(Map), "E2 belongs to the first entered room on B2, not a later room.");
    below.EnterRoom(Entry);
    Check(Is(below.Step(Map), Cue::B2Plan, Effect::PlanGarbled, 2.f), "E2 presents one two-second garbled map.");
    below.BeginFloor(4);
    below.Filed("memo:unattributed:0");
    below.EnterRoom(Entry);
    below.Filed("plan:evac");
    below.Filed("Memo:uppercase-is-different");
    Check(!below.Step(Notes), "B3 does not substitute another document for an actual lower-case memo ID with a room.");
    below.EnterRoom(Hall);
    below.Filed("memo:interoffice:0");
    below.EnterRoom(Entry);
    below.Filed("memo:terminal_1:0");
    Check(!below.Step(Notes), "E3 stays in the first memo's room.");
    below.EnterRoom(Hall);
    Check(!below.Step(Map), "E3 waits for Notes.");
    Check(Is(below.Step(Notes), Cue::B3ForeignNote, Effect::ForeignNote, 5.f), "E3 shows the foreign B3 note for five seconds.");
    below.BeginFloor(6);
    below.EnterRoom(Exit);
    Check(!below.Step(Map), "A B5 room requires the actual EXIT front cell, regardless of its ID.");
    below.EnterRoom(Exit, true);
    Check(Is(below.Step(Documents), Cue::B5Date, Effect::DateWrong, 3.f), "The actual B5 EXIT room fires E4 on any page.");
    below.BeginFloor(8);
    below.EnterRoom(Entry);
    Check(!below.Step(Map), "E5 waits for Notes.");
    below.EnterRoom(Hall);
    Check(!below.Step(Notes), "E5 is limited to the first room of B7.");
    below.EnterRoom(Entry);
    Check(Is(below.Step(Notes), Cue::B7ForeignNote, Effect::ForeignNote, 5.f), "E5 shows the foreign LEVEL 0 note for five seconds.");
}

void CheckPresentation() {
    Presentation display;
    display.Queue(Requests[1], 10.);
    Check(!display.Step(14., ViewNotes).active, "A pending map cue does not alter Notes.");
    Check(display.Step(30., ViewMap).active == Cue::B2Plan, "Exactly 20 seconds is still eligible.");
    Check(display.Step(31.999, ViewMap).active == Cue::B2Plan, "Map event holds one two-second frame.");
    Check(!display.Step(32., ViewMap).active, "The active deadline is inclusive.");
    display.Queue(Requests[1], 40.);
    Check(!display.Step(60.001, ViewMap).active, "A pending cue older than twenty seconds expires.");
    display.Queue(Requests[1], 70.);
    display.Queue(Requests[2], 70.1);
    Check(!display.Step(70.2, ViewMap).active, "A newer cue replaces the previous pending slot.");
    const auto start = display.Step(70.3, ViewNotes);
    Check(start.active == Cue::B3ForeignNote && start.resetNotesSelection, "The foreign note requests one Notes-selection reset.");
    Check(!display.Step(70.5, ViewNotes).resetNotesSelection, "Notes selection is not reset on every frame.");
    Check(!display.Step(70.6, ViewDocuments).active, "Leaving Notes cancels the active foreign note.");
    Check(!display.Step(70.7, ViewNotes).active, "Returning to its page cannot replay a canceled note.");
    display.Queue(Requests[0], 80.);
    auto view = ViewDocuments;
    view.up = false;
    Check(!display.Step(80., view).active, "A cue waits while the phone is raising.");
    Check(display.Step(80.2, ViewDocuments).active == Cue::FirstDockDate, "DateWrong may begin on Documents.");
    view = ViewMap;
    view.live = false;
    Check(display.Step(80.3, view).active == Cue::FirstDockDate, "An active date holds when world input is blocked.");
    view.reader = true;
    Check(!display.Step(80.4, view).active, "The active date ends when a reader opens.");
    display.Queue(Requests[0], 90.);
    display.Step(90., ViewMap);
    view = ViewMap;
    view.raised = false;
    Check(!display.Step(90.1, view).active, "An active cue ends on lower.");
    display.Queue(Requests[0], 100.);
    display.Step(100., ViewMap);
    view = ViewMap;
    view.dead = true;
    Check(!display.Step(100.1, view).active, "A death ends the active cue.");
    display.Queue({Cue::B5Date, Effect::DateWrong, 0.f}, 110.);
    Check(display.Step(10000., ViewMap).active == std::nullopt, "The pending expiry still applies to an open-ended cue.");
    display.Queue({Cue::B5Date, Effect::DateWrong, 0.f}, 111.);
    display.Step(111., ViewMap);
    Check(display.Step(10000., ViewMap).active == Cue::B5Date, "A non-positive duration remains active until gameplay cancels.");
    display = {};
    Check(!display.Step(10001., ViewMap).active, "A new run clears presentation state.");
}

void CheckDates() {
    Check(PaperNight(12, 5, 7) == Date{12, 4, 90}, "07:00 stamps the previous night.");
    Check(PaperNight(12, 5, 6) == Date{12, 3, 90}, "Before 07:00 stamps two days back.");
    Check(PaperNight(1, 1, 7) == Date{12, 31, 89}, "January crosses into the correct paper year.");
    Check(PaperNight(2, 29, 7) == Date{2, 27, 90}, "Leap-day real clocks normalize into the game's 1990.");
    Check(YearBack({12, 4, 90}) == Date{12, 4, 89}, "E4 changes only the year of the run stamp.");
    Check(YearBack({12, 4, 0}) == Date{12, 4, 99}, "E4 preserves the two-digit year wrap.");
}
}

int main() {
    CheckScheduler();
    CheckPresentation();
    CheckDates();
    std::cout << checks << " A73 checks, " << failures << " differences.\n";
    return failures ? 1 : 0;
}
