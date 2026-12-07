#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

namespace FrontRoomsLostSheetPaperMaterial
{
    inline constexpr TCHAR Path[] = TEXT("/Game/FrontRooms/RuntimeMaterials/LostPrint/M_LostEvacuationPaper.M_LostEvacuationPaper");
    inline const FName PrintParameter(TEXT("LostSheetPrint"));
    inline const FName GlowParameter(TEXT("LostSheetGlow"));
    inline const FName FlipVParameter(TEXT("LostSheetFlipV"));

    UMaterialInterface* Load();
    bool Bind(UMaterialInstanceDynamic& Sheet, UTexture2D& Albedo, UTexture2D& Glow);
#if WITH_EDITOR
    bool Generate();
#endif
}
