#include "FrontRoomsWarnLook.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace frontrooms::migration;
using namespace frontrooms::migration::warn_look;

namespace {

using Cells = std::set<GridCoord, WarnLook::RowOrder>;

relay::Point Middle(GridCoord cell) { return {(cell.x + .5f) * 3.f, 0.f, (cell.y + .5f) * 3.f}; }
GridCoord CellOf(relay::Point at) { return {static_cast<int>(std::floor(at.x / 3.f)), static_cast<int>(std::floor(at.z / 3.f))}; }
bool Near(double a, double b, double slack = 1e-4) { return std::abs(a - b) <= slack; }
bool Same(const Square& a, const Square& b) { return std::memcmp(&a, &b, sizeof a) == 0; }
bool Same(const Record& a, const Record& b) {
    return a.squares.size() == b.squares.size() && std::memcmp(a.squares.data(), b.squares.data(), a.squares.size() * sizeof(Square)) == 0 &&
        a.inUse == b.inUse && a.middle == b.middle && a.clock == b.clock && a.relayLoss == b.relayLoss && a.relayLight == b.relayLight &&
        a.age == b.age && a.ageSeconds == b.ageSeconds && a.tube == b.tube && a.bend == b.bend &&
        std::equal(a.arrows.begin(), a.arrows.end(), b.arrows.begin(), b.arrows.end(),
            [](const auto& x, const auto& y) { return x.cell == y.cell && x.direction == y.direction; });
}
bool IsEmpty(const Record& record) {
    return record.inUse == 0 && record.arrows.empty() && !record.HasScreen() && record.relayLoss == 0.f && record.relayLight == 0.f &&
        std::all_of(record.squares.begin(), record.squares.end(), [](const Square& square) { return Same(square, Square{}); });
}

// FNV-1a over 32-bit integers, low byte first, as the exporter has it.
struct Digest final {
    std::uint64_t value = 0xcbf29ce484222325ull;
    void Add(int number) {
        for (int shift = 0; shift < 32; shift += 8) value = (value ^ (static_cast<std::uint32_t>(number) >> shift & 255u)) * 0x100000001b3ull;
    }
    std::string Text() const {
        char text[17];
        std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(value));
        return text;
    }
};

// ---- the recorded walks

// A walk recorded from Unity's editor (Goldens/c6fbf18f/warn-look-*.txt): what the original's own look answered, frame by frame, on a piece of
// floor that the file carries with it. Its places are the world's, whose map has its corner at -192.
class Walk final {
public:
    // worldsWay: the distances are kept beside the look, as the game keeps them for its lamps.
    Walk(std::string name, const std::filesystem::path& folder, bool worldsWay)
        : name_(std::move(name)), file_(folder / ("warn-look-" + name_ + ".txt"), std::ios::binary), worldsWay_(worldsWay), look_(MakeMap()) {}

    // How many comparisons failed.
    int Play() {
        if (!file_) {
            std::cerr << name_ << ": its golden file is missing\n";
            return 1;
        }
        for (std::string line; std::getline(file_, line);) {
            if (line.empty() || line[0] == '#') {
                if (line.rfind("# tuning", 0) == 0) CheckTuning(line);
                continue;
            }
            Words words(line);
            switch (words.Int()) {
            case 0: Box(words); break;
            case 1: {
                const int z = words.Int();
                for (int x = x0_; x <= x1_; ++x) codes_[Index({x, z})] = words.Int();
                break;
            }
            case 2: {
                words.Int();
                const GridCoord cell = words.Cell();
                codes_[Index(cell)] = words.Int();
                changed_ = true;
                break;
            }
            case 3: ReadInput(words); break;
            case 4: {
                words.Int();
                const GridCoord cell = words.Cell();
                shares_[Index(cell)] = words.Int() / 256.f;
                break;
            }
            case 5: {
                words.Int();
                Started start;
                start.cell = words.Cell();
                start.grey = words.Int() != 0;
                start.step = words.Int();
                start.clock = words.Real();
                start.march = words.Real();
                starts_.push_back(start);
                break;
            }
            case 6: Frame(words); break;
            case 7: CheckSquare(words); break;
            case 8: Expect("frames", words.Int() == frames_); break;
            default: Expect("a kind of line nobody knows", false);
            }
        }
        std::cout << "  " << name_ << (worldsWay_ ? ", with the world's own distances: " : ": ") << frames_ << " frames, " << tables_ << " whole tables, "
                  << arrowsCompared_ << " arrows, " << microseconds_ / std::max(1, frames_) << " us a frame; farthest off";
        for (const auto& [what, off] : farthest_) if (off > 2e-5) std::cout << ' ' << what << ' ' << off;
        std::cout << std::endl;
        for (const auto& [what, wrong] : wrong_)
            std::cerr << "  " << name_ << " DIFFERS: " << what << " in " << wrong.second << " places, first in frame " << wrong.first << '\n';
        Expect("nothing was played", frames_ > 2000 && arrowsCompared_ > 1000);
        return static_cast<int>(wrong_.size());
    }

private:
    struct Words final {
        const char* at;
        explicit Words(const std::string& line) : at(line.c_str()) {}
        long long Number() {
            char* end = nullptr;
            const long long number = std::strtoll(at, &end, 10);
            assert(end != at);
            at = end;
            return number;
        }
        int Int() { return static_cast<int>(Number()); }
        double Real() { return static_cast<double>(Number()) / 100000.; }
        GridCoord Cell() {
            const int x = Int();
            return {x, Int()};
        }
        std::string Word() {
            while (*at == ' ') ++at;
            const char* const from = at;
            while (*at && *at != ' ') ++at;
            return {from, at};
        }
    };
    struct Started final {
        GridCoord cell;
        bool grey;
        int step;
        double clock, march;
    };

    Map MakeMap() {
        Map map;
        map.built = [this](GridCoord cell) { return Built(cell); };
        map.passage = [this](GridCoord a, GridCoord b) { return Passage(a, b); };
        map.opening = [](GridCoord, int) { return Opening{}; };
        map.ceiling = [](GridCoord) { return 2.7f; };
        map.printed = [](GridCoord) { return false; };
        map.lampShare = [this](GridCoord cell) { return shares_[Index(cell)]; };
        map.station = [](GridCoord) { return false; };
        if (worldsWay_) map.way = [this] { return kept_.Found() ? &kept_ : nullptr; };
        return map;
    }

