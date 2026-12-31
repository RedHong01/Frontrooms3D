#include "FrontRoomsFmodRuntime.h"

#include "FrontRoomsWindowFocus.h"
#include "Containers/StringConv.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsFmod, Log, All);

namespace FrontRoomsFmodRuntime
{
    const TCHAR* ResolveEvent(const TCHAR* Name)
    {
        if (!Name || !*Name) return nullptr;
        if (FCString::Strnicmp(Name, TEXT("event:/"), 7) == 0 && Name[7]) return Name;
        const struct { const TCHAR* Name; const TCHAR* Path; } Aliases[] = {
            { TEXT("door.open"), TEXT("event:/Mechanism/Door/Swing") },
            { TEXT("door.close"), TEXT("event:/Mechanism/Door/LatchStrike") },
            { TEXT("door.locked"), TEXT("event:/Mechanism/Door/Locked") },
            { TEXT("door.unlock"), TEXT("event:/Mechanism/Door/Unlatch") },
            { TEXT("key.pickup"), TEXT("event:/Foley/Player/KeyPickup") },
            { TEXT("relay.search"), TEXT("event:/Relay/Clicks") },
            { TEXT("relay.caught"), TEXT("event:/Relay/Footstep") },
            { TEXT("window.shatter"), TEXT("event:/Mechanism/Window/Shatter") },
        };
        for (const auto& Alias : Aliases)
            if (FCString::Stricmp(Name, Alias.Name) == 0) return Alias.Path;
        return nullptr;
    }

#if PLATFORM_WINDOWS
    namespace
    {
        struct FStudioSystem;
        struct FStudioBank;
        struct FStudioEventDescription;
        struct FStudioEventInstance;
        struct FStudioBus;
        struct FStudioVca;

        using FResult = int32;
        using FStudioBool = int32;
        enum class EPlayback : int32 { Playing, Sustaining, Stopped, Starting, Stopping };
        enum class EStop : int32 { FadeOut, Immediate };

        struct FStudioVector { float X, Y, Z; };
        struct FStudioAttributes
        {
            FStudioVector Position;
            FStudioVector Velocity;
            FStudioVector Forward;
            FStudioVector Up;
        };

        // Pinned FMOD 2.03.15 Studio C ABI. C# FMOD.VECTOR/ATTRIBUTES_3D are laid out identically.
        constexpr uint32 StudioVersion = 0x00020315;
        constexpr uint32 SynchronousUpdate = 0x4;
        static_assert(sizeof(FStudioAttributes) == 12 * sizeof(float));
        const TCHAR* Banks[] = { TEXT("Master.bank"), TEXT("Master.strings.bank"), TEXT("Ambience.bank"),
            TEXT("SFX.bank"), TEXT("Music.bank") };
        // The authored volume groups, in EVolume's order after the master bus.
        const char* VolumeGroups[] = { "vca:/VCA SFX", "vca:/VCA Ambience", "vca:/VCA Music" };
        constexpr int32 VolumeCount = 1 + UE_ARRAY_COUNT(VolumeGroups);

        FStudioVector ToStudio(FVector Value, double Scale = 1.0)
        {
            // Unreal X north, Y east, Z up -> FMOD/Unity X east, Y up, Z north.
            return { float(Value.Y * Scale), float(Value.Z * Scale), float(Value.X * Scale) };
        }

        FStudioAttributes ToStudio(const FEmitter& Value)
        {
            return { ToStudio(Value.Position, 0.01), ToStudio(Value.Velocity, 0.01),
                ToStudio(Value.Rotation.GetForwardVector()), ToStudio(Value.Rotation.GetUpVector()) };
        }

        bool ValidEmitter(const FEmitter& Value)
        {
            return !Value.Position.ContainsNaN() && !Value.Velocity.ContainsNaN() && Value.Rotation.IsNormalized();
        }

        bool ValidParameter(const FParameter& Parameter)
        {
            return !Parameter.Name.IsNone() && FMath::IsFinite(Parameter.Value);
        }

