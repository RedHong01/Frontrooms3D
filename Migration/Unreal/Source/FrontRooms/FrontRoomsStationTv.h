#pragma once

#include "Components/ActorComponent.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsStationTvInspection.h"
#include "FrontRoomsStationTv.generated.h"

class UFileMediaSource;
class UMaterialInterface;
class UMediaPlayer;
class UMediaTexture;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UPrimitiveComponent;

struct FFrontRoomsStationBeaconPath
{
    float Metres = 0.f;
    int32 ShutDoors = 0;
    FVector FirstPortal = FVector::ZeroVector;
};

UCLASS()
class FRONTROOMS_API UFrontRoomsStationTvComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsStationTvComponent();

    bool Configure(UStaticMeshComponent& Television);
    void SetStartLampsNorth(float Factor) { StartLampsNorth = FMath::Clamp(Factor, 0.f, 1.f); }
    void TakeKey();
    /** The set plays on without its sound, as once the visitor has used the terminal. */
    void Mute() { bMuted = true; }
    void SetBeaconPath(TOptional<FFrontRoomsStationBeaconPath> Path, bool bInsideStation, float InDuckDb);
    void SetArchitectureQuery(TFunction<bool(const UPrimitiveComponent&)> Query);
    void Shutdown();
    bool HasAuthoredTrack() const { return Track.Num() == 160; }
    bool HasDecodedPicture() const;
    bool CanWatch(const UCameraComponent& Camera, const APlayerController& Player, double FloorZ);
    bool OpenWatch(UCameraComponent& Camera, APlayerController& Player, double FloorZ);
    bool OpenWatchFromRay(UCameraComponent& Camera, APlayerController& Player, double FloorZ, FVector Start, FVector Direction);
    bool TryCloseWatch(bool bForced = false) { return Watch.TryClose(bForced); }
    bool IsWatching() const { return Watch.IsWatching(); }
    void AbortWatch() { Watch.Reset(); }
    bool IsWatchFraming() const { return Watch.IsFraming(); }
    void ResetWatchAim() { bWatchAim = false; }
    float GetShownAuthoredIntensity() const;
    FVector ScreenWorldPosition() const;

protected:
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> ScreenPlane;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> NativeMediaMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Picture;
    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> Lamp;
    UPROPERTY(Transient)
    TObjectPtr<UMediaPlayer> Media;
    UPROPERTY(Transient)
    TObjectPtr<UMediaTexture> MediaTexture;
    UPROPERTY(Transient)
    TObjectPtr<UFileMediaSource> Source;

    TWeakObjectPtr<UStaticMeshComponent> Cabinet;
    FFrontRoomsStationTvWatch Watch;
    bool bWatchAim = false;
    TArray<FVector4f> Track;
    FrontRoomsAudioBridge::FVoice Broadcast;
    FrontRoomsAudioBridge::FVoice Whine;
    float StartLampsNorth = 0.f;
    float TakenFor = 0.f;
    float Intensity = 0.f;
    float Audible = 0.f;
    float BeaconGain = 0.f;
    float BeaconCutoff = 22000.f;
    float DuckDb = 0.f;
    FVector BeaconEmitter = FVector::ZeroVector;
    TOptional<FFrontRoomsStationBeaconPath> RoomPath;
    TFunction<bool(const UPrimitiveComponent&)> IsArchitecture;
    bool bInStation = false;
    bool bFar = false;
    float StableSightFor = 0.f;
    float SightClock = 0.f;
    FLinearColor Colour = FLinearColor::White;
    double NextCaption = 0.;
    double LastOpenTry = -10.;
    double LastSync = -10.;
    bool bTaken = false;
    bool bMuted = false;
    bool bLightOff = false;
    bool bInSight = false;
    bool bSightCandidate = false;
    bool bMediaWasVisible = false;
    bool bAudioWasPaused = false;

    TOptional<FrontRoomsStationTvInspection::FView> FindWatch(const UCameraComponent& Camera,
        const APlayerController& Player, double FloorZ, FVector Start, FVector Direction, bool bSticky) const;
    void LoadTrack();
    void AdvanceLight(float Seconds, float LoopSeconds, bool bNear);
    void UpdateSound(FVector Eye, float Seconds, bool bWorldHeld);
    void UpdateMedia(FVector Eye, FVector Forward, double Now, bool bWorldHeld);
    void CreatePicture(UStaticMeshComponent& Television, FVector ScreenSocket);
    bool SeesScreen(FVector Eye, FVector At) const;
    TOptional<float> BroadcastTime() const;
};
