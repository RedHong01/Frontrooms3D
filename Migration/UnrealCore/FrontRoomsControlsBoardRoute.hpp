#pragma once

#include "FrontRoomsControlsBoard.hpp"

namespace frontrooms::migration::controls_board
{
    // Labels are their final measured bars in map units, indexed like rows. Authored straight
    // leaders are placed first so a changed binding can route around all settled leaders.
    std::vector<std::vector<Leader>> RouteLeaders(Deck deck, std::span<const PlacedCallout> rows,
        std::span<const Rect> labels);
}
