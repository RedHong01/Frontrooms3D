#pragma once

#include "CoreMinimal.h"

class ULightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

namespace frontrooms::migration { struct TitleLightGate; }

namespace FrontRoomsTitleWordmark
{
    inline constexpr TCHAR Path[] = TEXT("/Game/FrontRooms/RuntimeMaterials/M_TitleWordmark.M_TitleWordmark");
    inline const FName Ink(TEXT("TitleWordmarkInk"));

#if WITH_EDITOR
    bool Generate();
#endif
}

namespace FrontRoomsTitleLightMaterial
{
    UMaterialInterface* Load();
    void Bind(ULightComponent& Light, UMaterialInterface* Source);
    void Update(ULightComponent& Light, const frontrooms::migration::TitleLightGate& Gate);

    /** The stream's rooms and doors, for a material that draws GateShaderText. */
    inline const FName GateParameters[] = {TEXT("StreamArea"), TEXT("StreamNearDoors"), TEXT("StreamFarDoors")};
    void SetGate(UMaterialInstanceDynamic& Material, const frontrooms::migration::TitleLightGate& Gate);

#if WITH_EDITOR
    bool Generate();

    /** GateGeometry, named gate: whether a light sees a point through the stream's walls and doors. */
    extern const TCHAR* const GateShaderText;
#endif
}