    int Index(GridCoord cell) const {
        const bool inside = cell.x >= x0_ && cell.x <= x1_ && cell.y >= z0_ && cell.y <= z1_;
        return inside ? 1 + (cell.y - z0_) * (x1_ - x0_ + 1) + cell.x - x0_ : 0; // 0: beyond the box nothing is built.
    }
    bool Built(GridCoord cell) const { return codes_[Index(cell)] & 1; }
    relay::AcousticPassage Passage(GridCoord a, GridCoord b) const {
        const GridCoord from = b.x < a.x || b.y < a.y ? b : a;
        switch (codes_[Index(from)] >> (a.y == b.y ? 3 : 6) & 7) {
        case 1: return {EdgeKind::Open, 0.f};
        case 2: return {EdgeKind::Arch, 0.f};
        case 3: return {EdgeKind::Door, 0.f};
        case 4: return {EdgeKind::Door, relay::AjarOpening};
        case 5: return {EdgeKind::Door, relay::ShutOpening};
        case 6: return {EdgeKind::Window, 0.f};
        case 7: return {EdgeKind::Window, relay::ShutOpening};
        default: return {};
        }
    }
    bool Passable(GridCoord from, GridCoord to) const {
        const auto kind = Passage(from, to).kind;
        return Built(to) && kind != EdgeKind::Wall && kind != EdgeKind::Window;
    }

    void Box(Words& words) {
        for (int i = 0; i < 4; ++i) words.Int();
        x0_ = words.Int();
        z0_ = words.Int();
        x1_ = words.Int();
        z1_ = words.Int();
        codes_.assign(1 + (x1_ - x0_ + 1) * (z1_ - z0_ + 1), 0);
        shares_.assign(codes_.size(), 1.f);
    }

    void ReadInput(Words& words) {
        words.Int();
        const auto real = [&](float grain) { return static_cast<float>(words.Int()) / grain; };
        in_.seconds = real(4096.f);
        const bool on = words.Int() != 0;
        relay::Point at, player;
        at.x = real(1024.f) + 192.f;
        at.z = real(1024.f) + 192.f;
        in_.walking = words.Int() != 0;
        in_.heading.x = real(4096.f);
        in_.heading.z = real(4096.f);
        player.x = real(1024.f) + 192.f;
        player.z = real(1024.f) + 192.f;
        in_.phoneRaise = real(1024.f);
        in_.reduceFlashing = words.Int() != 0;
        in_.reduceMotion = words.Int() != 0;
        in_.relayAt = on ? std::optional<relay::Point>(at) : std::nullopt;
        in_.playerAt = player;
        if (changed_) ++in_.revision;
        changed_ = false;
    }

    void Frame(Words& words) {
        words.Int();
        KeepWay();
        const auto turnsBefore = look_.Turns();
        const auto arrowsBefore = look_.Now().arrows;
        const int buildsBefore = look_.FieldBuilds(), choicesBefore = look_.Choices();
        const bool works = in_.relayAt || look_.Busy() || in_.lampsFail;

        const auto begin = std::chrono::steady_clock::now();
        const Record& record = look_.Tick(in_);
        microseconds_ += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count();

        if (works && look_.Clock() >= arrowsAt_) {
            arrowsAt_ = look_.Clock() + .1f;
            CheckArrows(record, arrowsBefore);
        }
        const int built = words.Int();
        if (!worldsWay_) Whole("built", look_.FieldBuilds() - buildsBefore, built);
        Whole("moved", look_.Choices() - choicesBefore, words.Int());
        Real("march", look_.March(), words.Real(), .002);
        Real("marched", look_.Marched(), words.Real());
        Real("pace", look_.Pace(), words.Real());
        Real("slide", look_.Slide(), words.Real());

        std::map<GridCoord, const WarnLook::State*, WarnLook::RowOrder> table;
        double path = 0., number = 0., loss = 0., dark = 0.;
        look_.ForEach([&](const WarnLook::State& state) {
            table[state.cell] = &state;
            path += state.path;
            number += state.number;
            loss += state.loss;
            dark += state.dark;
        });
        Digest set, sides;
        for (const auto& [cell, state] : table) {
            if (state->grey) for (const int part : {cell.x, cell.y}) set.Add(part);
            for (const int part : {cell.x, cell.y, SidesIn(record, cell)}) sides.Add(part);
        }
        const int live = static_cast<int>(table.size());
        Whole("squares", look_.Squares(), words.Int());
        Expect("which squares", set.Text() == words.Word());
        Whole("live", live, words.Int());
        Whole("the record's count", record.inUse, live);
        Expect("sides", sides.Text() == words.Word());
        const double share = std::max(1, live);
        Real("path", path / share, words.Real() / share);
        Real("number", number / share, words.Real() / share);
        Real("loss", loss / share, words.Real() / share);
        Real("dark", dark / share, words.Real() / share);
        Real("numberAt", look_.NumberAt(in_.playerAt), words.Real());
        Real("bodyAt", look_.BodyAt(in_.playerAt), words.Real());
        Whole("ageIn", look_.Ageing(), words.Int());
        Real("age", record.age, words.Real(), .002);
        Real("ageSeconds", record.ageSeconds, words.Real());
        const double tube = words.Real(), bend = words.Real();
        Real("severity", look_.Severity(), words.Real());
        const double flat = words.Real();
        // With nothing left the screen's values are 0 whatever the phone does.
        Real("tube", record.tube, tube * flat);
        Real("bend", record.bend, bend * flat, .0001);
        const int lamps = words.Int();
        for (int i = 0; i < 3; ++i) words.Number();
        Whole("busy", look_.Busy() || lamps > 0, words.Int());
        in_.lampsFail = lamps > 0;

        CheckStarts(turnsBefore);
        ++frames_;
    }

    static int SidesIn(const Record& record, GridCoord cell) { return static_cast<int>(record.squares[WarnLook::SlotOf(cell)].sides & 255u); }

    // The world's own field, built anew by the original's rule.
    void KeepWay() {
        if (!worldsWay_) return;
        if (!in_.relayAt) {
            kept_.Clear();
            keptAt_.reset();
            return;
        }
        if (keptAt_ && keptFor_ == in_.revision && keptWalking_ == in_.walking && std::hypot(keptAt_->x - in_.relayAt->x, keptAt_->z - in_.relayAt->z) <= .25f) return;
        kept_.Build(*in_.relayAt, in_.walking, in_.heading, [this](GridCoord cell) { return Built(cell); }, [this](GridCoord a, GridCoord b) { return Passage(a, b); });
        keptAt_ = in_.relayAt;
        keptFor_ = in_.revision;
        keptWalking_ = in_.walking;
    }

