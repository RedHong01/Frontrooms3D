#include "FrontRoomsGrade.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    using FrontRoomsGrade::EZone;
    using FrontRoomsGrade::FLook;

    // The source tone maps with URP's ACES fit. The Filmic curve follows it within a quarter of a code value
    // with the film stock below, once the scene is scaled by ToneScale. On an HDR display the engine extends
    // the same picture through its ACES 2 transform (r.HDR.Aces.Version 2; version 1 would show magenta).
    constexpr float ToneScale = .699f;
    constexpr float FilmSlope = .84f, FilmToe = .553f, FilmShoulder = .419f, FilmWhiteClip = .001f;

    // One profile in the source's own numbers, inherited values filled in.
    struct FProfile
    {
        float Exposure, Contrast, Saturation;
        FVector2f White;                          // Unreal's temperature and tint for the source's white balance
        FVector3f Filter, Lift;
        float LiftOffset;
        FVector3f Shadows, Highlights;
        float BloomThreshold, BloomIntensity;
        FVector3f BloomTint;
        float Vignette;                           // cosine-fourth intensity nearest to the source's ellipse
        FVector3f VignetteTint;
        float Grain, Aberration;
    };

    const FVector3f One = FVector3f::OneVector;
    const FProfile Profiles[] = {
        /* Level0    */ {.15f, -6.f, -8.f, {7033.f, -.0585f}, One, {1.f, .99f, .94f}, .035f, {.97f, 1.f, .94f}, {1.f, .99f, .93f},
            1.05f, .55f, {1.f, .93f, .78f}, .444f, {.05f, .045f, .03f}, .22f, .06f},
        /* Office    */ {0.f, 4.f, -22.f, {6637.f, -.117f}, {.95f, .99f, .97f}, {.98f, 1.f, .98f}, .02f, {.95f, 1.f, 1.f}, {1.f, 1.f, .97f},
            1.05f, .55f, {1.f, .93f, .78f}, .444f, {.05f, .045f, .03f}, .18f, .03f},
        /* PoolClub  */ {.25f, -5.f, -6.f, {6329.f, -.0254f}, One, One, .035f, {.98f, 1.f, 1.f}, One,
            1.05f, .55f, {.98f, 1.f, 1.f}, .444f, {.04f, .045f, .048f}, .22f, .06f},
        /* PoolHall  */ {.45f, -4.f, 0.f, {5836.f, -.0172f}, One, {.99f, 1.f, 1.f}, .03f, {.98f, 1.f, 1.f}, One,
            1.05f, .55f, {.96f, 1.f, 1.f}, .444f, {.035f, .045f, .05f}, .22f, .06f},
        /* PoolLevel */ {.55f, -6.f, -2.f, {6066.f, -.0092f}, One, {.99f, 1.f, 1.f}, .03f, {.98f, 1.f, 1.f}, One,
            1.05f, .55f, {.95f, 1.f, 1.f}, .444f, {.035f, .05f, .055f}, .22f, .06f},
        /* PoolDark  */ {.4f, -4.f, 4.f, {3261.f, .019f}, One, One, .025f, One, One,
            1.05f, .55f, {1.f, .93f, .78f}, .444f, {.01f, .02f, .022f}, .22f, .06f},
        /* Run       */ {-.1f, 12.f, -10.f, {5985.f, 0.f}, One, One, 0.f, {.97f, 1.f, .94f}, {1.f, .99f, .93f},
            1.f, .6f, One, .368f, FVector3f::ZeroVector, .22f, .06f},
        /* DisplayPool     */ {.6f, -4.f, 2.f, {5989.f, -.0172f}, One, {1.f, .99f, .94f}, .035f, {.97f, 1.f, .94f}, {1.f, .99f, .93f},
            1.05f, .55f, {1.f, .93f, .78f}, .444f, {.05f, .045f, .03f}, .22f, .06f},
        /* DisplayPoolDark */ {.6f, -4.f, 6.f, {5306.f, -.0171f}, One, {1.f, .99f, .94f}, .035f, {.97f, 1.f, .94f}, {1.f, .99f, .93f},
            1.05f, .55f, {1.f, .93f, .78f}, .444f, {.05f, .045f, .03f}, .22f, .06f},
    };
    static_assert(UE_ARRAY_COUNT(Profiles) == int32(EZone::Count));

    FVector3f Linear(FVector3f Code)
    {
        const auto Channel = [](float V) { return V <= .04045f ? V / 12.92f : FMath::Pow((V + .055f) / 1.055f, 2.4f); };
        return {Channel(Code.X), Channel(Code.Y), Channel(Code.Z)};
    }

    float Luma(FVector3f Color) { return Color.Dot(FVector3f(.2126f, .7152f, .0722f)); }

    FLook Convert(const FProfile& Source)
    {
        const FVector3f Lift = Linear(Source.Lift) * .15f;
        const FVector3f Bloom = Linear(Source.BloomTint);
        FLook Look;
        Look.Exposure = Source.Exposure;
        Look.WhiteTemp = Source.White.X;
        Look.WhiteTint = Source.White.Y;
        Look.Saturation = 1.f + Source.Saturation * .01f;
        Look.Contrast = 1.f + Source.Contrast * .01f;
        Look.Gain = Linear(Source.Filter) * ToneScale;
        Look.Offset = (Lift + FVector3f(Source.LiftOffset - Luma(Lift))) * ToneScale;
        Look.Shadows = Linear(Source.Shadows);
        Look.Highlights = Linear(Source.Highlights);
        // The source thresholds the scene before its exposure and keeps what lies above; Unreal thresholds after it and
        // opens over two units. These factors give both the same bloom for a lens between one and three.
        Look.BloomThreshold = .8f * FMath::Pow(Source.BloomThreshold, 2.2f) * FMath::Exp2(Source.Exposure);
        Look.BloomIntensity = .72f * Source.BloomIntensity;
        Look.BloomTint = Bloom / Luma(Bloom);
        Look.Vignette = Source.Vignette;
        Look.VignetteTint = Source.VignetteTint;
        Look.Grain = Source.Grain;
        Look.Fringe = Source.Aberration * 5.f;
        return Look;
    }
}

