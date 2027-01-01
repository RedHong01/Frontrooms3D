#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace frontrooms::migration::terminal {

enum class Panel : std::uint8_t { Main, Doc, List, Help };
enum class Verb : std::uint8_t { Up, Down, Prev, Next, PageUp, PageDown, First, Last, Select, Cancel, Exit, Help };
enum class Refusal : std::uint8_t { NotAuthorized, TopOfData, BottomOfData };

struct Input {
    int move = 0, side = 0, page = 0, jump = 0;
    bool select = false, cancel = false, exit = false, help = false;
    // These two are not held, they happen in a frame: Android's Back, and a notch of the wheel, up (-1) or down (1).
    bool back = false;
    int wheel = 0;
};

// A finger on the picture: a key of its bottom row, or a line of the menu or of the list.
struct Spot {
    std::optional<Verb> key;
    int line = -1;
};

struct Shape {
    std::vector<int> memoMaxScroll;
    int printJobs = 0, helpRows = 0;
};

class State {
public:
    static constexpr float MinInterval = .34f, RepeatDelay = .50f, OpenLockout = .20f, WheelRest = .20f;
    static constexpr int BodyRows = 19, HelpView = 15;

    explicit State(Shape shape) : shape_(std::move(shape)), read_(shape_.memoMaxScroll.size(), false) {}

    // A display language changes wrapping while the same machine retains its panel and run memory.
    void SetDisplayShape(Shape shape) {
        shape_ = std::move(shape);
        read_.resize(shape_.memoMaxScroll.size(), false);
        selected_ = std::clamp(selected_, 0, MemoCount() + 1);
        lastOpened_ = std::clamp(lastOpened_, 0, MemoCount() + 1);
        memo_ = std::clamp(memo_, 0, std::max(0, MemoCount() - 1));
        scroll_ = std::clamp(scroll_, 0, std::max(0, MaxMemoScroll()));
        listSelected_ = std::clamp(listSelected_, 0, std::max(0, shape_.printJobs - 1));
        helpScroll_ = std::clamp(helpScroll_, 0, std::max(0, shape_.helpRows - HelpView));
    }

    void Open(float lockout = OpenLockout) {
        open_ = true;
        wantsExit_ = false;
        pending_.reset();
        refusal_.reset();
        panel_ = Panel::Main;
        selected_ = lastOpened_;
        scroll_ = 0;
        lockUntil_ = clock_ + std::max(0.f, lockout);
        baseline_ = true;
    }

    void Close() {
        open_ = wantsExit_ = false;
        pending_.reset();
        refusal_.reset();
        panel_ = Panel::Main;
        selected_ = lastOpened_;
    }

    void Apply(const Input& input, float seconds) {
        clock_ += std::max(0.f, seconds);
        if (!open_) return;
        if (baseline_) {
            baseline_ = false;
            move_ = Capture(input.move);
            side_ = Capture(input.side);
            page_ = Capture(input.page);
            jump_ = Sign(input.jump);
            previous_ = input;
            ApplyPending();
            return;
        }
        if (input.exit && !previous_.exit) Press(Verb::Exit);
        if (input.back || (input.cancel && !previous_.cancel)) Press(Verb::Cancel);
        if (input.select && !previous_.select) Press(Verb::Select);
        if (input.help && !previous_.help) Press(Verb::Help);
        previous_ = input;
        Repeat(move_, Sign(input.move), Verb::Up, Verb::Down);
        Repeat(side_, Sign(input.side), Verb::Prev, Verb::Next);
        Repeat(page_, Sign(input.page), Verb::PageUp, Verb::PageDown);
        const int jump = Sign(input.jump);
        if (jump != jump_) {
            jump_ = jump;
            if (jump != 0) Press(jump < 0 ? Verb::First : Verb::Last);
        }
        ApplyPending();
        // One turn of the wheel is one line, however many notches it has. It counts again once it has stood still.
        if (input.wheel != 0) {
            if (clock_ - lastWheel_ >= WheelRest) Press(input.wheel < 0 ? Verb::Up : Verb::Down);
            lastWheel_ = clock_;
        }
    }

    void Tick(float seconds) {
        clock_ += std::max(0.f, seconds);
        if (open_) ApplyPending();
    }

