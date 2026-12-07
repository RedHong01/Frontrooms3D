#include "FrontRoomsRunPost.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

void UFrontRoomsRunPostComponent::OnRegister()
{
    Super::OnRegister();
    if (auto* World = GetWorld()) World->AddPostProcessVolume(this);
}

void UFrontRoomsRunPostComponent::OnUnregister()
{
    if (auto* World = GetWorld()) World->RemovePostProcessVolume(this);
    Super::OnUnregister();
}

FPostProcessVolumeProperties UFrontRoomsRunPostComponent::GetProperties() const
{
    FPostProcessVolumeProperties Properties{};
    Properties.bIsEnabled = IsVisible();
    Properties.bIsUnbound = false;
    Properties.BlendRadius = BlendRadius;
    Properties.BlendWeight = 1.f;
    Properties.Priority = 2.f;
    Properties.Settings = &Settings;
    const FVector Diameter = 2. * BoxExtent * GetComponentScale().GetAbs();
    Properties.Size = Diameter.X * Diameter.Y * Diameter.Z;
    return Properties;
}

bool UFrontRoomsRunPostComponent::EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint)
{
    const FTransform& ToWorld = GetComponentTransform();
    const FVector Local = ToWorld.InverseTransformPosition(Point);
    const FVector Outside = (Local.GetAbs() - BoxExtent).ComponentMax(FVector::ZeroVector) * ToWorld.GetScale3D().GetAbs();
    const double DistanceSquared = Outside.SizeSquared();
    // The URP volume blends by squared distance. UE multiplies the supplied
    // distance by 1/radius, yielding the same weight for this bounded volume.
    if (OutDistanceToPoint)
        *OutDistanceToPoint = BlendRadius > 0.f ? float(DistanceSquared / BlendRadius) : float(FMath::Sqrt(DistanceSquared));
    return DistanceSquared <= FMath::Square(FMath::Max(0.f, SphereRadius));
}

namespace FrontRoomsRunPost
{
    namespace
    {
        void ApplyRunGrade(FPostProcessSettings& Settings)
        {
            // FrontRoomsPost_Run_B. Use the native colour grade, lens and
            // exposure controls for the supplied Unity look parameters.
            Settings.bOverride_WhiteTemp = true;
            // Convert the source daylight chromaticity (x=.32194077, y=.33793736)
            // to its correlated colour temperature for UE's white-balance control.
            Settings.WhiteTemp = 5990.f;
            Settings.bOverride_WhiteTint = true;
            Settings.WhiteTint = 0.f;
            Settings.bOverride_AutoExposureBias = true;
            Settings.AutoExposureBias = -.1f;
            Settings.bOverride_ColorSaturation = true;
            Settings.ColorSaturation = FVector4(1., 1., 1., .9);
            Settings.bOverride_ColorContrast = true;
            Settings.ColorContrast = FVector4(1., 1., 1., 1.12);
            Settings.bOverride_ColorGainShadows = true;
            Settings.ColorGainShadows = FVector4(.97, 1., .94, 1.);
            Settings.bOverride_ColorGainHighlights = true;
            Settings.ColorGainHighlights = FVector4(1., .99, .93, 1.);
            Settings.bOverride_ColorCorrectionShadowsMax = true;
            Settings.ColorCorrectionShadowsMax = .3f;
            Settings.bOverride_ColorCorrectionHighlightsMin = true;
            Settings.ColorCorrectionHighlightsMin = .55f;
            Settings.bOverride_ColorCorrectionHighlightsMax = true;
            Settings.ColorCorrectionHighlightsMax = 1.f;
            Settings.bOverride_BloomIntensity = true;
            Settings.BloomIntensity = .6f;
            Settings.bOverride_BloomThreshold = true;
            Settings.BloomThreshold = 1.f;
            Settings.bOverride_VignetteIntensity = true;
            Settings.VignetteIntensity = .32f;
            Settings.bOverride_FilmGrainIntensity = true;
            Settings.FilmGrainIntensity = .22f;
            Settings.bOverride_SceneFringeIntensity = true;
            Settings.SceneFringeIntensity = .3f;
        }
    }

    FVolumes Attach(AActor& Owner, USceneComponent& Parent, const FTransform& RoomPose,
        float Length, float EntranceHalfWidth)
    {
        // BuildPost in FrontRoomsRunRig uses the fixed full corridor length.
        // The boxes are centred on the corridor and each of its openings.
        constexpr double HalfHeight = 145., WallHalf = 8., HalfMouthDepth = 19., GoalHalfWidth = 50.;
        constexpr double MouthInset = HalfMouthDepth - WallHalf;
        FVolumes Volumes;
        const auto MakeVolume = [&](const TCHAR* Name, FVector Centre, FVector Extent, float Blend)
        {
            auto* Volume = NewObject<UFrontRoomsRunPostComponent>(&Owner, MakeUniqueObjectName(
                &Owner, UFrontRoomsRunPostComponent::StaticClass(), FName(Name)), RF_Transient);
            Owner.AddInstanceComponent(Volume);
            Volume->SetMobility(EComponentMobility::Movable);
            Volume->SetupAttachment(&Parent);
            Volume->SetRelativeTransform(FTransform(RoomPose.GetRotation(), RoomPose.TransformPosition(Centre)));
            Volume->Initialize(Extent, Blend);
            ApplyRunGrade(Volume->Settings);
            Volume->RegisterComponent();
            Volumes.Add(Volume);
        };

        const double HalfLength = Length * .5;
        MakeVolume(TEXT("RunBPostBody"), {HalfLength, 0., HalfHeight}, {HalfLength, 150., HalfHeight}, 30.f);
        MakeVolume(TEXT("RunBPostEntrance"), {MouthInset, 0., HalfHeight},
            {HalfMouthDepth, EntranceHalfWidth, HalfHeight}, 100.f);
        MakeVolume(TEXT("RunBPostGoal"), {Length - MouthInset, 0., HalfHeight},
            {HalfMouthDepth, GoalHalfWidth, HalfHeight}, 100.f);
        return Volumes;
    }

    void Remove(FVolumes& Volumes)
    {
        for (auto& Entry : Volumes)
            if (auto* Volume = Entry.Get())
            {
                if (auto* Owner = Volume->GetOwner()) Owner->RemoveInstanceComponent(Volume);
                Volume->DestroyComponent();
            }
        Volumes.Reset();
    }
}
