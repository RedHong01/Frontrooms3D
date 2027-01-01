#include "FrontRoomsStationTv.h"
#include "FrontRoomsCaptions.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStationTvLightMaterial.h"
#include "../../../UnrealCore/FrontRoomsStationBeacon.hpp"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "FileMediaSource.h"
#include "FrontRoomsProceduralLighting.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float LoopLength = 16.f;
    constexpr float TrackRate = 10.f;
    constexpr float KeyDecay = .12f;
    constexpr float KeyOff = .60f;
    constexpr double LampRange = 900.;
    constexpr double LampGate = 2400.;
    constexpr double PictureGate = 1800.;
    const FVector3f SetWhite(.86f, .91f, 1.f);

    FVector SourceTvSoundPosition(const UStaticMeshComponent& Set)
    {
        // FrontRoomsStationDress.SetUpTv places the sounding component on screenMount.
        constexpr double ScreenMountUp = .284 - .248 * (.31 / .19);
        constexpr double ScreenMountFront = .226 - (.194 + .004);
        return Set.GetComponentTransform().TransformPosition(FVector(100. * ScreenMountFront, 0., 100. * ScreenMountUp));
    }

    float Luma(FVector3f Linear) { return FVector3f::DotProduct(Linear, FVector3f(.2126f, .7152f, .0722f)); }

    template<class T>
    void DestroyPart(TObjectPtr<T>& Part, AActor& Owner)
    {
        if (!Part) return;
        Owner.RemoveInstanceComponent(Part);
        Part->DestroyComponent();
        Part = nullptr;
    }
}

UFrontRoomsStationTvComponent::UFrontRoomsStationTvComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CarriedMaterial(TEXT("/MediaPlate/M_MediaPlate_Opaque.M_MediaPlate_Opaque"));
    ScreenPlane = Plane.Object;
    NativeMediaMaterial = CarriedMaterial.Object;
}

bool UFrontRoomsStationTvComponent::Configure(UStaticMeshComponent& Television)
{
    AActor* Owner = GetOwner();
    if (!Owner || !Television.GetStaticMesh()) return false;
    Cabinet = &Television;
    LoadTrack();

    const UStaticMeshSocket* Socket = Television.GetStaticMesh()->FindSocket(TEXT("screen"));
    const FVector ScreenSocket = Socket ? Socket->RelativeLocation : FVector(24.5, 0., 28.4);
    Lamp = NewObject<USpotLightComponent>(Owner, NAME_None, RF_Transient);
    Owner->AddInstanceComponent(Lamp);
    Lamp->SetupAttachment(&Television);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetRelativeLocation(ScreenSocket + FVector::ForwardVector * 2.);
    Lamp->SetIntensityUnits(ELightUnits::Lumens);
    Lamp->SetInnerConeAngle(50.f);
    Lamp->SetOuterConeAngle(80.f);
    Lamp->SetAttenuationRadius(LampRange);
    Lamp->SetCastShadows(true);
    Lamp->SetLightingChannels(false, false, true);
    Lamp->SetVolumetricScatteringIntensity(0.f);
    Lamp->SetIntensity(0.f);
    Lamp->SetVisibility(false);
    Lamp->RegisterComponent();
    FrontRoomsStationTvLightMaterial::Bind(*Lamp);

    CreatePicture(Television, ScreenSocket);
    SetComponentTickEnabled(true);
    return true;
}

