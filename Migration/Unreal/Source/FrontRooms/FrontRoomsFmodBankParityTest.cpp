#include "FrontRoomsFmodRuntime.h"

#if PLATFORM_WINDOWS && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFmodBankParity, "FrontRooms.Audio.BankParity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFmodBankParity::RunTest(const FString&)
{
    using namespace FrontRoomsFmodRuntime;
    const FString Cache = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
        TEXT("../../Assets/Plugins/FMOD/Cache/Editor/FMODStudioCache.asset"));
    TArray<FString> Records;
    if (!TestTrue(TEXT("Read the versioned Unity FMOD event cache"), FFileHelper::LoadFileToStringArray(Records, *Cache))) return false;

    int32 Checked = 0;
    FString Event;
    TOptional<bool> Spatial, OneShot;
    for (const auto& Line : Records)
    {
        if (Line.StartsWith(TEXT("  Path: event:/")))
        {
            Event = Line.Mid(8);
            Spatial.Reset();
            OneShot.Reset();
        }
        if (Event.IsEmpty()) continue;
        if (Line.StartsWith(TEXT("  Is3D: "))) Spatial = Line.EndsWith(TEXT("1"));
        if (Line.StartsWith(TEXT("  IsOneShot: "))) OneShot = Line.EndsWith(TEXT("1"));
        if (!Spatial.IsSet() || !OneShot.IsSet()) continue;

        FEventInfo Native;
        if (TestTrue(Event + TEXT(" resolves in the pinned Windows banks"), InspectEvent(*Event, Native)))
        {
            TestEqual(Event + TEXT(" has the same spatial flag"), Native.bSpatial, Spatial.GetValue());
            TestEqual(Event + TEXT(" has the same one-shot flag"), Native.bOneShot, OneShot.GetValue());
        }
        ++Checked;
        Event.Reset();
    }
    TestTrue(TEXT("Read the authored event records"), Checked > 0);
    AddInfo(FString::Printf(TEXT("Compared %d original FMOD event descriptions."), Checked));

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world owns the Studio listener and voices"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    const FEmitter Listener{FVector(900, 600, 162), FQuat::Identity, FVector(40, 0, 0)};
    TestTrue(TEXT("The Studio listener accepts native gameplay axes and attenuation"), SetListener(World, Listener, FVector(905, 597, 0)));
    TestTrue(TEXT("The original Zone parameter accepts the level mix"), SetGlobalParameter(World, {TEXT("Zone"), 0.f}));
    TestTrue(TEXT("The original Tier parameter accepts the initial run tier"), SetGlobalParameter(World, {TEXT("Tier"), 1.f}));
    TestTrue(TEXT("The original Tension parameter accepts the chase mix"), SetGlobalParameter(World, {TEXT("Tension"), .25f}));
    TestTrue(TEXT("The Studio root bus can pause and resume"), SetBusPaused(World, TEXT("bus:/"), true) &&
        SetBusPaused(World, TEXT("bus:/"), false));

    const FEmitter Emitter{FVector(950, 620, 90), FQuat::Identity, FVector(30, 0, 0)};
    const FParameter HumParameters[]{{TEXT("PathGain"), .5f}, {TEXT("Occlusion"), .25f}};
    FPlayOptions HumOptions;
    HumOptions.Emitter = Emitter;
    HumOptions.Parameters = MakeArrayView(HumParameters);
    HumOptions.Volume = 0.f;
    FVoice Hum = StartVoice(World, TEXT("event:/Relay/Hum"), HumOptions);
    if (!TestTrue(TEXT("An original spatial Relay loop starts"), Hum.IsSet())) return false;
    const FVoice Started = Hum;
    TestTrue(TEXT("The Relay loop has Studio playback state and timeline"), IsVoicePlaying(Hum) && GetVoiceTimelineSeconds(Hum).IsSet());
    TestTrue(TEXT("The Studio voice accepts an updated emitter and matching occlusion parameter"),
        SetVoiceEmitter(Hum, Emitter) && SetVoiceParameter(Hum, {TEXT("Occlusion"), .65f}));
    TestTrue(TEXT("The original loop accepts pause and resume"), SetVoicePaused(Hum, true) && SetVoicePaused(Hum, false));
    TestTrue(TEXT("Stopping the loop clears its live handle"), StopVoice(Hum, true) && !Hum.IsSet() && !IsVoicePlaying(Started));

    FPlayOptions FootOptions;
    FootOptions.Emitter = Emitter;
    FootOptions.Volume = 0.f;
    TestTrue(TEXT("The original spatial Relay footstep can dispatch as a one-shot"), Emit(World, TEXT("event:/Relay/Footstep"), FootOptions));
    return true;
}
#endif
