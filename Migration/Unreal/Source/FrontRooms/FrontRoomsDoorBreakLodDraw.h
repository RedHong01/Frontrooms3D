#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsDoorBreakLodPlan.hpp"
#include "UObject/StrongObjectPtr.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsDoorBreakLod
{
    namespace Rules = frontrooms::migration::door_break_lod;

    UStaticMesh* FindPart(const FString& Family, const FString& Part, int32 Tier);

    struct FMaterialPair
    {
        TStrongObjectPtr<UMaterialInterface> Stock;
        TStrongObjectPtr<UMaterialInterface> Fade;
    };

    // Passed by the damage stage after its original material overrides have
    // been resolved by authored slot name. The placement owns no LOD policy.
    struct FTier
    {
        TStrongObjectPtr<UStaticMesh> Mesh;
        TArray<FMaterialPair> Materials;
    };

    class FLeafDrawPair
    {
    public:
        bool Attach(UStaticMeshComponent& Original, TArray<FTier> Tiers);
        bool WasRecentlyRendered() const;
        unsigned TierMask() const;
        void Present(const Rules::LodDraws& Draws, TFunctionRef<void(UMaterialInterface&, UMaterialInstanceDynamic&)> DriveFade);
        void Reset();

    private:
        struct FSlot
        {
            TWeakObjectPtr<UStaticMeshComponent> Mesh;
            TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Fades;
            int32 Tier = INDEX_NONE;
            bool bFading = false;
        };

        TWeakObjectPtr<UStaticMeshComponent> Original;
        bool bOriginalVisible = false;
        TArray<FTier> Tiers;
        FSlot Slots[2];

        bool Apply(FSlot& Slot, const Rules::LodDraw& Draw,
            TFunctionRef<void(UMaterialInterface&, UMaterialInstanceDynamic&)> DriveFade);
    };
}