void UFrontRoomsStationTvComponent::CreatePicture(UStaticMeshComponent& Television, FVector ScreenSocket)
{
    if (!FApp::CanEverRender() || !ScreenPlane || !NativeMediaMaterial) return;
    // As in the original: the film in the player's language where there is one, the same shots at the same times.
    const FString Film = FPaths::ProjectContentDir() / TEXT("Movies/FrontRooms_Ad_01");
    FString Path = Film + TEXT("_") + FrontRoomsPhoneText::Language() + TEXT(".mp4");
    if (!FPaths::FileExists(Path)) Path = Film + TEXT(".mp4");
    if (!FPaths::FileExists(Path)) return;
    Source = NewObject<UFileMediaSource>(this, NAME_None, RF_Transient);
    Source->SetFilePath(Path);
    Media = NewObject<UMediaPlayer>(this, NAME_None, RF_Transient);
    Media->PlayOnOpen = false;
    Media->SetLooping(true);
    MediaTexture = NewObject<UMediaTexture>(this, NAME_None, RF_Transient);
    MediaTexture->AutoClear = true;
    MediaTexture->ClearColor = FLinearColor::Black;
    MediaTexture->NewStyleOutput = true;
    MediaTexture->SetMediaPlayer(Media);
    MediaTexture->UpdateResource();

    AActor* Owner = GetOwner();
    Picture = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
    Owner->AddInstanceComponent(Picture);
    Picture->SetupAttachment(&Television);
    Picture->SetStaticMesh(ScreenPlane);
    Picture->SetMobility(EComponentMobility::Movable);
    // The plane's U grows along its X and V along its Y: seen from the front, that is toward the viewer's right and down.
    const FQuat Basis = FRotationMatrix::MakeFromXY(FVector::LeftVector, FVector::DownVector).ToQuat();
    Picture->SetRelativeTransform(FTransform(Basis, ScreenSocket - FVector::ForwardVector * 1.9, FVector(.41, .31, 1.)));
    Picture->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Picture->SetCanEverAffectNavigation(false);
    Picture->SetCastShadow(false);
    auto* Material = UMaterialInstanceDynamic::Create(NativeMediaMaterial, Picture);
    Material->SetTextureParameterValue(TEXT("MediaTexture"), MediaTexture);
    Picture->SetMaterial(0, Material);
    Picture->SetVisibility(false);
    Picture->RegisterComponent();
}

void UFrontRoomsStationTvComponent::LoadTrack()
{
    FString Json;
    TSharedPtr<FJsonObject> Object;
    const TArray<TSharedPtr<FJsonValue>>* Samples = nullptr;
    const FString File = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/StationTvLightTrack.json");
    if (!FFileHelper::LoadFileToString(Json, *File) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object ||
        !Object->TryGetArrayField(TEXT("rgby"), Samples) || Samples->Num() != 640)
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms station TV: no usable authored light track; using set white."));
        return;
    }
    Track.Reserve(160);
    for (int32 I = 0; I < Samples->Num(); I += 4)
    {
        Track.Emplace((*Samples)[I]->AsNumber(), (*Samples)[I + 1]->AsNumber(),
            (*Samples)[I + 2]->AsNumber(), (*Samples)[I + 3]->AsNumber());
    }
}

void UFrontRoomsStationTvComponent::TakeKey()
{
    if (bTaken) return;
    bTaken = true;
    Watch.TryClose(true);
    if (Picture) Picture->SetVisibility(false);
    if (Media) Media->Close();
    const bool bWasSounding = Broadcast.IsSet() || Whine.IsSet();
    FrontRoomsAudioBridge::StopVoice(Broadcast, true);
    FrontRoomsAudioBridge::StopVoice(Whine, true);
    if (const auto* Set = Cabinet.Get(); bWasSounding && Set)
        FrontRoomsAudioBridge::EmitAt(GetWorld(), TEXT("event:/Screen/PowerOff"), SourceTvSoundPosition(*Set));
}

bool UFrontRoomsStationTvComponent::HasDecodedPicture() const
{
    return Picture && Picture->IsVisible() && MediaTexture && MediaTexture->GetWidth() > 2;
}

