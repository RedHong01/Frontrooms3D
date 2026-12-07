#pragma once

#include "FrontRoomsRunEndDreamRun.hpp"
#include "FrontRoomsRunEndFarShoreAlarm.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <span>

namespace frontrooms::migration::dream_run {

namespace fixed_alarm = run_recede::far_shore;
enum class Ambient { Armed, Tripped, Red };

inline constexpr float HallStart=42.1f, HeadWallHalf=.08f, ShortDepth=3.02f;
inline constexpr float StripDropCm=9.2f, HaloDropCm=.3f, ShadowInterval=.2f;
inline constexpr float ReflectionLinear=.5f;
using RGB = std::array<float,3>;

constexpr Ambient PresetAt(Alarm phase,float clock,fixed_alarm::Look look,
    float across,float height,float forward,bool shortVisible) {
    if (shortVisible && forward-Rest>HeadWallHalf && forward-Rest<ShortDepth &&
        across>-HalfWidth && across<HalfWidth && height>-.5f && height<2.9f)
        return Ambient::Armed;
    if (forward>HallStart) return Ambient::Armed;
    if (phase==Alarm::Resetting) return clock<.45f?Ambient::Tripped:Ambient::Armed;
    if (phase!=Alarm::Tripped) return Ambient::Armed;
    if (look==fixed_alarm::Look::Today) return Ambient::Tripped;
    if (look==fixed_alarm::Look::Tide) return forward<=3.2f*(clock-.25f)?Ambient::Red:Ambient::Armed;
    return clock>=.35f?Ambient::Red:Ambient::Tripped;
}

struct Trilight { RGB sky,equator,ground; };
struct Probe { RGB constant, vertical, square; };

constexpr Trilight Colours(Ambient ambient) {
    switch (ambient) {
    case Ambient::Armed:
        return {{.06f*.93f,.06f*.97f,.06f},{.25f*.93f,.25f*.97f,.25f},{.40f*.93f,.40f*.97f,.40f}};
    case Ambient::Tripped:
        return {{.025f,.025f,.025f},{.05f,.05f,.05f},{.07f,.07f,.07f}};
    case Ambient::Red:
        return {{.05f,.05f*.30f,.05f*.24f},{.06f,.06f*.30f,.06f*.24f},{.08f,.08f*.30f,.08f*.24f}};
    }
    return {};
}

constexpr Probe DeriveProbe(Trilight colours) {
    // Axisymmetric transfer reconstructed from the settled Unity 6000.6.3f1
    // default Trilight probe, using the game's pinned Linear color space.
    Probe probe{};
    for (int i=0; i<3; ++i) {
        const float sky=colours.sky[i], equator=colours.equator[i], ground=colours.ground[i];
        probe.constant[i]=(sky+ground)*(11.f/96.f)+equator*(37.f/48.f);
        probe.vertical[i]=(sky-ground)*.27216552698f; // sqrt(2/27)
        probe.square[i]=(sky+ground-2.f*equator)*.15625f;
    }
    return probe;
}

struct Halo { RGB radiance; float level; bool red; };
constexpr Halo DecideHalo(float lens,float red) {
    const bool useRed=red>lens;
    const float level=useRed?std::clamp(red,0.f,1.f):std::max(lens,0.f);
    const RGB colour=useRed?RGB{.40f,.004f,.003f}:RGB{.45f,.47f,.50f};
    return {{colour[0]*level,colour[1]*level,colour[2]*level},level,useRed};
}

struct StripShadow { float distanceSquared; bool lit; };

class StripShadows {
public:
    static constexpr std::size_t Count=14;
    using Selection=std::array<bool,Count>;

    bool Advance(float dt,std::span<const StripShadow,Count> strips) {
        clock_-=dt;
        if (clock_>0.f) return false;
        clock_=ShadowInterval;
        selected_={};
        for (int rank=0; rank<3; ++rank) {
            std::size_t best=Count;
            float distance=std::numeric_limits<float>::max();
            for (std::size_t index=0; index<Count; ++index) {
                const auto& candidate=strips[index];
                if (candidate.lit && !selected_[index] && candidate.distanceSquared<distance) {
                    best=index;
                    distance=candidate.distanceSquared;
                }
            }
            if (best==Count) break;
            selected_[best]=true;
        }
        return true;
    }

    const Selection& Selected() const { return selected_; }

private:
    float clock_=0.f;
    Selection selected_{};
};

}