        FString FindBanks()
        {
            const FString Roots[] = {
                FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/Audio/FMOD/Banks")),
                FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), TEXT("../../Assets/StreamingAssets/FMOD"))
            };
            for (const FString& Root : Roots)
            {
                bool bComplete = true;
                for (const TCHAR* Name : Banks)
                    if (!FPaths::FileExists(FPaths::Combine(Root, Name))) { bComplete = false; break; }
                if (bComplete) return Root;
            }
            return {};
        }

        struct FStudioApi
        {
            FResult (*SystemCreate)(FStudioSystem**, uint32) = nullptr;
            FResult (*SystemInitialize)(FStudioSystem*, int32, uint32, uint32, void*) = nullptr;
            FResult (*SystemRelease)(FStudioSystem*) = nullptr;
            FResult (*SystemLoadBankFile)(FStudioSystem*, const char*, uint32, FStudioBank**) = nullptr;
            FResult (*BankLoadSampleData)(FStudioBank*) = nullptr;
            FResult (*SystemFlushSampleLoading)(FStudioSystem*) = nullptr;
            FResult (*SystemUpdate)(FStudioSystem*) = nullptr;
            FResult (*SystemGetEvent)(FStudioSystem*, const char*, FStudioEventDescription**) = nullptr;
            FResult (*SystemSetListener)(FStudioSystem*, int32, const FStudioAttributes*, const FStudioVector*) = nullptr;
            FResult (*SystemGetGlobal)(FStudioSystem*, const char*, float*, float*) = nullptr;
            FResult (*SystemSetGlobal)(FStudioSystem*, const char*, float, FStudioBool) = nullptr;
            FResult (*SystemGetBus)(FStudioSystem*, const char*, FStudioBus**) = nullptr;
            FResult (*BusGetVolume)(FStudioBus*, float*, float*) = nullptr;
            FResult (*BusSetVolume)(FStudioBus*, float) = nullptr;
            FResult (*BusGetPaused)(FStudioBus*, FStudioBool*) = nullptr;
            FResult (*BusSetPaused)(FStudioBus*, FStudioBool) = nullptr;
            FResult (*BusStopAll)(FStudioBus*, EStop) = nullptr;
            FResult (*SystemGetVca)(FStudioSystem*, const char*, FStudioVca**) = nullptr;
            FResult (*VcaGetVolume)(FStudioVca*, float*, float*) = nullptr;
            FResult (*VcaSetVolume)(FStudioVca*, float) = nullptr;
            FResult (*DescriptionIs3D)(FStudioEventDescription*, FStudioBool*) = nullptr;
            FResult (*DescriptionIsOneShot)(FStudioEventDescription*, FStudioBool*) = nullptr;
            FResult (*DescriptionCreateInstance)(FStudioEventDescription*, FStudioEventInstance**) = nullptr;
            FResult (*EventStart)(FStudioEventInstance*) = nullptr;
            FResult (*EventStop)(FStudioEventInstance*, EStop) = nullptr;
            FResult (*EventRelease)(FStudioEventInstance*) = nullptr;
            FResult (*EventGetState)(FStudioEventInstance*, EPlayback*) = nullptr;
            FResult (*EventGetTimelinePosition)(FStudioEventInstance*, int32*) = nullptr;
            FResult (*EventSetProperty)(FStudioEventInstance*, int32, float) = nullptr;
            FResult (*EventSetAttributes)(FStudioEventInstance*, const FStudioAttributes*) = nullptr;
            FResult (*EventSetParameter)(FStudioEventInstance*, const char*, float, FStudioBool) = nullptr;
            FResult (*EventSetVolume)(FStudioEventInstance*, float) = nullptr;
            FResult (*EventSetPaused)(FStudioEventInstance*, FStudioBool) = nullptr;
            FResult (*EventKeyOff)(FStudioEventInstance*) = nullptr;

            template <typename T>
            static bool LoadExport(void* Dll, T& Function, const TCHAR* Name)
            {
                Function = reinterpret_cast<T>(FPlatformProcess::GetDllExport(Dll, Name));
                if (!Function) UE_LOG(LogFrontRoomsFmod, Warning, TEXT("FMOD Studio export missing: %s"), Name);
                return Function != nullptr;
            }

            bool Load(void* Dll)
            {
#define FR_EXPORT(Member, Suffix) LoadExport(Dll, Member, TEXT("FMOD_Studio_") TEXT(Suffix))
                return FR_EXPORT(SystemCreate, "System_Create") &&
                    FR_EXPORT(SystemInitialize, "System_Initialize") &&
                    FR_EXPORT(SystemRelease, "System_Release") &&
                    FR_EXPORT(SystemLoadBankFile, "System_LoadBankFile") &&
                    FR_EXPORT(BankLoadSampleData, "Bank_LoadSampleData") &&
                    FR_EXPORT(SystemFlushSampleLoading, "System_FlushSampleLoading") &&
                    FR_EXPORT(SystemUpdate, "System_Update") &&
                    FR_EXPORT(SystemGetEvent, "System_GetEvent") &&
                    FR_EXPORT(SystemSetListener, "System_SetListenerAttributes") &&
                    FR_EXPORT(SystemGetGlobal, "System_GetParameterByName") &&
                    FR_EXPORT(SystemSetGlobal, "System_SetParameterByName") &&
                    FR_EXPORT(SystemGetBus, "System_GetBus") &&
                    FR_EXPORT(BusGetVolume, "Bus_GetVolume") &&
                    FR_EXPORT(BusSetVolume, "Bus_SetVolume") &&
                    FR_EXPORT(BusGetPaused, "Bus_GetPaused") &&
                    FR_EXPORT(BusSetPaused, "Bus_SetPaused") &&
                    FR_EXPORT(BusStopAll, "Bus_StopAllEvents") &&
                    FR_EXPORT(SystemGetVca, "System_GetVCA") &&
                    FR_EXPORT(VcaGetVolume, "VCA_GetVolume") &&
                    FR_EXPORT(VcaSetVolume, "VCA_SetVolume") &&
                    FR_EXPORT(DescriptionIs3D, "EventDescription_Is3D") &&
                    FR_EXPORT(DescriptionIsOneShot, "EventDescription_IsOneshot") &&
                    FR_EXPORT(DescriptionCreateInstance, "EventDescription_CreateInstance") &&
                    FR_EXPORT(EventStart, "EventInstance_Start") &&
                    FR_EXPORT(EventStop, "EventInstance_Stop") &&
                    FR_EXPORT(EventRelease, "EventInstance_Release") &&
                    FR_EXPORT(EventGetState, "EventInstance_GetPlaybackState") &&
                    FR_EXPORT(EventGetTimelinePosition, "EventInstance_GetTimelinePosition") &&
                    FR_EXPORT(EventSetProperty, "EventInstance_SetProperty") &&
                    FR_EXPORT(EventSetAttributes, "EventInstance_Set3DAttributes") &&
                    FR_EXPORT(EventSetParameter, "EventInstance_SetParameterByName") &&
                    FR_EXPORT(EventSetVolume, "EventInstance_SetVolume") &&
                    FR_EXPORT(EventSetPaused, "EventInstance_SetPaused") &&
                    FR_EXPORT(EventKeyOff, "EventInstance_KeyOff");
#undef FR_EXPORT
            }
        };

        struct FStudioVoice
        {
            FStudioEventInstance* Instance;
            TWeakObjectPtr<UWorld> Owner;
            bool bHasOwner = false;
            bool bStopping = false;
        };

        struct FBusState
        {
            FStudioBus* Bus = nullptr;
            float Volume = 1.0f;
            FStudioBool Paused = 0;
        };

        struct FRuntime
        {
            FStudioApi Api;
            void* Dll = nullptr;
            FStudioSystem* System = nullptr;
            FStudioBus* Master = nullptr;
            FStudioVca* Groups[UE_ARRAY_COUNT(VolumeGroups)] = {};
            float Volumes[VolumeCount] = { 1.f, 1.f, 1.f, 1.f };
            float CurtainGain = 1.f; // The title fades in through the master bus as well; both apply.
            int32 FailedStarts = 0;
            int32 StartsToFail = 0;
            double NextStart = 0.;
            bool bReady = false;
            bool bSilenced = false;
            uint64 NextVoice = 1;
            TMap<uint64, FStudioVoice> Voices;
            TMap<FString, FStudioEventDescription*> Events;
            TMap<FString, FBusState> Buses;
            TMap<FName, float> Globals;
            TWeakObjectPtr<UWorld> MixOwner;
            FDelegateHandle WorldCleanupHandle;
            FDelegateHandle ShutdownHandle;
            FTSTicker::FDelegateHandle TickHandle;

            /** Runs the whole sound engine without an output device, for tests on a computer that has to stay quiet. */
            static bool WantsNoDevice()
            {
#if WITH_DEV_AUTOMATION_TESTS
                static const bool bWants = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsSilentSound"));
                return bWants;
#else
                return false;
#endif
            }

            bool LeaveDeviceOut() const
            {
                constexpr int32 NoSoundOutput = 2; // FMOD_OUTPUTTYPE_NOSOUND
                FResult (*GetCore)(FStudioSystem*, void**) = nullptr;
                FResult (*SetOutput)(void*, int32) = nullptr;
                void* Core = nullptr;
                return FStudioApi::LoadExport(Dll, GetCore, TEXT("FMOD_Studio_System_GetCoreSystem")) &&
                    FStudioApi::LoadExport(Dll, SetOutput, TEXT("FMOD5_System_SetOutput")) &&
                    GetCore(System, &Core) == 0 && Core && SetOutput(Core, NoSoundOutput) == 0;
            }

            bool Init()
            {
                if (!IsInGameThread()) return false;
                if (bReady) return true;
                if (IsRunningDedicatedServer() || (FParse::Param(FCommandLine::Get(), TEXT("nosound")) && !WantsNoDevice())) return false;
                const double Now = FPlatformTime::Seconds();
                if (Now < NextStart) return false;
                if (Start()) return true;
                // An output device that was busy, asleep or unplugged comes back. Ask again, ever more rarely, instead of staying mute.
                NextStart = Now + FMath::Min(30., 2. * (1 << FMath::Min(FailedStarts, 4)));
                ++FailedStarts;
                return false;
            }

            void ReportFailedStart(const FString& Reason) const
            {
                if (FailedStarts > 0)
                {
                    UE_LOG(LogFrontRoomsFmod, Verbose, TEXT("%s, try %d"), *Reason, FailedStarts + 1);
                    return;
                }
                UE_LOG(LogFrontRoomsFmod, Warning, TEXT("%s; trying again"), *Reason);
            }

            bool Start()
            {
                if (StartsToFail > 0)
                {
                    --StartsToFail;
                    ReportFailedStart(TEXT("FMOD Studio start refused for a test"));
                    return false;
                }
                const FString BankDirectory = FindBanks();
                if (BankDirectory.IsEmpty())
                {
                    ReportFailedStart(TEXT("FMOD Studio bank set is unavailable"));
                    return false;
                }

                FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Binaries/Win64/fmodstudio.dll"));
                if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("fmodstudio.dll"));
                Dll = FPlatformProcess::GetDllHandle(*Path);
                if (!Dll || !Api.Load(Dll))
                {
                    ReportFailedStart(TEXT("FMOD Studio runtime unavailable: ") + Path);
                    Shutdown();
                    return false;
                }

                // Studio owns the Core system and uses its default device. Do not cast that handle across exported Core ABIs.
                if (Api.SystemCreate(&System, StudioVersion) != 0 || !System || (WantsNoDevice() && !LeaveDeviceOut()) ||
                    Api.SystemInitialize(System, 256, SynchronousUpdate, 0, nullptr) != 0)
                {
                    ReportFailedStart(TEXT("FMOD Studio initialization failed"));
                    Shutdown();
                    return false;
                }

                for (const TCHAR* Name : Banks)
                {
                    const FString BankPath = FPaths::Combine(BankDirectory, Name);
                    const FTCHARToUTF8 Utf8(*BankPath);
                    FStudioBank* Bank = nullptr;
                    const bool bStrings = FCString::Stricmp(Name, TEXT("Master.strings.bank")) == 0;
                    if (Api.SystemLoadBankFile(System, Utf8.Get(), 0, &Bank) != 0 || !Bank ||
                        (!bStrings && Api.BankLoadSampleData(Bank) != 0))
                    {
                        ReportFailedStart(TEXT("FMOD bank load failed: ") + BankPath);
                        Shutdown();
                        return false;
                    }
                }
                if (Api.SystemFlushSampleLoading(System) != 0)
                {
                    ReportFailedStart(TEXT("FMOD sample load did not complete"));
                    Shutdown();
                    return false;
                }

                bReady = true;
                FailedStarts = 0;
                if (Api.SystemGetBus(System, "bus:/", &Master) != 0) Master = nullptr;
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(VolumeGroups); ++Index)
                    if (Api.SystemGetVca(System, VolumeGroups[Index], &Groups[Index]) != 0) Groups[Index] = nullptr;
                for (int32 Index = 0; Index < VolumeCount; ++Index) ApplyVolume(Index);
                WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddRaw(this, &FRuntime::OnWorldCleanup);
                ShutdownHandle = FCoreDelegates::OnEnginePreExit.AddRaw(this, &FRuntime::Shutdown);
                TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FRuntime::Tick));
                UE_LOG(LogFrontRoomsFmod, Display, TEXT("FMOD Studio ready: %d stock banks from %s"), UE_ARRAY_COUNT(Banks), *BankDirectory);
                return true;
            }

            void ApplyVolume(int32 Index) const
            {
                if (Index == 0) { if (Master) Api.BusSetVolume(Master, Volumes[0] * CurtainGain); }
                else if (Groups[Index - 1]) Api.VcaSetVolume(Groups[Index - 1], Volumes[Index]);
            }

            bool SetCurtain(UWorld* World, float Gain)
            {
                if (!Master) return false;
                UseMix(World);
                CurtainGain = Gain;
                return Api.BusSetVolume(Master, Volumes[0] * CurtainGain) == 0;
            }

            FStudioEventDescription* FindEvent(const TCHAR* Path)
            {
                if (!Path) return nullptr;
                if (auto* Existing = Events.Find(Path)) return *Existing;
                const FTCHARToUTF8 Utf8(Path);
                FStudioEventDescription* Description = nullptr;
                if (Api.SystemGetEvent(System, Utf8.Get(), &Description) != 0 || !Description)
                {
                    UE_LOG(LogFrontRoomsFmod, Warning, TEXT("FMOD event missing from the installed banks: %s"), Path);
                    Events.Add(Path, nullptr);
                    return nullptr;
                }
                Events.Add(Path, Description);
                return Description;
            }

            bool Inspect(const TCHAR* Path, FEventInfo& Out)
            {
                Out = {};
                auto* Description = FindEvent(Path);
                FStudioBool Spatial = 0, OneShot = 0;
                if (!Description || Api.DescriptionIs3D(Description, &Spatial) != 0 ||
                    Api.DescriptionIsOneShot(Description, &OneShot) != 0) return false;
                Out.bSpatial = Spatial != 0;
                Out.bOneShot = OneShot != 0;
                return true;
            }

            bool ApplyEmitter(FStudioEventInstance* Instance, const FEmitter& Emitter) const
            {
                if (!ValidEmitter(Emitter)) return false;
                const FStudioAttributes Attributes = ToStudio(Emitter);
                return Api.EventSetAttributes(Instance, &Attributes) == 0;
            }

            bool ApplyParameter(FStudioEventInstance* Instance, const FParameter& Parameter) const
            {
                if (!ValidParameter(Parameter)) return false;
                const FTCHARToUTF8 Name(*Parameter.Name.ToString());
                return Api.EventSetParameter(Instance, Name.Get(), Parameter.Value, Parameter.bIgnoreSeekSpeed) == 0;
            }

            FVoice Start(UWorld* World, const TCHAR* Path, const FPlayOptions& Options, bool bOneShotOnly)
            {
                if (!FMath::IsFinite(Options.Volume) || Options.Volume < 0.0f) return {};
                auto* Description = FindEvent(Path);
                if (!Description) return {};
                if (bOneShotOnly)
                {
                    FStudioBool OneShot = 0;
                    if (Api.DescriptionIsOneShot(Description, &OneShot) != 0 || !OneShot)
                    {
                        UE_LOG(LogFrontRoomsFmod, Verbose, TEXT("FMOD event requires an owned voice: %s"), Path);
                        return {};
                    }
                }

                FStudioEventInstance* Instance = nullptr;
                if (Api.DescriptionCreateInstance(Description, &Instance) != 0 || !Instance) return {};
                if ((Options.Emitter.IsSet() && !ApplyEmitter(Instance, *Options.Emitter)) ||
                    (Options.Volume != 1.0f && Api.EventSetVolume(Instance, Options.Volume) != 0))
                {
                    Api.EventRelease(Instance);
                    return {};
                }
                for (const FParameter& Parameter : Options.Parameters)
                {
                    if (!ApplyParameter(Instance, Parameter))
                        UE_LOG(LogFrontRoomsFmod, Verbose, TEXT("FMOD event %s did not accept parameter %s"), Path, *Parameter.Name.ToString());
                }
                if (Api.EventStart(Instance) != 0)
                {
                    Api.EventRelease(Instance);
                    return {};
                }
                const uint64 Id = NextVoice++;
                Voices.Add(Id, { Instance, World, World != nullptr, false });
                UE_LOG(LogFrontRoomsFmod, Verbose, TEXT("FMOD playback: %s"), Path);
                return { Id };
            }

            FStudioEventInstance* FindVoice(FVoice Voice)
            {
                if (!IsInGameThread() || !bReady || !Voice.IsSet()) return nullptr;
                const FStudioVoice* Entry = Voices.Find(Voice.Id);
                return Entry && !Entry->bStopping ? Entry->Instance : nullptr;
            }

            bool Stop(FVoice& Voice, bool bImmediate)
            {
                if (!IsInGameThread()) return false;
                const uint64 Id = Voice.Id;
                Voice.Reset();
                auto* Entry = Voices.Find(Id);
                if (!Entry || Entry->bStopping) return false;
                const FResult Result = Api.EventStop(Entry->Instance, bImmediate ? EStop::Immediate : EStop::FadeOut);
                if (bImmediate || Result != 0)
                {
                    Api.EventRelease(Entry->Instance);
                    Voices.Remove(Id);
                }
                else Entry->bStopping = true; // The world owns the fading voice until Studio actually stops it.
                return Result == 0;
            }

            bool Tick(float)
            {
                if (!bReady) return false;
                // Everything holds under the master bus and goes on from the same place, whatever menu or reading paused below it.
                if (const bool bAway = FrontRoomsWindowFocus::IsAway(); bAway != bSilenced && Master &&
                    Api.BusSetPaused(Master, bAway) == 0) bSilenced = bAway;
                Api.SystemUpdate(System);
                for (auto It = Voices.CreateIterator(); It; ++It)
                {
                    FStudioVoice& Voice = It.Value();
                    EPlayback State = EPlayback::Starting;
                    if (Voice.bHasOwner && !Voice.Owner.IsValid())
                        Api.EventStop(Voice.Instance, EStop::Immediate);
                    else if (Api.EventGetState(Voice.Instance, &State) == 0 && State != EPlayback::Stopped) continue;
                    Api.EventRelease(Voice.Instance);
                    It.RemoveCurrent();
                }
                return true;
            }

            void OnWorldCleanup(UWorld* World, bool, bool)
            {
                const TWeakObjectPtr<UWorld> Owner(World);
                for (auto It = Voices.CreateIterator(); It; ++It)
                {
                    FStudioVoice& Voice = It.Value();
                    if (!Voice.bHasOwner || Voice.Owner != Owner) continue;
                    Api.EventStop(Voice.Instance, EStop::Immediate);
                    Api.EventRelease(Voice.Instance);
                    It.RemoveCurrent();
                }
                if (MixOwner == Owner) RestoreMix();
            }

            void UseMix(UWorld* World)
            {
                if (MixOwner == TWeakObjectPtr<UWorld>(World)) return;
                RestoreMix();
                MixOwner = World;
            }

            FStudioBus* FindBus(UWorld* World, const TCHAR* Path)
            {
                if (!Path || FCString::Strnicmp(Path, TEXT("bus:/"), 5) != 0) return nullptr;
                UseMix(World);
                if (FBusState* Previous = Buses.Find(Path)) return Previous->Bus;

                FBusState Initial;
                const FTCHARToUTF8 Name(Path);
                if (Api.SystemGetBus(System, Name.Get(), &Initial.Bus) != 0 || !Initial.Bus ||
                    Api.BusGetVolume(Initial.Bus, &Initial.Volume, nullptr) != 0 ||
                    Api.BusGetPaused(Initial.Bus, &Initial.Paused) != 0) return nullptr;
                Buses.Add(Path, Initial);
                return Initial.Bus;
            }

            bool SetGlobal(UWorld* World, const FParameter& Parameter)
            {
                if (!ValidParameter(Parameter)) return false;
                UseMix(World);
                const FTCHARToUTF8 Name(*Parameter.Name.ToString());
                if (!Globals.Contains(Parameter.Name))
                {
                    float Before = 0.0f;
                    if (Api.SystemGetGlobal(System, Name.Get(), &Before, nullptr) != 0) return false;
                    Globals.Add(Parameter.Name, Before);
                }
                return Api.SystemSetGlobal(System, Name.Get(), Parameter.Value, Parameter.bIgnoreSeekSpeed) == 0;
            }

            void RestoreMix()
            {
                for (const auto& Pair : Buses)
                {
                    Api.BusSetVolume(Pair.Value.Bus, Pair.Value.Volume);
                    Api.BusSetPaused(Pair.Value.Bus, Pair.Value.Paused);
                }
                for (const auto& Pair : Globals)
                {
                    const FTCHARToUTF8 Name(*Pair.Key.ToString());
                    Api.SystemSetGlobal(System, Name.Get(), Pair.Value, true);
                }
                Buses.Reset();
                Globals.Reset();
                MixOwner.Reset();
                CurtainGain = 1.f;
                ApplyVolume(0);
            }

            void Shutdown()
            {
                bReady = false;
                if (TickHandle.IsValid()) FTSTicker::RemoveTicker(TickHandle);
                if (WorldCleanupHandle.IsValid()) FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
                if (ShutdownHandle.IsValid()) FCoreDelegates::OnEnginePreExit.Remove(ShutdownHandle);
                TickHandle.Reset();
                WorldCleanupHandle.Reset();
                ShutdownHandle.Reset();
                if (System)
                {
                    for (const auto& Pair : Voices)
                    {
                        Api.EventStop(Pair.Value.Instance, EStop::Immediate);
                        Api.EventRelease(Pair.Value.Instance);
                    }
                    Api.SystemRelease(System);
                    System = nullptr;
                }
                Master = nullptr;
                for (auto*& Group : Groups) Group = nullptr;
                CurtainGain = 1.f;
                bSilenced = false;
                Voices.Reset();
                Events.Reset();
                Buses.Reset();
                Globals.Reset();
                if (Dll) FPlatformProcess::FreeDllHandle(Dll);
                Dll = nullptr;
            }
        };

        FRuntime& Runtime()
        {
            static FRuntime Instance;
            return Instance;
        }
    }