    // The squares that were given their moment in this frame, no more and no fewer.
    void CheckStarts(const std::map<GridCoord, WarnLook::Turn, WarnLook::RowOrder>& before) {
        std::size_t begun = 0;
        for (const auto& [cell, turn] : look_.Turns()) {
            const auto was = before.find(cell);
            begun += !std::isinf(turn.clock) && (was == before.end() || was->second.clock != turn.clock || was->second.march != turn.march);
        }
        Expect("how many squares begin", begun == starts_.size());
        for (const auto& start : starts_) {
            const auto found = look_.Turns().find(start.cell);
            if (found == look_.Turns().end()) {
                Expect("a square that begins", false);
                continue;
            }
            Whole("step", found->second.step, start.step);
            Whole("there or back", look_.IsChosen(start.cell), start.grey);
            Real("begins by the clock", found->second.clock, start.clock, .002);
            Real("begins by the beat", found->second.march, start.march, .002);
        }
        starts_.clear();
    }

    // The files hold no arrows. Their rule was held against Unity as ChooseTowardArrows: a square both of them name points the same way.
    void CheckArrows(const Record& record, const std::vector<way_cue::TowardArrow>& before) {
        if (!in_.relayAt) {
            Expect("arrows of a Relay that is away", record.arrows.empty());
            return;
        }
        const auto built = [this](GridCoord cell) { return Built(cell); };
        const auto passage = [this](GridCoord a, GridCoord b) { return Passage(a, b); };
        const relay::RelayWay& way = look_.Way();
        theirs_.Refresh(*in_.relayAt, way.AheadCell(), false, look_.Clock(), built, passage);
        std::map<GridCoord, int, WarnLook::RowOrder> last, other;
        for (const auto& arrow : before) last[arrow.cell] = arrow.direction;
        for (const auto& arrow : way_cue::ChooseTowardArrows(CellOf(*in_.relayAt), CellOf(in_.playerAt), theirs_, [&](GridCoord cell) { return way.Body(cell); },
                 [&](GridCoord cell) { return way.Ahead(cell); }, [this](GridCoord a, GridCoord b) { return Passable(a, b); },
                 [&](GridCoord cell) { return last.count(cell) ? last[cell] : -1; })) other[arrow.cell] = arrow.direction;
        for (const auto& arrow : record.arrows) {
            const auto* state = look_.Find(arrow.cell);
            Expect("an arrow before its square", state && (state->number < Tuning::reach || way.Ahead(arrow.cell) <= relay::RelayWay::Near));
            if (!other.count(arrow.cell)) continue;
            Whole("direction", arrow.direction, other[arrow.cell]);
            ++arrowsCompared_;
        }
        std::size_t missing = 0;
        look_.ForEach([&](const WarnLook::State& state) {
            missing += state.number < Tuning::reach && other.count(state.cell) && state.toward < 0;
        });
        Expect("a black and white square without its arrow", missing == 0);
    }

    // One square of the whole table: the rules' numbers, and what the picture gets of them.
    void CheckSquare(Words& words) {
        const int frame = words.Int();
        if (frame != tableFrame_) {
            tableFrame_ = frame;
            ++tables_;
        }
        const GridCoord cell = words.Cell();
        const auto* state = look_.Find(cell);
        if (!state) {
            Expect("a square of the whole table", false);
            return;
        }
        const Square& square = look_.Now().squares[WarnLook::SlotOf(cell)];
        Whole("grey", state->grey, words.Int());
        Real("a square's path", state->path, words.Number() / 10000.);
        Real("a square's number", square.number, words.Number() / 10000.);
        const double loss = words.Number() / 10000., dark = words.Number() / 10000.;
        Real("a square's loss", (square.lossDark & 65535u) / 65535., loss);
        Real("a square's dark", (square.lossDark >> 16) / 65535., dark);
        Whole("a square's sides", static_cast<int>(square.sides & 255u), words.Int());
        Expect("a square's place", square.cell == cell && (square.sides & Square::InUse) && state->number == square.number);
        for (int side = 0; side < 4; ++side) {
            const GridCoord next{cell.x + (side == 0) - (side == 1), cell.y + (side == 2) - (side == 3)};
            const auto kind = Built(next) ? Passage(cell, next).kind : EdgeKind::Wall;
            const bool open = kind != EdgeKind::Wall && kind != EdgeKind::Window;
            const bool saysOpen = square.sides >> (8 + side) & 1u, drawsWall = square.sides >> (12 + side) & 1u;
            Expect("a square's openings", saysOpen == open && drawsWall == (kind != EdgeKind::Open));
        }
    }

    void CheckTuning(const std::string& line) {
        Words words(line);
        for (int i = 0; i < 4; ++i) words.Word();
        const Tuning defaults;
        std::set<std::string> named;
        for (std::string name = words.Word(); !name.empty(); name = words.Word()) {
            const double value = words.Number() / 1000.;
            named.insert(name);
            if (name == "reach") Real("reach", Tuning::reach, value, 1e-6);
            else if (name == "roomStep") Real("roomStep", Tuning::roomStep, value, 1e-6);
            else if (name == "holdSeconds") Real("holdSeconds", Tuning::holdSeconds, value, 1e-6);
            else {
                const auto* found = std::find_if(std::begin(Settings), std::end(Settings), [&](const Setting& setting) { return setting.name == name; });
                Expect("tuning " + name, found != std::end(Settings) && Near(defaults.*found->value, value, 1e-6));
            }
        }
        Expect("tuning", named.size() == std::size(Settings) + 3);
    }

    void Expect(const std::string& what, bool right) {
        if (right) return;
        auto& wrong = wrong_.try_emplace(what, frames_, 0).first->second;
        ++wrong.second;
    }
    void Whole(const char* what, int mine, int theirs) { if (mine != theirs) Expect(what, false); }
    void Real(const char* what, double mine, double theirs, double slack = .001) {
        const double off = std::abs(mine - theirs);
        double& most = farthest_[what];
        most = std::max(most, off);
        if (!(off <= slack)) Expect(what, false);
    }

    std::string name_;
    std::ifstream file_;
    bool worldsWay_, changed_ = false;
    int x0_ = 0, z0_ = 0, x1_ = -1, z1_ = -1;
    std::vector<int> codes_{0};
    std::vector<float> shares_{1.f};
    std::vector<Started> starts_;
    Input in_;
    relay::RelayWay kept_;
    std::optional<relay::Point> keptAt_;
    int keptFor_ = -1;
    bool keptWalking_ = false;
    WarnLook look_;
    way_cue::WarnSquares theirs_;
    float arrowsAt_ = 0.f;
    int frames_ = 0, tables_ = 0, tableFrame_ = -1, arrowsCompared_ = 0;
    double microseconds_ = 0.;
    std::map<std::string, std::pair<int, int>> wrong_; // first frame, how often
    std::map<std::string, double> farthest_;
};