TOptional<FrontRoomsStationTvInspection::FView> UFrontRoomsStationTvComponent::FindWatch(
    const UCameraComponent& Camera, const APlayerController& Player, double FloorZ, FVector Start, FVector Direction, bool bSticky) const
{
    using namespace FrontRoomsStationTvInspection;
    UWorld* World = GetWorld();
    if (!World || World->IsPaused() || bTaken || !HasDecodedPicture() || Watch.IsFraming()) return {};

    const FVector Scale = Picture->GetComponentScale().GetAbs();
    const FFace Face{Picture->GetComponentLocation(),
        FRotationMatrix::MakeFromXZ(Picture->GetUpVector(), -Picture->GetRightVector()).ToQuat(),
        FVector2D(Scale.X * 100., Scale.Y * 100.)};
    const FTransform Eye = Camera.GetComponentTransform();
    const FVector ViewDirection = Direction.GetSafeNormal();
    const auto Distance = AimDistance(Face, Start, ViewDirection, bSticky);
    if (!Distance) return {};

    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsStationTvWatch), false, Player.GetPawn());
    Query.bFindInitialOverlaps = true;
    FHitResult Aim;
    const FVector AlongAim = Start + ViewDirection * (Distance.GetValue() + 2.);
    if (World->LineTraceSingleByChannel(Aim, Start, AlongAim, ECC_Visibility, Query) &&
        Distance.GetValue() > Aim.Distance + 2.) return {};

    int32 Width = 0;
    int32 Height = 0;
    Player.GetViewportSize(Width, Height);
    const double Aspect = Width > 0 && Height > 0 ? double(Width) / double(Height) : Camera.AspectRatio;
    return Solve(Face, Eye, FloorZ, Camera.FieldOfView, Aspect, Camera.AspectRatio, 6.,
        [&](FVector Start, FVector End, double Radius)
        {
            return World->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Visibility,
                FCollisionShape::MakeSphere(static_cast<float>(Radius)), Query);
        },
        [&](FVector At, double Radius)
        {
            return World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Visibility,
                FCollisionShape::MakeSphere(static_cast<float>(Radius)), Query);
        });
}

bool UFrontRoomsStationTvComponent::CanWatch(
    const UCameraComponent& Camera, const APlayerController& Player, double FloorZ)
{
    bWatchAim = FindWatch(Camera, Player, FloorZ, Camera.GetComponentLocation(), Camera.GetForwardVector(), bWatchAim).IsSet();
    return bWatchAim;
}

bool UFrontRoomsStationTvComponent::OpenWatch(UCameraComponent& Camera, APlayerController& Player, double FloorZ)
{
    const auto Pose = FindWatch(Camera, Player, FloorZ, Camera.GetComponentLocation(), Camera.GetForwardVector(), bWatchAim);
    bWatchAim = false;
    return Pose && Watch.Open(Camera, Player, Pose.GetValue());
}

bool UFrontRoomsStationTvComponent::OpenWatchFromRay(UCameraComponent& Camera, APlayerController& Player, double FloorZ,
    FVector Start, FVector Direction)
{
    const auto Pose = FindWatch(Camera, Player, FloorZ, Start, Direction, false);
    return Pose && Watch.Open(Camera, Player, Pose.GetValue());
}

float UFrontRoomsStationTvComponent::GetShownAuthoredIntensity() const
{
    return Lamp && Lamp->IsVisible() ? Intensity : 0.f;
}

FVector UFrontRoomsStationTvComponent::ScreenWorldPosition() const
{
    return Lamp ? Lamp->GetComponentLocation() : FVector::ZeroVector;
}

TOptional<float> UFrontRoomsStationTvComponent::BroadcastTime() const
{
    if (const auto Time = FrontRoomsAudioBridge::GetVoiceTimelineSeconds(Broadcast))
        return FMath::Fmod(Time.GetValue(), LoopLength);
    if (Media && Media->IsReady()) return static_cast<float>(Media->GetTime().GetTotalSeconds());
    return {};
}