    void Press(Verb verb) {
        if (!Listens()) return;
        if (verb == Verb::Exit || (verb == Verb::Cancel && panel_ == Panel::Main && !pending_)) {
            wantsExit_ = true;
            return;
        }
        Give({verb});
    }

    // A line is lit first, and the next touch on it opens it.
    void Tap(Spot spot) {
        if (Listens() && (spot.key || spot.line >= 0)) Give(spot);
    }

    std::optional<int> TakeOpenedMemo() { return std::exchange(openedMemo_, std::nullopt); }
    bool IsOpen() const { return open_; }
    bool WantsExit() const { return wantsExit_; }
    int Selected() const { return selected_; }
    int ListSelected() const { return listSelected_; }
    int Memo() const { return memo_; }
    int Scroll() const { return scroll_; }
    int HelpScroll() const { return helpScroll_; }
    int MaxMemoScroll() const { return MemoCount() == 0 ? 0 : shape_.memoMaxScroll[static_cast<std::size_t>(memo_)]; }
    int MemoCount() const { return static_cast<int>(read_.size()); }
    int Unread() const { return static_cast<int>(std::count(read_.begin(), read_.end(), false)); }
    bool WasRead(int index) const { return read_[static_cast<std::size_t>(index)]; }
    Panel CurrentPanel() const { return panel_; }
    std::optional<Refusal> CurrentRefusal() const { return refusal_; }

private:
    struct Channel { int level = 0; bool latch = false; float next = 0.f; };
    Shape shape_;
    std::vector<bool> read_;
    Panel panel_ = Panel::Main, helpFrom_ = Panel::Main;
    int selected_ = 0, lastOpened_ = 0, listSelected_ = 0, memo_ = 0, scroll_ = 0, helpScroll_ = 0;
    bool open_ = false, wantsExit_ = false, baseline_ = false;
    float clock_ = 0.f, lastChange_ = -100.f, lastWheel_ = -100.f, lockUntil_ = 0.f;
    std::optional<Spot> pending_;
    std::optional<Refusal> refusal_;
    std::optional<int> openedMemo_;
    Input previous_;
    Channel move_, side_, page_;
    int jump_ = 0;

    static int Sign(int value) { return (value > 0) - (value < 0); }
    static Channel Capture(int value) { return {Sign(value), value != 0}; }

    void Repeat(Channel& channel, int level, Verb negative, Verb positive) {
        if (level != channel.level) {
            channel.level = level;
            channel.latch = false;
            if (level != 0) {
                Press(level < 0 ? negative : positive);
                channel.next = clock_ + RepeatDelay;
            }
        } else if (level != 0 && !channel.latch && clock_ >= channel.next) {
            Press(level < 0 ? negative : positive);
            channel.next = clock_ + MinInterval;
        }
    }

    bool Listens() const { return open_ && clock_ >= lockUntil_ && !wantsExit_; }

    void Give(Spot command) {
        if (pending_) return;
        if (clock_ - lastChange_ >= MinInterval) Do(command);
        else pending_ = command;
    }

    void ApplyPending() {
        if (!pending_ || clock_ - lastChange_ < MinInterval) return;
        const auto command = *pending_;
        pending_.reset();
        if (command.key == Verb::Cancel && panel_ == Panel::Main) wantsExit_ = true;
        else Do(command);
    }

    void Do(Spot command) {
        const auto previousRefusal = refusal_;
        const bool changed = command.key ? Act(*command.key) : Touch(command.line);
        if (changed) refusal_.reset();
        if (changed || refusal_ != previousRefusal) lastChange_ = clock_;
    }

    bool Touch(int line) {
        int& lit = panel_ == Panel::List ? listSelected_ : selected_;
        return line == lit ? Act(Verb::Select) : Move(lit, line, line);
    }

    static bool Move(int& current, int requested, int last) {
        const int value = std::clamp(requested, 0, std::max(0, last));
        if (current == value) return false;
        current = value;
        return true;
    }

    bool OpenMemo(int index, bool atEnd) {
        memo_ = lastOpened_ = index;
        read_[static_cast<std::size_t>(index)] = true;
        panel_ = Panel::Doc;
        scroll_ = atEnd ? MaxMemoScroll() : 0;
        openedMemo_ = index;
        return true;
    }

