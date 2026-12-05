#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsMapHash.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace frontrooms::migration::pool {

struct PoolRecipeModule final {
    std::string id;
    std::int32_t width, depth;
    float weight;
    std::int32_t maxPerRun;
};

struct PoolRecipeOptions final {
    std::string_view l0, m0, slotM;

    static constexpr PoolRecipeOptions Variant(int variant) {
        return variant == 0 ? PoolRecipeOptions{"", "PL_Leisure", "PL_Court"} :
                              PoolRecipeOptions{"", "PL_PoMo", "PL_Weird"};
    }
};

enum class PoolRecipePart : std::uint8_t { Approach, Club, Level, Dark };
enum class PoolRecipeTransform : std::uint8_t { Approach, Authored, ExitDryNorthEast, DarkCopy };

struct PoolRecipeRoom final {
    std::string id, label, sourceId;
    PoolRecipePart part;
    PoolRecipeTransform variant;
    GridCoord origin;
    std::int32_t width, depth;
};

struct PoolRecipe final {
    std::array<GridCoord, 8> chunks;
    std::vector<PoolRecipeRoom> rooms;
};

namespace recipe_detail {

// FrontRoomsPoolPlan.ChunkSteps and Slots are both ordered inputs.
inline constexpr std::array<GridCoord, 8> ChunkSteps{{
    {0, 0}, {0, 1}, {0, 2}, {1, 2}, {0, 3}, {1, 3}, {0, 4}, {1, 4}
}};

struct Slot final {
    char name;
    GridCoord at;
    std::int32_t width, depth;
};

inline constexpr std::array<Slot, 17> Slots{{
    {'a', {4, 16}, 2, 2}, {'b', {6, 16}, 2, 2}, {'c', {0, 16}, 2, 2},
    {'d', {0, 18}, 2, 3}, {'e', {0, 21}, 2, 3}, {'f', {8, 16}, 2, 3},
    {'g', {10, 16}, 2, 3}, {'l', {12, 16}, 2, 3}, {'h', {12, 19}, 2, 3},
    {'k', {12, 22}, 2, 2}, {'m', {6, 24}, 2, 4}, {'n', {6, 28}, 2, 2},
    {'o', {0, 30}, 2, 2}, {'p', {2, 30}, 2, 2}, {'q', {4, 30}, 2, 2},
    {'r', {12, 24}, 2, 2}, {'t', {14, 24}, 2, 2}
}};

inline constexpr std::array<std::string_view, 15> ModuleIds{
    "PC_Entry", "PC_Lockers", "PC_Hall", "PL_Turn", "PL_Chain", "PL_OfficeCeiling",
    "PL_PillarHall", "PL_BasinRoom", "PL_FireStair", "PL_Gallery", "PL_PoMo",
    "PL_Leisure", "PL_Court", "PL_Weird", "PL_Dark"
};

inline constexpr std::array<std::string_view, 2> M0Choices{"PL_Leisure", "PL_PoMo"};
inline constexpr std::array<std::string_view, 2> SmallSlotChoices{"PL_Chain", "PL_Weird"};
inline constexpr std::array<std::string_view, 3> LargeSlotChoices{"PL_Court", "PL_Chain", "PL_Weird"};

} // namespace recipe_detail