// ---- a floor made by hand

struct Scene final {
    std::set<std::pair<int, int>> cells;
    std::map<std::pair<std::pair<int, int>, std::pair<int, int>>, relay::AcousticPassage> sides;
    std::map<std::pair<int, int>, float> shares;
    std::set<std::pair<int, int>> station;
    Opening opening;
    WarnLook look{MakeMap()};
    Input in;

    Scene() { in.seconds = 1.f / 60.f; }
    Scene(const Scene&) = delete;

    void Room(int x0, int z0, int x1, int z1, bool there = true) {
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x) {
                if (there) cells.insert({x, z});
                else cells.erase({x, z});
            }
        ++in.revision;
    }
    void Side(GridCoord a, GridCoord b, relay::AcousticPassage passage) {
        sides[std::minmax(std::pair{a.x, a.y}, std::pair{b.x, b.y})] = passage;
        ++in.revision;
    }
    const Record& Run(float seconds) {
        for (float left = seconds; left > 1e-4f; left -= in.seconds) look.Tick(in);
        return look.Now();
    }
    const Square& At(GridCoord cell) const { return look.Now().squares[WarnLook::SlotOf(cell)]; }

private:
    bool Built(GridCoord cell) const { return cells.count({cell.x, cell.y}) != 0; }
    relay::AcousticPassage Passage(GridCoord a, GridCoord b) const {
        if (!Built(a) || !Built(b)) return {};
        const auto found = sides.find(std::minmax(std::pair{a.x, a.y}, std::pair{b.x, b.y}));
        return found == sides.end() ? relay::AcousticPassage{EdgeKind::Open, 0.f} : found->second;
    }
    Map MakeMap() {
        Map map;
        map.built = [this](GridCoord cell) { return Built(cell); };
        map.passage = [this](GridCoord a, GridCoord b) { return Passage(a, b); };
        map.opening = [this](GridCoord, int) { return opening; };
        map.ceiling = [](GridCoord cell) { return cell.x < 0 ? 5.4f : 2.7f; };
        map.printed = [](GridCoord cell) { return cell.x >= 0; };
        map.lampShare = [this](GridCoord cell) {
            const auto found = shares.find({cell.x, cell.y});
            return found == shares.end() ? 1.f : found->second;
        };
        map.station = [this](GridCoord cell) { return station.count({cell.x, cell.y}) != 0; };
        return map;
    }
};

} // namespace

static void Values() {
    Tuning tuning;
    assert(tuning.Set("squareSeconds", 3.4f) && tuning.squareSeconds == 3.4f && tuning.Set("bend", 0.f) && tuning.bend == 0.f);
    // The reach, the step and the hold are WarnSquares': nobody may believe to have set them here.
    for (const char* name : {"reach", "roomStep", "holdSeconds", "bendy", ""}) assert(!tuning.Set(name, 1.f));
    const Tuning defaults;
    for (const auto& setting : Settings) assert(setting.low <= defaults.*setting.value && defaults.*setting.value <= setting.high);
    assert(Near(AgeSeconds(defaults, false), 2.2727f) && Near(AgeSeconds(defaults, true), 3.074f));

    // On average the turning runs at .543 of its even speed, however long the frames are.
    for (const float seconds : {1.f / 60.f, .25f}) {
        Beat beat;
        beat.rng = Seed({3, 4}, 5);
        double got = 0.;
        const int frames = static_cast<int>(60000.f / seconds);
        for (int i = 0; i < frames; ++i) got += beat.Run(seconds, defaults);
        assert(Near(got / (frames * static_cast<double>(seconds)), .543, .01));
    }
    Tuning even;
    even.beatPause = even.beatSurge = 0.f;
    Beat beat;
    assert(beat.Run(.125f, even) == .125f && beat.Pace() == 1.f);
}

// The record's one square, bit for bit as FWarnSquare has it.
static void Table() {
    Scene scene;
    scene.Room(-3, -3, 3, 3);
    scene.Side({0, 0}, {1, 0}, {EdgeKind::Arch, 0.f});
    scene.Side({0, 0}, {-1, 0}, {EdgeKind::Door, relay::ShutOpening});
    scene.Side({0, 0}, {0, -1}, {EdgeKind::Window, relay::ShutOpening});
    scene.opening = {.3f, 1.6f};
    scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    scene.look.Tick(scene.in);
    const Square& square = scene.At({0, 0});
    assert(square.cell == (GridCoord{0, 0}) && scene.look.Now().inUse == 49);
    assert((square.sides >> 8) == (0b0111u | 0b1011u << 4 | 1u << 8 | 1u << 9)); // Open to +x, -x, +z; a wall drawn on +x, -x, -z; paper; in use.
    // The doorway's middle .3 m along: (.3 / 3 + .5) * 255. A side without an opening keeps 128.
    assert(square.middle == (153u | 153u << 8 | 128u << 16 | 128u << 24) && square.halfWidth == (136u | 136u << 8 | 128u << 16 | 128u << 24));
    assert(square.lampCeiling == Share16(2.7 / 8.) << 16 && scene.At({-1, 0}).lampCeiling == Share16(5.4 / 8.) << 16);
    assert(!(scene.At({-1, 0}).sides & Square::Paper));
    assert(scene.At({9, 9}).cell == Square{}.cell && Same(scene.At({9, 9}), Square{}));
    // A door as it is, one metre wide, its middle where the side has it.
    Scene door;
    door.Room(0, 0, 1, 0);
    door.Side({0, 0}, {1, 0}, {EdgeKind::Door, 0.f});
    door.in.relayAt = door.in.playerAt = Middle({0, 0});
    door.look.Tick(door.in);
    assert((door.At({0, 0}).halfWidth & 255u) == 85u && (door.At({0, 0}).middle & 255u) == 128u);

    // While all is one room of black and white the field runs on inside, and the line lies in the openings of its edge.
    Scene edge;
    edge.Room(0, 0, 40, 0);
    edge.in.relayAt = edge.in.playerAt = Middle({0, 0});
    edge.Run(8.f);
    const int last = edge.look.Squares() - 1;
    assert(last == 5 && (edge.At({last, 0}).sides & 255u) == (2u | 1u << 2) && (edge.At({last + 1, 0}).sides & 255u) == (1u | 2u << 2));
    assert((edge.At({0, 0}).sides & 255u) == 1u && Near(edge.At({last, 0}).number, 8.6));
}

