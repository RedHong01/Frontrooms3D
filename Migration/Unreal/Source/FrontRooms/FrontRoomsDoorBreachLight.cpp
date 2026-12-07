#include "FrontRoomsDoorBreachLight.h"

#include "Components/SpotLightComponent.h"
#include "GameFramework/Actor.h"

namespace FrontRoomsDoorBreachLight
{
    float Evaluate(int32 LastClosedStage, float FarLampLevel, TOptional<float> SecondsSinceLiveBreak)
    {
        if (!FMath::IsFinite(FarLampLevel)) return 0.f;
        const float FarLamp = FMath::Clamp(FarLampLevel, 0.f, 1.f);
        const float Closed = LastClosedStage >= 3 ? .35f : LastClosedStage == 2 ? .18f : 0.f;
        if (!SecondsSinceLiveBreak.IsSet()) return FarLamp * Closed;
        if (!FMath::IsFinite(SecondsSinceLiveBreak.GetValue())) return 0.f;

        const float Age = FMath::Max(0.f, SecondsSinceLiveBreak.GetValue());
        if (Age < FlareRiseSeconds) return FarLamp * FMath::Lerp(Closed, 1.f, Age / FlareRiseSeconds);
        if (Age < FadeStartsSeconds) return FarLamp;
        return FarLamp * FMath::Max(0.f, 1.f - (Age - FadeStartsSeconds) / FadeSeconds);
    }

    bool IsActive(float PeakShare)
    {
        return PeakShare > .001f;
    }

    float FullBreachCandela()
    {
        // Match the on-axis intensity of the map fixture calibrated at Unity 5 and UE 1750 lm.
        // The fixture's 81 degree UE cone is already half-angle. The breach's 75 Unity degrees are full aperture.
        static const float ReferenceCandela = 1750.f * ULocalLightComponent::GetUnitsConversionFactor(
            ELightUnits::Lumens, ELightUnits::Candelas, FMath::Cos(FMath::DegreesToRadians(81.f)));
        return ReferenceCandela * (6.f / 5.f);
    }

    FTransform LocalTransform(float BurstSign)
    {
        // The imported frame maps Unity (X,Y,Z) to UE (Z,X,Y). Only the depth axis mirrors.
        const float Side = BurstSign < 0.f ? -1.f : 1.f;
        const FVector Position(75., -120. * Side, 125.);
        const FVector Aim(17., 120. * Side, -15.);
        return FTransform(FRotationMatrix::MakeFromXZ(Aim, FVector::UpVector).ToQuat(), Position);
    }

    USpotLightComponent* Create(AActor& Owner, USceneComponent& Frame, float BurstSign)
    {
#if PLATFORM_DESKTOP
        auto* Light = NewObject<USpotLightComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Light);
        Light->SetupAttachment(&Frame);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeTransform(LocalTransform(BurstSign));
        Light->SetUseInverseSquaredFalloff(true);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetOuterConeAngle(OuterHalfAngleDegrees);
        Light->SetInnerConeAngle(InnerHalfAngleDegrees);
        Light->SetAttenuationRadius(RangeCm);
        Light->SetLightColor(FLinearColor(1.f, .93f, .80f), false);
        Light->SetCastShadows(true);
        Light->SetVolumetricScatteringIntensity(0.f);
        Apply(*Light, 0.f);
        Light->RegisterComponent();
        return Light;
#else
        return nullptr;
#endif
    }

    void Apply(USpotLightComponent& Light, float PeakShare)
    {
        const float Share = FMath::IsFinite(PeakShare) ? FMath::Clamp(PeakShare, 0.f, 1.f) : 0.f;
        Light.SetIntensity(FullBreachCandela() * Share);
        Light.SetVisibility(IsActive(Share));
    }
}