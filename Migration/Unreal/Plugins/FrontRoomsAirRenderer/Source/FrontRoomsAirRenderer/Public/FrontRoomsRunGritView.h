#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

class FSceneInterface;

namespace FrontRoomsRunGrit
{
    inline constexpr int32 Capacity = 4096;
    inline constexpr int32 MaxSceneLights = 64;

    struct FGrain
    {
        FVector3f PositionMetres;
        float StartTime;
        FVector3f VelocityMetres;
        uint32 Packed;
    };
    static_assert(sizeof(FGrain) == 32);

    struct FSphereLight
    {
        FVector3f PositionMetres;
        float InverseRangeSquared;
        FVector3f Forward;
        float ConeScale;
        FVector3f LinearColor;
        float ConeOffset;
    };

    struct FUpload
    {
        int32 Destination = 0;
        TArray<FGrain> Grains;
    };

    struct FFrame
    {
        FTextureReferenceRHIRef Atlas;
        TArray<FUpload> Writes;
        TArray<FSphereLight,TInlineAllocator<MaxSceneLights>> Lights;
        TStaticArray<FVector3f,9> CorridorAmbient{InPlace,FVector3f::ZeroVector};
        TStaticArray<FVector3f,9> HallAmbient{InPlace,FVector3f::ZeroVector};
        FTransform WorldFromCorridor = FTransform::Identity;
        FVector3f FogLinearColor = FVector3f::ZeroVector;
        FVector2f FogDepthProjection = FVector2f::ZeroVector;
        float FogExp2Scale = 0.f;
        float SourceFarMetres = 46.f;
        float HeadLine = 0.f;
        float FloorMetres = 0.f;
        float Clock = 0.f;
        int32 Count = 0;
    };

#if WITH_DEV_AUTOMATION_TESTS
    struct FPixelSample
    {
        explicit FPixelSample(FBox InProjectedControl):ProjectedControl(InProjectedControl) {}
        const FBox ProjectedControl;
        TAtomic<bool> Ready{false};
        bool bReadSucceeded = false;
        bool bAtlasIsReady = false;
        float Clock = 0.f;
        int32 Count = 0;
        int32 NumLights = 0;
        FIntPoint PrimarySize = FIntPoint::ZeroValue;
        FIntPoint OutputSize = FIntPoint::ZeroValue;
        FIntRect ControlRect;
        TArray<FLinearColor> Before;
        TArray<FLinearColor> After;
    };
#endif

    class FRONTROOMSAIRRENDERER_API FView final
    {
    public:
        FView();
        ~FView();
        FView(const FView&) = delete;
        FView& operator=(const FView&) = delete;

        void Start(FSceneInterface& Scene, bool bAllowSceneCapture = false);
        void Publish(FFrame&& Frame);
        void Stop();
#if WITH_DEV_AUTOMATION_TESTS
        void RequestPixelSample(TSharedRef<FPixelSample,ESPMode::ThreadSafe> Request) const;
#endif

    private:
        struct FState;
        TSharedPtr<FState,ESPMode::ThreadSafe> State;
    };
}
