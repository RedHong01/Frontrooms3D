#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsLampTiming.hpp"

class UInstancedStaticMeshComponent;
class ULocalLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsPoolRoute { struct FPlan; }

namespace FrontRoomsPoolFixtureScene
{
    enum class EKind : uint8 { Troffer, Flush, Strip, Fire, LockerGlobe };

    struct FPlacement
    {
        EKind Kind = EKind::Troffer;
        FIntPoint Cell = FIntPoint::ZeroValue;
        int32 RoomIndex = INDEX_NONE;
        int32 Salt = 0;
        frontrooms::migration::ModuleLamp Lamp = frontrooms::migration::ModuleLamp::Auto;
        FVector LensPosition = FVector::ZeroVector;
        FVector LensSize = FVector::ZeroVector;
        FVector LightPosition = FVector::ZeroVector;
        FLinearColor Tint = FLinearColor::White;
        FLinearColor Emission = FLinearColor::Black;
        float Power = 0.f;
        float Range = 0.f;
        float Outer = 0.f;
        float Inner = 0.f;
        bool bCanShadow = false;
    };

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Source);

    struct FFixture
    {
        FPlacement Placement;
        frontrooms::migration::lamps::State State;
        TWeakObjectPtr<ULocalLightComponent> Light;
        TWeakObjectPtr<ULocalLightComponent> ShadowLight;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Lens;
        TWeakObjectPtr<UStaticMeshComponent> Housing;
        TWeakObjectPtr<UStaticMeshComponent> Soil;
        int32 LensInstance = INDEX_NONE;
        float ShadowShare = 0.f;
        float LastLitAt = -TNumericLimits<float>::Max();
        float Intensity = 0.f;
        float LensLevel = -1.f;
        bool bPreviouslyLit = false;
        bool bWantsShadow = false;
    };

    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(USceneComponent& InRoot, const FrontRoomsPoolRoute::FPlan& Source, int32 Tier = 1);
        void Tick(float DeltaSeconds, TOptional<FVector> Listener = {});
        void Reset();
        TConstArrayView<FFixture> GetFixtures() const { return MakeArrayView(Fixtures); }

    private:
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UStaticMesh> TrofferHousing[2];
        TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Lenses;
        TArray<FFixture> Fixtures;
        TArray<int32> PreviousShadows;
        float Clock = 0.f;
    };

#if WITH_EDITOR
    bool GenerateMaterials();
#endif
}
