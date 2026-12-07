#include "FrontRoomsRunLookBackGrit.h"

#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "RHIGlobals.h"
#include "TextureResource.h"

namespace Source = frontrooms::migration::run_recede::grit;
namespace Native = FrontRoomsRunGrit;

namespace
{
    FVector3f SourceAxes(FVector V)
    {
        return FVector3f(V.Y,V.Z,V.X);
    }

    void FillAmbient(TStaticArray<FVector3f,9>& Array,Source::Bounce Bounce)
    {
        const Source::SH Values=Source::Ambient(Bounce);
        for (int32 I=0; I<Array.Num(); ++I)
        {
            const auto& C=Values[I];
            Array[I]=FVector3f(C[0],C[1],C[2]);
        }
    }

    void AppendFixture(Native::FFrame& Frame,const ULocalLightComponent* Light,bool bEmergency)
    {
        if (!Light || !Light->GetVisibleFlag() || Light->Intensity<=0.f || Light->AttenuationRadius<=0.f ||
            Frame.Lights.Num()>=Native::MaxSceneLights) return;
        const auto& Corridor=Frame.WorldFromCorridor;
        const float Range=Light->AttenuationRadius*.01f;
        const FVector3f Position=SourceAxes(Corridor.InverseTransformPositionNoScale(Light->GetComponentLocation())*.01);
        const auto* Spot=Cast<USpotLightComponent>(Light);
        float Scale=0.f;
        float Offset=1.f;
        FVector3f Forward=FVector3f::ZeroVector;
        if (Spot)
        {
            Forward=SourceAxes(Corridor.InverseTransformVectorNoScale(Spot->GetForwardVector()));
            const float Outer=FMath::Cos(FMath::DegreesToRadians(Spot->OuterConeAngle));
            const float Inner=FMath::Cos(FMath::DegreesToRadians(Spot->InnerConeAngle));
            Scale=1.f/FMath::Max(.001f,Inner-Outer);
            Offset=-Outer*Scale;
        }

        // Reverse the exact native calibration used by the Study fixtures. The source shader's
        // URP VisibleLight finalColor uses its original linear RGB multiplied by Unity intensity.
        static const float CdPerSource=350.f*ULocalLightComponent::GetUnitsConversionFactor(
            ELightUnits::Lumens,ELightUnits::Candelas,FMath::Cos(FMath::DegreesToRadians(81.f)));
        const float Power=Light->Intensity/(bEmergency ? CdPerSource : 350.f);
        const FLinearColor Hue=Light->GetLightColor()*Power;
        Frame.Lights.Add({Position,1.f/(Range*Range),Forward,Scale,FVector3f(Hue.R,Hue.G,Hue.B),Offset});
    }
}

FFrontRoomsRunLookBackGrit::FFrontRoomsRunLookBackGrit() = default;
FFrontRoomsRunLookBackGrit::~FFrontRoomsRunLookBackGrit() = default;

