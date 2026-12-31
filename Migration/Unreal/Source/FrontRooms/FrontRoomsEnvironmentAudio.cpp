#include "FrontRoomsEnvironmentAudio.h"

#include "FrontRoomsOpeningEntrance.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr double FixtureRadius = 1000.0;
    constexpr double FixtureInterval = 0.20;
    constexpr double FixtureStagger = 0.53;
    constexpr double RecheckBeds = 1.0;
    constexpr double SourceExpiry = 0.45;
    constexpr double HistoryExpiry = 30.0;

    // FrontRoomsSoundDirector.OnPaused leaves uncategorized menu audio on the master bus.
    constexpr const TCHAR* PauseMenuBuses[] = {
        TEXT("bus:/SFX"), TEXT("bus:/AMB"), TEXT("bus:/Music"), TEXT("bus:/Subjective")
    };

    constexpr const TCHAR* ReadingBuses[] = {
        TEXT("bus:/SFX/Foley"), TEXT("bus:/SFX/Mechanism"), TEXT("bus:/Music"), TEXT("bus:/Subjective")
    };

    struct FFixtureCandidate
    {
        FFrontRoomsFixtureAudioSample Sample;
        TWeakObjectPtr<AActor> Source;
        double Distance = 0.0;
    };
}

void UFrontRoomsEnvironmentAudioSubsystem::Submit(AActor& Source, TConstArrayView<FFrontRoomsFixtureAudioSample> Fixtures)
{
    UWorld* World = Source.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio || !Audio->IsInitialized()) return;
    FSource& Entry = Audio->Sources.FindOrAdd(TWeakObjectPtr<AActor>(&Source));
    Entry.Fixtures.Reset(Fixtures.Num());
    if (!Fixtures.IsEmpty()) Entry.Fixtures.Append(Fixtures.GetData(), Fixtures.Num());
    Entry.SubmittedAt = World->GetRealTimeSeconds();
}

void UFrontRoomsEnvironmentAudioSubsystem::Keep(AActor& Source)
{
    UWorld* World = Source.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (FSource* Entry = Audio ? Audio->Sources.Find(TWeakObjectPtr<AActor>(&Source)) : nullptr)
        Entry->SubmittedAt = World->GetRealTimeSeconds();
}

void UFrontRoomsEnvironmentAudioSubsystem::Forget(AActor& Source)
{
    UWorld* World = Source.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (Audio) Audio->Sources.Remove(TWeakObjectPtr<AActor>(&Source));
}

bool UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(UWorld* World, bool bPaused)
{
    bool bUpdated = true;
    for (const TCHAR* Path : PauseMenuBuses)
        bUpdated &= FrontRoomsAudioBridge::SetBusPaused(World, Path, bPaused);
    if (auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr)
    {
        Audio->bPauseMenu = bPaused;
        bUpdated &= Audio->ApplyReadingMix(*World);
    }
    return bUpdated;
}

bool UFrontRoomsEnvironmentAudioSubsystem::SetReadingMix(UWorld* World, bool bReading, bool bHoldScreens)
{
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio) return false;
    Audio->bReadingHoldsScreens = bReading && bHoldScreens;
    if (Audio->bReadingMix == bReading) return true;
    Audio->bReadingMix = bReading;
    return Audio->ApplyReadingMix(*World);
}

bool UFrontRoomsEnvironmentAudioSubsystem::ShouldHoldScreens(const UWorld& World)
{
    if (!World.IsPaused()) return false;
    const auto* Audio = World.GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>();
    return !Audio || Audio->bPauseMenu || !Audio->bReadingMix || Audio->bReadingHoldsScreens;
}

bool UFrontRoomsEnvironmentAudioSubsystem::ApplyReadingMix(UWorld& World) const
{
    bool bUpdated = true;
    for (const TCHAR* Path : ReadingBuses)
        bUpdated &= FrontRoomsAudioBridge::SetBusPaused(&World, Path, bReadingMix || bPauseMenu);
    bUpdated &= FrontRoomsAudioBridge::SetBusVolume(&World, TEXT("bus:/SFX/Relay"), bReadingMix ? .501f : 1.f);
    bUpdated &= FrontRoomsAudioBridge::SetBusVolume(&World, TEXT("bus:/AMB"), bReadingMix ? .316f : 1.f);
    return bUpdated;
}