#endif

    void SetVolume(EVolume Which, float Volume)
    {
#if PLATFORM_WINDOWS
        if (!IsInGameThread() || !FMath::IsFinite(Volume)) return;
        const int32 Index = static_cast<int32>(Which);
        FRuntime& State = Runtime();
        State.Volumes[Index] = FMath::Clamp(Volume, 0.f, 1.f);
        if (State.bReady) State.ApplyVolume(Index);
#endif
    }

#if WITH_DEV_AUTOMATION_TESTS
    FEngineProbe ReadEngineForTest()
    {
        FEngineProbe Probe;
#if PLATFORM_WINDOWS
        const FRuntime& State = Runtime();
        Probe.bReady = State.bReady;
        Probe.FailedStarts = State.FailedStarts;
        Probe.Wait = FMath::Max(0., State.NextStart - FPlatformTime::Seconds());
        if (!State.bReady) return Probe;
        Probe.Voices = State.Voices.Num();
        FStudioBool Paused = 0;
        if (State.Master)
        {
            State.Api.BusGetVolume(State.Master, &Probe.Volumes[0], nullptr);
            Probe.bSilenced = State.Api.BusGetPaused(State.Master, &Paused) == 0 && Paused != 0;
        }
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(VolumeGroups); ++Index)
            if (State.Groups[Index]) State.Api.VcaGetVolume(State.Groups[Index], &Probe.Volumes[Index + 1], nullptr);
