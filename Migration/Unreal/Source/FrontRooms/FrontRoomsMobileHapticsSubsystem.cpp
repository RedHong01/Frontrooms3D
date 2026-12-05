#include "FrontRoomsMobileHapticsSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

#if PLATFORM_ANDROID
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidPlatformMisc.h"
#endif

namespace Haptics = frontrooms::migration::mobile_haptics;

#if PLATFORM_IOS
extern "C" void FrontRoomsPlayIOSHaptic(int32 Style, float Intensity);
#endif

namespace
{
    TAutoConsoleVariable<int32> GameplayHaptics(TEXT("FrontRooms.Touch.Haptics"), 1,
        TEXT("Enable handheld gameplay haptics."), ECVF_Default);
    TAutoConsoleVariable<int32> ControlHaptics(TEXT("FrontRooms.Touch.HapticsControls"), 1,
        TEXT("Enable handheld controls haptics."), ECVF_Default);
    TAutoConsoleVariable<int32> PreviewHaptics(TEXT("FrontRooms.Touch.HapticsPreview"), 0,
        TEXT("Emit handheld haptic events for tests, without using Windows force feedback."), ECVF_Default);

    Haptics::Settings Settings()
    {
#if PLATFORM_IOS || PLATFORM_ANDROID
        constexpr bool bHandheld = true;
#else
        const bool bHandheld = PreviewHaptics.GetValueOnGameThread() != 0;
#endif
        return {bHandheld, GameplayHaptics.GetValueOnGameThread() != 0, ControlHaptics.GetValueOnGameThread() != 0};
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
    if (!Settings().handheld) return;
    const auto* Local = World ? World->GetFirstPlayerController() : nullptr;
    const auto* Pawn = Local && Local->IsLocalController() ? Local->GetPawn() : nullptr;
    if (Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(), Source) <= FMath::Square(360.))
        Play(World, Moment, Value);
}

bool UFrontRoomsMobileHapticsSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UFrontRoomsMobileHapticsSubsystem::Play(FMoment Moment, float Value)
{
    if (!GetWorld()) return;
    Pulses.MomentAt(Moment, GetWorld()->GetRealTimeSeconds(), Settings(), [this](FChannel Channel, FStyle Style, float Intensity)
    {
        Dispatch(Channel, Style, Intensity);
    }, Value);
}

void UFrontRoomsMobileHapticsSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!GetWorld()) return;
    Pulses.Tick(GetWorld()->GetRealTimeSeconds(), Settings(), [this](FChannel Channel, FStyle Style, float Intensity)
    {
        Dispatch(Channel, Style, Intensity);
    });
}

void UFrontRoomsMobileHapticsSubsystem::Dispatch(FChannel Channel, FStyle Style, float Intensity)
{
    OnPulse.Broadcast(Channel, Style, Intensity);
    PlayNative(Style, Intensity);
}

TStatId UFrontRoomsMobileHapticsSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsMobileHapticsSubsystem, STATGROUP_Tickables);
}