// A square turns whole, waits for its moment, and its strip settles last; its lamp out makes the print glow.
static void Turning() {
    Scene scene;
    scene.Room(-20, 0, 20, 0);
    scene.look.tuning.beatPause = scene.look.tuning.beatSurge = scene.look.tuning.beatJumble = 0.f; // An even turning, by the clock.
    scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    const float dt = scene.in.seconds;
    scene.look.Tick(scene.in);
    const auto& turns = scene.look.Turns();
    for (int x = -5; x <= 5; ++x) assert(turns.at({x, 0}).step == std::abs(x) && Near(turns.at({x, 0}).clock, dt + std::abs(x) * 3. / 16.));
    assert(!turns.count({6, 0}) && scene.look.Squares() == 11 && Near(scene.look.NumberAt(Middle({5, 0})), 19.6));
    // Its turn takes one second, the strip's rest .8 more.
    float began = 0.f, black = 0.f, still = 0.f;
    for (int i = 0; i < 300; ++i) {
        scene.look.Tick(scene.in);
        const float number = scene.look.Find({5, 0})->number;
        if (began == 0.f && number < 19.6f) began = scene.look.Clock();
        if (black == 0.f && number <= 11.6f) black = scene.look.Clock();
        if (still == 0.f && number <= 8.6f) still = scene.look.Clock();
    }
    assert(Near(began, dt + 5. * 3. / 16., 2. * dt) && Near(black - began, 1., 3. * dt) && Near(still - black, .8, 3. * dt));
    assert(scene.look.IsGrey({5, 0}) && !scene.look.IsGrey({6, 0}) && scene.look.Find({0, 0})->number == 0.f);

    // Within 7.5 m all colour is gone, from 30 m on none is. A black and white square is no less without it than its number says.
    assert(scene.look.Find({2, 0})->loss == 1.f && Near(scene.look.Find({5, 0})->loss, Smooth(0.f, 1.f, (30. - 8.6) / 22.5)) && scene.look.Find({11, 0})->loss == 0.f);
    assert(scene.look.Find({8, 0})->loss > 0.f && scene.look.Find({8, 0})->loss < 1.f && scene.look.Now().relayLoss == 1.f);
    scene.shares[{1, 0}] = .1f;
    scene.shares[{2, 0}] = .225f;
    scene.shares[{3, 0}] = .35f;
    scene.Run(1.f);
    assert(scene.look.Find({1, 0})->dark == 1.f && Near(scene.look.Find({2, 0})->dark, .5) && scene.look.Find({3, 0})->dark == 0.f);

    // Between two middles the number runs on where the way is open, and stays flat toward a wall.
    const float five = scene.look.Find({5, 0})->number, six = scene.look.Find({6, 0})->number;
    assert(Near(scene.look.NumberAt({18.f, 0.f, 1.5f}), (five + six) / 2.) && Near(scene.look.NumberAt({16.5f, 0.f, 2.9f}), five));
    assert(Near(scene.look.BodyAt({4.5f, 0.f, 1.5f}), 3.) && Near(scene.look.BodyAt({3.f, 0.f, 1.5f}), 1.5) && scene.look.BodyAt(Middle({200, 0})) == Far);
}

// The rarer values of its beat, which no recorded walk has.
static void Beats() {
    const auto start = [](Scene& scene) {
        scene.Room(-20, 0, 20, 0);
        scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    };
    // Slowly at first, in a rush at the end: five squares take as long as before.
    Scene rush;
    start(rush);
    rush.look.tuning.beatJumble = 0.f;
    rush.look.tuning.beatRush = 1.f;
    rush.look.Tick(rush.in);
    const auto at = [&](int x) { return (rush.look.Turns().at({x, 0}).clock - rush.in.seconds) * 16. / 3.; };
    assert(Near(at(0), 0.) && Near(at(5), 5.) && at(1) > 2. && at(1) < 3. && at(2) - at(1) > at(3) - at(2) && at(4) < 5.);

    // Each in its own time: no square waits for the shared beat, and the halts are their own.
    Scene alone;
    start(alone);
    alone.look.tuning.beatTogether = 0.f;
    bool apart = false;
    for (int i = 0; i < 120; ++i) {
        const float west = alone.look.Find({-1, 0}) ? alone.look.Find({-1, 0})->number : 0.f, east = alone.look.Find({1, 0}) ? alone.look.Find({1, 0})->number : 0.f;
        alone.look.Tick(alone.in);
        const auto* a = alone.look.Find({-1, 0});
        const auto* b = alone.look.Find({1, 0});
        apart |= i > 0 && (a->number == west) != (b->number == east) && a->number > 12.f && b->number > 12.f;
    }
    assert(apart);

    // Seven times a second it shows how far it has got. Reduce Flashing takes no steps.
    for (const bool calm : {false, true}) {
        Scene steps;
        start(steps);
        steps.look.tuning.beatPause = steps.look.tuning.beatSurge = 0.f;
        steps.look.tuning.beatSteps = 7.f;
        steps.in.reduceFlashing = calm;
        int shown = 0;
        float was = Far;
        for (int i = 0; i < 60; ++i) {
            steps.look.Tick(steps.in);
            const float now = steps.look.Find({0, 0})->number;
            shown += now != was;
            was = now;
        }
        assert(calm ? shown > 50 : shown >= 5 && shown <= 9);
    }

    // It gives way while it halts half way, and never by more than 1.6 m.
    Scene back;
    start(back);
    back.look.tuning.beatBack = 1.f;
    float most = 0.f;
    for (int i = 0; i < 240; ++i) {
        back.look.Tick(back.in);
        const auto* state = back.look.Find({0, 0});
        assert(state->number >= state->even && state->number <= state->even + 1.61f);
        most = std::max(most, state->number - state->even);
    }
    assert(most > .2f);
}

