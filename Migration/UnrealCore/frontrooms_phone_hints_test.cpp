#include "FrontRoomsPhoneHintLayout.hpp"
#include "FrontRoomsPhoneHints.hpp"

#include <cmath>
#include <iostream>
#include <string_view>

using namespace frontrooms::migration::phone_hints;
namespace layout = frontrooms::migration::phone_hint_layout;

namespace {
int checks = 0, failures = 0;
void Check(bool actual, std::string_view message) {
    ++checks;
    if (!actual) {
        ++failures;
        std::cerr << message << '\n';
    }
}

// The line for the lowered phone, stepped as the game steps it. It begins with the phone just put away.
struct Line {
    static constexpr float Step = 1.f / 128.f;
    BackLearning learned;
    BackState state;
    BackFrame frame{Step, Device::Keyboard, false, true};
    float alpha = 0.f;

    void Lower() { frame.raised = false; frame.open = true; }
    void Raise() { frame.raised = true; frame.open = false; }
    void RaiseWithKey() { Raise(); learned.RaisedByOwnInput(frame.device); }
    void CloseUp() { frame.raised = false; frame.open = false; }

    float Next() { return alpha = state.Advance(frame, learned); }

    // Seconds until it is so, or -1 when that never comes.
    template <class Reached> float Until(Reached&& reached) {
        for (int n = 1; n <= 1000; ++n)
            if (reached(Next())) return n * Step;
        return -1.f;
    }
    float UntilShown() { return Until([](float a) { return a > 0.f; }); }
    float UntilFull() { return Until([](float a) { return a == 1.f; }); }
    float UntilGone() { return Until([](float a) { return a == 0.f; }); }
};

bool About(float actual, float seconds) { return actual > seconds - .01f && actual < seconds + .02f; }

void CheckCounting() {
    BackLearning learned;
    Check(!learned.Taught(Device::Keyboard) && !learned.Taught(Device::Pad), "A new player has learned no way back.");
    learned.RaisedByOwnInput(Device::None);
    Check(learned.Counts() == BackCounts{}, "A finger's raise teaches no key.");
    learned.RaisedByOwnInput(Device::Keyboard);
    Check(learned.Counts() == BackCounts{1, 0} && !learned.Taught(Device::Keyboard), "One raise with the key is not enough.");
    learned.RaisedByOwnInput(Device::Keyboard);
    learned.RaisedByOwnInput(Device::Keyboard);
    Check(learned.Counts() == BackCounts{BackRaises, 0} && learned.Taught(Device::Keyboard) && !learned.Taught(Device::Pad),
        "Two raises teach the keyboard, not the pad, and a third counts no further.");
    learned.SetAll(false);
    Check(learned.Counts() == BackCounts{}, "PHONE HINTS on gives the line back, counted from 0.");
    learned.SetAll(true);
    Check(learned.Taught(Device::Keyboard) && learned.Taught(Device::Pad), "PHONE HINTS off retires it for both devices.");

    BackLearning kept({1, 2});
    Check(!kept.Taught(Device::Keyboard) && kept.Taught(Device::Pad), "What was saved still holds.");
    kept.RaisedByOwnInput(Device::Keyboard);
    Check(kept.Taught(Device::Keyboard), "One raise in an earlier session and one now are two.");
}

void CheckTiming() {
    Line line;
    Check(About(line.UntilShown(), .4f), "The line leaves the phone .4 s to go.");
    Check(About(line.UntilFull(), .3f), "It fades in over .3 s.");
    Check(line.Next() == 1.f && line.state.Stands(), "It stands as long as the phone is down.");
    line.Raise();
    Check(line.Next() > .9f && !line.state.Stands(), "A raise does not cut it off.");
    Check(About(line.UntilGone(), .1f), "It is gone .1 s after the raise.");
    line.Lower();
    Check(About(line.UntilShown(), .4f), "It comes again with every time the phone is put away.");

    line.UntilFull();
    line.CloseUp();
    Check(line.Next() == 0.f, "A close-up, the settings or a catch take it away at once.");
    line.Lower();
    Check(About(line.UntilShown(), .4f), "After a close-up it waits as if the phone had just gone down.");

    Line quick;
    for (int n = 0; n < 20; ++n) quick.Next();
    quick.Raise();
    Check(quick.Next() == 0.f && quick.UntilShown() < 0.f, "A raise before its time shows nothing.");

    Line calm;
    calm.frame.reduceFlashing = true;
    Check(About(calm.UntilShown(), .4f) && About(calm.UntilFull(), .6f), "REDUCE FLASHING fades it in over .6 s.");
    calm.Raise();
    Check(About(calm.UntilGone(), .3f), "REDUCE FLASHING fades it out over .3 s.");
}

void CheckDevices() {
    Line line;
    line.UntilFull();
    line.frame.device = Device::Pad;
    Check(line.Next() == 1.f, "Another device in the hand changes the key without a new wait.");
    line.frame.device = Device::None;
    Check(line.Next() == 0.f && line.UntilShown() < 0.f, "With a finger on the screen there is no line.");

    line.frame.device = Device::Keyboard;
    line.UntilFull();
    line.RaiseWithKey();
    line.UntilGone();
    line.Lower();
    Check(About(line.UntilShown(), .4f), "After one raise with the key the line still comes.");
    line.UntilFull();
    line.RaiseWithKey();
    Check(line.Next() > .9f, "The raise that teaches the key takes the line out like any other.");
    line.UntilGone();
    line.Lower();
    Check(line.UntilShown() < 0.f, "After the second it does not come any more.");
    line.frame.device = Device::Pad;
    Check(About(line.UntilShown(), .4f), "A pad's own button is still to be learned.");
    line.UntilFull();
    line.frame.device = Device::Keyboard;
    Check(line.Next() == 0.f, "Back at the keyboard, which is learned, it goes at once.");
}

void CheckMouse() {
    constexpr float frame = 1.f / 64.f;
    MouseTravel mouse;
    Check(!mouse.Step(39.f, frame) && !mouse.Step(0.f, frame), "A bumped desk does not take the prompts off a pad.");
    Check(mouse.Step(1.f, frame), "Forty pixels in one go do.");
    Check(!mouse.Step(39.f, frame), "The next movement begins anew.");
    for (int n = 0; n < 20; ++n) mouse.Step(0.f, frame);
    Check(!mouse.Step(39.f, frame), "Two nudges with a rest between them are not one movement.");

    MouseTravel creeping;
    bool came = false;
    for (int n = 0; n < 640; ++n) came |= creeping.Step(1.f, frame);
    Check(!came, "A mouse that creeps under a resting hand never does.");
}

void CheckPlace() {
    const auto near = [](float actual, float expected) { return std::abs(actual - expected) < .01f; };
    layout::View desktop;
    desktop.size = {1920.f, 1080.f};
    desktop.safe = {0.f, 0.f, 1920.f, 1080.f};
    desktop.glass = {1526.f, 269.f, 1814.f, 653.f};
    const auto place = layout::PlaceBack(desktop, 100.f, 20.f);
    const auto& row = place.rows[0];
    Check(std::abs(row.x + row.width - 1896.f) <= .5f, "On a desktop the line ends 24 units from the right edge.");
    Check(near(row.x, 1750.f) && near(row.width, 145.647f), "The chevrons' room is kept behind the word.");
    Check(near(row.foot + place.band * .5f, 461.f), "It stands on the middle height of the raised glass.");
    const auto held = layout::PlaceBack(desktop, 160.f, 20.f).rows[0];
    Check(held.foot == row.foot && std::abs(held.x + held.width - row.x - row.width) <= 1.f, "HOLD before the key moves only its beginning.");

    desktop.density = 2.f / 3.f;
    const auto coarse = layout::PlaceBack(desktop, 100.f, 20.f).rows[0];
    Check(near(coarse.x, 1750.5f) && near(coarse.foot, 448.5f), "At 720 lines it stands on whole pixels.");

    layout::View phone;
    phone.size = {874.f, 402.f};
    phone.safe = {62.f, 21.f, 812.f, 402.f};
    phone.glass = {555.667f, 31.333f, 812.f, 373.f};
    phone.density = 3.f;
    phone.handheld = true;
    const auto hand = layout::PlaceBack(phone, 80.f, 17.f);
    Check(std::abs(hand.rows[0].x + hand.rows[0].width - 796.f) <= .5f / 3.f + .001f, "On a handheld it ends 16 points inside the safe area.");
    Check(near(hand.band, 24.f * 11.f / 13.f) && near(hand.rows[0].foot, 192.f), "A handheld's chip is smaller, on the same height of the glass.");
}

// The map's legend, a second at a time. The picture follows the step that decided it, so a view's first step counts nothing.
void CheckLegend() {
    MapLegend legend;
    Check(legend.Row(1) == -1, "No legend while no map is up.");
    bool drawn = false;
    const auto view = [&](int seconds, int type) {
        for (int n = 0; n < seconds; ++n) { legend.Step(true, drawn, 1.f); drawn = legend.Row(type) >= 0; }
    };
    const auto leave = [&] { legend.Step(false, drawn, 1.f); drawn = false; };
    view(1, 1);
    Check(legend.Row(1) == LegendRows && legend.Row(2) == 0 && legend.Seconds() == 0.f, "A new player's first map has it, all rows in single type and the first in double type.");
    view(3, 2);
    Check(legend.Row(2) == 1 && legend.Seconds() == 3.f, "In double type the rows take turns, two and a half seconds each.");
    view(3, 2);
    Check(legend.Row(2) == 2, "The third row after five seconds.");
    view(2, 2);
    Check(legend.Row(2) == 0, "And round again.");
    legend.Step(true, false, 1.f);
    Check(legend.Seconds() == 8.f, "A map without the legend on it (no plan, or no room for it) does not use its time up.");
    legend.Step(true, true, -1.f);
    Check(legend.Seconds() == 8.f, "Nor does a frame that took no time.");
    leave();
    Check(legend.Row(1) == -1 && legend.Seconds() == 8.f && !legend.InView(), "It goes with the map.");
    view(2, 2);
    Check(legend.Row(2) == 0 && legend.Seconds() == 9.f, "The next view begins with the first row and goes on with the same time.");
    view(40, 1);
    Check(legend.Row(1) == LegendRows && legend.Seconds() > LegendSeconds, "A view keeps its legend to the end, however long.");
    leave();
    view(2, 1);
    Check(legend.Row(1) == -1, "After half a minute in all the next view has none.");
    leave();
    legend = MapLegend(LegendSeconds - .5f);
    view(1, 1);
    Check(legend.Row(1) == LegendRows, "A saved time short of it still gives one more view.");
    legend.SetTaught(true);
    Check(legend.Row(1) == LegendRows, "PHONE HINTS off leaves the view under way alone.");
    leave();
    view(1, 1);
    Check(legend.Row(1) == -1, "And takes the legend from the next.");
    leave();
    legend.SetTaught(false);
    Check(legend.Seconds() == 0.f, "On gives it back with its whole time.");
    view(1, 1);
    Check(legend.Row(1) == LegendRows, "From the next view on.");
}
}

int main() {
    CheckCounting();
    CheckTiming();
    CheckDevices();
    CheckMouse();
    CheckPlace();
    CheckLegend();
    std::cout << checks << " phone hint checks, " << failures << " differences.\n";
    return failures ? 1 : 0;
}
