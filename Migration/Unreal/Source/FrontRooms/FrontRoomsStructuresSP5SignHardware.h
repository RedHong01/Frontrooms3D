#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

namespace FrontRoomsStructuresSP5SignHardware
{
    enum class EVariant : uint8 { New, Today };

    struct FAnchors
    {
        USceneComponent* Placard = nullptr;
        USceneComponent* BladeFront = nullptr;
        USceneComponent* BladeBack = nullptr;
        USceneComponent* Marks[4]{};
    };

    // The district owns the original plate, supports and unlit indicator lines.
    // The text uses the returned top-edge and mark-local coordinate frames.
    bool Build(AActor& Owner, USceneComponent& Root, EVariant Variant = EVariant::New);
    FAnchors FindAnchors(const AActor& Owner);

    // Apply the last gallery M state after mounting text under the mark roots.
    void SetMetricsVisible(const AActor& Owner, bool bVisible);
}
