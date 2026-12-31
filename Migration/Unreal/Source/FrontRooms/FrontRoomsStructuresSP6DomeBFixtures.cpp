#include "FrontRoomsStructuresSP6DomeBFixtures.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsStructuresSP6DryFixtures.h"
#include "FrontRoomsStructuresSP6PoolFixtures.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsStructuresSP6DomeBFixtures
{
namespace
{
    constexpr float CandelaPerSource=FrontRoomsPhotometry::CandelaPerUnityIntensity;
    const FName GlowParameter(FrontRoomsDoorLeakMaterial::ColorParameter);
    FVector Axes(Source::Vec3 P) { return FVector(P.z,P.x,P.y); }
    FLinearColor Color(Source::Vec3 P) { return FLinearColor(P.x,P.y,P.z); }
}

FState::~FState() { Reset(); }

bool FState::Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal)
{
    Reset();
    Error.Reset();
    if (!Root.IsRegistered() || Root.GetOwner()!=&Owner)
    {
        Error=TEXT("SP6 Dome B requires the registered district root.");
        return false;
    }

    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Steel=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    if (!Cube || !Cylinder || !Steel || !Glow)
    {
        Error=TEXT("SP6 Dome B fixture geometry requires the native stainless material and HDR surface.");
        return false;
    }

    const auto Attach=[&]<class T>(FVector At,FQuat Rotation,FVector Scale=FVector::OneVector)
    {
        auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Root);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetRelativeTransform(FTransform(Rotation,At,Scale));
        Part->SetVisibility(false);
        Parts.Add(Part);
        return Part;
    };
    const auto Mesh=[&](UStaticMesh& Shape,FVector At,FQuat Rotation,FVector Scale,UMaterialInterface& Finish)
    {
        auto* Part=Attach.template operator()<UStaticMeshComponent>(At,Rotation,Scale);
        Part->SetStaticMesh(&Shape);
        Part->SetMaterial(0,&Finish);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->ComponentTags.AddUnique(HardwareTag);
        Part->RegisterComponent();
        Hardware.Add(Part);
        return Part;
    };
    const FVector CylinderSize=Cylinder->GetBoundingBox().GetSize();
    const auto Round=[&](FVector At,FQuat Rotation,double Diameter,double Thickness)
    {
        const FVector TargetSize(Diameter*100.,Diameter*100.,Thickness*100.);
        return Mesh(*Cylinder,At,Rotation,TargetSize/CylinderSize,*Glow);
    };
    const auto Drive=[&](UStaticMeshComponent& Part,Source::Vec3 Emission)
    {
        auto* MID=Part.CreateDynamicMaterialInstance(0,Glow);
        FLinearColor Previous;
        if (!MID || !MID->GetVectorParameterValue(FMaterialParameterInfo(GlowParameter),Previous)) return false;
        MID->SetVectorParameterValue(GlowParameter,FrontRoomsLampLens::LinearPropertyBlockEmission(Color(Emission)));
        return true;
    };

    Lamps.Reserve(9);
    WallArms.Reserve(4);
    bool bReady=true;
    Source::Build([&](const Source::Lamp& Plan)
    {
        auto& Lamp=Lamps.AddDefaulted_GetRef();
        Lamp.SourceLamp=Plan;
        Lamp.ShadowOrdinal=FirstShadowOrdinal+Plan.ordinal;
        Lamp.PeakCandela=CandelaPerSource*Plan.intensity;
        const FVector At=Axes(Plan.mount)*100.;
        const FVector Aim=Axes(Plan.aim).GetSafeNormal();
        const FVector Up=FMath::Abs(Aim.Z)>.95?FVector::ForwardVector:FVector::UpVector;
        const auto Frame=FRotationMatrix::MakeFromXZ(Aim,Up);
        if (Plan.diameter>0.f)
        {
            const auto Size=Plan.fixtureSize;
            Lamp.Housing=Mesh(*Cube,At-Aim*(Size.z*50.),Frame.ToQuat(),FVector(Size.z,Size.x,Size.y),*Steel);
            const auto DiscFrame=FRotationMatrix::MakeFromXZ(Frame.GetScaledAxis(EAxis::Y),Aim).ToQuat();
            Lamp.Lens=Round(At+Aim*.4,DiscFrame,Plan.diameter,Source::RoundLensThickness);
            bReady&=Drive(*Lamp.Lens,Plan.emission);
        }

        // Same 50 mm forward child mount as FrontRoomsStructuresKit.Lamp.
        const FVector LightAt=At+Aim*5.;
        UPointLightComponent* Light=nullptr;
        if (Plan.form==Source::Form::Spot)
        {
            auto* Spot=Attach.template operator()<UFrontRoomsPanelLightComponent>(LightAt,Frame.ToQuat());
            // A square as large as the round lens.
            if (Plan.diameter>0.f) Spot->SetLens(Plan.diameter*88.6,Plan.diameter*88.6);
            Spot->SetOuterConeAngle(Plan.outer*.5f);
            Spot->SetInnerConeAngle(Plan.inner*.5f);
            Light=Spot;
        }
        else
        {
            Light=Attach.template operator()<UPointLightComponent>(LightAt,Frame.ToQuat());
            FrontRoomsPanelLight::Share(*Light);
        }

        Lamp.Light=Light;
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetUseInverseSquaredFalloff(true);
        Light->SetIntensity(Lamp.PeakCandela);
        Light->SetAttenuationRadius(Plan.range*100.f);
        Light->SetLightColor(Color(Source::MetalHalide),false);
        Light->SetCastShadows(false);
        Light->ComponentTags.AddUnique(BTag);
        if (Plan.forcedShadow) Light->ComponentTags.AddUnique(SouthernTag);
        Light->RegisterComponent();
    },[&](const Source::Arm& Arm)
    {
        const FVector A=Axes(Arm.lower)*100.,B=Axes(Arm.upper)*100.;
        WallArms.Add(Mesh(*Cube,(A+B)*.5,FQuat::Identity,(B-A)*.01,*Steel));
    });
    OculusPanel=Round(Axes(Source::DiffuserCentre)*100.,FQuat::Identity,Source::DiffuserDiameter,Source::DiffuserThickness);
    OculusPanel->ComponentTags.AddUnique(DiffuserTag);
    bReady&=Drive(*OculusPanel,Source::DiffuserEmission);
    if (!bReady)
    {
        Reset();
        Error=TEXT("SP6 Dome B missing native HDR emission drive.");
        return false;
    }
    return true;
}

