#pragma once

#include "FrontRoomsAudioBridge.h"
#include "Subsystems/WorldSubsystem.h"
#include "FrontRoomsEnvironmentAudio.generated.h"

class AActor;

struct FFrontRoomsFixtureAudioSample
{
    FIntVector Key = FIntVector::ZeroValue;
    FVector Position = FVector::ZeroVector;
    float Level = 0.0f;
};

/** Shares the same local listener and room tone through the title handoff. */
UCLASS()
class FRONTROOMS_API UFrontRoomsEnvironmentAudioSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static void Submit(AActor& Source, TConstArrayView<FFrontRoomsFixtureAudioSample> Fixtures);
    static void Keep(AActor& Source);   // as it was submitted last
    static void Forget(AActor& Source);
    static bool SetPauseMenuMix(UWorld* World, bool bPaused);
    static bool SetReadingMix(UWorld* World, bool bReading, bool bHoldScreens);
    static bool ShouldHoldScreens(const UWorld& World);
    static void ObserveTitleDoor(AActor& Source, int32 Room, float Progress, float Swing,
        float DeltaSeconds, const FTransform& DoorFrame);
    static void UpdateWindowHold(AActor& User, AActor& Window, bool bGlass, FVector Position, float Progress);
    static void StopWindowHold(AActor& User, bool bImmediate = false);
    static TOptional<FVector> StopSoundsAtWindow(const AActor& Window);

    void SetSuppressed(bool bSuppress);
    void SetWarningGroan(bool bWarning) { bWarningGroan = bWarning; }
    bool IsWarningGroanActive() const { return bWarningGroan; }

    void Tick(float DeltaSeconds) override;
    TStatId GetStatId() const override;
    void Deinitialize() override;
    void OnWorldEndPlay(UWorld& World) override;

protected:
    bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    static constexpr int32 FixtureVoices = 4;

    struct FFixtureHistory
    {
        float Previous = -1.0f;
        double AllowedAt = 0.0;
        double SeenAt = 0.0;
    };

    struct FTitleDoor
    {
        float PreviousAngle = 0.0f;
        float StillSeconds = 0.0f;
        bool bMoving = false;
        double SeenAt = 0.0;
    };

    struct FSource
    {
        TArray<FFrontRoomsFixtureAudioSample> Fixtures;
        TMap<FIntVector, FFixtureHistory> History;
        TMap<int32, FTitleDoor> TitleDoors;
        double SubmittedAt = 0.0;
    };

    struct FVoiceSlot
    {
        FrontRoomsAudioBridge::FVoice Voice;
        double StartAt = -1.0;
    };

    struct FWindowVoice
    {
        TWeakObjectPtr<AActor> Window;
        FrontRoomsAudioBridge::FVoice Voice;
        FVector Position = FVector::ZeroVector;
        bool bGlass = false;
    };

    TMap<TWeakObjectPtr<AActor>, FSource> Sources;
    TMap<TWeakObjectPtr<AActor>, FWindowVoice> Windows;
    FVoiceSlot Slots[FixtureVoices];
    FrontRoomsAudioBridge::FVoice HumBed;
    FrontRoomsAudioBridge::FVoice AirBed;
    double NextToneCheck = 0.0;
    double NextFixtureCheck = 0.0;
    bool bLastListenerValid = false;
    bool bSuppressed = false;
    bool bWarningGroan = false;
    bool bPauseMenu = false;
    bool bReadingMix = false;
    bool bReadingHoldsScreens = false;
    float Groan = 0.0f;
    float LastSentGroan = 0.0f;
    FVector LastListener = FVector::ZeroVector;

    void UpdateFixtures(UWorld& World, FVector Listener, double Now);
    void ObserveFixture(UWorld& World, FSource& Source, const FFrontRoomsFixtureAudioSample& Fixture, double Now);
    bool ApplyReadingMix(UWorld& World) const;
    void StopRoomTone();
    void Stop();
};
