#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtrTemplates.h"

class UMaterialInstanceDynamic;
class USpotLightComponent;
class UTexture2D;

/**
 * The strip of wall below the ceiling that a painted pair's spot cannot reach. The source adds its light there with the ambient, without a
 * shadow or a highlight (FRPairTop), and so do the painted ambient's materials: each pixel reads the lamps around it from a small table.
 */
namespace FrontRoomsPairStrip
{
    /** The map's lamps lie in the table by their cells, which repeat after this many. Painted lamps burn far closer together. */
    inline constexpr int32 CellWindow = 16;
    inline constexpr int32 Slots = CellWindow * CellWindow;
    inline int32 SlotOf(FIntPoint Cell) { return (Cell.X & (CellWindow - 1)) + (Cell.Y & (CellWindow - 1)) * CellWindow; }

    inline const FName Parameter(TEXT("PairStrip"));
    inline const FName TableParameter(TEXT("PairLamps"));

    /** The lamps of one material. Fill it anew for every frame. */
    class FTable final
    {
    public:
        void Begin();
        /** Candela is the lamp's own light, without what its spot adds for the light function. Lamps that draw no pair are left out. */
        void Add(const USpotLightComponent& Light, float Candela, int32 Slot, int32 WallRow = 0);
        void End(UMaterialInstanceDynamic& Material);
        int32 Num() const { return Count; }

    private:
        TArray<FLinearColor> Lamps;
        TArray<FLinearColor> Shown;
        TStrongObjectPtr<UTexture2D> Texture;
        FVector2f Heights = FVector2f::ZeroVector;
        int32 Count = 0;
    };

#if WITH_EDITOR
    /** Both add to strip what the pairs around a pixel send it. The map asks each lamp's wall row, a title room the stream's gate. */
    FString MapShader();
    FString TitleShader();
#endif
}