bool FState::HandleKey(FKey Key,FrontRoomsStructuresSP6DryFixtures::FState& Dry,FrontRoomsStructuresSP6PoolFixtures::FState& Pool,
    FVector Eye,bool bCurrent,bool bForceCapture)
{
    if (Key!=EKeys::L || !bCurrent) return false;
    if (Lamps.Num()!=9 || !Dry.HasDomeAChannels() || !Pool.HasDomeAChannels()) return true;

    bEnabled=!bEnabled;
    Dry.SetDomeAEnabled(!bEnabled);
    Pool.SetDomeAEnabled(!bEnabled);
    for (const auto& Weak:Hardware)
        if (auto* Piece=Weak.Get()) Piece->SetVisibility(bEnabled);
    Clock={};
    Tick(0.f,Eye,bCurrent,bForceCapture);
    return true;
}

void FState::Tick(float DeltaSeconds,FVector Eye,bool bCurrent,bool bForceCapture)
{
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<0.f) return;
    const bool bRefresh=bCurrent!=bLastCurrent || bForceCapture!=bLastForce;
    bLastCurrent=bCurrent;
    bLastForce=bForceCapture;
    if (!Clock.BudgetDue(DeltaSeconds,bRefresh)) return;

    const bool bTraced=FrontRoomsTracedLight::IsLive();
    for (const auto& Lamp:Lamps)
    {
        auto* Light=Lamp.Light.Get();
        if (!Light) continue;
        const float Distance=FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced);
        const auto& Plan=Lamp.SourceLamp;
        const float Gain=bEnabled?Policy::Budget(Distance,bCurrent,false,Plan.view,bForceCapture,1.f):0.f;
        const bool bOn=Gain>.001f;
        if (Light->IsVisible()!=bOn) Light->SetVisibility(bOn);
        if (bOn && Light->Intensity!=Lamp.PeakCandela*Gain) Light->SetIntensity(Lamp.PeakCandela*Gain);
        const bool bShadow=bOn && (bTraced || Plan.forcedShadow || (Distance<9.f && Policy::MayShadow(Lamp.ShadowOrdinal,false)));
        if (Light->CastShadows!=bShadow) Light->SetCastShadows(bShadow);
    }
}

void FState::Reset()
{
    for (const auto& Weak:Parts)
        if (auto* Part=Weak.Get())
        {
            if (auto* Owner=Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    Lamps.Reset();
    Parts.Reset();
    Hardware.Reset();
    WallArms.Reset();
    OculusPanel.Reset();
    Clock={};
    bEnabled=false;
}
}
