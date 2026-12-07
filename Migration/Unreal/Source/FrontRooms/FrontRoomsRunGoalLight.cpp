#include "FrontRoomsRunGoalLight.h"

#include "Components/SpotLightComponent.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRunEmergency.h"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsRunGoalLight
{
    namespace Goal = frontrooms::migration::run_goal_light;

    void FSpot::Mount(AActor& Owner, USceneComponent& MapRoot, const Goal::Emitter& Emitter)
    {
        if (Light.IsValid()) return;
        auto* Spot = NewObject<USpotLightComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Spot);
        Spot->ComponentTags.Add(TEXT("FrontRooms.RunGoal.FarSpot"));
        Spot->SetupAttachment(&MapRoot);
        Spot->SetMobility(EComponentMobility::Movable);
        const auto P = Emitter.position;
        const auto D = Emitter.direction;
        Spot->SetRelativeLocationAndRotation(FVector(P.z,P.x,P.y)*100.,
            FRotationMatrix::MakeFromXZ(FVector(D.z,D.x,D.y),FVector::UpVector).ToQuat());
        Spot->SetAttenuationRadius(Goal::RangeMetres*100.f);
        Spot->SetOuterConeAngle(Goal::OuterDegrees*.5f);
        Spot->SetInnerConeAngle(Goal::InnerDegrees*.5f);
        Spot->SetUseInverseSquaredFalloff(true);
        Spot->SetIntensityUnits(ELightUnits::Candelas);
        Spot->SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(
            FLinearColor(Emitter.typedColor[0],Emitter.typedColor[1],Emitter.typedColor[2])));
        Spot->SetCastShadows(false);
        Spot->SetIndirectLightingIntensity(0.f);
        Spot->SetVolumetricScatteringIntensity(0.f);
        Spot->SetIntensity(0.f);
        Spot->SetVisibility(false);
        Spot->RegisterComponent();
        FullCandelas = Emitter.sourceIntensity*FrontRoomsRunEmergency::CandelaPerSourceUnit;
        Light = Spot;
    }

    void FSpot::Update(float Weight)
    {
        if (auto* Spot = Light.Get())
        {
            Spot->SetIntensity(FullCandelas*Weight);
            Spot->SetVisibility(Weight > .001f);
        }
    }

    void FSpot::Clear()
    {
        if (auto* Spot = Light.Get())
        {
            if (auto* Owner = Spot->GetOwner()) Owner->RemoveInstanceComponent(Spot);
            Spot->DestroyComponent();
        }
        Light.Reset();
        FullCandelas = 0.f;
    }

    USpotLightComponent* FSpot::GetLight() const { return Light.Get(); }
}