void UFrontRoomsStationTvComponent::AdvanceLight(float Seconds, float LoopSeconds, bool bNear)
{
    if (!Lamp || bLightOff) return;
    FVector3f Target = SetWhite;
    float Luminance = .140f;
    if (!Track.IsEmpty())
    {
        const float Time = FMath::Fmod(FMath::Max(0.f, LoopSeconds), LoopLength);
        const FVector4f& Sample = Track[FMath::FloorToInt32(Time * TrackRate) % Track.Num()];
        Target = FVector3f(Sample.X, Sample.Y, Sample.Z);
        Luminance = Sample.W;
    }
    const float Power = FMath::Clamp(6.f * FMath::Sqrt(FMath::Max(0.f, Luminance) / .140f), 4.86f, 8.4f);
    const FVector3f Blend = FMath::Lerp(Target / FMath::Max(Luma(Target), .0001f), SetWhite / Luma(SetWhite), .60f);
    const FVector3f Color = Blend / FMath::Max(.0001f, FMath::Max3(Blend.X, Blend.Y, Blend.Z));
    // A title warm slot prepares lit geometry before the real opening can release its lamp group.
    const AActor* Owner = GetOwner();
    const bool bWarmSlot = Owner && Owner->ActorHasTag(TEXT("FrontRooms.TitleWarmLamps"));
    const float LampGateGain = bWarmSlot ? 1.f : StartLampsNorth;
    const float Goal = bTaken ? 0.f : Power * .71f / FMath::Max(Luma(Color), .001f) * LampGateGain;
    const float Tau = bTaken || !FrontRoomsProceduralLighting::GetReduceFlashing() ? KeyDecay : .50f;
    const float Alpha = 1.f - FMath::Exp(-Seconds / Tau);
    Intensity = FMath::Lerp(Intensity, Goal, Alpha);
    Colour = FMath::Lerp(Colour, FLinearColor(Color.X, Color.Y, Color.Z), Alpha);
    if (bTaken && (TakenFor += Seconds) >= KeyOff)
    {
        bLightOff = true;
        Intensity = 0.f;
    }
    Lamp->SetIntensity(FrontRoomsPhotometry::SpotLumens(Intensity, Lamp->OuterConeAngle));
    Lamp->SetLightColor(Colour);
    Lamp->SetVisibility(!bLightOff && (bWarmSlot || bNear) && Intensity > .001f);
}

bool UFrontRoomsStationTvComponent::SeesScreen(FVector Eye, FVector At) const
{
    if (!GetWorld()) return false;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsStationTvSight), false);
    if (const auto* Mesh = Cabinet.Get()) Query.AddIgnoredComponent(Mesh);
    for (int32 I = 0; I < 16; ++I)
    {
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, At, ECC_Visibility, Query)) return true;
        const UPrimitiveComponent* Primitive = Hit.GetComponent();
        if (!Primitive || !IsArchitecture || IsArchitecture(*Primitive)) return false;
        Query.AddIgnoredComponent(Primitive);
    }
    return false;
}

void UFrontRoomsStationTvComponent::SetBeaconPath(TOptional<FFrontRoomsStationBeaconPath> Path, bool bInsideStation, float InDuckDb)
{
    RoomPath = MoveTemp(Path);
    bInStation = bInsideStation;
    DuckDb = FMath::Min(0.f, InDuckDb);
}

void UFrontRoomsStationTvComponent::SetArchitectureQuery(TFunction<bool(const UPrimitiveComponent&)> Query)
{
    IsArchitecture = MoveTemp(Query);
}

