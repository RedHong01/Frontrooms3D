#pragma once

#include "FrontRoomsMapGenerator.hpp"

#include <algorithm>
#include <unordered_set>
#include <vector>

namespace frontrooms::migration {

struct PlanningZoneVisit final {
    GridCoord zone;
    std::int32_t tier;

    bool operator==(const PlanningZoneVisit&) const = default;
};

// One trace belongs to the adopted floor cache, including its failed layout
// attempts. It records first visits without advancing live Run! or its deck.
class PlanningZoneVisits final {
public:
    const std::vector<PlanningZoneVisit>& Ordered() const { return ordered_; }

    ZoneInfo ReadZone(MapGenerator& generator, GridCoord cell, std::int32_t tier) {
        const auto zone = generator.ZoneOf(cell);
        Meet(zone.id, tier);
        return zone;
    }

    void ReadChunk(MapGenerator& generator, GridCoord coord, std::int32_t tier) {
        if (!chunks_.insert(coord).second) return;
        Meet(coord, tier);
        for (std::int32_t y = 0; y < MapConstants::ChunkCells; ++y) {
            for (std::int32_t x = 0; x < MapConstants::ChunkCells; ++x) {
                Meet(generator.ZoneOf(MapGenerator::Cell(coord, x, y)).id, tier);
            }
        }
    }

private:
    void Meet(GridCoord zone, std::int32_t tier) {
        if (zones_.insert(zone).second) ordered_.push_back({zone, std::max(1, tier)});
    }

    std::unordered_set<GridCoord, MapGenerator::CoordHash> chunks_, zones_;
    std::vector<PlanningZoneVisit> ordered_;
};

inline ZoneInfo PlanningZoneOf(MapGenerator& generator, GridCoord cell, std::int32_t tier, PlanningZoneVisits* visits) {
    return visits ? visits->ReadZone(generator, cell, tier) : generator.ZoneOf(cell);
}

}  // namespace frontrooms::migration