// A chunk that goes takes its squares with it at once; when it comes back they are new ones.
static void ChunkLeaves() {
    Scene scene;
    scene.Room(0, 0, 23, 23);
    scene.in.relayAt = scene.in.playerAt = Middle({12, 12});
    scene.Run(6.f);
    const GridCoord gone{16, 12}, beside{15, 12};
    assert(scene.look.Find(gone) && scene.look.IsGrey(gone) && scene.look.Find(gone)->loss > .9f);
    const int before = scene.look.Now().inUse;
    int inChunk = 0;
    scene.look.ForEach([&](const WarnLook::State& state) { inChunk += state.cell.x >= 16 && state.cell.y >= 8 && state.cell.y <= 15; });
    assert(inChunk > 40);
    scene.Room(16, 8, 23, 15, false);
    scene.look.Tick(scene.in);
    assert(!scene.look.Find(gone) && Same(scene.At(gone), Square{}) && scene.look.NumberAt(Middle(gone)) == Far);
    assert(scene.look.Now().inUse == before - inChunk && scene.look.IsGrey(beside));
    // Toward the hole there is a wall now. It takes a few frames until every square has been read anew.
    scene.Run(.2f);
    assert((scene.At(beside).sides & 3u) == 0u && !(scene.At(beside).sides >> 8 & 1u) && (scene.At(beside).sides >> 12 & 1u));

    // Those it holds are read first, 96 in a frame, and the ones that came back after them.
    scene.Room(16, 8, 23, 15);
    int frames = 0;
    while (!scene.look.Find(gone) && frames++ < 60) scene.look.Tick(scene.in);
    assert(frames >= before / WarnLook::ReadsAFrame - 1 && frames <= before / WarnLook::ReadsAFrame + 2);
    const auto* back = scene.look.Find(gone);
    assert(back && back->grey && back->number > 19.f && back->loss < .05f && back->dark == 0.f);
    scene.Run(.2f);
    assert((scene.At(beside).sides >> 8 & 1u) && !(scene.At(beside).sides >> 12 & 1u));
    scene.Run(6.f);
    assert(scene.look.IsGrey(gone) && scene.look.Now().inUse == before);
}

// The Relay is gone: every square turns back, the farthest first, and at the end nothing of the look is left.
static void RelayLeaves() {
    Scene scene;
    scene.Room(-20, -20, 20, 20);
    scene.look.tuning.beatJumble = 0.f;
    scene.in.relayAt = Middle({0, 0});
    scene.in.playerAt = Middle({1, 0});
    scene.in.heading = {1.f, 0.f, 0.f};
    scene.Run(8.f);
    assert(scene.look.Busy() && scene.look.Now().age == scene.look.Now().ageSeconds && scene.look.Now().tube > .5f && !scene.look.Now().arrows.empty());
    const auto turns = scene.look.Turns();
    std::vector<GridCoord> chosen;
    int last = 0;
    scene.look.ForEach([&](const WarnLook::State& state) {
        if (!state.grey) return;
        chosen.push_back(state.cell);
        last = std::max(last, turns.at(state.cell).step);
    });
    assert(static_cast<int>(chosen.size()) == scene.look.Squares() && last >= 5);

    scene.in.relayAt.reset();
    scene.look.Tick(scene.in);
    assert(scene.look.Squares() == 0 && scene.look.BodyAt(scene.in.playerAt) == Far && scene.look.Now().relayLoss == 0.f);
    for (const auto cell : chosen)
        assert(Near(scene.look.Turns().at(cell).march - scene.look.March(), (last - turns.at(cell).step) * 3. / 16., 1e-3));
    bool ordered = true, arrows = false;
    for (int i = 0; i < 1200 && scene.look.Busy(); ++i) {
        scene.look.Tick(scene.in);
        // On the row through it a square is never behind one nearer to where it stood.
        for (int x = 0; x < 5; ++x) {
            const auto *inner = scene.look.Find({x, 0}), *outer = scene.look.Find({x + 1, 0});
            if (inner && outer) ordered &= outer->number >= inner->number - 1e-4f;
        }
        arrows |= i > 7 && !scene.look.Now().arrows.empty();
    }
    assert(ordered && !arrows && !scene.look.Busy() && scene.look.Clock() < 25.f && IsEmpty(scene.look.Now()));
    scene.look.Tick(scene.in);
    assert(scene.look.Turns().empty() && IsEmpty(scene.look.Now()));

    // A lamp that still shows it keeps the look at work, so that its beat runs on.
    const float march = scene.look.March();
    scene.in.lampsFail = true;
    scene.Run(1.f);
    assert(scene.look.March() > march);
    scene.in.lampsFail = false;

    // It is only where nothing is built, and goes before a square was chosen: the next place it is seen at counts, however near.
    scene.in.relayAt = relay::Point{63.5f, 0.f, 1.5f};
    scene.in.playerAt = Middle({19, 0});
    scene.Run(.5f);
    assert(scene.look.Squares() == 0 && scene.look.Busy());
    scene.in.relayAt.reset();
    scene.Run(.1f);
    scene.in.relayAt = relay::Point{62.5f, 0.f, 1.5f};
    scene.look.Tick(scene.in);
    assert(scene.look.Squares() > 0 && scene.look.IsChosen({20, 0}));
    scene.in.relayAt.reset();
    scene.Run(20.f);
    assert(!scene.look.Busy());

    // It comes back to the very same place: the distances are there at once.
    scene.in.playerAt = Middle({1, 0});
    scene.in.relayAt = Middle({0, 0});
    scene.look.Tick(scene.in);
    assert(Near(scene.look.BodyAt(Middle({1, 0})), 3.) && scene.look.Squares() == static_cast<int>(chosen.size()));
}

// A new run is as the first one was. A new floor has nothing of the old one left, in the same frame.
static void NewRun() {
    const auto play = [](Scene& scene, std::vector<Record>& frames) {
        scene.in.relayAt = Middle({2, 2});
        scene.in.playerAt = Middle({3, 2});
        scene.in.heading = {1.f, 0.f, 0.f};
        for (int i = 0; i < 400; ++i) {
            scene.in.walking = i > 150;
            if (scene.in.walking) scene.in.relayAt->x += .06f;
            frames.push_back(scene.look.Tick(scene.in));
        }
    };
    Scene scene;
    scene.Room(-12, -3, 40, 6);
    std::vector<Record> first, second;
    scene.look.Begin();
    play(scene, first);
    assert(scene.look.Busy() && first.back().age > 0.f);
    scene.look.Begin();
    assert(scene.look.Clock() == 0.f && !scene.look.Busy() && IsEmpty(scene.look.Now()));
    play(scene, second);
    for (std::size_t i = 0; i < first.size(); ++i) assert(Same(first[i], second[i]));

    const float clock = scene.look.Clock();
    scene.look.Clear();
    assert(scene.look.Clock() == clock && !scene.look.Busy() && IsEmpty(scene.look.Now()) && scene.look.Turns().empty());
    assert(scene.look.NumberAt(scene.in.playerAt) == Far && scene.look.BodyAt(scene.in.playerAt) == Far && scene.look.March() == 0.f);
    // There the squares begin to turn anew, none is black and white already.
    scene.Run(.15f);
    assert(scene.look.NumberAt(scene.in.playerAt) < 19.61f && scene.look.NumberAt(scene.in.playerAt) > 16.f && scene.look.Now().age == 0.f);
    // The picture's clock begins again after ten minutes, the look's own does not.
    scene.look.Clear();
    scene.in.relayAt.reset();
    scene.in.seconds = .5f;
    scene.Run(600.f);
    assert(scene.look.Clock() > 600.f && Near(scene.look.Now().clock, scene.look.Clock() - 600.f, 1e-3));
}

