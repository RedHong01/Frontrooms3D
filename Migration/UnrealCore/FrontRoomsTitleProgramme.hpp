#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace frontrooms::migration {

enum class TitleFamily : std::uint8_t { Level0, Office, Run, Waiting, Pool, Low, Club, DarkPool, RunTail, Computer, Files, Training, Dock };
enum class TitleProgramme : std::uint8_t { Today, Tour, Drift, Descent };
enum class TitleDoorZone : std::uint8_t { Level0, Office, NightPost, BackOfHouse, Run, Pool };

using TitleFamilyMask = std::uint16_t;
constexpr TitleFamilyMask TitleBit(TitleFamily family) {
    return static_cast<TitleFamilyMask>(1u << static_cast<unsigned>(family));
}
constexpr std::uint8_t TitleDoorBit(TitleDoorZone zone) {
    return static_cast<std::uint8_t>(1u << static_cast<unsigned>(zone));
}

struct TitleProgrammeOptions final {
    TitleProgramme programme = TitleProgramme::Tour;
    bool poolStopsReady = true;
    bool todayDoors = false;
    bool poolDoorsLive = true;
    std::int32_t driftSeed = 0;
    // Zone meshes are a separate availability gate from the vignettes behind them.
    std::uint8_t builtDoors = 0x3fu;
};

struct TitleDoorLook final {
    TitleDoorZone zone = TitleDoorZone::Level0;
    int side = 0;
};

struct TitleProgrammeSlot final {
    std::int32_t sequence = 0;
    TitleFamily family = TitleFamily::Level0;
    TitleDoorZone farDoor = TitleDoorZone::Level0;
    bool connected = false;
    bool opening = false;
    bool opened = false;
    bool broken = false;
    float doorProgress = 0.f;
};

struct TitleProgrammeTerminal final {
    std::int32_t firstClosed = 0, sequence = 0;
    bool turnIntoLevel0 = false;
    bool replaceWithLevel0Door = false;
};

namespace title_detail {

// Unity's seeded System.Random subtractive sequence. Arithmetic wraps like C# int in unchecked mode.
class UnityRandom final {
public:
    explicit UnityRandom(std::int32_t seed) {
        constexpr std::int32_t max = std::numeric_limits<std::int32_t>::max();
        const std::int32_t absSeed = seed == std::numeric_limits<std::int32_t>::min() ? max : seed < 0 ? -seed : seed;
        std::int32_t mj = 161803398 - absSeed;
        values_[55] = mj;
        std::int32_t mk = 1;
        for (int i = 1; i < 55; ++i) {
            const int index = 21 * i % 55;
            values_[index] = mk;
            mk = Subtract(mj, mk);
            if (mk < 0) mk += max;
            mj = values_[index];
        }
        for (int iteration = 0; iteration < 4; ++iteration) {
            for (int i = 1; i < 56; ++i) {
                values_[i] = Subtract(values_[i], values_[1 + (i + 30) % 55]);
                if (values_[i] < 0) values_[i] += max;
            }
        }
    }

    int Next(int exclusiveMaximum) {
        return static_cast<int>(NextDouble() * exclusiveMaximum);
    }

    double NextDouble() {
        if (++next_ == 56) next_ = 1;
        if (++nextPair_ == 56) nextPair_ = 1;
        constexpr auto max = std::numeric_limits<std::int32_t>::max();
        auto sample = Subtract(values_[next_], values_[nextPair_]);
        if (sample == max) --sample;
        if (sample < 0) sample += max;
        values_[next_] = sample;
        return static_cast<double>(sample) * (1.0 / max);
    }

private:
    std::array<std::int32_t, 56> values_{};
    int next_ = 0, nextPair_ = 21;

    static std::int32_t Subtract(std::int32_t a, std::int32_t b) {
        return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
    }
};

using Family = TitleFamily;
constexpr Family WetTour[] = {
    Family::Office, Family::Level0, Family::Run, Family::RunTail, Family::Level0, Family::Waiting, Family::Level0,
    Family::Pool, Family::Level0, Family::Computer, Family::Level0, Family::Files, Family::Level0, Family::Dock,
    Family::Level0, Family::Training, Family::Level0,
};
constexpr Family DryTour[] = {
    Family::Office, Family::Level0, Family::Run, Family::RunTail, Family::Level0, Family::Waiting, Family::Level0,
    Family::Computer, Family::Level0, Family::Files, Family::Level0, Family::Dock, Family::Level0, Family::Training,
    Family::Level0,
};
constexpr Family DescentOrder[] = {
    Family::Office, Family::Training, Family::Computer, Family::Files, Family::Run, Family::RunTail, Family::Dock,
    Family::Low, Family::Waiting, Family::Club, Family::Pool, Family::DarkPool,
};
constexpr Family DriftBag[] = {
    Family::Office, Family::Run, Family::Waiting, Family::Pool, Family::Low, Family::Club, Family::Computer,
    Family::Files, Family::Training, Family::Dock,
};
constexpr Family Preview[] = {
    Family::Office, Family::Run, Family::RunTail, Family::Waiting, Family::Pool, Family::Low, Family::DarkPool,
    Family::Computer, Family::Files, Family::Training, Family::Dock,
};

} // namespace title_detail

