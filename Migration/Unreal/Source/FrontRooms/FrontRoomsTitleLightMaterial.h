#pragma once

#include "CoreMinimal.h"

class ULightComponent;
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

#if WITH_EDITOR
    bool Generate();
#endif
}