#endif
        return Probe;
    }

    void FailStartsForTest(int32 Count)
    {
#if PLATFORM_WINDOWS
        FRuntime& State = Runtime();
        State.Shutdown();
        State.StartsToFail = Count;
        State.FailedStarts = 0;
        State.NextStart = 0.;
#endif
    }
#endif

    bool Emit(UWorld* World, const TCHAR* Name, const FPlayOptions& Options)
    {
#if PLATFORM_WINDOWS
        const TCHAR* Path = ResolveEvent(Name);
        if (!Path || !Runtime().Init()) return false;
        // While the window is away nobody hears it. Under the held bus it would wait, and start with all the others when the window is back.
        return Runtime().bSilenced || Runtime().Start(World, Path, Options, true).IsSet();
#else
        return false;
#endif
    }

    FVoice StartVoice(UWorld* World, const TCHAR* Name, const FPlayOptions& Options)
    {
#if PLATFORM_WINDOWS
        const TCHAR* Path = ResolveEvent(Name);
        if (World && Path && Runtime().Init()) return Runtime().Start(World, Path, Options, false);
#endif
        return {};
    }

    bool IsVoicePlaying(FVoice Voice)
    {
#if PLATFORM_WINDOWS
        FRuntime& State = Runtime();
        if (auto* Event = State.FindVoice(Voice))
        {
            EPlayback Current = EPlayback::Stopped;
            return State.Api.EventGetState(Event, &Current) == 0 && Current != EPlayback::Stopped;
        }
#endif
        return false;
    }

    TOptional<float> GetVoiceTimelineSeconds(FVoice Voice)
    {
#if PLATFORM_WINDOWS
        FRuntime& State = Runtime();
        if (auto* Event = State.FindVoice(Voice))
        {
            int32 Milliseconds = 0;
            if (State.Api.EventGetTimelinePosition(Event, &Milliseconds) == 0 && Milliseconds >= 0)
                return static_cast<float>(Milliseconds) * .001f;
        }
#endif
        return {};
    }

    bool SetVoiceEmitter(FVoice Voice, const FEmitter& Emitter)
    {
#if PLATFORM_WINDOWS
        if (auto* Event = Runtime().FindVoice(Voice)) return Runtime().ApplyEmitter(Event, Emitter);
#endif
        return false;
    }

    bool SetVoiceParameter(FVoice Voice, const FParameter& Parameter)
    {
#if PLATFORM_WINDOWS
        if (auto* Event = Runtime().FindVoice(Voice)) return Runtime().ApplyParameter(Event, Parameter);
#endif
        return false;
    }

    bool SetVoiceVolume(FVoice Voice, float Volume)
    {
#if PLATFORM_WINDOWS
        if (auto* Event = Runtime().FindVoice(Voice))
            return FMath::IsFinite(Volume) && Volume >= 0.0f && Runtime().Api.EventSetVolume(Event, Volume) == 0;
#endif
        return false;
    }

    bool SetVoiceDistances(FVoice Voice, float MinMetres, float MaxMetres)
    {
#if PLATFORM_WINDOWS
        FRuntime& State = Runtime();
        if (auto* Event = State.FindVoice(Voice))
        {
            constexpr int32 MinDistanceProperty = 3, MaxDistanceProperty = 4;
            const bool bMin = State.Api.EventSetProperty(Event, MinDistanceProperty, MinMetres) == 0;
            const bool bMax = State.Api.EventSetProperty(Event, MaxDistanceProperty, MaxMetres) == 0;
            return bMin && bMax;
        }
#endif
        return false;
    }

    bool SetVoicePaused(FVoice Voice, bool bPaused)
    {
#if PLATFORM_WINDOWS
        if (auto* Event = Runtime().FindVoice(Voice)) return Runtime().Api.EventSetPaused(Event, bPaused) == 0;
#endif
        return false;
    }

    bool KeyOffVoice(FVoice Voice)
    {
#if PLATFORM_WINDOWS
        if (auto* Event = Runtime().FindVoice(Voice)) return Runtime().Api.EventKeyOff(Event) == 0;
#endif
        return false;
    }

    bool StopVoice(FVoice& Voice, bool bImmediate)
    {
#if PLATFORM_WINDOWS
        return Runtime().Stop(Voice, bImmediate);
#else
        Voice.Reset();
        return false;
#endif
    }

    bool InspectEvent(const TCHAR* Name, FEventInfo& OutInfo)
    {
        OutInfo = {};
#if PLATFORM_WINDOWS
        const TCHAR* Path = ResolveEvent(Name);
        return Path && Runtime().Init() && Runtime().Inspect(Path, OutInfo);
#else
        return false;
#endif
    }

    bool SetListener(UWorld* World, const FEmitter& Listener, TOptional<FVector> AttenuationPosition)
    {
#if PLATFORM_WINDOWS
        FRuntime& State = Runtime();
        if (!World || !ValidEmitter(Listener) || (AttenuationPosition.IsSet() && AttenuationPosition->ContainsNaN()) ||
            !State.Init()) return false;
        const FStudioAttributes Attributes = ToStudio(Listener);
        const FStudioVector Attenuation = ToStudio(AttenuationPosition.Get(Listener.Position), 0.01);
        return State.Api.SystemSetListener(State.System, 0, &Attributes, AttenuationPosition.IsSet() ? &Attenuation : nullptr) == 0;
#else
        return false;
#endif
    }

    bool SetGlobalParameter(UWorld* World, const FParameter& Parameter)
    {
#if PLATFORM_WINDOWS
        return World && Runtime().Init() && Runtime().SetGlobal(World, Parameter);
#else
        return false;
#endif
    }

    bool SetBusPaused(UWorld* World, const TCHAR* BusPath, bool bPaused)
    {
#if PLATFORM_WINDOWS
        if (World && Runtime().Init())
            if (auto* Bus = Runtime().FindBus(World, BusPath)) return Runtime().Api.BusSetPaused(Bus, bPaused) == 0;
#endif
        return false;
    }