void UFrontRoomsStationTvComponent::UpdateSound(FVector Eye, float Seconds, bool bWorldHeld)
{
    using namespace frontrooms::migration::stationBeacon;
    const auto* Set = Cabinet.Get();
    if (bTaken || !Set) return;
    if (StartLampsNorth <= 0.f)
    {
        FrontRoomsAudioBridge::StopVoice(Broadcast, true);
        FrontRoomsAudioBridge::StopVoice(Whine, true);
        return;
    }
    const FVector At = SourceTvSoundPosition(*Set);
    UWorld* World = GetWorld();
    if (bWorldHeld != bAudioWasPaused)
    {
        FrontRoomsAudioBridge::SetVoicePaused(Broadcast, bWorldHeld);
        FrontRoomsAudioBridge::SetVoicePaused(Whine, bWorldHeld);
        bAudioWasPaused = bWorldHeld;
    }
    if (bWorldHeld) return;

    const bool bStarting = !Broadcast.IsSet();
    if (bStarting)
    {
        bInSight = bSightCandidate = bInStation || SeesScreen(Eye, At);
        BeaconEmitter = At;
        bFar = false;
        SightClock = 0.f;
    }
    SightClock += Seconds;
    if (SightClock >= .10f)
    {
        const bool bSeen = bInStation || SeesScreen(Eye, At);
        if (bSeen == bInSight || bSeen != bSightCandidate) StableSightFor = 0.f;
        else StableSightFor += SightClock;
        bSightCandidate = bSeen;
        if (StableSightFor >= .25f) bInSight = bSightCandidate;
        SightClock = 0.f;
    }
    const bool bWantFar = !bInSight && RoomPath.IsSet();
    const float Level = !bMuted && (bInSight || bWantFar) ? 1.f : 0.f;
    constexpr bool bHandheld = PLATFORM_IOS || PLATFORM_ANDROID;
    const float TargetGain = bWantFar ? GainDb(RoomPath->Metres, RoomPath->ShutDoors, bHandheld) : 0.f;
    const float TargetCutoff = bWantFar ? CutoffHz(RoomPath->Metres, RoomPath->ShutDoors, bHandheld) : 22000.f;
    const FName GainParameter(TEXT("BeaconGain"));
    const FName CutoffParameter(TEXT("BeaconCutoff"));
    if (bStarting)
    {
        Audible = Level;
        BeaconGain = TargetGain;
        BeaconCutoff = TargetCutoff;
        const FrontRoomsAudioBridge::FParameter Params[] = {
            { GainParameter, BeaconGain }, { CutoffParameter, BeaconCutoff }
        };
        FrontRoomsAudioBridge::FPlayOptions Options;
        Options.Emitter = FrontRoomsAudioBridge::FEmitter{At};
        Options.Parameters = MakeArrayView(Params);
        Options.Volume = Audible;
        Broadcast = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Screen/TitleTV"), Options);
        if (Broadcast.IsSet())
        {
            Options.Parameters = {};
            Whine = FrontRoomsAudioBridge::StartVoice(World, TEXT("event:/Screen/Whine"), Options);
        }
    }
    if (!Broadcast.IsSet()) return;

    if (bWantFar != bFar)
    {
        bFar = bWantFar;
        FrontRoomsAudioBridge::SetVoiceDistances(Broadcast, bFar ? 95.f : -1.f, bFar ? 100.f : -1.f);
        if (bFar) BeaconEmitter = At;
    }
    const float ParameterBlend = 1.f - FMath::Exp(-Seconds / .20f);
    BeaconGain = FMath::Lerp(BeaconGain, TargetGain + DuckDb, ParameterBlend);
    BeaconCutoff = FMath::Exp(FMath::Lerp(FMath::Loge(BeaconCutoff), FMath::Loge(TargetCutoff), ParameterBlend));
    BeaconEmitter = bFar ? FMath::Lerp(BeaconEmitter, RoomPath->FirstPortal + FVector::UpVector * 140.,
        1.f - FMath::Exp(-Seconds / .13f)) : At;
    Audible = FMath::FInterpConstantTo(Audible, Level, Seconds, 2.5f);
    FrontRoomsAudioBridge::SetVoiceParameter(Broadcast, { GainParameter, FMath::Clamp(BeaconGain, -80.f, 0.f) });
    FrontRoomsAudioBridge::SetVoiceParameter(Broadcast, { CutoffParameter, BeaconCutoff });
    FrontRoomsAudioBridge::SetVoiceEmitter(Broadcast, { BeaconEmitter });
    FrontRoomsAudioBridge::SetVoiceEmitter(Whine, { At });
    FrontRoomsAudioBridge::SetVoiceVolume(Broadcast, Audible);
    FrontRoomsAudioBridge::SetVoiceVolume(Whine, Audible);
    const double Now = World->GetRealTimeSeconds();
    if (Audible > .5f && Now >= NextCaption)
    {
        const bool bNear = !bFar && FVector::DistSquared(Eye, At) <= 800. * 800.;
        if (bNear || (bFar && BeaconGain > -45.f))
        {
            NextCaption = Now + 20.;
            FrontRoomsCaptions::Post(World, bNear ? TEXT("[TV]") : TEXT("[TV, MUFFLED]"), bNear ? At : BeaconEmitter);
        }
    }
}