void UFrontRoomsEnvironmentAudioSubsystem::ObserveTitleDoor(AActor& Source, int32 Room, float Progress, float Swing,
    float DeltaSeconds, const FTransform& DoorFrame)
{
    if (DeltaSeconds <= UE_SMALL_NUMBER) return;
    UWorld* World = Source.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio || Audio->bSuppressed || !Audio->IsInitialized()) return;
    FSource& Entry = Audio->Sources.FindOrAdd(TWeakObjectPtr<AActor>(&Source));
    FTitleDoor& Door = Entry.TitleDoors.FindOrAdd(Room);

    const float P = FMath::Clamp(Progress, 0.0f, 1.0f);
    const float Angle = 88.0f * P * P * (3.0f - 2.0f * P);
    const float Difference = Angle - Door.PreviousAngle;
    Door.PreviousAngle = Angle;
    Door.SeenAt = World->GetRealTimeSeconds();

    // A recycled room snaps. Sound only motion, as the original hinge observer does.
    if (FMath::Abs(Difference) > 45.0f)
    {
        Door.bMoving = false;
        Door.StillSeconds = 0.0f;
        return;
    }
    const float Speed = FMath::Abs(Difference) / DeltaSeconds;
    if (Door.bMoving)
    {
        Door.StillSeconds = Speed > 2.0f ? 0.0f : Door.StillSeconds + DeltaSeconds;
        if (Door.StillSeconds > 0.05f) Door.bMoving = false;
        return;
    }
    if (Speed <= 6.0f) return;

    Door.bMoving = true;
    Door.StillSeconds = 0.0f;
    const TCHAR* Event = Difference < 0.0f ? TEXT("event:/Mechanism/Door/StreamClose") : TEXT("event:/Mechanism/Door/StreamOpen");
    const double HalfWidth = FFrontRoomsOpeningEntrance::Width * 0.5;
    const double LeafCentre = (HalfWidth - 1.0) * 0.5;
    const double LeafHeight = (FFrontRoomsOpeningEntrance::Head - 3.0) * 0.5;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const double Sign = Side == 0 ? 1.0 : -1.0;
        const FRotator Hinge(0.0, Sign * (90.0 - Angle * Swing), 0.0);
        const FVector Local = FVector(0.0, -Sign * HalfWidth, LeafHeight) + Hinge.RotateVector(FVector(LeafCentre, 0.0, 0.0));
        const FrontRoomsAudioBridge::FParameter Leaf{ FName(TEXT("Leaf")), static_cast<float>(Side) };
        FrontRoomsAudioBridge::EmitAt(World, Event, DoorFrame.TransformPosition(Local), MakeArrayView(&Leaf, 1));
    }
}

void UFrontRoomsEnvironmentAudioSubsystem::UpdateWindowHold(AActor& User, AActor& Window, bool bGlass,
    FVector Position, float Progress)
{
    UWorld* World = User.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio || Audio->bSuppressed || !Audio->IsInitialized()) return;
    FWindowVoice& Sound = Audio->Windows.FindOrAdd(TWeakObjectPtr<AActor>(&User));
    if (Sound.Window.Get() != &Window || Sound.bGlass != bGlass)
        FrontRoomsAudioBridge::StopVoice(Sound.Voice);
    Sound.Window = &Window;
    Sound.Position = Position;
    Sound.bGlass = bGlass;

    const FrontRoomsAudioBridge::FEmitter Emitter{ Position };
    const FrontRoomsAudioBridge::FParameter Value{ FName(TEXT("Progress")), FMath::Clamp(Progress, 0.0f, 1.0f) };
    if (FrontRoomsAudioBridge::IsVoicePlaying(Sound.Voice))
    {
        FrontRoomsAudioBridge::SetVoiceEmitter(Sound.Voice, Emitter);
        FrontRoomsAudioBridge::SetVoiceParameter(Sound.Voice, Value);
    }
    else
    {
        FrontRoomsAudioBridge::FPlayOptions Options;
        Options.Emitter = Emitter;
        Options.Parameters = MakeArrayView(&Value, 1);
        const TCHAR* Event = bGlass ? TEXT("event:/Mechanism/Window/Stress") : TEXT("event:/Mechanism/Window/SashStrain");
        Sound.Voice = FrontRoomsAudioBridge::StartVoice(World, Event, Options);
    }
}

void UFrontRoomsEnvironmentAudioSubsystem::StopWindowHold(AActor& User, bool bImmediate)
{
    UWorld* World = User.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio) return;
    FWindowVoice Sound;
    if (Audio->Windows.RemoveAndCopyValue(TWeakObjectPtr<AActor>(&User), Sound))
        FrontRoomsAudioBridge::StopVoice(Sound.Voice, bImmediate);
}