#if PLATFORM_WINDOWS && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    bool ReadBusMixForTest(UWorld& World, const TCHAR* BusPath, bool& bPaused, float& Volume)
    {
        auto& Studio = Runtime();
        if (!Studio.Init()) return false;
        auto* Bus = Studio.FindBus(&World, BusPath);
        if (!Bus) return false;
        FStudioBool Paused = 0;
        float FinalVolume = 0.f;
        if (Studio.Api.BusGetPaused(Bus, &Paused) != 0 || Studio.Api.BusGetVolume(Bus, &Volume, &FinalVolume) != 0)
            return false;
        bPaused = Paused != 0;
        return true;
    }

    bool ReadScreenVoicesForTest(UWorld& World, const TCHAR* Path, TArray<FScreenVoiceProbe>& Result)
    {
        Result.Reset();
        auto& Studio = Runtime();
        if (!Studio.Init()) return false;
        auto* Description = Studio.FindEvent(Path);
        if (!Description || Studio.Api.SystemUpdate(Studio.System) != 0) return false;

        FResult (*Flush)(FStudioSystem*) = nullptr;
        FResult (*GetDescription)(FStudioEventInstance*, FStudioEventDescription**) = nullptr;
        FResult (*GetEmitter)(FStudioEventInstance*, FStudioAttributes*) = nullptr;
        FResult (*GetVolume)(FStudioEventInstance*, float*, float*) = nullptr;
        FResult (*GetProperty)(FStudioEventInstance*, int32, float*) = nullptr;
        FResult (*GetParameter)(FStudioEventInstance*, const char*, float*, float*) = nullptr;
        FResult (*GetPaused)(FStudioEventInstance*, FStudioBool*) = nullptr;
        if (!FStudioApi::LoadExport(Studio.Dll, Flush, TEXT("FMOD_Studio_System_FlushCommands")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetDescription, TEXT("FMOD_Studio_EventInstance_GetDescription")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetEmitter, TEXT("FMOD_Studio_EventInstance_Get3DAttributes")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetVolume, TEXT("FMOD_Studio_EventInstance_GetVolume")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetProperty, TEXT("FMOD_Studio_EventInstance_GetProperty")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetParameter, TEXT("FMOD_Studio_EventInstance_GetParameterByName")) ||
            !FStudioApi::LoadExport(Studio.Dll, GetPaused, TEXT("FMOD_Studio_EventInstance_GetPaused")) ||
            Flush(Studio.System) != 0) return false;

        const bool bBeacon = FCString::Strcmp(Path, TEXT("event:/Screen/TitleTV")) == 0;
        for (const auto& Pair : Studio.Voices)
        {
            if (Pair.Value.Owner.Get() != &World) continue;
            auto* Instance = Pair.Value.Instance;
            FStudioEventDescription* Actual = nullptr;
            if (GetDescription(Instance, &Actual) != 0 || Actual != Description) continue;
            FScreenVoiceProbe Probe;
            FStudioAttributes At{};
            EPlayback State = EPlayback::Stopped;
            FStudioBool Paused = 0;
            float Smoothed = 0.f;
            if (GetEmitter(Instance, &At) != 0 || GetVolume(Instance, &Probe.Volume, &Smoothed) != 0 ||
                GetPaused(Instance, &Paused) != 0 || Studio.Api.EventGetState(Instance, &State) != 0 ||
                Studio.Api.EventGetTimelinePosition(Instance, &Probe.TimelineMilliseconds) != 0) return false;
            if (bBeacon &&
                (GetProperty(Instance, 3, &Probe.MinMetres) != 0 || GetProperty(Instance, 4, &Probe.MaxMetres) != 0 ||
                    GetParameter(Instance, "BeaconGain", &Probe.GainDb, &Smoothed) != 0 ||
                    GetParameter(Instance, "BeaconCutoff", &Probe.CutoffHz, &Smoothed) != 0)) return false;
            Probe.Id = Pair.Key;
            Probe.Emitter = FVector(At.Position.Z, At.Position.X, At.Position.Y) * 100.;
            Probe.bPaused = Paused != 0;
            Probe.bPlaying = State == EPlayback::Playing || State == EPlayback::Sustaining || State == EPlayback::Starting;
            Result.Add(Probe);
        }
        return true;
    }
#endif

    bool StopBusEvents(UWorld* World, const TCHAR* BusPath, bool bImmediate)
    {
#if PLATFORM_WINDOWS
        if (World && Runtime().Init())
            if (auto* Bus = Runtime().FindBus(World, BusPath))
                return Runtime().Api.BusStopAll(Bus, bImmediate ? EStop::Immediate : EStop::FadeOut) == 0;
#endif
        return false;
    }

    bool SetBusVolume(UWorld* World, const TCHAR* BusPath, float Volume)
    {
#if PLATFORM_WINDOWS
        if (World && FMath::IsFinite(Volume) && Volume >= 0.0f && Runtime().Init())
        {
            if (BusPath && FCString::Strcmp(BusPath, TEXT("bus:/")) == 0) return Runtime().SetCurtain(World, Volume);
            if (auto* Bus = Runtime().FindBus(World, BusPath)) return Runtime().Api.BusSetVolume(Bus, Volume) == 0;
        }
#endif
        return false;
    }
}
