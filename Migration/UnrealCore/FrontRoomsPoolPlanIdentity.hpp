#pragma once

#include "FrontRoomsMapData.hpp"

#include <cstdint>

namespace frontrooms::migration::pool {

class PlanIdentity final {
public:
    constexpr void Mix(std::uint32_t value) { hash_ = (hash_ ^ value) * 16777619u; }

    constexpr void MixEdge(GridCoord lower, bool east, EdgeKind kind) {
        const auto x = static_cast<std::uint64_t>(static_cast<std::uint32_t>(lower.x));
        const auto y = static_cast<std::uint64_t>(static_cast<std::uint32_t>(lower.y) & 0x7fffffffu);
        const std::uint64_t key = (x << 33) ^ (y << 1) ^ static_cast<std::uint64_t>(east);
        Mix(static_cast<std::uint32_t>(key & 0x7fffffffu));
        Mix(static_cast<std::uint32_t>(key >> 31));
        Mix(static_cast<std::uint32_t>(kind));
    }

    constexpr std::uint32_t Value() const { return hash_; }

private:
    std::uint32_t hash_ = 2166136261u;
};

} // namespace frontrooms::migration::pool
