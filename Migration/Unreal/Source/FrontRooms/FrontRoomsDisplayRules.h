#pragma once

#include "CoreMinimal.h"

/**
 * The rules of the DISPLAY rows and of FRAME RATE, from the source's FrontRoomsDisplay and FrontRoomsQuality: which sizes a screen
 * offers, where the size goes when the screen or the mode changes, and how often a picture is shown.
 *
 * Nothing here looks at the engine or at a real screen. FrontRoomsDisplaySettings does that.
 */
namespace FrontRoomsDisplayRules
{
    /** How long a changed screen waits for an answer before it goes back by itself. */
    constexpr double AskSeconds = 20.;

    /** The question takes Enter and clicks only after this: the press that applied, doubled, must not answer for a screen not seen yet. */
    constexpr double AnswerDelay = .4;

    enum class EMode : uint8 { FullScreen, Windowed };

    struct FScreen
    {
        /** What the maker calls it, for the player. */
        FString Name;
        /** What the system calls it, for the saved choice. */
        FString Id;
        /** Its own size in pixels. */
        FIntPoint Native = FIntPoint::ZeroValue;
        /** The largest picture a window can show there: the work area without the taskbar, less the window's own frame. */
        FIntPoint Room = FIntPoint::ZeroValue;
        /** The sizes its driver can switch to. */
        TArray<FIntPoint> Listed;
    };

    struct FSetup
    {
        int32 Screen = 0;
        EMode Mode = EMode::FullScreen;
        FIntPoint Size = FIntPoint::ZeroValue;

        bool operator==(const FSetup& Other) const
        {
            return Screen == Other.Screen && Mode == Other.Mode && Size == Other.Size;
        }
        bool operator!=(const FSetup& Other) const { return !(*this == Other); }
    };

    /**
     * The sizes a screen offers in a mode, smallest first. Every one has the screen's own shape, and none is under 720 high unless
     * the screen is. FULL SCREEN: the screen's own size and the smaller ones its driver can switch to. WINDOWED: the usual heights
     * and the driver's sizes that leave room for the window's frame, closed by the largest that fits.
     */
    TArray<FIntPoint> Sizes(const FScreen& Screen, EMode Mode);

    /** The size nearest in height, then in width; the smaller one when two are as near. */
    int32 Nearest(TConstArrayView<FIntPoint> Sizes, FIntPoint Size);

    /**
     * The draft after its screen or mode became another. Back on what the screen shows, the shown size, so a switch and back changes
     * nothing. A window comes back at its last size. Full screen takes the screen's own size. Otherwise a size the new list has
     * stays, the largest stays the largest, and the rest take the nearest.
     */
    FSetup Move(TConstArrayView<FScreen> Screens, FSetup Draft, int32 Screen, EMode Mode, const FSetup& Shown, FIntPoint LastWindow);

    /** MONITOR's word for a screen: its number, and its name while that is short enough and in letters the face has. */
    FString ScreenWord(int32 Index, const FString& Name);

    /** A size in pixels, as every row of the page writes it. */
    FString SizeWord(FIntPoint Size);

    /** FRAME RATE's two words beside the numbers. */
    constexpr int32 FollowDisplay = 0;
    constexpr int32 NoCap = INDEX_NONE;

    struct FPacing
    {
        /** Every how many refreshes of the screen a picture is shown while VSYNC is on. */
        int32 Interval = 1;
        /** The most frames a second the engine draws. Zero: no limit of its own. */
        int32 Limit = 0;
        /** The frames a second that this can reach. */
        int32 Target = 60;
    };

    FPacing Pace(bool bVSync, int32 Rate, int32 Refresh);
}
