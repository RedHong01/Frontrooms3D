#pragma once

#include "CoreMinimal.h"
#include "Engine/VolumeTexture.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include "../../../UnrealCore/FrontRoomsTitleLightGate.hpp"

class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USceneComponent;
class USpotLightComponent;
class UTexture2D;
namespace FrontRoomsAirRenderer { class FHighView; }
namespace FrontRoomsWallRows { class FState; }

namespace FrontRoomsAirAnalytic
{
    UVolumeTexture* CreateMarchNoiseTexture(TConstArrayView<uint8> Voxels);

    struct FTitleLamp
    {
        TWeakObjectPtr<USpotLightComponent> Spot;
        FVector2D LensHalfCm = FVector2D::ZeroVector; // Unity X/Z order.
        float UnityIntensity = 0.f;
    };

    struct FTitleFrame
    {
        frontrooms::migration::TitleLightGate Gate;
        TWeakObjectPtr<UMaterialInstanceDynamic> Ambient;
        TWeakObjectPtr<UPostProcessComponent> Presentation;
        TArray<FTitleLamp, TInlineAllocator<40>> Lamps;
    };

    class FView final
    {
    public:
        bool Update(USceneComponent& Root, FVector Focus, const FrontRoomsWallRows::FState& Walls,
            const TMap<FIntPoint, FVector2D>& Lenses, bool bMarch, bool bMotesOnly = false,
            const FTitleFrame* Title = nullptr);
        bool UpdateTitle(USceneComponent& Root, FVector Focus, const FTitleFrame& Title, bool bMarch, bool bMotesOnly);
        void Deactivate();
        void Reset();
        int32 LampCount() const { return NumLamps; }
        int32 LampsBeyondPrimary() const { return NumBeyondPrimary; }
        int32 WorldMoteCount() const { return NumWorldMotes; }

    private:
        bool UpdateView(USceneComponent& Root, FVector Focus, const FrontRoomsWallRows::FState* Walls,
            const TMap<FIntPoint, FVector2D>& Lenses, bool bMarch, bool bMotesOnly, const FTitleFrame* Title);

        TWeakObjectPtr<UPostProcessComponent> Volume;
        TWeakObjectPtr<UMaterialInstanceDynamic> Radiance;
        TWeakObjectPtr<UMaterialInstanceDynamic> Composite;
        TStrongObjectPtr<UTexture2D> Lamps;
        TStrongObjectPtr<UTexture2D> Cells;
        TStrongObjectPtr<UTexture2D> TitleGate;
        TStrongObjectPtr<UVolumeTexture> DensityNoise;
        TSharedPtr<FrontRoomsAirRenderer::FHighView, ESPMode::ThreadSafe> High;
        TWeakObjectPtr<UPostProcessComponent> MapAmbient;
        TWeakObjectPtr<UPostProcessComponent> TitleAmbient;
        TOptional<uint32> LightKey;
        TOptional<uint32> CellKey;
        TOptional<uint32> GateKey;
        int32 NumLamps = 0;
        int32 NumBeyondPrimary = 0;
        int32 NumWorldMotes = 0;
    };
}