// The table is a torus of 192 m: a square and the one 64 further share a slot and never each other's numbers.
static void Torus() {
    Scene scene;
    scene.Room(-40, -1, 140, 1);
    const GridCoord here{10, 0}, there{74, 0};
    assert(WarnLook::SlotOf(here) == WarnLook::SlotOf(there) && WarnLook::SlotOf({-54, 0}) == WarnLook::SlotOf(here));
    scene.in.relayAt = scene.in.playerAt = Middle(here);
    scene.Run(6.f);
    std::map<GridCoord, float, WarnLook::RowOrder> numbers;
    scene.look.ForEach([&](const WarnLook::State& state) { numbers[state.cell] = state.number; });
    assert(scene.look.Find(here) && !scene.look.Find(there) && scene.At(here).cell == here && scene.look.NumberAt(Middle(there)) == Far);

    // Both are put 192 m on. The old squares are gone in the same frame, not turned back.
    scene.in.relayAt = scene.in.playerAt = Middle(there);
    scene.look.Tick(scene.in);
    assert(scene.look.Now().middle == there && !scene.look.Find(here) && scene.look.Find(there) && scene.At(here).cell == there);
    assert(scene.look.NumberAt(Middle(here)) == Far && scene.look.Find(there)->number > 19.f);
    scene.look.ForEach([&](const WarnLook::State& state) { assert(std::abs(state.cell.x - there.x) <= WarnLook::Window); });
    scene.Run(8.f);
    assert(!numbers.empty() && scene.look.Now().inUse == static_cast<int>(numbers.size()));
    for (const auto& [cell, number] : numbers) assert(Near(scene.look.Find({cell.x + 64, cell.y})->number, number, 1e-3));

    // Only the player goes: past 31 squares the table lets go of what it holds, though the Relay still stands there.
    scene.in.playerAt = Middle({there.x + 60, 0});
    scene.look.Tick(scene.in);
    assert(scene.look.Now().inUse == 0 && scene.look.Squares() > 0 && scene.look.Busy());
    scene.in.playerAt = Middle({there.x + 30, 0});
    scene.look.Tick(scene.in);
    assert(scene.look.Find(there) && scene.look.Find(there)->number > 19.f && !scene.look.Find({there.x - 2, 0}));
}

// Reduce Flashing ages the screen evenly by a slower set, Reduce Motion keeps the glass flat; both take the bend away at once.
static void Comfort() {
    const auto near = [](Scene& scene) {
        scene.Room(-15, -15, 15, 15);
        scene.in.relayAt = Middle({0, 0});
        scene.in.playerAt = Middle({1, 0});
    };
    Scene plain;
    near(plain);
    plain.Run(12.f);
    const Record at = plain.look.Now();
    assert(at.age == at.ageSeconds && Near(at.tube, .8 * Smooth(0.f, 1.f, (18. - plain.look.BodyAt(plain.in.playerAt)) / 15.)) && Near(at.bend, .007, 1e-4));

    // The phone in hand: both lie flat, half way half as much.
    plain.in.phoneRaise = .5f;
    plain.look.Tick(plain.in);
    assert(Near(plain.look.Now().tube, at.tube * .5, 1e-3) && Near(plain.look.Now().bend, at.bend * .5, 1e-4));
    plain.in.phoneRaise = 1.f;
    plain.look.Tick(plain.in);
    assert(plain.look.Now().tube == 0.f && plain.look.Now().bend == 0.f && plain.look.Now().age > 0.f);
    plain.in.phoneRaise = 0.f;

    plain.in.reduceMotion = true;
    plain.look.Tick(plain.in);
    assert(plain.look.Now().bend == 0.f && Near(at.tube - plain.look.Now().tube, .9 * plain.in.seconds, 1e-3));
    plain.Run(1.5f);
    assert(plain.look.Now().tube == 0.f && plain.look.Now().age == plain.look.Now().ageSeconds);
    plain.in.reduceMotion = false;
    plain.look.Tick(plain.in);
    assert(plain.look.Now().bend > 0.f && plain.look.Now().bend < .001f); // Back as slowly as ever, not in one stroke.

    Scene calm;
    near(calm);
    calm.in.reduceFlashing = true;
    float began = 0.f, old = 0.f;
    for (int i = 0; i < 900; ++i) {
        const float age = calm.look.Now().age;
        const Record& now = calm.look.Tick(calm.in);
        assert(now.bend == 0.f && Near(now.ageSeconds, 3.074));
        if (began == 0.f && now.age > 0.f) began = calm.look.Clock();
        if (began > 0.f && now.age < now.ageSeconds) assert(Near(now.age - age, calm.in.seconds, 1e-5)); // No halts.
        if (old == 0.f && now.age == now.ageSeconds) old = calm.look.Clock();
    }
    assert(Near(old - began, 3.074, .05) && calm.look.Now().tube > .5f);

    // The player walks out: the glass lies flat first, then the screen turns new, twice as fast as it grew old.
    calm.in.reduceFlashing = false;
    calm.look.tuning.beatScreen = 0.f;
    calm.in.playerAt = Middle({12, 0});
    float flat = 0.f, fresh = 0.f;
    for (int i = 0; i < 900 && fresh == 0.f; ++i) {
        const Record& now = calm.look.Tick(calm.in);
        if (now.tube >= .05f) assert(now.age >= now.ageSeconds);
        else if (flat == 0.f) flat = calm.look.Clock();
        if (now.age == 0.f) fresh = calm.look.Clock();
    }
    assert(flat > 0.f && Near(fresh - flat, 2.2727 / 2., .05));
}

// In a pause nothing moves, whatever the host says meanwhile, and after it all goes on as if it had not been.
static void Pause() {
    Scene played, paused;
    for (Scene* scene : {&played, &paused}) {
        scene->Room(-12, -6, 30, 6);
        scene->in.relayAt = Middle({0, 0});
        scene->in.playerAt = Middle({2, 0});
        scene->in.heading = {1.f, 0.f, 0.f};
        scene->in.walking = true;
    }
    for (int i = 0; i < 500; ++i) {
        for (Scene* scene : {&played, &paused}) scene->in.relayAt->x += .04f;
        played.look.Tick(played.in);
        paused.look.Tick(paused.in);
        assert(Same(played.look.Now(), paused.look.Now()));
        if (i % 7) continue;
        Input stopped = paused.in;
        stopped.seconds = 0.f;
        stopped.phoneRaise = 1.f;
        stopped.reduceFlashing = true;
        if (i % 2) stopped.relayAt.reset();
        const float clock = paused.look.Clock();
        assert(Same(paused.look.Tick(stopped), played.look.Now()) && paused.look.Clock() == clock);
    }
}