void UFrontRoomsStationTvComponent::UpdateMedia(FVector Eye, FVector Forward, double Now, bool bWorldHeld)
{
    if (!Media || !Picture || bTaken) return;
    const FVector Aimed = ScreenWorldPosition() - Eye;
    const bool bVisible = Aimed.SizeSquared() <= FMath::Square(PictureGate) &&
        FVector::DotProduct(Forward, Aimed.GetSafeNormal()) > 0.35 && SeesScreen(Eye, ScreenWorldPosition());
    if (!bVisible || bWorldHeld)
    {
        if (Media->IsPlaying()) Media->Pause();
        if (!bVisible) Picture->SetVisibility(false);
        bMediaWasVisible = false;
        return;
    }
    if (!Media->IsReady())
    {
        if (!Media->IsPreparing() && Now - LastOpenTry >= 2.)
        {
            LastOpenTry = Now;
            Media->OpenSource(Source);
        }
        return;
    }

    const float Current = static_cast<float>(Media->GetTime().GetTotalSeconds());
    const auto BroadcastSeconds = FrontRoomsAudioBridge::GetVoiceTimelineSeconds(Broadcast);
    if (BroadcastSeconds && (!bMediaWasVisible || Now - LastSync >= .50))
    {
        const float Time = FMath::Fmod(BroadcastSeconds.GetValue(), LoopLength);
        const float Drift = FMath::Abs(Current - Time);
        if (!bMediaWasVisible || FMath::Min(Drift, FMath::Abs(LoopLength - Drift)) > .25f)
            Media->Seek(FTimespan::FromSeconds(Time));
        LastSync = Now;
    }
    if (!bMediaWasVisible) Media->SetNativeVolume(0.f);
    bMediaWasVisible = true;
    if (!Media->IsPlaying()) Media->Play();
    Picture->SetVisibility(MediaTexture && MediaTexture->GetWidth() > 2);
}

void UFrontRoomsStationTvComponent::TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaSeconds, TickType, TickFunction);
    UWorld* World = GetWorld();
    if (!World || !Cabinet.IsValid()) return;
    if (Watch.IsFraming()) Watch.Tick(static_cast<float>(FApp::GetDeltaTime()));
    const APlayerController* Player = World->GetFirstPlayerController();
    const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
    const FVector Eye = Camera ? Camera->GetCameraLocation() : ScreenWorldPosition();
    const FVector Forward = Camera ? Camera->GetCameraRotation().Vector() : FVector::ForwardVector;
    const bool bWorldHeld = World->IsPaused();
    const float Dt = FMath::Max(0.f, DeltaSeconds);
    if (Camera)
    {
        const bool bScreenHeld = UFrontRoomsEnvironmentAudioSubsystem::ShouldHoldScreens(*World);
        const float ScreenDt = bWorldHeld ? static_cast<float>(FApp::GetDeltaTime()) : Dt;
        UpdateSound(Eye, bScreenHeld ? 0.f : ScreenDt, bScreenHeld);
        UpdateMedia(Eye, Forward, World->GetRealTimeSeconds(), bScreenHeld);
    }
    if (!bWorldHeld)
        AdvanceLight(Dt, BroadcastTime().Get(static_cast<float>(World->GetTimeSeconds())),
            !Camera || FVector::DistSquared(Eye, ScreenWorldPosition()) <= FMath::Square(LampGate));
}

void UFrontRoomsStationTvComponent::Shutdown()
{
    Watch.Reset();
    SetComponentTickEnabled(false);
    FrontRoomsAudioBridge::StopVoice(Broadcast, true);
    FrontRoomsAudioBridge::StopVoice(Whine, true);
    if (Media) Media->Close();
    if (AActor* Owner = GetOwner())
    {
        DestroyPart(Picture, *Owner);
        DestroyPart(Lamp, *Owner);
    }
    Media = nullptr;
    MediaTexture = nullptr;
    Source = nullptr;
    Cabinet.Reset();
}

void UFrontRoomsStationTvComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Shutdown();
    Super::EndPlay(Reason);
}
