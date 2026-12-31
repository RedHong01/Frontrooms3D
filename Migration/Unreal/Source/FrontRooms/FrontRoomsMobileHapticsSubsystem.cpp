#include "FrontRoomsMobileHapticsSubsystem.h"

#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsWindowFocus.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/IInputInterface.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

#if PLATFORM_ANDROID
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidPlatformMisc.h"
#endif

namespace Haptics = frontrooms::migration::mobile_haptics;

#if PLATFORM_IOS
extern "C" void FrontRoomsPlayIOSHaptic(int32 Style, float Intensity);
extern "C" bool FrontRoomsIOSHapticsSupported();
#endif

namespace
{
    TAutoConsoleVariable<int32> GameplayHaptics(TEXT("FrontRooms.Touch.Haptics"), 1,
        TEXT("Enable handheld gameplay haptics."), ECVF_Default);
    TAutoConsoleVariable<int32> ControlHaptics(TEXT("FrontRooms.Touch.HapticsControls"), 1,
        TEXT("Enable handheld controls haptics."), ECVF_Default);
    TAutoConsoleVariable<int32> PreviewHaptics(TEXT("FrontRooms.Touch.HapticsPreview"), 0,
        TEXT("Emit handheld haptic events for tests, without using Windows force feedback."), ECVF_Default);

    constexpr const TCHAR* HapticPreferences = TEXT("FrontRooms.Controls");
    constexpr const TCHAR* HapticPreferenceName(bool bGameplay)
    {
        return bGameplay ? TEXT("TouchHaptics") : TEXT("TouchHapticsControls");
    }

    TAutoConsoleVariable<int32>& Preference(bool bGameplay)
    {
        return bGameplay ? GameplayHaptics : ControlHaptics;
    }

    bool IsHandheld()
    {
#if PLATFORM_IOS || PLATFORM_ANDROID
        return true;
#else
        return PreviewHaptics.GetValueOnGameThread() != 0;
#endif
    }

    // On a desktop the world's own moments rumble the controller in hand. Never a menu press, and never while the mouse is in use.
    bool PadRumbles(const UWorld* World)
    {
        using namespace FrontRoomsLookPreferences;
        return !IsHandheld() && Get(EChoice::PadRumble) != 0 && World && IsPadInUse();
    }

    Haptics::Settings Settings(const UWorld* World)
    {
        if (!IsHandheld()) return {PadRumbles(World), true, false};
        return {true, GameplayHaptics.GetValueOnGameThread() != 0, ControlHaptics.GetValueOnGameThread() != 0};
    }

    void PlayNative(Haptics::Style Style, float Intensity)
    {
#if PLATFORM_IOS
        FrontRoomsPlayIOSHaptic(static_cast<int32>(Style), Intensity);
#elif PLATFORM_ANDROID
        JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
        jobject Activity = AndroidJavaEnv::GetGameActivityThis();
        const int32 Api = FAndroidMisc::GetAndroidBuildVersion();
        if (!Env || !Activity || Api < 26 || Env->PushLocalFrame(16) < 0) return;

        jclass ActivityClass = Env->GetObjectClass(Activity);
        jmethodID GetService = ActivityClass ? Env->GetMethodID(ActivityClass, "getSystemService",
            "(Ljava/lang/String;)Ljava/lang/Object;") : nullptr;
        jstring ServiceName = Env->NewStringUTF("vibrator");
        jobject Vibrator = GetService && ServiceName ? Env->CallObjectMethod(Activity, GetService, ServiceName) : nullptr;
        if (Vibrator && !Env->ExceptionCheck())
        {
            jclass Device = Env->GetObjectClass(Vibrator);
            jclass Effects = Env->FindClass("android/os/VibrationEffect");
            if (Device && Effects && !Env->ExceptionCheck())
            {
                const int32 Weight = Style == Haptics::Style::Heavy ? 2 :
                    (Style == Haptics::Style::Medium || Style == Haptics::Style::Rigid ? 1 : 0);
                jobject Effect = nullptr;
                if (Api >= 29)
                {
                    jmethodID Predefined = Env->GetStaticMethodID(Effects, "createPredefined", "(I)Landroid/os/VibrationEffect;");
                    if (Predefined)
                    {
                        constexpr int32 Codes[] = {2, 0, 5};
                        Effect = Env->CallStaticObjectMethod(Effects, Predefined, Codes[Weight]);
                    }
                }
                else
                {
                    jmethodID HasAmplitude = Env->GetMethodID(Device, "hasAmplitudeControl", "()Z");
                    if (HasAmplitude && Env->CallBooleanMethod(Vibrator, HasAmplitude) && !Env->ExceptionCheck())
                    {
                        constexpr jlong Durations[] = {12, 22, 40};
                        const jint Amplitude = FMath::Clamp(static_cast<int32>(FMath::RoundHalfToEven(Intensity * 255.f)), 1, 255);
                        jmethodID OneShot = Env->GetStaticMethodID(Effects, "createOneShot", "(JI)Landroid/os/VibrationEffect;");
                        if (OneShot) Effect = Env->CallStaticObjectMethod(Effects, OneShot, Durations[Weight], Amplitude);
                    }
                }
                if (Effect && !Env->ExceptionCheck())
                {
                    jmethodID Vibrate = Env->GetMethodID(Device, "vibrate", "(Landroid/os/VibrationEffect;)V");
                    if (Vibrate) Env->CallVoidMethod(Vibrator, Vibrate, Effect);
                }
            }
        }
        if (Env->ExceptionCheck()) Env->ExceptionClear();
        Env->PopLocalFrame(nullptr);
#endif
    }
}