// The arrows follow the squares as they turn, not as they are chosen.
static void Arrows() {
    const auto find = [](const Record& record, GridCoord cell) {
        for (const auto& arrow : record.arrows) if (arrow.cell == cell) return arrow.direction;
        return -1;
    };
    // Two squares beyond the reach the black and white runs on to the wall: chosen with the others, but their arrows wait until they have turned.
    Scene scene;
    scene.Room(-20, 0, 7, 0);
    scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    scene.look.Tick(scene.in);
    const Record& now = scene.look.Now();
    assert(scene.look.IsChosen({7, 0}) && !scene.look.IsChosen({-6, 0}) && find(now, {0, 0}) == -1);
    assert(find(now, {-5, 0}) == 0 && find(now, {-1, 0}) == 0 && find(now, {1, 0}) == 2 && find(now, {5, 0}) == 2);
    assert(find(now, {6, 0}) == -1 && find(now, {7, 0}) == -1);
    int late = 0;
    for (int i = 0; i < 480; ++i) {
        scene.look.Tick(scene.in);
        const bool turned = scene.look.IsGrey({7, 0}), points = find(now, {7, 0}) == 2;
        assert(turned || !points);
        late += turned && !points;
    }
    assert(find(now, {7, 0}) == 2 && find(now, {6, 0}) == 2 && late <= 7); // Ten times a second.

    // Ahead of a walking Relay they are out before it comes, and point back at it.
    Scene walk;
    walk.Room(-20, 0, 30, 0);
    walk.in.relayAt = walk.in.playerAt = Middle({0, 0});
    walk.in.heading = {1.f, 0.f, 0.f};
    walk.in.walking = true;
    walk.look.Tick(walk.in);
    assert(walk.look.IsChosen({7, 0}) && !walk.look.IsGrey({7, 0}) && find(walk.look.Now(), {7, 0}) == 2 && find(walk.look.Now(), {8, 0}) == -1);

    // Two ways of one length: the one it points already is kept while it still leads there.
    Scene ring;
    ring.Room(0, 0, 2, 2);
    ring.cells.erase({1, 1});
    ring.in.relayAt = ring.in.playerAt = Middle({0, 0});
    ring.Side({1, 2}, {2, 2}, {});
    ring.look.Tick(ring.in);
    assert(find(ring.look.Now(), {2, 2}) == 3);
    ring.Side({1, 2}, {2, 2}, {EdgeKind::Open, 0.f});
    ring.Run(.5f);
    assert(ring.look.Way().Body({1, 2}) == ring.look.Way().Body({2, 1}) && find(ring.look.Now(), {2, 2}) == 3);
    ring.Side({2, 1}, {2, 2}, {});
    ring.Run(.5f);
    assert(find(ring.look.Now(), {2, 2}) == 2);

    // No arrow leads through a window, though the black and white reaches through it.
    Scene window;
    window.Room(0, 0, 2, 0);
    window.Side({0, 0}, {1, 0}, {EdgeKind::Window, 0.f});
    window.in.relayAt = window.in.playerAt = Middle({0, 0});
    window.Run(3.f);
    assert(window.look.IsGrey({1, 0}) && find(window.look.Now(), {1, 0}) == -1 && find(window.look.Now(), {2, 0}) == 2);
}

// Floor 1's warden: how it walks is read from where it stands, and the station keeps its arrows.
static void Staged() {
    Scene scene;
    scene.Room(-20, 0, 20, 0);
    scene.station.insert({2, 0});
    scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    scene.in.staged = true;
    const auto points = [&](GridCoord cell) {
        const auto& arrows = scene.look.Now().arrows;
        return std::any_of(arrows.begin(), arrows.end(), [&](const auto& arrow) { return arrow.cell == cell; });
    };
    scene.Run(1.f);
    assert(!scene.look.Way().AheadCell() && points({1, 0}) && !points({2, 0}) && points({3, 0}));
    for (int i = 0; i < 30; ++i) {
        scene.in.relayAt->x -= 1.2f * scene.in.seconds;
        scene.look.Tick(scene.in);
    }
    assert(scene.look.Way().AheadCell() && scene.look.Way().AheadCell()->x < 0);
    scene.Run(1.f);
    assert(!scene.look.Way().AheadCell());
    // The real one says it itself, and then the station's arrows turn too.
    scene.in.staged = false;
    scene.in.walking = true;
    scene.in.heading = {1.f, 0.f, 0.f};
    scene.Run(.2f);
    assert(scene.look.Way().AheadCell() && scene.look.Way().AheadCell()->x > 0 && points({2, 0}));
}

// Its own cool light: on where its square's lamp is under half, slowly; off at once with it.
static void OwnLight() {
    Scene scene;
    scene.Room(-5, 0, 5, 0);
    scene.in.relayAt = scene.in.playerAt = Middle({0, 0});
    scene.in.ownLamp = 1.f;
    assert(scene.Run(2.f).relayLight == 0.f);
    scene.in.ownLamp = 0.f;
    assert(Near(scene.Run(1.f).relayLight, 1.6 * (1. - std::exp(-1.)), .02));
    scene.look.tuning.relayGlow = 0.f; // Never less than it takes to see it.
    assert(Near(scene.Run(8.f).relayLight, .8, .01));
    scene.in.ownLamp = .25f;
    assert(Near(scene.Run(8.f).relayLight, .4, .01));
    scene.in.hasBody = false;
    assert(scene.look.Tick(scene.in).relayLight == 0.f);
    scene.in.hasBody = true;
    assert(scene.look.Tick(scene.in).relayLight < .02f);
}

int main(int argc, char** argv) {
    const std::filesystem::path beside = std::filesystem::path(__FILE__).parent_path() / "Goldens" / "c6fbf18f";
    const std::filesystem::path folder = argc > 1 ? argv[1] : std::filesystem::exists(beside) ? beside : std::filesystem::path("Goldens") / "c6fbf18f";
    int wrong = 0;
    for (const char* name : {"past", "chase", "away"}) wrong += Walk(name, folder, false).Play();
    wrong += Walk("chase", folder, true).Play();
    if (wrong) {
        std::cerr << "The black and white look does not play the recorded walks\n";
        return 1;
    }
    Values();
    Table();
    Turning();
    Beats();
    ChunkLeaves();
    RelayLeaves();
    NewRun();
    Torus();
    Comfort();
    Pause();
    Arrows();
    Staged();
    OwnLight();
    std::cout << "Black and white look tests passed\n";
}
