#include "FrontRoomsTerminalState.hpp"

#include <iostream>

using namespace frontrooms::migration::terminal;

int main() {
    State terminal({{25, 0}, 2, 16});
    int checks = 0, errors = 0;
    const auto check = [&](bool pass, const char* message) {
        ++checks;
        if (pass) return;
        ++errors;
        std::cerr << message << '\n';
    };
    const auto press = [&](Verb verb) { terminal.Tick(.35f); terminal.Press(verb); };
    check(!terminal.IsOpen() && terminal.Unread() == 2, "The glance has MAIN and two unread memos.");
    terminal.Open();
    terminal.Press(Verb::Select);
    check(!terminal.TakeOpenedMemo(), "Open lock-out refuses a new press.");
    Input keys;
    keys.select = true;
    terminal.Apply(keys, .21f);
    terminal.Apply(keys, .10f);
    check(!terminal.TakeOpenedMemo(), "Holding SELECT at open does not cross the baseline latch.");
    terminal.Apply({}, .01f);
    terminal.Apply(keys, .01f);
    check(terminal.TakeOpenedMemo() == 0 && terminal.Unread() == 1, "A fresh SELECT opens exactly one original memo.");
    terminal.Press(Verb::PageDown);
    terminal.Press(Verb::Next);
    terminal.Tick(.35f);
    check(terminal.Scroll() == State::BodyRows && !terminal.TakeOpenedMemo(), "One rapid key waits and a second is dropped.");
    press(Verb::PageDown);
    check(terminal.Scroll() == 25 && !terminal.TakeOpenedMemo(), "Typing past the first page scrolls to the memo tail.");
    press(Verb::PageDown);
    check(terminal.TakeOpenedMemo() == 1 && terminal.Scroll() == 0 && terminal.Unread() == 0, "Paging across the tail opens the next memo.");
    press(Verb::PageDown);
    check(terminal.CurrentRefusal() == Refusal::BottomOfData && !terminal.TakeOpenedMemo(), "Last memo refuses the next page.");
    press(Verb::PageUp);
    check(terminal.TakeOpenedMemo() == 0 && terminal.Scroll() == 25 && !terminal.CurrentRefusal(), "Paging backward opens the other memo at its tail.");
    press(Verb::Help);
    check(terminal.CurrentPanel() == Panel::Help, "F1 opens Help from Read Memo.");
    press(Verb::Last);
    check(terminal.HelpScroll() == 1, "Help scroll is clamped to the visible rows.");
    press(Verb::Cancel);
    check(terminal.CurrentPanel() == Panel::Doc, "Cancel restores the invoking panel.");
    press(Verb::Cancel);
    check(terminal.CurrentPanel() == Panel::Main && terminal.Selected() == 0, "Cancel from DOC returns to its highlighted item.");
    press(Verb::Down);
    press(Verb::Down);
    press(Verb::Select);
    check(terminal.CurrentPanel() == Panel::List && !terminal.TakeOpenedMemo(), "Print queue is a real panel, not a memo.");
    press(Verb::Select);
    check(terminal.CurrentRefusal() == Refusal::NotAuthorized, "Print queue refuses Select.");
    terminal.Press(Verb::Exit);
    check(terminal.WantsExit(), "Exit bypasses the screen change interval.");
    terminal.Close();
    terminal.Open();
    check(terminal.CurrentPanel() == Panel::Main && terminal.Selected() == 2 && terminal.Unread() == 0,
        "Reopen remembers the last item and read marks.");
    const auto tap = [&](Spot spot) {
        terminal.Tick(.35f);
        terminal.Tap(spot);
    };
    tap({{}, 1});
    check(terminal.Selected() == 1 && terminal.CurrentPanel() == Panel::Main, "A finger lights a line first.");
    terminal.Tap({{}, 0});
    terminal.Tap({{}, 1});
    check(terminal.Selected() == 1 && terminal.CurrentPanel() == Panel::Main, "A rapid touch waits.");
    terminal.Tick(.35f);
    check(terminal.Selected() == 0, "It counts when the screen is ready, and the one after it is dropped.");
    tap({{}, 0});
    check(terminal.TakeOpenedMemo() == 0, "The next touch on the lit line opens it.");
    tap({Verb::Cancel});
    check(terminal.CurrentPanel() == Panel::Main, "A key on the screen does what its key does.");
    tap({});
    check(terminal.CurrentPanel() == Panel::Main && terminal.Selected() == 0 && !terminal.WantsExit(), "A touch on nothing does nothing.");
    terminal.Apply({}, .35f);
    Input wheel;
    wheel.wheel = 1;
    terminal.Apply(wheel, .01f);
    check(terminal.Selected() == 1, "A notch of the wheel goes a line down.");
    for (int notch = 0; notch < 40; ++notch) terminal.Apply(wheel, .02f);
    terminal.Apply({}, .01f);
    check(terminal.Selected() == 1, "All the notches of one turn are one line.");
    terminal.Apply({}, .25f);
    wheel.wheel = -1;
    terminal.Apply(wheel, .01f);
    check(terminal.Selected() == 0, "After a rest the wheel counts again, and goes the way it is turned.");
    press(Verb::Select);
    Input back;
    back.back = true;
    terminal.Apply(back, .35f);
    check(terminal.CurrentPanel() == Panel::Main && !terminal.WantsExit(), "Back goes from a page to the menu.");
    terminal.Apply(back, .01f);
    check(terminal.WantsExit(), "And out of the menu when it is pressed again, in the very next frame too: it is no key that is held.");
    std::cout << checks << " terminal input checks, " << errors << " differences.\n";
    return errors ? 1 : 0;
}