void FrontRoomsMobileHaptics::Play(UWorld* World, FMoment Moment, float Value)
{
    if (auto* Feedback = World ? World->GetSubsystem<UFrontRoomsMobileHapticsSubsystem>() : nullptr)
        Feedback->Play(Moment, Value);
}

void FrontRoomsMobileHaptics::PlayNear(UWorld* World, FVector Source, FMoment Moment, float Value)
{
    if (!Settings(World).handheld) return;
    const auto* Local = World ? World->GetFirstPlayerController() : nullptr;
    const auto* Pawn = Local && Local->IsLocalController() ? Local->GetPawn().Get() : nullptr;
    if (Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(), Source) <= FMath::Square(360.))
        Play(World, Moment, Value);
}

void FrontRoomsMobileHaptics::UpdateWindowProgress(UWorld* World, bool bGlass, float Progress)
{
    if (auto* Feedback = World ? World->GetSubsystem<UFrontRoomsMobileHapticsSubsystem>() : nullptr)
        Feedback->UpdateWindowProgress(bGlass, Progress);
}

void FrontRoomsMobileHaptics::ResetWindowProgress(UWorld* World, bool bGlass)
{
    if (auto* Feedback = World ? World->GetSubsystem<UFrontRoomsMobileHapticsSubsystem>() : nullptr)
        Feedback->ResetWindowProgress(bGlass);
}

bool FrontRoomsMobileHaptics::PreferencesAvailable()
{
#if PLATFORM_IOS
    return FrontRoomsIOSHapticsSupported();
#else
    return IsHandheld();
#endif
}

bool FrontRoomsMobileHaptics::IsEnabled(bool bGameplay)
{
    return Preference(bGameplay).GetValueOnGameThread() != 0;
}

