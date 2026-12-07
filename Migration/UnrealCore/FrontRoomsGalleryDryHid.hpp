#pragma once

#include "FrontRoomsPoolWallBox.hpp"

#include <cmath>
#include <compare>
#include <cstdint>
#include <map>
#include <optional>

namespace frontrooms::migration::gallery_dry_hid {

namespace hid = pool_wall_box;

enum class District : std::uint8_t { Slide = 1, Well = 2, PoolTerrain = 6 };
enum class Entry : std::uint8_t { Fresh, ContinueGallery };

struct BuildSignature final {
    std::uint8_t value{};
    bool operator==(const BuildSignature&) const = default;

    bool HasDryHid() const { return value != 0; }
};

// FrontRoomsStructuresAssets.Signature includes only asks that rebuild geometry.
constexpr BuildSignature SourceSignature(bool newAssets, std::uint8_t edge = 0,
    bool uniformCurve = false, bool twoLineRail = false) {
    if (!newAssets) return {};
    return {static_cast<std::uint8_t>(1u + (edge << 1) + (uniformCurve << 4) + (twoLineRail << 5))};
}

struct LampId final {
    std::uint32_t authored{};
    auto operator<=>(const LampId&) const = default;
};

struct LampSnapshot final {
    hid::HidState arc;
    hid::HidOutput published;
};

struct Frame final {
    float mains;
    float deltaSeconds;
};

class Session final {
    struct DistrictBuild final {
        BuildSignature signature;
        std::map<LampId, LampSnapshot> lamps;
    };

    struct Dip final {
        District district;
        double until;
    };

    std::map<District, DistrictBuild> builds;
    std::optional<District> activeDistrict;
    std::optional<double> worldTime;
    std::optional<Dip> dip;
    double gameTime{};
    bool hasActiveBuild{};

    bool Current(District district) const {
        return hasActiveBuild && activeDistrict == district;
    }

public:
    void EnterWorld(Entry entry, std::optional<District> district, double worldGameSeconds) {
        if (entry == Entry::Fresh) *this = Session{};
        activeDistrict = district;
        worldTime = worldGameSeconds;
        hasActiveBuild = false;
    }

    void ObserveWorldTime(double worldGameSeconds) {
        if (!worldTime || !std::isfinite(worldGameSeconds) || worldGameSeconds < *worldTime) return;
        gameTime += worldGameSeconds - *worldTime;
        worldTime = worldGameSeconds;
    }

    void LeaveWorld() {
        activeDistrict.reset();
        worldTime.reset();
        hasActiveBuild = false;
    }

    void SelectBuild(District district, BuildSignature signature) {
        if (activeDistrict != district) return;
        auto [it, inserted] = builds.try_emplace(district, DistrictBuild{signature, {}});
        if (!inserted && it->second.signature != signature) it->second = DistrictBuild{signature, {}};
        hasActiveBuild = true;
    }

    bool Home(District district, bool shift) {
        if (shift || !Current(district) || !builds.at(district).signature.HasDryHid()) return false;
        // The source owns one cutoff for the whole gallery. A second dip replaces it.
        dip = Dip{district, gameTime + 1.2};
        return true;
    }

    std::optional<Frame> TickFor(District district, float activeDeltaSeconds) const {
        if (!Current(district) || !builds.at(district).signature.HasDryHid() ||
            !std::isfinite(activeDeltaSeconds) || activeDeltaSeconds < 0.f) return std::nullopt;
        const bool dropped = dip && dip->district == district && gameTime < dip->until;
        return Frame{dropped ? .6f : 1.f, activeDeltaSeconds};
    }

    bool SaveLamp(District district, LampId lamp, const LampSnapshot& snapshot) {
        if (!Current(district)) return false;
        auto& build = builds.at(district);
        if (!build.signature.HasDryHid()) return false;
        build.lamps.insert_or_assign(lamp, snapshot);
        return true;
    }

    std::optional<LampSnapshot> RestoreLamp(District district, LampId lamp) const {
        if (!Current(district)) return std::nullopt;
        const auto& lamps = builds.at(district).lamps;
        const auto it = lamps.find(lamp);
        if (it == lamps.end()) return std::nullopt;
        return it->second;
    }
};

} // namespace frontrooms::migration::gallery_dry_hid