class TitleProgrammeSchedule final {
public:
    static constexpr int FirstFamily = 2, DriftLength = 512, MinFamilyGap = 5;
    static constexpr float FloorY = 0.f, EyeHeight = 1.62f, DoorHead = 2.66f;

    TitleProgrammeSchedule() = default;
    TitleProgrammeSchedule(TitleProgrammeOptions options, TitleFamilyMask built, std::int32_t launchTick = 1)
        : options_(options), built_(built | TitleBit(TitleFamily::Level0)) {
        if (options_.programme == TitleProgramme::Descent) BuildDescent();
        if (options_.programme == TitleProgramme::Drift) {
            usedSeed_ = options_.driftSeed != 0 ? options_.driftSeed : (launchTick & 0x7fffffff) | 1;
            BuildDrift();
        }
    }

    TitleProgramme ActiveProgramme() const { return options_.programme; }
    std::int32_t ActiveDriftSeed() const { return usedSeed_; }
    bool ActiveFamilies() const { return options_.programme != TitleProgramme::Today; }

    static int VignetteSeed(TitleFamily family) { return 7919 * static_cast<int>(family) + 104729; }

    static bool MayBuild(TitleProgrammeOptions options, TitleFamily family, TitleFamilyMask available) {
        const bool pool = family == TitleFamily::Pool || family == TitleFamily::DarkPool || family == TitleFamily::Club;
        if (pool && !options.poolStopsReady) return false;
        if (family == TitleFamily::RunTail) family = TitleFamily::Run;
        return (available & TitleBit(family)) != 0;
    }

    static std::vector<TitleFamily> Wanted(TitleProgrammeOptions options, TitleFamilyMask available, bool preview = false) {
        using namespace title_detail;
        if (preview) return {std::begin(Preview), std::end(Preview)};
        std::span<const Family> source;
        switch (options.programme) {
        case TitleProgramme::Tour: source = options.poolStopsReady ? std::span<const Family>(WetTour) : std::span<const Family>(DryTour); break;
        case TitleProgramme::Descent: source = DescentOrder; break;
        default: source = DriftBag; break;
        }
        std::vector<Family> result;
        auto seen = TitleBit(Family::Level0);
        for (const auto family : source) {
            if ((seen & TitleBit(family)) || !MayBuild(options, family, available)) continue;
            result.push_back(family);
            seen |= TitleBit(family);
        }
        if ((seen & TitleBit(Family::Run)) && !(seen & TitleBit(Family::RunTail))) result.push_back(Family::RunTail);
        return result;
    }

    bool Built(TitleFamily family) const { return (built_ & TitleBit(family)) != 0; }

    TitleFamily Desired(std::int32_t sequence, bool playing = false) const {
        using namespace title_detail;
        if (sequence < FirstFamily || playing) return Family::Level0;
        const auto k = static_cast<std::size_t>(sequence - FirstFamily);
        Family family = Family::Level0;
        switch (options_.programme) {
        case TitleProgramme::Tour: {
            const auto cycle = options_.poolStopsReady && Built(Family::Pool)
                ? std::span<const Family>(WetTour) : std::span<const Family>(DryTour);
            family = cycle[k % cycle.size()];
            break;
        }
        case TitleProgramme::Descent:
            if (!descent_.empty()) family = descent_[k % descent_.size()];
            break;
        case TitleProgramme::Drift:
            family = drift_[FirstFamily + k % (DriftLength - FirstFamily)];
            break;
        default:
            break;
        }
        return Built(family) ? family : Family::Level0;
    }

    bool Wake(std::int32_t sequence, bool playing = false) const {
        if (options_.programme != TitleProgramme::Descent || playing || sequence < FirstFamily || descent_.empty()) return false;
        return static_cast<std::size_t>(sequence - FirstFamily) % descent_.size() == descent_.size() - 1;
    }

    static TitleFamily PublicFamily(TitleFamily family) { return family == TitleFamily::RunTail ? TitleFamily::Run : family; }

    // A live Run needs its separate tail cover, reserved at the head's attach, and a tail needs its real attached head.
    TitleFamily Attached(std::int32_t sequence, TitleFamilyMask occupied, bool previousRunSeam, bool reservedTail) const {
        const auto family = Desired(sequence);
        if (family == TitleFamily::Run && (!Built(TitleFamily::RunTail) || (occupied & TitleBit(TitleFamily::RunTail))))
            return TitleFamily::Level0;
        if (family == TitleFamily::RunTail) {
            if (previousRunSeam && (reservedTail || !(occupied & TitleBit(family)))) return family;
            return TitleFamily::Level0;
        }
        return (occupied & TitleBit(family)) ? TitleFamily::Level0 : family;
    }