void FrontRoomsMobileHaptics::SetEnabled(bool bGameplay, bool bEnabled)
{
    Preference(bGameplay).AsVariable()->Set(bEnabled ? 1 : 0, ECVF_SetByGameSetting);
    if (GConfig)
    {
        GConfig->SetBool(HapticPreferences, HapticPreferenceName(bGameplay), bEnabled, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void FrontRoomsMobileHaptics::DrivePad(UWorld* World, FForceFeedbackValues& Motors)
{
    if (auto* Feedback = World ? World->GetSubsystem<UFrontRoomsMobileHapticsSubsystem>() : nullptr)
        Feedback->DrivePad(Motors);
}

void UFrontRoomsMobileHapticsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (FSlateApplication::IsInitialized())
        FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &ThisClass::OnWindowActivation);
    if (!GConfig || !FrontRoomsMobileHaptics::PreferencesAvailable()) return;
    for (const bool bGameplay : {true, false})
    {
        bool bEnabled = true;
        GConfig->GetBool(HapticPreferences, HapticPreferenceName(bGameplay), bEnabled, GGameUserSettingsIni);
        Preference(bGameplay).AsVariable()->Set(bEnabled ? 1 : 0, ECVF_SetByGameSetting);
    }
}

void UFrontRoomsMobileHapticsSubsystem::Deinitialize()
{
    if (FSlateApplication::IsInitialized()) FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
    Super::Deinitialize();
}

void UFrontRoomsMobileHapticsSubsystem::OnWindowActivation(bool bActive)
{
    if (bActive || PadStopsAt < 0.) return;
    PadStopsAt = -1.;
    // The engine serves no controller while another program is in front, so the motors get their stop now or run on.
    auto& Slate = FSlateApplication::Get();
    const auto* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
    const auto Platform = Slate.GetPlatformApplication();
    if (!Local || !Platform || !Slate.GetInputInterface()) return;
    Slate.GetInputInterface()->SetForceFeedbackChannelValues(Local->GetControllerId(), FForceFeedbackValues());
    Platform->PollGameDeviceState(0.f);
}

void UFrontRoomsMobileHapticsSubsystem::UpdateWindowProgress(bool bGlass, float Progress)
{
    if (!Settings(GetWorld()).handheld) return;
    Progress = FMath::Clamp(Progress, 0.f, 1.f);
    float& Last = bGlass ? GlassBeat : PryBeat;
    if (!bGlass && Progress < Last) Last = 0.f;
    if (Progress <= 0.f || Progress - Last < .2f) return;
    Last = Progress;
    Play(FMoment::GlassBeat, Progress);
}

void UFrontRoomsMobileHapticsSubsystem::ResetWindowProgress(bool bGlass)
{
    (bGlass ? GlassBeat : PryBeat) = 0.f;
}

bool UFrontRoomsMobileHapticsSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UFrontRoomsMobileHapticsSubsystem::Play(FMoment Moment, float Value)
{
    if (!GetWorld()) return;
    Pulses.MomentAt(Moment, GetWorld()->GetRealTimeSeconds(), Settings(GetWorld()), [this](FChannel Channel, FStyle Style, float Intensity)
    {
        Dispatch(Channel, Style, Intensity);
    }, Value);
}

void UFrontRoomsMobileHapticsSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!GetWorld()) return;
    Pulses.Tick(GetWorld()->GetRealTimeSeconds(), Settings(GetWorld()), [this](FChannel Channel, FStyle Style, float Intensity)
    {
        Dispatch(Channel, Style, Intensity);
    });
}

void UFrontRoomsMobileHapticsSubsystem::Dispatch(FChannel Channel, FStyle Style, float Intensity)
{
    OnPulse.Broadcast(Channel, Style, Intensity);
    if (PadRumbles(GetWorld())) PlayPad(Style, Intensity);
    else PlayNative(Style, Intensity);
}

void UFrontRoomsMobileHapticsSubsystem::PlayPad(FStyle Style, float Intensity)
{
    // The original's pulses: the heavy motor, the light motor and how long both run.
    struct FPulse { float Heavy, Light, Seconds; };
    static constexpr FPulse Pulse[] = {
        {0.f, .2f, .03f}, {.12f, .3f, .06f}, {.4f, .5f, .1f}, {.75f, .85f, .16f}, {.15f, .6f, .05f}, {.35f, .1f, .12f}
    };
    static_assert(static_cast<int32>(FStyle::Selection) == 0 && static_cast<int32>(FStyle::Soft) == UE_ARRAY_COUNT(Pulse) - 1);
    using namespace FrontRoomsLookPreferences;
    const FPulse& Now = Pulse[static_cast<int32>(Style)];
    const float Strength = FMath::Clamp(Intensity, 0.f, 1.f) * Get(EChoice::PadRumbleStrength) * .01f;
    PadHeavy = Now.Heavy * Strength;
    PadLight = Now.Light * Strength;
    PadStopsAt = FMath::Max(PadStopsAt, GetWorld()->GetRealTimeSeconds() + Now.Seconds);
    bPadPulseSent = false;
}

void UFrontRoomsMobileHapticsSubsystem::DrivePad(FForceFeedbackValues& Motors)
{
    if (PadStopsAt < 0.) return;
    // A pulse shorter than a frame still reaches the motors for one frame.
    if ((bPadPulseSent && GetWorld()->GetRealTimeSeconds() >= PadStopsAt) || FrontRoomsWindowFocus::IsAway())
    {
        PadStopsAt = -1.;
        return;
    }
    bPadPulseSent = true;
    Motors.LeftLarge = FMath::Max(Motors.LeftLarge, PadHeavy);
    Motors.RightSmall = FMath::Max(Motors.RightSmall, PadLight);
}

TStatId UFrontRoomsMobileHapticsSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsMobileHapticsSubsystem, STATGROUP_Tickables);
}
