#pragma once

#include "CoreMinimal.h"
#include "Scalability.h"

/**
 * What the QUALITY row stands for. One table, read when a level is applied, when the page asks which level is on, and when the
 * game picks the first level for a computer.
 *
 * The rooms are lit in one of two ways (FrontRoomsTracedLight): traced on a graphics card that can, painted on every other.
 * Every level exists in both. The RAY TRACING row picks the painted one on a card that could trace.
 */
namespace FrontRoomsGraphicsLevels
{
    constexpr int32 Low = 0, Medium = 1, High = 2, Ultra = 3, Count = 4;

    /** The choice a level makes on each row of the page. */
    struct FRows
    {
        /** Percent of the window's size, in a window of up to 2560 x 1440. 100 is AUTO. */
        int32 Scale;
        int32 AntiAliasing;
        int32 AmbientOcclusion;
        int32 Shadows;
        int32 Bloom;
        bool bDriftingAir;
    };

    const FRows& Rows(int32 Level);

    /**
     * The percentage a level draws in a window of so many million pixels. A 4K or 5K window gets less than the level's row says:
     * the upscaler has pixels to spare there, and what a level shows is worth more than the last of them. ULTRA stays whole.
     */
    int32 Scale(int32 Level, double Megapixels);

    /** The engine's own quality groups for a level. The render scale is not in them. */
    Scalability::FQualityLevels Groups(int32 Level, bool bTraced);

    /** True when this graphics card can trace the light. */
    bool CanTrace();

    /** Sets a renderer variable; without a value the engine's own one counts again. */
    using FWrite = TFunctionRef<void(const TCHAR*, TOptional<float>)>;

    /** The half of the light that the groups do not carry: who draws the lamps, and how finely. Shadows is the SHADOWS row. */
    void ApplyLight(bool bTraced, int32 Shadows, FWrite Write);

    /** What the first choice of a level looks at. */
    struct FComputer
    {
        /** The engine's benchmark of the graphics card. Zero when it never ran. */
        float Speed = 0.f;
        /** The size of the picture on the screen. */
        double Megapixels = 0.;
        bool bTraced = false;
        /** A Windows handheld: a small battery, a warm case and a small screen. */
        bool bHandheld = false;
    };

    /** The milliseconds a frame should take on the graphics card, scaled from the one card the table was measured on. */
    double ExpectedCost(const FComputer& Computer, int32 Level);

    /** The highest level that should hold 60 frames a second. */
    int32 Recommend(const FComputer& Computer);

    /**
     * Looks at this computer, with the engine's benchmark once per graphics card, about a second. Unattended runs do not:
     * they start at ULTRA, so that a test shows the same picture on every machine.
     */
    void Measure();

    /** True when the speed of this computer's graphics card is known, and so its level. */
    bool IsMeasured();

    /** True when Measure() found another graphics card than the time before. */
    bool IsNewCard();

    /** The level for this computer: what a first start gets, and what RESET GRAPHICS goes back to. */
    int32 Default();

    /** Whether this computer traces when nobody has said otherwise. A handheld paints: it can trace, but not at speed. */
    bool TracesByDefault();
}
