#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// FrontRoomsCodex, FrontRoomsRecord and FrontRoomsCodexLines: what a player keeps from run to run. The rules they have lived
// through and the deepest floor. The host stores Saved, translates the words and draws the lines.
namespace frontrooms::migration::run_records {

// Saved by number: append only, never renumber or reuse.
enum class Rule : std::uint8_t {
    ComesToSound = 0,        // The Relay turned toward a noise the player made.
    BareWallsWhereItWas = 1, // A wall that came down where it lingered was seen, or a stripped room walked into.
    CloseDoors = 2,          // A door the player shut held it.
    RunRoomRingsAlarm = 3,   // The first Run! trip.
    HideWhenItComes = 4,
    GoesToRingingPhone = 5,
    MakesItsRounds = 6,      // A sweep the player perceived.
    FlickerMeansNear = 7,    // The lamp overhead failed because of it, then it was in sight.
    GrayArrowsPointToIt = 8,
};

inline constexpr int RuleCount = 9;

// The keys of the language tables.
inline constexpr const char* Words(Rule rule) {
    constexpr const char* words[RuleCount] = {
        "IT COMES TO SOUND.",
        "WHERE THE WALLS ARE TORN, IT HAS BEEN. BARE WALLS HAVE NOTHING LEFT FOR YOU.",
        "CLOSE DOORS BEHIND YOU.",
        "AN ALARM ZONE TRIPS THE ALARM. MAKE FOR THE LIT DOOR.",
        "HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN.",
        "IT GOES TO A RINGING PHONE.",
        "IT MAKES ITS ROUNDS. NOISE BRINGS IT STRAIGHT TO YOU.",
        "WHEN THE LIGHTS FLICKER, IT IS NEAR.",
        "IN THE GRAY, THE WALL ARROWS POINT TO IT, NOT THE WAY OUT.",
    };
    return words[static_cast<int>(rule)];
}

struct Saved final {
    std::string learned; // The rules in the order they were learned: "4,0,3".
    int unread = 0;      // A bit for each rule learned since the rules' page was last opened.
    int words = 0;       // The changes of words this machine has shown, a bit each.
    int deepest = 0;     // 1 is LEVEL 0.
    bool operator==(const Saved&) const = default;
};

// A line of a stairwell landing, in the order they are said.
struct Line final {
    enum class Kind : std::uint8_t { Record, NewRecord, Rule } kind = Kind::Record; // "B3 · RECORD B4", "B5 · NEW RECORD", "RULE · ..."
    int floor = 0, record = 0;
    Rule rule{};
    float seconds = 0.f;
};

class RunRecords final {
public:
    static constexpr float RecordSeconds = 3.f, RuleSeconds = 4.f;

    // True when the saved values have to be written again: the words of a rule it knows are new and its dot came back.
    bool Load(const Saved& saved) {
        *this = {};
        std::string_view rest = saved.learned;
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const auto part = rest.substr(0, comma);
            rest = comma == rest.npos ? std::string_view{} : rest.substr(comma + 1);
            int number = -1;
            const auto read = std::from_chars(part.data(), part.data() + part.size(), number);
            if (read.ec != std::errc{} || read.ptr != part.data() + part.size() || number < 0 || number >= RuleCount || Knows(Rule(number))) continue;
            known_ |= 1 << number;
            order_.push_back(Rule(number));
        }
        unread_ = saved.unread & known_;
        deepest_ = atRunStart_ = std::max(0, saved.deepest);
        words_ = saved.words;
        const int fresh = WordsChanges & ~words_;
        for (int bit = 0; bit < static_cast<int>(WordsChangeRules.size()); ++bit)
            if (fresh & 1 << bit) unread_ |= Bit(WordsChangeRules[bit]) & known_;
        words_ |= fresh;
        return fresh != 0;
    }

    Saved Save() const {
        Saved saved{{}, unread_, words_, deepest_};
        for (const auto rule : order_) saved.learned += (saved.learned.empty() ? "" : ",") + std::to_string(static_cast<int>(rule));
        return saved;
    }

    // True only the first time ever. Stored at once, held from every screen until the next safe moment: a landing, the
    // caught card or a run's start.
    bool Learn(Rule rule) {
        if (Knows(rule)) return false;
        known_ |= Bit(rule);
        unread_ |= Bit(rule);
        held_ |= Bit(rule);
        order_.push_back(rule);
        return true;
    }

    bool Knows(Rule rule) const { return known_ & Bit(rule); }
    const std::vector<Rule>& Learned() const { return order_; } // Oldest first, the held ones last.
    int HeldCount() const { return Count(held_); }
    int ShownCount() const { return static_cast<int>(order_.size()) - HeldCount(); }
    bool UnreadShown() const { return unread_ & ~held_; }

    // The rules' page was opened. False when nothing changed.
    bool MarkRead() {
        if (!UnreadShown()) return false;
        unread_ &= held_;
        return true;
    }

    int Deepest() const { return deepest_; }
    int AtRunStart() const { return atRunStart_; }
    // Worth showing once some run got below LEVEL 0.
    bool HasRecord() const { return deepest_ >= 2; }

    // The player is on this floor. True when no run went that deep before.
    bool Reach(int floor) {
        if (floor <= deepest_) return false;
        deepest_ = floor;
        return true;
    }

    // The record to beat is the one standing now, and what an earlier run left held comes out without a line. True when the
    // deepest floor changed.
    bool BeginRun() {
        atRunStart_ = deepest_;
        lines_.clear();
        Release();
        return Reach(1);
    }

    // The floor's landing: its record line, then a line for each rule held since the last one. Replaces what is still queued.
    void Landing(int floor) {
        lines_.clear();
        if (atRunStart_ >= 2 && floor >= 2)
            lines_.push_back({floor > atRunStart_ ? Line::Kind::NewRecord : Line::Kind::Record, floor, atRunStart_, {}, RecordSeconds});
        for (const auto rule : Release()) lines_.push_back({Line::Kind::Rule, floor, 0, rule, RuleSeconds});
    }

    // The next landing line, once the last one has had its time.
    std::optional<Line> Next() {
        if (lines_.empty()) return {};
        const Line line = lines_.front();
        lines_.pop_front();
        return line;
    }
    int Queued() const { return static_cast<int>(lines_.size()); }

    // A catch: one a noise of the player's brought about teaches that it comes to sound. The newest held rule is the caught
    // card's line, the others come out unread.
    std::optional<Rule> Caught(bool bySound) {
        lines_.clear();
        if (bySound) Learn(Rule::ComesToSound);
        const auto out = Release();
        return out.empty() ? std::nullopt : std::optional<Rule>(out.back());
    }

private:
    // A learned rule whose words changed gets its dot back once. A bit a change, never reused.
    static constexpr std::array WordsChangeRules{Rule::BareWallsWhereItWas, Rule::HideWhenItComes};
    static constexpr int WordsChanges = (1 << WordsChangeRules.size()) - 1;

    std::vector<Rule> order_;
    std::deque<Line> lines_;
    int known_ = 0, unread_ = 0, held_ = 0, words_ = 0, deepest_ = 0, atRunStart_ = 0;

    static constexpr int Bit(Rule rule) { return 1 << static_cast<int>(rule); }
    static int Count(int bits) {
        int count = 0;
        for (; bits; bits &= bits - 1) ++count;
        return count;
    }

    // Oldest first.
    std::vector<Rule> Release() {
        std::vector<Rule> out(order_.end() - HeldCount(), order_.end());
        held_ = 0;
        return out;
    }
};

} // namespace frontrooms::migration::run_records
