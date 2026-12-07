#pragma once

#include "FrontRoomsPhoneHintLayout.hpp"
#include <cmath>

namespace frontrooms::migration::threat_readout
{
    namespace screen = phone_hint_layout;

    struct Layout
    {
        float right, top, width, rowPitch, statePixels, distancePixels;
    };

    // The authored desktop Canvas Scaler matches width and height equally in logarithmic space.
    inline Layout Desktop(screen::Point viewport)
    {
        const float scale = std::sqrt((viewport.x / 1920.f) * (viewport.y / 1080.f));
        return {viewport.x - 96.f * scale, 90.f * scale, 660.f * scale, 39.f * scale, 20.f * scale, 13.f * scale};
    }

    inline Layout MobileBase(const screen::View& view)
    {
        const float width = std::max(1.f, view.safe.Width());
        const bool compact = width < 600.f;
        return {view.safe.right - 16.f, view.size.y - view.safe.top + (compact ? 110.f : 16.f),
            std::max(1.f, compact ? width - 32.f : std::min(360.f, width * .4f - 44.f)), 18.f, 11.f, 11.f};
    }

    inline screen::Point MobileGiveWay(const screen::View& view, Layout layout, float measuredWidth)
    {
        const float top = view.size.y - layout.top;
        const float width = std::clamp(measuredWidth, 0.f, layout.width);
        const screen::Rect block{layout.right - width, top - 40.f, layout.right, top};
        const auto clear = screen::ClearHandheldBlock(view, block, 16.f);
        return {clear.right - block.right, block.top - clear.top};
    }
}
