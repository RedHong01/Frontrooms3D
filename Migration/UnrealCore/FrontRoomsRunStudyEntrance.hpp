#pragma once

#include <array>

namespace frontrooms::migration::run_study::entrance
{
    struct Point { float along,across,up; };
    struct Box { Point min,max; };
    struct Opening { float halfWidth,height,arm; };

    constexpr Opening Aperture(bool door)
    {
        return door?Opening{.50f,2.10f,2.50f}:Opening{.70f,2.20f,1.50f};
    }

    constexpr std::array<Box,3> Wall(bool door,float alongMin,float alongMax)
    {
        const auto o=Aperture(door);
        return {{
            {{alongMin,-1.50f,0.f},{alongMax,-o.halfWidth,2.90f}},
            {{alongMin,-o.halfWidth,o.height},{alongMax,o.halfWidth,2.90f}},
            {{alongMin,o.halfWidth,0.f},{alongMax,1.50f,2.90f}}
        }};
    }

    inline constexpr std::array<Box,3> Casing{{
        {{-.10f,-.56f,0.f},{.10f,-.50f+.004f,2.16f}},
        {{-.10f,.50f-.004f,0.f},{.10f,.56f,2.16f}},
        {{-.10f,-.56f,2.10f-.004f},{.10f,.56f,2.16f}}
    }};

    // Corridor coordinates relative to the hinge. The clear F5 lite and the
    // handles have no separate blocker; the full RN-F leaf box is the collider.
    inline constexpr Point Hinge{0.f,-.50f,0.f};
    inline constexpr Box LeafCollision{{-.0225f,.01f,.01f},{.0225f,.99f,2.09f}};
    inline constexpr float OpenYaw=-95.f;
    inline constexpr std::array<Box,4> LeafPieces{{
        {{-.0225f,.01f,.01f},{.0225f,.1495f,2.09f}},
        {{-.0225f,.5305f,.01f},{.0225f,.99f,2.09f}},
        {{-.0225f,.1495f,.01f},{.0225f,.5305f,1.1938f}},
        {{-.0225f,.1495f,1.5748f},{.0225f,.5305f,2.09f}}
    }};
    inline constexpr Box Lite{{-.006f,.1495f,1.1938f},{.006f,.5305f,1.5748f}};
    inline constexpr Box PanicBar{{.035f,.10f,.975f},{.085f,.90f,1.025f}};
    inline constexpr Box Lever{{-.06f,.80f,.99f},{-.04f,.92f,1.01f}};
}
