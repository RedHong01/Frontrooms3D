#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

class FFrontRoomsPrintMaterialState
{
public:
    static constexpr int32 Side = 64;

    UMaterialInterface* ForSurface(UMaterialInterface* Surface, bool bWallPlate = false);
    void Update(FVector WorldOrigin, TConstArrayView<FColor> InCells, FLinearColor InClock);

private:
    TMap<TPair<UMaterialInterface*, bool>, TStrongObjectPtr<UMaterialInstanceDynamic>> Materials;
    TStrongObjectPtr<UTexture2D> Cells;
    TArray<FColor> LastCells;
    FLinearColor Origin = FLinearColor::Transparent;
    FLinearColor Clock = FLinearColor::Transparent;
};