const FrontRoomsGrade::FLook& FrontRoomsGrade::Look(EZone Zone)
{
    static const TArray<FLook> Looks = []
    {
        TArray<FLook> Built;
        for (const FProfile& Profile : Profiles) Built.Add(Convert(Profile));
        // These zones have a painted ambient and haze. Screen traces would take both from the picture for real light,
        // and a room would brighten and dim as its walls enter and leave the view.
        for (const EZone Zone : {EZone::Level0, EZone::Office, EZone::Run}) Built[int32(Zone)].bScreenBounce = false;
        return Built;
    }();
    return Looks[int32(Zone)];
}

FrontRoomsGrade::FLook FrontRoomsGrade::Mix(const FLook& From, const FLook& To, float Weight)
{
    FLook Out;
#define MIX(Field) Out.Field = FMath::Lerp(From.Field, To.Field, Weight)
    MIX(Exposure); MIX(WhiteTemp); MIX(WhiteTint); MIX(Saturation); MIX(Contrast);
    MIX(Gain); MIX(Offset); MIX(Shadows); MIX(Highlights);
    MIX(BloomThreshold); MIX(BloomIntensity); MIX(BloomTint);
    MIX(Vignette); MIX(VignetteTint); MIX(Grain); MIX(Fringe);
#undef MIX
    Out.bScreenBounce = Weight < .5f ? From.bScreenBounce : To.bScreenBounce;
    return Out;
}

void FrontRoomsGrade::Write(FPostProcessSettings& Settings, const FLook& Look)
{
    const auto Four = [](FVector3f Color, double W) { return FVector4(Color.X, Color.Y, Color.Z, W); };
#define SET(Field, ...) Settings.bOverride_##Field = true; Settings.Field = __VA_ARGS__
    // The source has no eye adaptation and no motion blur: every light and emission is authored against a fixed exposure.
    SET(AutoExposureMethod, AEM_Manual);
    SET(AutoExposureApplyPhysicalCameraExposure, false);
    SET(AutoExposureBias, Look.Exposure);
    SET(MotionBlurAmount, 0.f);
    SET(LumenFinalGatherScreenTraces, Look.bScreenBounce);

    SET(TonemappingMethod, ETonemappingMethod::Filmic);
    SET(FilmSlope, ::FilmSlope);
    SET(FilmToe, ::FilmToe);
    SET(FilmShoulder, ::FilmShoulder);
    SET(FilmBlackClip, 0.f);
    SET(FilmWhiteClip, ::FilmWhiteClip);
    SET(BlueCorrection, 0.f);
    SET(ExpandGamut, 0.f);

    SET(WhiteTemp, Look.WhiteTemp);
    SET(WhiteTint, Look.WhiteTint);
    SET(ColorSaturation, FVector4(1., 1., 1., Look.Saturation));
    SET(ColorContrast, FVector4(1., 1., 1., Look.Contrast));
    SET(ColorGain, Four(Look.Gain, 1.));
    SET(ColorOffset, Four(Look.Offset, 0.));
    SET(ColorGainShadows, Four(Look.Shadows, 1.));
    SET(ColorGainHighlights, Four(Look.Highlights, 1.));
    SET(ColorCorrectionShadowsMax, .3f);
    SET(ColorCorrectionHighlightsMin, .55f);
    SET(ColorCorrectionHighlightsMax, 1.f);

    // URP blends a chain of six half-resolution levels (scatter 0.72, so each passes 0.698 on). Unreal averages six Gaussians;
    // these have the levels' weights and widths.
    constexpr float Scatter = .698f;
    const FLinearColor Bloom = FLinearColor(Look.BloomTint) * 6.f;
    float Pass = 1.f;
#define STAGE(Index, Share, Percent) SET(Bloom##Index##Tint, Bloom * (Pass * (Share))); SET(Bloom##Index##Size, Percent); Pass *= Scatter
    STAGE(1, 1.f - Scatter, .1f);
    STAGE(2, 1.f - Scatter, 1.02f);
    STAGE(3, 1.f - Scatter, 2.27f);
    STAGE(4, 1.f - Scatter, 4.65f);
    STAGE(5, 1.f - Scatter, 9.4f);
    STAGE(6, 1.f, 18.8f);
#undef STAGE
    SET(BloomSizeScale, 4.f);
    SET(BloomThreshold, Look.BloomThreshold);
    SET(BloomIntensity, Look.BloomIntensity);

    SET(VignetteIntensity, Look.Vignette);
    SET(VignetteColor, FLinearColor(Look.VignetteTint));
    SET(FilmGrainIntensity, Look.Grain);
    SET(SceneFringeIntensity, Look.Fringe);
#undef SET
}