TOptional<FVector> UFrontRoomsEnvironmentAudioSubsystem::StopSoundsAtWindow(const AActor& Window)
{
    UWorld* World = Window.GetWorld();
    auto* Audio = World ? World->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>() : nullptr;
    if (!Audio) return {};

    TOptional<FVector> LastPosition;
    for (auto It = Audio->Windows.CreateIterator(); It; ++It)
    {
        FWindowVoice& Sound = It.Value();
        if (Sound.Window.Get() != &Window) continue;
        LastPosition = Sound.Position;
        FrontRoomsAudioBridge::StopVoice(Sound.Voice, true);
        It.RemoveCurrent();
    }
    return LastPosition;
}

void UFrontRoomsEnvironmentAudioSubsystem::SetSuppressed(bool bSuppress)
{
    if (bSuppressed == bSuppress) return;
    bSuppressed = bSuppress;
    if (bSuppressed) Stop();
}

bool UFrontRoomsEnvironmentAudioSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

TStatId UFrontRoomsEnvironmentAudioSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsEnvironmentAudioSubsystem, STATGROUP_Tickables);
}

void UFrontRoomsEnvironmentAudioSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UWorld& World = GetWorldRef();
    const double Now = World.GetRealTimeSeconds();
    for (auto It = Sources.CreateIterator(); It; ++It)
        if (!It.Key().IsValid() || Now - It.Value().SubmittedAt > SourceExpiry) It.RemoveCurrent();
    for (auto It = Windows.CreateIterator(); It; ++It)
    {
        if (It.Key().IsValid() && It.Value().Window.IsValid()) continue;
        FrontRoomsAudioBridge::StopVoice(It.Value().Voice, true);
        It.RemoveCurrent();
    }

    const APlayerController* Player = World.GetFirstPlayerController();
    const APlayerCameraManager* Camera = Player && Player->IsLocalController() ? Player->PlayerCameraManager.Get() : nullptr;
    if (!Camera || bSuppressed)
    {
        Stop();
        return;
    }

    // The ears follow the camera in every map: steps and other placed sounds need them even where no lamp or window is heard.
    const FVector Listener = Camera->GetCameraLocation();
    const FVector Displacement = Listener - LastListener;
    // Title rebases and floor swaps are discontinuities, so do not send a Doppler spike.
    const FVector Velocity = bLastListenerValid && DeltaSeconds > UE_SMALL_NUMBER && Displacement.SizeSquared() < FMath::Square(500.0)
        ? Displacement / DeltaSeconds : FVector::ZeroVector;
    bLastListenerValid = true;
    LastListener = Listener;
    const bool bPlaced = FrontRoomsAudioBridge::SetListener(&World, { Listener, Camera->GetCameraRotation().Quaternion(), Velocity });
    if (Sources.IsEmpty())
    {
        StopRoomTone();
        return;
    }
    if (!bPlaced) return;

    if (Now >= NextToneCheck)
    {
        NextToneCheck = Now + RecheckBeds;
        if (!FrontRoomsAudioBridge::IsVoicePlaying(HumBed))
        {
            HumBed = FrontRoomsAudioBridge::StartVoice(&World, TEXT("event:/Ambience/HumBed"));
            LastSentGroan = 0.0f;
        }
        if (!FrontRoomsAudioBridge::IsVoicePlaying(AirBed))
            AirBed = FrontRoomsAudioBridge::StartVoice(&World, TEXT("event:/Ambience/AirBed"));
    }
    const float TargetGroan = bWarningGroan ? 1.0f : 0.0f;
    Groan = FMath::FInterpConstantTo(Groan, TargetGroan, DeltaSeconds, 1.0f / (TargetGroan > Groan ? 0.10f : 0.30f));
    if (Groan != LastSentGroan && FrontRoomsAudioBridge::SetVoiceParameter(HumBed, { FName(TEXT("Groan")), Groan }))
        LastSentGroan = Groan;

    if (Now >= NextFixtureCheck)
    {
        NextFixtureCheck = Now + FixtureInterval;
        UpdateFixtures(World, Listener, Now);
    }
}

