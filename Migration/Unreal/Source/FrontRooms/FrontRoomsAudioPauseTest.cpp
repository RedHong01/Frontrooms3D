#include "FrontRoomsEnvironmentAudio.h"

#if PLATFORM_WINDOWS && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/ScopeExit.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
    constexpr const TCHAR* Events[] = {
        TEXT("event:/Ambience/HumBed"), TEXT("event:/Ambience/AirBed"), TEXT("event:/Ambience/Fixture")
    };

    class FCheckPauseMix final : public IAutomationLatentCommand
    {
    public:
        FCheckPauseMix(FAutomationTestBase& InTest, UWorld& InWorld) : Test(InTest), World(InWorld) {}

        ~FCheckPauseMix() override
        {
            for (auto& Voice : Voices) FrontRoomsAudioBridge::StopVoice(Voice, true);
            if (bPaused) UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(&World, false);
            World.DestroyWorld(false);
        }

        bool Start()
        {
            using namespace FrontRoomsAudioBridge;
            if (!Test.TestTrue(TEXT("Install the test listener"), SetListener(&World, { FVector::ZeroVector }))) return false;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Events); ++Index)
            {
                FPlayOptions Options;
                Options.Volume = 0.f;
                if (Index == UE_ARRAY_COUNT(Events) - 1) Options.Emitter = FEmitter{ FVector(100., 0., 0.) };
                Voices[Index] = StartVoice(&World, Events[Index], Options);
                if (!Test.TestTrue(Events[Index], Voices[Index].IsSet())) return false;
            }
            ReadyAt = FPlatformTime::Seconds() + .35;
            return true;
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() < ReadyAt) return false;
            switch (Phase)
            {
                case EPhase::Warm:
                    if (!Read(Baseline)) return true;
                    Advance(EPhase::Playing);
                    return false;
                case EPhase::Playing:
                    if (!Compare(true)) return true;
                    bPaused = true;
                    if (!Test.TestTrue(TEXT("Pause the original four campaign buses"),
                        UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(&World, true))) return true;
                    Advance(EPhase::Settling);
                    return false;
                case EPhase::Settling:
                    if (!Read(Baseline)) return true;
                    Advance(EPhase::Paused);
                    return false;
                case EPhase::Paused:
                    if (!Compare(false)) return true;
                    if (!Test.TestTrue(TEXT("Resume the original four campaign buses"),
                        UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(&World, false))) return true;
                    bPaused = false;
                    Advance(EPhase::Resumed);
                    return false;
                case EPhase::Resumed:
                    Compare(true);
                    return true;
            }
            return true;
        }

    private:
        enum class EPhase { Warm, Playing, Settling, Paused, Resumed };

        FAutomationTestBase& Test;
        UWorld& World;
        TStaticArray<FrontRoomsAudioBridge::FVoice, UE_ARRAY_COUNT(Events)> Voices;
        TStaticArray<float, UE_ARRAY_COUNT(Events)> Baseline;
        double ReadyAt = 0.;
        EPhase Phase = EPhase::Warm;
        bool bPaused = false;

        void Advance(EPhase Next)
        {
            Phase = Next;
            ReadyAt = FPlatformTime::Seconds() + .28;
        }

        bool Read(TStaticArray<float, UE_ARRAY_COUNT(Events)>& Times)
        {
            for (int32 Index = 0; Index < Voices.Num(); ++Index)
            {
                const auto At = FrontRoomsAudioBridge::GetVoiceTimelineSeconds(Voices[Index]);
                if (!Test.TestTrue(FString::Printf(TEXT("%s retains its live timeline"), Events[Index]), At.IsSet())) return false;
                Times[Index] = At.GetValue();
            }
            return true;
        }

        bool Compare(bool bAdvancing)
        {
            TStaticArray<float, UE_ARRAY_COUNT(Events)> Times;
            if (!Read(Times)) return false;
            bool bMatches = true;
            for (int32 Index = 0; Index < Times.Num(); ++Index)
            {
                const float Delta = FMath::Abs(Times[Index] - Baseline[Index]);
                Test.AddInfo(FString::Printf(TEXT("%s %s timeline delta %.3f s"),
                    Events[Index], bAdvancing ? TEXT("running") : TEXT("paused"), Delta));
                bMatches &= Test.TestTrue(FString::Printf(TEXT("%s %s its authored loop"), Events[Index],
                    bAdvancing ? TEXT("advances") : TEXT("holds")),
                    bAdvancing ? Delta > .065f : Delta < .005f);
            }
            return bMatches;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAudioPauseMix, "FrontRooms.Audio.PauseMenuMix",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAudioPauseMix::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World owns the authored Studio voices"), World)) return false;
    auto Command = MakeShared<FCheckPauseMix>(*this, *World);
    if (!Command->Start()) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(Command);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAudioReadingMix, "FrontRooms.Audio.ReadingMix",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAudioReadingMix::RunTest(const FString&)
{
    using FAudio = UFrontRoomsEnvironmentAudioSubsystem;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World owns the original Studio buses"), World)) return false;
    ON_SCOPE_EXIT
    {
        World->GetWorldSettings()->SetPauserPlayerState(nullptr);
        FAudio::SetReadingMix(World, false, false);
        FAudio::SetPauseMenuMix(World, false);
        World->DestroyWorld(false);
    };
    APlayerState* Pauser = World->SpawnActor<APlayerState>();
    if (!TestNotNull(TEXT("Reading can pause the player world"), Pauser)) return false;

    const auto CheckBus = [this, World](const TCHAR* Path, bool bExpectedPause, float ExpectedVolume)
    {
        bool bPaused = false;
        float Volume = 0.f;
        if (!TestTrue(Path, FrontRoomsFmodRuntime::ReadBusMixForTest(*World, Path, bPaused, Volume))) return;
        TestEqual(FString::Printf(TEXT("%s pause state"), Path), bPaused, bExpectedPause);
        TestEqual(FString::Printf(TEXT("%s volume"), Path), Volume, ExpectedVolume, .001f);
    };

    TestTrue(TEXT("Opening a physical document applies the original reading mix"), FAudio::SetReadingMix(World, true, true));
    World->GetWorldSettings()->SetPauserPlayerState(Pauser);
    TestTrue(TEXT("A physical close-up holds the other screens"), FAudio::ShouldHoldScreens(*World));
    for (const TCHAR* Path : {TEXT("bus:/SFX/Foley"), TEXT("bus:/SFX/Mechanism"), TEXT("bus:/Music"), TEXT("bus:/Subjective")})
        CheckBus(Path, true, 1.f);
    CheckBus(TEXT("bus:/SFX/Relay"), false, .501f);
    CheckBus(TEXT("bus:/AMB"), false, .316f);

    TestTrue(TEXT("The phone reader keeps the reading mix"), FAudio::SetReadingMix(World, true, false));
    TestFalse(TEXT("The phone reader leaves the TV broadcasts live"), FAudio::ShouldHoldScreens(*World));
    TestTrue(TEXT("Pausing over a reader applies the menu mix"), FAudio::SetPauseMenuMix(World, true));
    TestTrue(TEXT("The pause menu holds TV broadcasts"), FAudio::ShouldHoldScreens(*World));
    CheckBus(TEXT("bus:/AMB"), true, .316f);

    TestTrue(TEXT("Closing the pause menu restores the underlying reader mix"), FAudio::SetPauseMenuMix(World, false));
    TestFalse(TEXT("Removing the pause menu releases the phone reader's TV broadcasts"), FAudio::ShouldHoldScreens(*World));
    CheckBus(TEXT("bus:/SFX/Mechanism"), true, 1.f);
    CheckBus(TEXT("bus:/AMB"), false, .316f);
    TestTrue(TEXT("Closing the reader restores normal gameplay sound"), FAudio::SetReadingMix(World, false, false));
    CheckBus(TEXT("bus:/SFX/Mechanism"), false, 1.f);
    CheckBus(TEXT("bus:/SFX/Relay"), false, 1.f);
    CheckBus(TEXT("bus:/AMB"), false, 1.f);
    return true;
}

#endif
