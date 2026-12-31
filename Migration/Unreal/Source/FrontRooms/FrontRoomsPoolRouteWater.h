#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtrTemplates.h"

class UMaterial;
class UMaterialExpressionCustom;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

namespace FrontRoomsPoolRouteWater
{
    enum class EKind : uint8 { Level, Club, Dark };
    inline constexpr float CausticCeilingOffsetCm = .8f;
    inline const FName RippleMotionParameter(TEXT("PoolRouteRippleMotion"));
    inline const FName CausticMotionParameter(TEXT("PoolRouteCausticMotion"));

    struct FRingSlot
    {
        FVector4f CentreAgeVolume;
        FVector4f RadiusSplashAgitation;
        FVector4f HeadingSeedBody;
    };

    struct FRingSheet
    {
        FVector4f Bounds;
        float SurfaceYMetres;
        int32 Body;
    };

    // The coordinates are absolute Unity-order metres (UE Y, X for XZ, UE Z for water height).
    class FRingFrame final
    {
    public:
        UMaterialInstanceDynamic* Bind(UMaterialInterface& Base, UObject& Owner);
        bool Update(TConstArrayView<FRingSlot> Rings, TConstArrayView<FRingSheet> Sheets, float ClockSeconds);

    private:
        TStrongObjectPtr<UTexture2D> Texture;
    };

    struct FLook
    {
        FLinearColor GrayboxTint;
        float GrayboxBump;
        float AbsorptionScale;
    };

    // Invalid zone values take the source's PoolLevel default.
    const FLook& Look(EKind Kind);
    UMaterialInterface* LoadSurface(EKind Kind, bool bGraybox = false);
    UMaterialInterface* LoadPlanarSurface(EKind Kind);
    UMaterialInterface* LoadCeilingCaustics(EKind Kind);
    UMaterialInterface* LoadGutter();

#if WITH_EDITOR
    bool Generate();
    bool GeneratePlanar();
    // Lets the ripples of a single-layer water bend what lies below it.
    void BendBelow(UMaterial& Material, UMaterialExpressionCustom& Ripples);
    // Every water surface of the route, over the ring textures that are already baked.
    bool GenerateSurfaces();
    bool GenerateAuxiliaryMaterials();
#endif
}