UFrontRoomsGradeVolume* UFrontRoomsGradeVolume::Attach(AActor& Owner, USceneComponent& Parent, FName Name, FrontRoomsGrade::EZone Zone,
    const FTransform& Pose, FVector HalfSize, float BlendDistance, float Priority)
{
    auto* Volume = NewObject<UFrontRoomsGradeVolume>(&Owner, MakeUniqueObjectName(&Owner, StaticClass(), Name), RF_Transient);
    Owner.AddInstanceComponent(Volume);
    Volume->SetMobility(EComponentMobility::Movable);
    Volume->SetupAttachment(&Parent);
    Volume->SetRelativeTransform(Pose);
    Volume->BoxExtent = HalfSize;
    Volume->BlendRadius = BlendDistance;
    Volume->VolumePriority = Priority;
    Volume->SetLook(Zone);
    Volume->RegisterComponent();
    return Volume;
}

void UFrontRoomsGradeVolume::Remove(UFrontRoomsGradeVolume* Volume)
{
    if (!IsValid(Volume)) return;
    if (auto* Owner = Volume->GetOwner()) Owner->RemoveInstanceComponent(Volume);
    Volume->DestroyComponent();
}

void UFrontRoomsGradeVolume::OnRegister()
{
    Super::OnRegister();
    if (auto* World = GetWorld()) World->AddPostProcessVolume(this);
}

void UFrontRoomsGradeVolume::OnUnregister()
{
    if (auto* World = GetWorld()) World->RemovePostProcessVolume(this);
    Super::OnUnregister();
}

FPostProcessVolumeProperties UFrontRoomsGradeVolume::GetProperties() const
{
    FPostProcessVolumeProperties Properties{};
    Properties.bIsEnabled = IsVisible();
    Properties.bIsUnbound = BoxExtent.IsZero();
    Properties.BlendRadius = BlendRadius;
    Properties.BlendWeight = 1.f;
    Properties.Priority = VolumePriority;
    Properties.Settings = &Settings;
    const FVector Diameter = 2. * BoxExtent * GetComponentScale().GetAbs();
    Properties.Size = Diameter.X * Diameter.Y * Diameter.Z;
    return Properties;
}

bool UFrontRoomsGradeVolume::EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint)
{
    const FTransform& ToWorld = GetComponentTransform();
    const FVector Local = ToWorld.InverseTransformPosition(Point);
    const FVector Outside = (Local.GetAbs() - BoxExtent).ComponentMax(FVector::ZeroVector) * ToWorld.GetScale3D().GetAbs();
    const double DistanceSquared = Outside.SizeSquared();
    // URP blends by squared distance. The engine multiplies the supplied distance by 1/radius, which gives the same weight.
    if (OutDistanceToPoint)
        *OutDistanceToPoint = BlendRadius > 0.f ? float(DistanceSquared / BlendRadius) : float(FMath::Sqrt(DistanceSquared));
    return DistanceSquared <= FMath::Square(FMath::Max(0.f, SphereRadius));
}
