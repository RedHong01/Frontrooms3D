#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UPrimitiveComponent;

namespace FrontRoomsTitleLensDrive
{
    struct FBinding final
    {
        void Bind(UPrimitiveComponent& Mesh);
        void Set(FLinearColor Color, float Level, float Peak, bool bTrofferTint = false, float RestEmission = .02f) const;

    private:
        TArray<TWeakObjectPtr<UMaterialInstanceDynamic>, TInlineAllocator<2>> Materials;
    };

#if WITH_EDITOR
    bool Generate();
    bool GeneratePoolNiches();
#endif
}
