#pragma once

#include "FrontRoomsMapHash.hpp"
#include "FrontRoomsTerminalState.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <utility>

namespace frontrooms::migration::terminal {

enum class ContentSlot : std::uint8_t { Interoffice, Terminal1, Terminal2, Terminal3 };

struct ZoneKey {
    std::int32_t floor = 0, floorSeed = 0, zoneX = 0, zoneY = 0;

    bool operator<(const ZoneKey& other) const {
        return std::tie(floor, floorSeed, zoneX, zoneY) <
            std::tie(other.floor, other.floorSeed, other.zoneX, other.zoneY);
    }
};

// One deck belongs to one run. The viewer calls Activate in first-ACTIVE order.
class Deck final {
public:
    explicit Deck(std::int32_t runSeed)
        : random_(MapHash::Mix(static_cast<std::uint32_t>(runSeed) ^ UINT32_C(0x7465726d))) {
        if (random_ == 0) random_ = UINT32_C(0x9e3779b9);
        Shuffle();
    }

    Deck(const Deck&) = delete;
    Deck& operator=(const Deck&) = delete;

    bool Mount(const ZoneKey& key) {
        auto& claim = zones_[key];
        if (claim.mounted) return false;
        claim.mounted = true;
        return true;
    }

    // The loader supplies the shape only when the original content can be opened.
    // A failed load or a mount that never becomes ACTIVE leaves the deck untouched.
    template <typename LoadShape>
    State* Activate(const ZoneKey& key, LoadShape&& load) {
        auto found = zones_.find(key);
        if (found == zones_.end() || !found->second.mounted) return nullptr;
        auto& saved = found->second.saved;
        const ContentSlot content = saved ? saved->content : order_[next_];
        std::optional<Shape> shape = load(content);
        if (!shape) return nullptr;
        if (!saved) {
            saved.emplace(Assignment{content, State(std::move(*shape))});
            if (++next_ == order_.size()) Shuffle();
        }
        return &saved->state;
    }

    void Unmount(const ZoneKey& key) {
        auto found = zones_.find(key);
        if (found == zones_.end() || !found->second.mounted) return;
        auto& claim = found->second;
        if (!claim.saved) {
            zones_.erase(found);
            return;
        }
        claim.saved->state.Close();
        claim.mounted = false;
    }

private:
    struct Assignment {
        ContentSlot content;
        State state;
    };
    struct Claim {
        std::optional<Assignment> saved;
        bool mounted = false;
    };

    static constexpr std::array all_{ContentSlot::Interoffice, ContentSlot::Terminal1,
        ContentSlot::Terminal2, ContentSlot::Terminal3};
    std::array<ContentSlot, all_.size()> order_;
    std::map<ZoneKey, Claim> zones_;
    std::uint32_t random_;
    std::size_t next_ = 0;

    void Shuffle() {
        order_ = all_;
        for (std::size_t count = order_.size(); count > 1; --count) {
            const auto index = MapHash::Next(random_) % static_cast<std::uint32_t>(count);
            std::swap(order_[count - 1], order_[index]);
        }
        next_ = 0;
    }
};

} // namespace frontrooms::migration::terminal