void UFrontRoomsEnvironmentAudioSubsystem::UpdateFixtures(UWorld& World, FVector Listener, double Now)
{
    TArray<FFixtureCandidate, TInlineAllocator<FixtureVoices>> Nearest;
    for (auto& Pair : Sources)
    {
        for (auto It = Pair.Value.History.CreateIterator(); It; ++It)
            if (Now - It.Value().SeenAt > HistoryExpiry) It.RemoveCurrent();
        for (auto It = Pair.Value.TitleDoors.CreateIterator(); It; ++It)
            if (Now - It.Value().SeenAt > HistoryExpiry) It.RemoveCurrent();

        for (const auto& Fixture : Pair.Value.Fixtures)
        {
            const double Distance = FVector::DistSquared(Listener, Fixture.Position);
            if (Distance > FMath::Square(FixtureRadius)) continue;
            int32 At = 0;
            while (At < Nearest.Num() && Nearest[At].Distance <= Distance) ++At;
            if (At >= FixtureVoices) continue;
            if (Nearest.Num() == FixtureVoices) Nearest.Pop(EAllowShrinking::No);
            Nearest.Insert({ Fixture, Pair.Key, Distance }, At);
        }
    }

    for (int32 Index = 0; Index < FixtureVoices; ++Index)
    {
        FVoiceSlot& Slot = Slots[Index];
        if (Index >= Nearest.Num())
        {
            FrontRoomsAudioBridge::StopVoice(Slot.Voice);
            Slot.StartAt = -1.0;
            continue;
        }

        const FFixtureCandidate& NearestFixture = Nearest[Index];
        const auto& Fixture = NearestFixture.Sample;
        ObserveFixture(World, Sources.FindChecked(NearestFixture.Source), Fixture, Now);
        const FrontRoomsAudioBridge::FEmitter Emitter{ Fixture.Position };
        const FrontRoomsAudioBridge::FParameter Level{ FName(TEXT("Level")), Fixture.Level };
        if (FrontRoomsAudioBridge::IsVoicePlaying(Slot.Voice))
        {
            FrontRoomsAudioBridge::SetVoiceEmitter(Slot.Voice, Emitter);
            FrontRoomsAudioBridge::SetVoiceParameter(Slot.Voice, Level);
            continue;
        }

        if (Slot.StartAt < 0.0) Slot.StartAt = Now + Index * FixtureStagger;
        if (Now < Slot.StartAt) continue;
        FrontRoomsAudioBridge::FPlayOptions Options;
        Options.Emitter = Emitter;
        Options.Parameters = MakeArrayView(&Level, 1);
        Slot.Voice = FrontRoomsAudioBridge::StartVoice(&World, TEXT("event:/Ambience/Fixture"), Options);
        Slot.StartAt = -1.0;
    }
}

void UFrontRoomsEnvironmentAudioSubsystem::ObserveFixture(UWorld& World, FSource& Source,
    const FFrontRoomsFixtureAudioSample& Fixture, double Now)
{
    FFixtureHistory& History = Source.History.FindOrAdd(Fixture.Key);
    const float Previous = History.Previous;
    History.Previous = Fixture.Level;
    History.SeenAt = Now;
    if (Previous < 0.0f || World.GetTimeSeconds() < History.AllowedAt) return;

    const bool bStrike = Previous < 0.15f && Fixture.Level > 0.6f;
    const bool bTick = Previous > 0.6f && Fixture.Level < 0.15f;
    if (!bStrike && !bTick) return;
    const FrontRoomsAudioBridge::FParameter Event{ FName(TEXT("FixtureEvent")), bStrike ? 0.0f : 1.0f };
    FrontRoomsAudioBridge::EmitAt(&World, TEXT("event:/Ambience/FixtureEvent"), Fixture.Position, MakeArrayView(&Event, 1));
    History.AllowedAt = World.GetTimeSeconds() + (bStrike ? 1.2 : 0.3);
}

void UFrontRoomsEnvironmentAudioSubsystem::StopRoomTone()
{
    FrontRoomsAudioBridge::StopVoice(HumBed, true);
    FrontRoomsAudioBridge::StopVoice(AirBed, true);
    for (FVoiceSlot& Slot : Slots)
    {
        FrontRoomsAudioBridge::StopVoice(Slot.Voice, true);
        Slot.StartAt = -1.0;
    }
    NextToneCheck = NextFixtureCheck = 0.0;
    bLastListenerValid = false;
    Groan = LastSentGroan = 0.0f;
}

void UFrontRoomsEnvironmentAudioSubsystem::Stop()
{
    StopRoomTone();
    for (auto& Pair : Windows) FrontRoomsAudioBridge::StopVoice(Pair.Value.Voice, true);
    Windows.Reset();
}

void UFrontRoomsEnvironmentAudioSubsystem::OnWorldEndPlay(UWorld& World)
{
    Stop();
    Sources.Reset();
    Super::OnWorldEndPlay(World);
}

void UFrontRoomsEnvironmentAudioSubsystem::Deinitialize()
{
    Stop();
    Sources.Reset();
    Super::Deinitialize();
}