    bool OpenHelp() {
        helpFrom_ = panel_;
        helpScroll_ = 0;
        panel_ = Panel::Help;
        return true;
    }

    bool ToMain() {
        panel_ = Panel::Main;
        selected_ = lastOpened_;
        return true;
    }

    bool Act(Verb verb) {
        switch (panel_) {
        case Panel::Main:
            switch (verb) {
            case Verb::Up: case Verb::Prev: return Move(selected_, selected_ - 1, MemoCount() + 1);
            case Verb::Down: case Verb::Next: return Move(selected_, selected_ + 1, MemoCount() + 1);
            case Verb::PageUp: case Verb::First: return Move(selected_, 0, MemoCount() + 1);
            case Verb::PageDown: case Verb::Last: return Move(selected_, MemoCount() + 1, MemoCount() + 1);
            case Verb::Select:
                lastOpened_ = selected_;
                if (selected_ < MemoCount()) return OpenMemo(selected_, false);
                if (selected_ > MemoCount()) return OpenHelp();
                listSelected_ = 0;
                panel_ = Panel::List;
                return true;
            case Verb::Help: return OpenHelp();
            default: return false;
            }
        case Panel::Doc:
            switch (verb) {
            case Verb::Up: return Move(scroll_, scroll_ - 1, MaxMemoScroll());
            case Verb::Down: return Move(scroll_, scroll_ + 1, MaxMemoScroll());
            case Verb::Prev: case Verb::PageUp:
                if (scroll_ > 0) return Move(scroll_, scroll_ - BodyRows, MaxMemoScroll());
                if (memo_ > 0) return OpenMemo(memo_ - 1, true);
                refusal_ = Refusal::TopOfData;
                return false;
            case Verb::Next: case Verb::PageDown:
                if (scroll_ < MaxMemoScroll()) return Move(scroll_, scroll_ + BodyRows, MaxMemoScroll());
                if (memo_ + 1 < MemoCount()) return OpenMemo(memo_ + 1, false);
                refusal_ = Refusal::BottomOfData;
                return false;
            case Verb::First: return Move(scroll_, 0, MaxMemoScroll());
            case Verb::Last: return Move(scroll_, MaxMemoScroll(), MaxMemoScroll());
            case Verb::Cancel: return ToMain();
            case Verb::Help: return OpenHelp();
            default: return false;
            }
        case Panel::List:
            switch (verb) {
            case Verb::Up: case Verb::Prev: return Move(listSelected_, listSelected_ - 1, shape_.printJobs - 1);
            case Verb::Down: case Verb::Next: return Move(listSelected_, listSelected_ + 1, shape_.printJobs - 1);
            case Verb::PageUp: case Verb::First: return Move(listSelected_, 0, shape_.printJobs - 1);
            case Verb::PageDown: case Verb::Last: return Move(listSelected_, shape_.printJobs - 1, shape_.printJobs - 1);
            case Verb::Select: if (shape_.printJobs > 0) refusal_ = Refusal::NotAuthorized; return false;
            case Verb::Cancel: return ToMain();
            case Verb::Help: return OpenHelp();
            default: return false;
            }
        case Panel::Help:
            switch (verb) {
            case Verb::Up: return Move(helpScroll_, helpScroll_ - 1, shape_.helpRows - HelpView);
            case Verb::Down: return Move(helpScroll_, helpScroll_ + 1, shape_.helpRows - HelpView);
            case Verb::Prev: case Verb::PageUp: return Move(helpScroll_, helpScroll_ - HelpView, shape_.helpRows - HelpView);
            case Verb::Next: case Verb::PageDown: return Move(helpScroll_, helpScroll_ + HelpView, shape_.helpRows - HelpView);
            case Verb::First: return Move(helpScroll_, 0, shape_.helpRows - HelpView);
            case Verb::Last: return Move(helpScroll_, shape_.helpRows, shape_.helpRows - HelpView);
            case Verb::Cancel: panel_ = helpFrom_; return true;
            default: return false;
            }
        }
        return false;
    }
};

} // namespace frontrooms::migration::terminal
