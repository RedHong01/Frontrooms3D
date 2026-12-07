#pragma once

#include "FrontRoomsStructuresWellCore.hpp"

namespace frontrooms::migration::structures_well::gallery
{
    constexpr float Height=4.5f;
    constexpr float SlabThickness=.3f;
    constexpr float GuardThickness=.2f;
    constexpr float CapHeight=.045f;

    struct TileBlock { Point lo, hi; };
    struct TileGuard { Point start, end; float floor, height, width, cap; };
    struct LaylightFrame { Point lo, hi; };

    template<class Emit>
    void EmitGallery(Emit&& Out)
    {
        Out(TileBlock{{15.f,Height-SlabThickness,7.45f},{19.5f,Height,9.f}});
        Out(TileGuard{{15.1f,0.f,7.5f},{19.45f,0.f,7.5f},Height,CoreGuardHeight,GuardThickness,CapHeight});
        Out(TileBlock{{15.f,Height-SlabThickness,9.f},{21.f,Height,18.f}});
        Out(TileBlock{{15.4f,0.f,11.75f},{15.9f,Height-.3f,12.25f}});
        Out(TileBlock{{15.4f,0.f,14.75f},{15.9f,Height-.3f,15.25f}});
        Out(TileGuard{{15.1f,0.f,7.45f},{15.1f,0.f,18.f},Height,CoreGuardHeight,GuardThickness,CapHeight});
        Out(TileGuard{{15.f,0.f,17.9f},{20.92f,0.f,17.9f},Height,CoreGuardHeight,GuardThickness,CapHeight});
        Out(TileGuard{{19.5f,0.f,9.1f},{20.92f,0.f,9.1f},Height,CoreGuardHeight,GuardThickness,CapHeight});
    }

    template<class Emit>
    void EmitLaylightTileCoffer(Emit&& Out)
    {
        constexpr float Base=8.7f,Ceiling=9.45f;
        Out(LaylightFrame{{16.35f,Base,1.35f},{16.5f,Ceiling,7.65f}});
        Out(LaylightFrame{{22.5f,Base,1.35f},{22.65f,Ceiling,7.65f}});
        Out(LaylightFrame{{16.5f,Base,1.35f},{22.5f,Ceiling,1.5f}});
        Out(LaylightFrame{{16.5f,Base,7.5f},{22.5f,Ceiling,7.65f}});
    }
}