    static TitleDoorZone FamilyDoor(TitleFamily family) {
        switch (family) {
        case TitleFamily::Office:
        case TitleFamily::Computer: return TitleDoorZone::Office;
        case TitleFamily::Waiting: return TitleDoorZone::NightPost;
        case TitleFamily::Low:
        case TitleFamily::Files:
        case TitleFamily::Dock: return TitleDoorZone::BackOfHouse;
        case TitleFamily::Run:
        case TitleFamily::RunTail: return TitleDoorZone::Run;
        case TitleFamily::Pool:
        case TitleFamily::Club:
        case TitleFamily::DarkPool: return TitleDoorZone::Pool;
        default: return TitleDoorZone::Level0;
        }
    }

    TitleDoorLook Door(std::int32_t sequence, TitleFamily actualFamily, bool playing = false) const {
        if (!ActiveFamilies() || options_.todayDoors) return {};
        const auto ahead = sequence < std::numeric_limits<std::int32_t>::max() ? FamilyDoor(Desired(sequence + 1, playing)) : TitleDoorZone::Level0;
        if (DoorAvailable(ahead)) return {ahead, 1};
        const auto own = FamilyDoor(actualFamily);
        if (DoorAvailable(own)) return {own, -1};
        return {};
    }

    static bool StrikeCapped(TitleFamily family) {
        return family == TitleFamily::Pool || family == TitleFamily::DarkPool || family == TitleFamily::Waiting;
    }

    bool PoolDoorReveal(TitleFamily family, TitleDoorZone entryDoor) const {
        return ActiveFamilies() && options_.poolDoorsLive && !options_.todayDoors && family == TitleFamily::Level0 && entryDoor == TitleDoorZone::Pool;
    }

    std::optional<TitleProgrammeTerminal> Terminal(std::span<const TitleProgrammeSlot> slots, std::int32_t current) const {
        const auto find = [&](std::int32_t sequence) -> const TitleProgrammeSlot* {
            const auto it = std::find_if(slots.begin(), slots.end(), [sequence](const auto& s) { return s.sequence == sequence; });
            return it != slots.end() ? &*it : nullptr;
        };
        for (auto sequence = current; const auto* slot = find(sequence); ++sequence) {
            if (!slot->opened && !slot->opening && !slot->broken && slot->doorProgress <= 0.f) {
                const auto* terminal = slot;
                if (ActiveFamilies() && (slot->family != TitleFamily::Level0 || slot->farDoor != TitleDoorZone::Level0)) {
                    const auto* next = sequence < std::numeric_limits<std::int32_t>::max() ? find(sequence + 1) : nullptr;
                    if (next && !next->connected) terminal = next;
                }
                return TitleProgrammeTerminal{sequence, terminal->sequence,
                    ActiveFamilies() && terminal->family != TitleFamily::Level0 && !terminal->connected,
                    ActiveFamilies() && terminal->farDoor != TitleDoorZone::Level0 && terminal->sequence > current};
            }
            if (sequence == std::numeric_limits<std::int32_t>::max()) break;
        }
        return {};
    }

private:
    TitleProgrammeOptions options_{TitleProgramme::Today};
    TitleFamilyMask built_ = TitleBit(TitleFamily::Level0);
    std::int32_t usedSeed_ = 0;
    std::array<TitleFamily, DriftLength> drift_{};
    std::vector<TitleFamily> descent_;

    bool DoorAvailable(TitleDoorZone zone) const {
        return zone != TitleDoorZone::Level0 && (options_.builtDoors & TitleDoorBit(zone)) &&
            (zone != TitleDoorZone::Pool || options_.poolDoorsLive);
    }

    void BuildDescent() {
        for (const auto family : title_detail::DescentOrder)
            if (Built(family)) descent_.push_back(family);
        if (descent_.size() < MinFamilyGap - 1) descent_.resize(MinFamilyGap - 1, TitleFamily::Level0);
        descent_.push_back(TitleFamily::Level0);
    }

    void BuildDrift() {
        title_detail::UnityRandom random(usedSeed_);
        std::vector<TitleFamily> bag;
        for (const auto family : title_detail::DriftBag) if (Built(family)) bag.push_back(family);
        std::array<int, 13> last;
        last.fill(std::numeric_limits<int>::min() / 2);
        int at = FirstFamily;
        bool first = true;
        while (at < DriftLength && !bag.empty()) {
            for (int i = static_cast<int>(bag.size()) - 1; i > 0; --i)
                std::swap(bag[i], bag[random.Next(i + 1)]);
            for (const auto family : bag) {
                if (at >= DriftLength) break;
                const auto index = static_cast<std::size_t>(family);
                if (!first) at += 1 + random.Next(2);
                while (at - last[index] < MinFamilyGap) ++at;
                const bool two = family == TitleFamily::Run && Built(TitleFamily::RunTail);
                if (at >= DriftLength || (two && at + 1 >= DriftLength)) break;
                drift_[at] = family;
                last[index] = at++;
                if (two) {
                    drift_[at] = TitleFamily::RunTail;
                    last[static_cast<std::size_t>(TitleFamily::RunTail)] = at++;
                }
                first = false;
            }
        }
    }
};

} // namespace frontrooms::migration