// Places FrontRoomsPoolPlan.Build's rooms inside a chosen candidate block. The
// caller supplies the normalized code library, then builds the room terrain and edges.
inline std::optional<PoolRecipe> BuildPoolRecipe(std::int32_t seed, GridCoord originChunk,
    std::span<const PoolRecipeModule> library, const PoolRecipeOptions& options = {}) {
    using namespace recipe_detail;
    using Part = PoolRecipePart;
    using Transform = PoolRecipeTransform;
    constexpr auto n = MapConstants::ChunkCells;
    constexpr auto saltL0 = 242, saltM0 = 243, saltSlot = 244;
    constexpr auto minCell = std::numeric_limits<std::int32_t>::min();
    constexpr auto maxCell = std::numeric_limits<std::int32_t>::max();
    const auto originX = static_cast<std::int64_t>(originChunk.x) * n;
    const auto originY = static_cast<std::int64_t>(originChunk.y) * n;
    if (originX < minCell || originY < minCell || originX + 2 * n > maxCell || originY + 5 * n > maxCell)
        return std::nullopt;
    const GridCoord origin{static_cast<std::int32_t>(originX), static_cast<std::int32_t>(originY)};

    const auto find = [&](std::string_view id) -> const PoolRecipeModule* {
        const auto entry = std::find_if(library.begin(), library.end(), [&](const auto& module) { return module.id == id; });
        return entry != library.end() ? &*entry : nullptr;
    };
    for (const auto id : ModuleIds) {
        if (!find(id)) return std::nullopt;
    }

    PoolRecipe recipe;
    for (std::size_t i = 0; i < ChunkSteps.size(); ++i) {
        const auto offset = ChunkSteps[i];
        recipe.chunks[i] = {originChunk.x + offset.x, originChunk.y + offset.y};
    }
    recipe.rooms.reserve(18 + Slots.size());
    const auto place = [&](PoolRecipeRoom room, GridCoord at) {
        if (room.width <= 0 || room.depth <= 0 || room.width > n || room.depth > n) return false;
        const GridCoord chunk{at.x / n, at.y / n};
        if (chunk.x != (at.x + room.width - 1) / n || chunk.y != (at.y + room.depth - 1) / n ||
            std::find(ChunkSteps.begin(), ChunkSteps.end(), chunk) == ChunkSteps.end())
            return false;
        room.origin = {origin.x + at.x, origin.y + at.y};
        const CellRect rect{room.origin.x, room.origin.y, room.width, room.depth};
        for (const auto& placed : recipe.rooms) {
            if (rect.Overlaps({placed.origin.x, placed.origin.y, placed.width, placed.depth})) return false;
        }
        recipe.rooms.push_back(std::move(room));
        return true;
    };
    const auto add = [&](std::string_view id, std::string_view label, Part part, GridCoord at,
        Transform variant = Transform::Authored, std::string_view source = {}) {
        const auto* module = find(source.empty() ? id : source);
        return module && place({std::string{id}, std::string{label}, module->id, part, variant, {},
            module->width, module->depth}, at);
    };

    const auto unit = [&](int salt, int k) {
        return MapHash::Unit(MapHash::Hash(seed, originChunk.x, originChunk.y, salt, k));
    };
    std::unordered_map<std::string_view, int> used;
    const auto pickWeighted = [&](std::span<const std::string_view> ids, int width, int depth, float roll) {
        std::array<const PoolRecipeModule*, LargeSlotChoices.size()> fit{};
        std::size_t count = 0;
        float total = 0.f;
        for (const auto id : ids) {
            const auto* module = find(id);
            if (!module || module->weight <= 0.f || module->width > width || module->depth > depth ||
                (module->maxPerRun > 0 && used[id] >= module->maxPerRun))
                continue;
            fit[count++] = module;
            total += module->weight;
        }
        if (count == 0) return static_cast<const PoolRecipeModule*>(nullptr);
        float t = roll * total;
        for (std::size_t k = 0; k < count; ++k) {
            if (t < fit[k]->weight) return fit[k];
            t -= fit[k]->weight;
        }
        return fit[count - 1];
    };

    constexpr std::string_view office = "PL_OfficeCeiling", pillars = "PL_PillarHall";
    const auto l0 = options.l0 == office || options.l0 == pillars ? options.l0 :
        unit(saltL0, 0) < .5f ? office : pillars;
    const auto l1 = l0 == office ? pillars : office;
    const auto* m0 = std::find(M0Choices.begin(), M0Choices.end(), options.m0) != M0Choices.end()
        ? find(options.m0) : pickWeighted(M0Choices, 99, 99, unit(saltM0, 0));
    const auto* exitChain = find("PL_Chain");
    if (!m0 || exitChain->width != 2 || exitChain->depth != 2) return std::nullopt;

    if (!place({"Approach", "approach", {}, Part::Approach, Transform::Approach, {}, 1, 3}, {1, 0}) ||
        !add("PC_Entry", "PC_Entry", Part::Club, {1, 3}) ||
        !add("PC_Lockers", "PC_Lockers", Part::Club, {1, 5}) ||
        !add("PC_Hall", "PC_Hall", Part::Club, {1, 8}) ||
        !add("PL_Turn", "PL_Turn", Part::Level, {2, 16}) ||
        !add(l0, std::string{l0} + " (L0)", Part::Level, {2, 18}) ||
        !add(m0->id, m0->id + " (M0)", Part::Level, {8, m0->depth >= 5 ? 19 : 20}) ||
        !add("PL_Chain", "PL_Chain (gallery)", Part::Level, {14, 17}) ||
        !add("PL_Gallery", "PL_Gallery", Part::Level, {15, 19}) ||
        !add(l1, std::string{l1} + " (L1)", Part::Level, {0, 24}) ||
        !add("PL_BasinRoom", "PL_BasinRoom (M1)", Part::Level, {8, 24}) ||
        !add("PL_Chain", "PL_Chain (EXIT)", Part::Level, {13, 26}, Transform::ExitDryNorthEast) ||
        !add("PL_FireStair", "PL_FireStair", Part::Level, {11, 28}) ||
        !add("PL_Dark", "PL_Dark (gate)", Part::Dark, {10, 32}) ||
        !add("PL_Dark_OfficeCeiling", "dark office", Part::Dark, {8, 34}, Transform::DarkCopy, office) ||
        !add("PL_Dark_BasinRoom", "dark basin", Part::Dark, {4, 34}, Transform::DarkCopy, "PL_BasinRoom") ||
        !add("PL_Dark", "PL_Dark (west 1)", Part::Dark, {2, 34}) ||
        !add("PL_Dark", "PL_Dark (west 2)", Part::Dark, {2, 36}))
        return std::nullopt;

    // Unity counts a forced m before picking any slots, but still places it in table order.
    const auto* forcedM = options.slotM.empty() ? nullptr : find(options.slotM);
    if (forcedM) ++used[forcedM->id];
    for (std::size_t k = 0; k < Slots.size(); ++k) {
        const auto& slot = Slots[k];
        const auto ids = slot.name == 'm' ? std::span<const std::string_view>{LargeSlotChoices} :
            std::span<const std::string_view>{SmallSlotChoices};
        const auto* forced = slot.name == 'm' ? forcedM : nullptr;
        const auto* module = forced ? forced : pickWeighted(ids, slot.width, slot.depth, unit(saltSlot, static_cast<int>(k)));
        if (!module || module->width > slot.width || module->depth > slot.depth) return std::nullopt;
        if (!forced) ++used[module->id];
        if (!add(module->id, module->id + " (slot " + slot.name + ")", Part::Level, slot.at)) return std::nullopt;
    }
    return recipe;
}

} // namespace frontrooms::migration::pool
