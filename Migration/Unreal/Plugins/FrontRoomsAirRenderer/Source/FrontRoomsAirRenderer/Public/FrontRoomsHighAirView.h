#pragma once

#include "CoreMinimal.h"
#include "RHIFwd.h"
#include "SceneViewExtension.h"

class UMaterialInterface;
class UTexture2D;
class UVolumeTexture;
class UWorld;

namespace FrontRoomsAirRenderer
{
    enum class EHaze : uint8 { March, Analytic, Off };

    struct FInputs
    {
        UTexture2D* RoomTone = nullptr;
        UTexture2D* LampTable = nullptr;
        UTexture2D* WallRows = nullptr;
        UTexture2D* CellTable = nullptr;
        UTexture2D* TitleGate = nullptr;
        UVolumeTexture* DensityNoise = nullptr;
        // The runtime retains the MID in its postprocess owner until the view extension stops.
        const UMaterialInterface* AmbientBeforeAir = nullptr;
        const UMaterialInterface* TitleAmbientBeforeAir = nullptr;
        // Darkens creases once all light on the surfaces is known, and before the haze in front of them.
        const UMaterialInterface* ShadeBeforeAir = nullptr;
        const UMaterialInterface* LowWriter = nullptr;
        const UMaterialInterface* LowComposite = nullptr;
        EHaze Haze = EHaze::March;
        FVector OriginCm = FVector::ZeroVector;
        FVector4f Axes = FVector4f(0.f, 1.f, 1.f, 0.f);
        FVector4f ToneGrid = FVector4f::Zero();
        FVector4f LampGrid = FVector4f::Zero();
        FVector3f Sky = FVector3f::ZeroVector;
        float WorldSeconds = 0.f;
        int32 MoteCount = 0;
        bool bMoteGlints = true;
    };

    class FRONTROOMSAIRRENDERER_API FHighView final : public FWorldSceneViewExtension
    {
    public:
        FHighView(const FAutoRegister& Register, UWorld* World);
        bool Publish(const FInputs& New);
        void Clear();
        static FIntPoint MarchExtent(FIntPoint ViewSize);

        bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;
        void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
            FPostProcessingPassDelegateArray& Callbacks, bool bIsPassEnabled) override;

    private:
        struct FFrame
        {
            FTextureReferenceRHIRef RoomTone, LampTable, WallRows, CellTable, DensityNoise, TitleGate;
            const UMaterialInterface* AmbientBeforeAir = nullptr;
            const UMaterialInterface* TitleAmbientBeforeAir = nullptr;
            const UMaterialInterface* ShadeBeforeAir = nullptr;
            const UMaterialInterface* LowWriter = nullptr;
            const UMaterialInterface* LowComposite = nullptr;
            EHaze Haze = EHaze::March;
            FVector OriginCm = FVector::ZeroVector;
            FVector4f Axes = FVector4f(0.f, 1.f, 1.f, 0.f);
            FVector4f ToneGrid = FVector4f::Zero();
            FVector4f LampGrid = FVector4f::Zero();
            FVector3f Sky = FVector3f::ZeroVector;
            float WorldSeconds = 0.f;
            int32 MoteCount = 0;
            bool bMoteGlints = true;
            bool IsValid() const;
        };

        FScreenPassTexture Render(FRDGBuilder& GraphBuilder, const FSceneView& View,
            const FPostProcessMaterialInputs& Inputs);
        void Queue(FFrame New);

        bool bEnabled = false;
        FFrame RenderFrame;
    };
}