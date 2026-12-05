#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

namespace FrontRoomsPoolRouteMaterials
{
    enum class EFinish : uint8 { Field, Course, FireStairBlock, Nosing };

    inline constexpr float DryWaterY = -1000.f;
    extern const FName WaterHeightParameter;

    UMaterialInterface* Load(EFinish Finish);

    /** One cache per material set. A height is in world metres; equal millimetres share a material slot. */
    class FWaterlineSlots final
    {
    public:
        int32 FindOrAdd(EFinish Finish, float WorldWaterYMetres, UObject& Owner, TArray<UMaterialInterface*>& Materials);

    private:
        TMap<FIntPoint, int32> Slots;
    };

#if WITH_EDITOR
    bool Generate();
#endif
}

