#include "FrontRoomsPoolRecipe.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace frontrooms::migration;
using namespace frontrooms::migration::pool;

namespace {

void Check(bool passed, const char* message) {
    if (passed) return;
    std::fprintf(stderr, "%s\n", message);
    std::exit(1);
}

// Source: FrontRoomsPoolModules.New inputs and normalized library exported by Unity 6000.6.3f1.
const std::array<PoolRecipeModule, 15> Library{{
    {"PC_Entry", 2, 2, 0.f, 0}, {"PC_Lockers", 2, 3, 0.f, 0}, {"PC_Hall", 5, 8, 0.f, 0},
    {"PL_Turn", 2, 2, 0.f, 0}, {"PL_Chain", 2, 2, 400.f, 0}, {"PL_OfficeCeiling", 6, 6, 120.f, 2},
    {"PL_PillarHall", 6, 6, 120.f, 2}, {"PL_BasinRoom", 4, 4, 150.f, 0}, {"PL_FireStair", 1, 4, 0.f, 1},
    {"PL_Gallery", 1, 5, 80.f, 1}, {"PL_PoMo", 4, 4, 60.f, 1}, {"PL_Leisure", 4, 5, 60.f, 1},
    {"PL_Court", 2, 4, 50.f, 1}, {"PL_Weird", 2, 3, 90.f, 2}, {"PL_Dark", 2, 2, 0.f, 0}
}};

// Digest only the fields in the ordered Unity rooms array. The full source
// planHash also includes edge topology, which is outside the recipe.
std::uint32_t RoomsDigest(const PoolRecipe& recipe) {
    std::uint32_t hash = 2166136261u;
    const auto mix = [&](std::uint32_t value) { hash = (hash ^ value) * 16777619u; };
    const auto text = [&](std::string_view value) {
        for (const auto c : value) mix(static_cast<std::uint8_t>(c));
        mix(0);
    };
    constexpr std::array<std::string_view, 4> parts{"approach", "club", "level", "dark"};
    for (const auto& room : recipe.rooms) {
        text(room.id);
        text(parts[static_cast<std::size_t>(room.part)]);
        mix(static_cast<std::uint32_t>(room.origin.x));
        mix(static_cast<std::uint32_t>(room.origin.y));
        mix(static_cast<std::uint32_t>(room.width));
        mix(static_cast<std::uint32_t>(room.depth));
    }
    return hash;
}

} // namespace

int main() {
    struct OracleRow final { int seed; GridCoord origin; int variant; std::uint32_t digest; };
    // Ordered rooms from real Unity exports at origin/main 25746afff7215058a14c85d45b912aa9634d74aa.
    const std::array<OracleRow, 4> oracle{{
        {20261001, {0, 2}, 0, 0x5caf90a9u}, {20261001, {0, 2}, 1, 0xbf524d61u},
        {20261002, {-2, 2}, 0, 0xf2686465u}, {20261002, {-2, 2}, 1, 0xcb575defu}
    }};
    for (const auto& row : oracle) {
        const auto recipe = BuildPoolRecipe(row.seed, row.origin, Library, PoolRecipeOptions::Variant(row.variant));
        Check(recipe && recipe->rooms.size() == 35, "Unity room recipe completeness");
        Check(RoomsDigest(*recipe) == row.digest, "Unity ordered room IDs, parts, origins and dimensions");
        const std::array<GridCoord, 8> chunks{{
            {row.origin.x, 2}, {row.origin.x, 3}, {row.origin.x, 4}, {row.origin.x + 1, 4},
            {row.origin.x, 5}, {row.origin.x + 1, 5}, {row.origin.x, 6}, {row.origin.x + 1, 6}
        }};
        Check(recipe->chunks == chunks, "Unity eight-chunk shape and order");
        const auto& rooms = recipe->rooms;
        Check(rooms[11].variant == PoolRecipeTransform::ExitDryNorthEast && rooms[11].sourceId == "PL_Chain",
            "EXIT chain's authored variant");
        Check(rooms[14].variant == PoolRecipeTransform::DarkCopy && rooms[14].sourceId == "PL_OfficeCeiling" &&
            rooms[15].variant == PoolRecipeTransform::DarkCopy && rooms[15].sourceId == "PL_BasinRoom",
            "dark copy source identities");
        Check(std::count_if(rooms.begin(), rooms.end(), [](const auto& room) { return room.id == "PL_Weird"; }) == 2,
            "forced m counts against the PL_Weird maximum");
    }

    const auto weighted = BuildPoolRecipe(20261005, {0, 1}, Library);
    Check(weighted && weighted->rooms[5].id == "PL_PillarHall" && weighted->rooms[6].id == "PL_Leisure" &&
        weighted->rooms[28].id == "PL_Chain", "Unity unforced L0, M0 and slot m choices");

    const auto bad = BuildPoolRecipe(20261001, {0, 2}, Library, {"", "", "PC_Hall"});
    Check(!bad, "Unity rejects a forced m too large for the slot");
    std::puts("Pool recipe matched the four ordered Unity room fixtures.");
}
