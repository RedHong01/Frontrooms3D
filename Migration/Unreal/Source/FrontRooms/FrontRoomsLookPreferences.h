#pragma once

#include "CoreMinimal.h"

/** The desktop's LOOK and HAPTICS rows: the saved choices, and what they do to the mouse, the sticks and the motors. */
namespace FrontRoomsLookPreferences
{
    enum class EChoice : uint8
    {
        MouseSensitivity, InvertMouse, PadLookSpeed, InvertPad, PadResponse, PadDeadZone, VerticalLook, PadRumble, PadRumbleStrength
    };

    int32 Get(EChoice Choice);
    int32 Default(EChoice Choice);
    /** The percent stops of a slider row; empty for a switch or a word. */
    TConstArrayView<int32> Stops(EChoice Choice);
    void Save(EChoice Choice, int32 Value);
    /** Reads the saved choices again, as the next start of the game does. */
    void Load();

    float MouseScale();
    float VerticalScale();
    /** A stick's tilt past its dead zone, from zero to one. */
    FVector2D StickTilt(FVector2D Raw);
    /** How fast the right stick turns the view, in degrees a second to the right and up. */
    FVector2D StickTurn(FVector2D Raw);
    /** Whether the player holds the controller now, and not the mouse and the keys. */
    bool IsPadInUse();
}