bool FFrontRoomsRunLookBackGrit::Start(UWorld& World)
{
#if PLATFORM_WINDOWS
    if (GUsingNullRHI || !World.Scene || World.GetFeatureLevel()<ERHIFeatureLevel::SM6) return false;
    Atlas.Reset(LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Textures/Door_Grain_D.Door_Grain_D")));
#if WITH_EDITOR
    // A newly loaded editor texture can still report the compiling placeholder's size.
    if (Atlas.IsValid() && Atlas->IsDefaultTexture()) Atlas->BlockOnAnyAsyncBuild();
#endif
    if (!Atlas.IsValid() || Atlas->SRGB || Atlas->GetSizeX()!=128 || Atlas->GetSizeY()!=16)
    {
        UE_LOG(LogTemp, Warning, TEXT("Run Look Back grit: Door_Grain_D loaded=%d sRGB=%d logical=%d x %d."),
            Atlas.IsValid(), Atlas.IsValid() && Atlas->SRGB,
            Atlas.IsValid() ? Atlas->GetSizeX() : 0, Atlas.IsValid() ? Atlas->GetSizeY() : 0);
        return false;
    }
    Atlas->SetForceMipLevelsToBeResident(1.f);
    Atlas->WaitForStreaming();
    View.Start(*World.Scene);
    return true;
#else
    return false;
#endif
}

void FFrontRoomsRunLookBackGrit::Stop()
{
    View.Stop();
    Atlas.Reset();
}

void FFrontRoomsRunLookBackGrit::Emit(float Clock,float Line,std::span<const Source::Span> Spans,float Bed,float Height)
{
    if (!Atlas.IsValid()) return;
    Emitter.SetClock(Clock);
    Source::Frame At;
    At.origin.z=Line;
    for (const auto& Write : Emitter.Emit(At,Spans,Bed,Height,Clock))
    {
        if (Write.grains.empty()) continue;
        Native::FUpload& Upload=Uploads.AddDefaulted_GetRef();
        Upload.Destination=Write.destination;
        Upload.Grains.Reserve(static_cast<int32>(Write.grains.size()));
        for (const Source::Grain& Grain : Write.grains)
            Upload.Grains.Add({FVector3f(Grain.p0.x,Grain.p0.y,Grain.p0.z),Grain.t0,
                FVector3f(Grain.v0.x,Grain.v0.y,Grain.v0.z),Grain.packed});
    }
}

void FFrontRoomsRunLookBackGrit::Bed(float Clock,float Line,float CenterX,float CenterY,float Width,float Height)
{
    const Source::Span Course{CenterX-Width*.5f,CenterX+Width*.5f};
    Emit(Clock,Line,std::span(&Course,1),CenterY-Height*.5f,Height);
}

void FFrontRoomsRunLookBackGrit::Sill(float Clock,float Line)
{
    Emit(Clock,Line,Source::SillSpans,Source::SillBed,.02f);
}

void FFrontRoomsRunLookBackGrit::ResetClock(float Clock)
{
    Emitter.SetClock(Clock);
    Native::FFrame Empty;
    Empty.Clock=Clock;
    Empty.Writes=MoveTemp(Uploads);
    View.Publish(MoveTemp(Empty));
}

void FFrontRoomsRunLookBackGrit::Submit(float Clock,float HeadLine,const FTransform& Corridor,
    Source::Alarm Alarm,float LightClock,TConstArrayView<const ULocalLightComponent*> Emergency,
    TConstArrayView<const ULocalLightComponent*> Wrap)
{
    if (!Atlas.IsValid()) return;
    Emitter.SetClock(Clock);
    const double Now=FPlatformTime::Seconds();
    if (Now>=NextResidencyRefresh)
    {
        Atlas->SetForceMipLevelsToBeResident(1.f);
    Atlas->WaitForStreaming();
        NextResidencyRefresh=Now+.5;
    }

    Native::FFrame Frame;
    Frame.Atlas=Atlas->TextureReference.TextureReferenceRHI;
    Frame.Writes=MoveTemp(Uploads);
    Frame.WorldFromCorridor=Corridor;
    Frame.HeadLine=HeadLine;
    Frame.Count=Emitter.Alive();
    Frame.FloorMetres=Emitter.Floor();
    Frame.Clock=Clock;
    if (Frame.Count>0)
    {
        FillAmbient(Frame.CorridorAmbient,Source::CorridorBounce(Alarm,LightClock));
        FillAmbient(Frame.HallAmbient,Source::Bounce::Armed);
        Frame.FogLinearColor=FVector3f(Source::SRGBToLinear(.16f),Source::SRGBToLinear(.15f),Source::SRGBToLinear(.11f));
        Frame.FogDepthProjection=FVector2f(Source::NearMetres,Source::FarMetres/(Source::FarMetres-Source::NearMetres));
        Frame.FogExp2Scale=Source::FogExp2Scale;
        Frame.SourceFarMetres=Source::FarMetres;
        for (const auto* Light : Emergency) AppendFixture(Frame,Light,true);
        for (const auto* Light : Wrap) AppendFixture(Frame,Light,false);
    }
    View.Publish(MoveTemp(Frame));
}
