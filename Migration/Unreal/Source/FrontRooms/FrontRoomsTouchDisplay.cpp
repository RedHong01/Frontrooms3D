#include "FrontRoomsTouchDisplay.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

#if PLATFORM_ANDROID
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidWindow.h"
#elif PLATFORM_IOS
extern "C" void FrontRoomsIOSDeferRightEdge(bool bDefer);
#endif

namespace
{
    TAutoConsoleVariable<int32> TouchHudPreview(TEXT("FrontRooms.Touch.HudPreview"), 0,
        TEXT("Enable the handheld touch HUD on desktop for the local viewport."));
    TAutoConsoleVariable<int32> TouchFloatingStick(TEXT("FrontRooms.Touch.FloatingStick"), 1,
        TEXT("1 starts the touch stick at the finger; 0 uses the fixed safe-area control."));
    TAutoConsoleVariable<int32> TouchRunWithStick(TEXT("FrontRooms.Touch.RunWithStick"), 1,
        TEXT("1 runs beyond the touch stick; 0 uses the separate RUN button."));
    TAutoConsoleVariable<int32> TouchScale(TEXT("FrontRooms.Touch.Scale"), 100,
        TEXT("Handheld touch control size percentage."));
    TAutoConsoleVariable<int32> TouchOpacity(TEXT("FrontRooms.Touch.Opacity"), 34,
        TEXT("Handheld touch control opacity percentage."));

    TAutoConsoleVariable<int32> TouchLookSpeed(TEXT("FrontRooms.Touch.LookSpeed"), 100,
        TEXT("Scale the handheld camera angle per point of touch drag."));

    constexpr TCHAR ControlsSection[] = TEXT("FrontRooms.Touch");

    TAutoConsoleVariable<int32> TouchGyroLook(TEXT("FrontRooms.Touch.GyroLook"), 0,
        TEXT("Handheld gyro look: 0 off, 1 while touching, 2 always."));

#if WITH_DEV_AUTOMATION_TESTS
    TOptional<FVector2D> TestGyroscopeRate;
    FrontRoomsTouchDisplay::EGyroLookMode TestGyroMode = FrontRoomsTouchDisplay::EGyroLookMode::Off;
#endif

#if PLATFORM_ANDROID
    jmethodID AndroidGyroscopeMethod(JNIEnv* Env, jobject Activity, const char* Name, const char* Signature)
    {
        jclass Class = Env->GetObjectClass(Activity);
        const jmethodID Method = Class ? Env->GetMethodID(Class, Name, Signature) : nullptr;
        if (Class) Env->DeleteLocalRef(Class);
        if (Env->ExceptionCheck()) Env->ExceptionClear();
        return Method;
    }
#endif

    bool HasGyroscope()
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (TestGyroscopeRate.IsSet()) return true;
#endif
#if PLATFORM_ANDROID
        JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
        jobject Activity = AndroidJavaEnv::GetGameActivityThis();
        if (!Env || !Activity) return false;
        static const jmethodID Method = AndroidGyroscopeMethod(Env, Activity, "AndroidThunkJava_FrontRoomsHasGyro", "()Z");
        static const bool bAvailable = Method && Env->CallBooleanMethod(Activity, Method);
        return bAvailable;
#elif PLATFORM_IOS
        return FrontRoomsTouchDisplay::IOS::HasGyroscope();
#else
        return false;
#endif
    }

    int32 NormalizeGyroLook(int32 Mode)
    {
        return FMath::Clamp(Mode, static_cast<int32>(FrontRoomsTouchDisplay::EGyroLookMode::Off),
            static_cast<int32>(FrontRoomsTouchDisplay::EGyroLookMode::Always));
    }

    struct FControlOption
    {
        TAutoConsoleVariable<int32>& Variable;
        const TCHAR* Key;
        int32 DefaultValue;
        TConstArrayView<int32> Stops;

        int32 Normalize(int32 Value) const
        {
            if (Stops.IsEmpty()) return Value != 0;
            int32 Best = Stops[0];
            for (int32 Stop : Stops)
            {
                // Unity keeps the lower stop on a tie.
                if (FMath::Abs(int64(Value) - Stop) < FMath::Abs(int64(Value) - Best)) Best = Stop;
            }
            return Best;
        }

        void Apply(int32 Value) const
        {
            Variable->Set(Value, ECVF_SetByGameSetting);
        }
    };

    const FControlOption ControlOptions[] = {
        {TouchFloatingStick, TEXT("FloatingStick"), 1, {}},
        {TouchRunWithStick, TEXT("SprintSocket"), 1, {}},
        {TouchScale, TEXT("Scale"), 100, FrontRoomsTouchDisplay::SizeStops},
        {TouchOpacity, TEXT("Opacity"), 34, FrontRoomsTouchDisplay::OpacityStops},
        {TouchLookSpeed, TEXT("LookSpeed"), 100, FrontRoomsTouchDisplay::LookSpeedStops}
    };

#if PLATFORM_IOS || (WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS)
    bool ContainsRegion(const FVector4f& Outer, const FVector4f& Inner)
    {
        return Outer != Inner && Inner.X >= Outer.X && Inner.Y >= Outer.Y &&
            Inner.Z < Outer.Z && Inner.W < Outer.W;
    }

    bool OverlapsRegion(const FVector4f& A, const FVector4f& B)
    {
        return A.X < B.Z && A.Z > B.X && A.Y < B.W && A.W > B.Y;
    }

    // FrontRoomsHandheld.ComputeShape keeps local hardware obstructions distinct from its rectangular safe area.
    void ApplyIOSShape(FrontRoomsTouchDisplay::FViewport& Viewport,
        const FrontRoomsTouchDisplay::FNativeRegions& Occlusions, int32 Orientation, float& HomeInset)
    {
        using namespace FrontRoomsTouchDisplay;
        for (const FVector4f& Region : Occlusions)
        {
            if (!Occlusions.ContainsByPredicate([&](const FVector4f& Other) { return ContainsRegion(Region, Other); }))
                Viewport.Cutouts.Add(Region);
        }

        const float Width = static_cast<float>(Viewport.Points.X);
        const float Height = static_cast<float>(Viewport.Points.Y);
        const bool bLandscape = Orientation == 3 || Orientation == 4;
        const auto FillsDisplay = [Width, Height, bLandscape](float PortraitWidth, float PortraitHeight)
        {
            return FMath::Abs(Width - (bLandscape ? PortraitHeight : PortraitWidth)) < 1.f &&
                FMath::Abs(Height - (bLandscape ? PortraitWidth : PortraitHeight)) < 1.f;
        };
        const bool bOuter = FillsDisplay(466.f, 678.f);
        const bool bInner = FillsDisplay(669.f, 951.f);
        if (!bOuter && !bInner) return;

        FCutouts Explainers;
        for (const FVector4f& Region : Occlusions) Explainers.Add(Region);
        if (bOuter && Orientation >= 1 && Orientation <= 4)
        {
            // iOS folds the always-present outer camera into one whole edge's safe inset.
            constexpr float CameraX = 466.f - 47.83f, CameraY = 47.83f, Radius = 18.5f;
            FVector2f TopLeftPoint(CameraX, CameraY);
            FVector4f FallbackCorners(8, 59, 8, 59);
            switch (Orientation)
            {
                case 2:
                    TopLeftPoint = FVector2f(466.f - CameraX, 678.f - CameraY);
                    FallbackCorners = FVector4f(59, 8, 59, 8);
                    break;
                case 3:
                    TopLeftPoint = FVector2f(CameraY, 466.f - CameraX);
                    FallbackCorners = FVector4f(8, 8, 59, 59);
                    break;
                case 4:
                    TopLeftPoint = FVector2f(678.f - CameraY, CameraX);
                    FallbackCorners = FVector4f(59, 59, 8, 8);
                    break;
                default:
                    break;
            }
            if (Viewport.CornerPoints == FVector4f(0, 0, 0, 0)) Viewport.CornerPoints = FallbackCorners;
            const float CentreY = Height - TopLeftPoint.Y;
            const FVector4f Camera(TopLeftPoint.X - Radius, CentreY - Radius,
                TopLeftPoint.X + Radius, CentreY + Radius);
            if (!Viewport.Cutouts.ContainsByPredicate([&](const FVector4f& Region) { return OverlapsRegion(Region, Camera); }))
                Viewport.Cutouts.Add(Camera);
            Explainers.Add(Camera);
        }

        FMargin& Bleed = Viewport.BleedInsets;
        bool bBottomBand = false;
        for (const FVector4f& Region : Explainers)
        {
            const float RegionWidth = Region.Z - Region.X;
            const float RegionHeight = Region.W - Region.Y;
            if (Bleed.Left > .5f && Region.Z <= Bleed.Left + 1.f && RegionHeight < Height * .45f) Bleed.Left = 0.f;
            if (Bleed.Right > .5f && Region.X >= Width - Bleed.Right - 1.f && RegionHeight < Height * .45f) Bleed.Right = 0.f;
            if (Bleed.Top > .5f && Region.Y >= Height - Bleed.Top - 1.f && RegionWidth < Width * .45f) Bleed.Top = 0.f;
            if (Bleed.Bottom > .5f && Region.W <= Bleed.Bottom + 1.f && RegionWidth < Width * .45f) bBottomBand = true;
        }
        if (bBottomBand) Bleed.Bottom = FMath::Min(Bleed.Bottom, HomeInset);
        else if (Bleed.Bottom > .5f && bOuter) HomeInset = Bleed.Bottom;
    }
#endif

#if PLATFORM_ANDROID
    float ReadAndroidDisplayDensity()
    {
        JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
        jobject Activity = AndroidJavaEnv::GetGameActivityThis();
        if (!Env || !Activity || Env->PushLocalFrame(8) < 0) return 0.f;

        const auto ReadObject = [Env](jobject Instance, const char* Name, const char* Sig) -> jobject
        {
            if (!Instance || Env->ExceptionCheck()) return nullptr;
            jclass Type = Env->GetObjectClass(Instance);
            if (jmethodID Method = Type ? Env->GetMethodID(Type, Name, Sig) : nullptr)
                return Env->CallObjectMethod(Instance, Method);
            return nullptr;
        };
        jobject Resources = ReadObject(Activity, "getResources", "()Landroid/content/res/Resources;");
        jobject Metrics = ReadObject(Resources, "getDisplayMetrics", "()Landroid/util/DisplayMetrics;");
        jclass Type = Metrics && !Env->ExceptionCheck() ? Env->GetObjectClass(Metrics) : nullptr;
        jfieldID Field = Type ? Env->GetFieldID(Type, "density", "F") : nullptr;
        const float Density = Field ? Env->GetFloatField(Metrics, Field) : 0.f;
        if (Env->ExceptionCheck()) Env->ExceptionClear();
        Env->PopLocalFrame(nullptr);
        return Density;
    }

    bool AndroidPrefersReducedMotion()
    {
        static double NextPoll = 0.;
        static bool bReduced = false;
        const double Now = FPlatformTime::Seconds();
        if (Now < NextPoll) return bReduced;
        NextPoll = Now + 1.;

        JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
        jobject Activity = AndroidJavaEnv::GetGameActivityThis();
        if (!Env || !Activity || Env->PushLocalFrame(4) < 0) return bReduced;
        const jclass Game = Env->GetObjectClass(Activity);
        const jmethodID Read = Game ? Env->GetMethodID(Game, "AndroidThunkJava_FrontRoomsReduceMotion", "()Z") : nullptr;
        bReduced = Read && Env->CallBooleanMethod(Activity, Read) == JNI_TRUE;
        if (Env->ExceptionCheck())
        {
            Env->ExceptionClear();
            bReduced = false;
        }
        Env->PopLocalFrame(nullptr);
        return bReduced;
    }

    void AndroidClaimRightEdge(const FIntRect& Pixels)
    {
        static TOptional<FIntRect> Applied;
        if (Applied && Applied.GetValue() == Pixels) return;
        JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
        jobject Activity = AndroidJavaEnv::GetGameActivityThis();
        if (!Env || !Activity || Env->PushLocalFrame(4) < 0) return;
        jclass Game = Env->GetObjectClass(Activity);
        jmethodID SetExclusion = Game ? Env->GetMethodID(Game, "AndroidThunkJava_FrontRoomsClaimRightEdge", "(IIII)V") : nullptr;
        if (SetExclusion)
        {
            Env->CallVoidMethod(Activity, SetExclusion, Pixels.Min.X, Pixels.Min.Y, Pixels.Max.X, Pixels.Max.Y);
            if (!Env->ExceptionCheck()) Applied = Pixels;
        }
        if (Env->ExceptionCheck()) Env->ExceptionClear();
        Env->PopLocalFrame(nullptr);
    }

    float AndroidPixelsPerPoint(FVector2D Pixels)
    {
        static float Density = 0.f;
        if (Density <= .5f)
        {
            Density = ReadAndroidDisplayDensity();
            if (Density <= .5f) return 1.f;
        }

        int32 Width = 0, Height = 0;
        FAndroidWindow::CalculateSurfaceSize(Width, Height);
        const double SurfaceDiagonal = FVector2D(Width, Height).Size();
        return SurfaceDiagonal > 0. && !Pixels.IsZero() ?
            FMath::Max(.01f, static_cast<float>(Density * Pixels.Size() / SurfaceDiagonal)) : Density;
    }
#endif
}

frontrooms::migration::phoneMotion::GlassViewport FrontRoomsTouchDisplay::PhoneViewport(FVector2D Pixels)
{
    const FViewport Display = Query(Pixels);
    const float Scale = Display.PixelsPerPoint;
    const FMargin Inset = Display.BleedInsets * Scale;
    double Ppi = Display.IsLarge() ? 132. * Scale : 153. * Scale;
#if PLATFORM_ANDROID
    Ppi = 160. * Scale;
#elif PLATFORM_IOS
    int32 Density = 0;
    if (Display.NativeDisplayScale > 0.f &&
        FPlatformApplicationMisc::GetPhysicalScreenDensity(Density) != EScreenPhysicalAccuracy::Unknown && Density > 0)
        Ppi = Density * Scale / Display.NativeDisplayScale;
#endif
    frontrooms::migration::phoneMotion::GlassViewport View{
        Pixels.X, Pixels.Y, Inset.Left, Inset.Bottom, Inset.Right, Inset.Top, Ppi, Display.bHandheld,
        Display.bHandheld && (Display.IsLarge() || !Display.bTabletHardware), Scale};
    View.bottomRightCornerPoints = Display.CornerPoints.Y;
    for (const FVector4f& Region : Display.Cutouts)
    {
        if (View.ownedCutoutCount >= static_cast<int32>(View.ownedCutouts.size())) break;
        View.ownedCutouts[View.ownedCutoutCount++] = {Region.X, Region.Y, Region.Z, Region.W};
    }
    return View;
}

void FrontRoomsTouchDisplay::LoadControlPreferences()
{
    for (const auto& Option : ControlOptions)
    {
        int32 Value = Option.DefaultValue;
        if (GConfig)
        {
            if (Option.Stops.IsEmpty())
            {
                bool bOn = Value != 0;
                GConfig->GetBool(ControlsSection, Option.Key, bOn, GGameUserSettingsIni);
                Value = bOn;
            }
            else GConfig->GetInt(ControlsSection, Option.Key, Value, GGameUserSettingsIni);
        }
        Option.Apply(Option.Normalize(Value));
    }
    if (HasGyroscope())
    {
        int32 Mode = static_cast<int32>(EGyroLookMode::Off);
        if (GConfig) GConfig->GetInt(ControlsSection, TEXT("Gyro"), Mode, GGameUserSettingsIni);
        TouchGyroLook->Set(NormalizeGyroLook(Mode), ECVF_SetByGameSetting);
    }
}

FrontRoomsTouchDisplay::FControlPreferences FrontRoomsTouchDisplay::ControlPreferences()
{
    return {ControlPreference(EControlPreference::FloatingStick) != 0,
        ControlPreference(EControlPreference::RunWithStick) != 0,
        ControlPreference(EControlPreference::Scale), ControlPreference(EControlPreference::Opacity)};
}

int32 FrontRoomsTouchDisplay::ControlPreference(EControlPreference Setting)
{
    const auto& Option = ControlOptions[static_cast<uint8>(Setting)];
    return Option.Normalize(Option.Variable.GetValueOnGameThread());
}

void FrontRoomsTouchDisplay::SaveControlPreference(EControlPreference Setting, int32 Value)
{
    const auto& Option = ControlOptions[static_cast<uint8>(Setting)];
    Value = Option.Normalize(Value);
    Option.Apply(Value);
    if (!GConfig) return;
    if (Option.Stops.IsEmpty()) GConfig->SetBool(ControlsSection, Option.Key, Value != 0, GGameUserSettingsIni);
    else GConfig->SetInt(ControlsSection, Option.Key, Value, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

TOptional<FrontRoomsTouchDisplay::EGyroLookMode> FrontRoomsTouchDisplay::GyroLookPreference()
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestGyroscopeRate.IsSet()) return TestGyroMode;
#endif
    if (!HasGyroscope()) return {};
    return static_cast<EGyroLookMode>(NormalizeGyroLook(TouchGyroLook.GetValueOnGameThread()));
}

void FrontRoomsTouchDisplay::SaveGyroLookPreference(EGyroLookMode Mode)
{
    if (!HasGyroscope()) return;

    const int32 Value = NormalizeGyroLook(static_cast<int32>(Mode));
#if WITH_DEV_AUTOMATION_TESTS
    if (TestGyroscopeRate.IsSet())
    {
        TestGyroMode = static_cast<EGyroLookMode>(Value);
        return;
    }
#endif
    TouchGyroLook->Set(Value, ECVF_SetByGameSetting);
    if (!GConfig) return;
    GConfig->SetInt(ControlsSection, TEXT("Gyro"), Value, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

TOptional<FVector2D> FrontRoomsTouchDisplay::ReadGyroscope(bool bTracking)
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestGyroscopeRate.IsSet()) return bTracking ? TestGyroscopeRate : TOptional<FVector2D>{};
#endif
#if PLATFORM_ANDROID
    JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
    jobject Activity = AndroidJavaEnv::GetGameActivityThis();
    if (!Env || !Activity) return {};
    static const jmethodID Method = AndroidGyroscopeMethod(Env, Activity, "AndroidThunkJava_FrontRoomsGyroRate", "(Z)[F");
    if (!Method) return {};
    auto Sample = static_cast<jfloatArray>(Env->CallObjectMethod(Activity, Method, static_cast<jboolean>(bTracking)));
    if (!Sample) return {};

    jfloat Values[3]{};
    Env->GetFloatArrayRegion(Sample, 0, UE_ARRAY_COUNT(Values), Values);
    Env->DeleteLocalRef(Sample);

    using namespace frontrooms::migration::touchGameplay;
    const auto Rotation = static_cast<ScreenRotation>(static_cast<int32>(Values[2])); // Android Surface.ROTATION_0/90/180/270.
    const auto Rate = ScreenAngularVelocity({Values[0], Values[1]}, Rotation);
    return FVector2D(Rate.x, Rate.y);
#elif PLATFORM_IOS
    return IOS::ReadGyroscope(bTracking);
#else
    return {};
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
void FrontRoomsTouchDisplay::SetGyroscopeForTest(TOptional<FVector2D> ScreenRadiansPerSecond, EGyroLookMode Mode)
{
    TestGyroscopeRate = ScreenRadiansPerSecond;
    TestGyroMode = Mode;
}
#endif

bool FrontRoomsTouchDisplay::WantsTouchControls()
{
    return PLATFORM_IOS || PLATFORM_ANDROID || TouchHudPreview.GetValueOnGameThread() != 0;
}

bool FrontRoomsTouchDisplay::PrefersReducedMotion()
{
    const auto* CameraMotion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (CameraMotion && CameraMotion->GetFloat() <= 0.f) return true;

#if WITH_DEV_AUTOMATION_TESTS
    static const bool bPreviewOS = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPreviewOSReduceMotion"));
    if (bPreviewOS) return true;
#endif

#if PLATFORM_IOS
    return IOS::ReadMetrics().bReduceMotion;
#elif PLATFORM_ANDROID
    return AndroidPrefersReducedMotion();
#else
    return false;
#endif
}

float FrontRoomsTouchDisplay::PreferredBodyPointSize()
{
#if PLATFORM_IOS
    const float Points = IOS::ReadMetrics().PreferredBodyPointSize;
    return Points > 0.f ? Points : 17.f;
#else
    return 17.f;
#endif
}

FrontRoomsTouchDisplay::FViewport FrontRoomsTouchDisplay::Query(FVector2D Pixels)
{
    FViewport Viewport;
#if PLATFORM_IOS
    const auto Native = IOS::ReadMetrics();
    Viewport.bHandheld = true;
    Viewport.bTabletHardware = Native.bTablet;
    Viewport.NativeDisplayScale = Native.DisplayScale;
    if (Native.Points.Y > 0. && Pixels.Y > 0.)
        Viewport.PixelsPerPoint = FMath::Max(.01f, static_cast<float>(Pixels.Y / Native.Points.Y));
    else if (Native.DisplayScale > 0.f) Viewport.PixelsPerPoint = Native.DisplayScale;
#elif PLATFORM_ANDROID
    Viewport.bHandheld = true;
    Viewport.PixelsPerPoint = AndroidPixelsPerPoint(Pixels);
#else
    static const float PreviewScale = []
    {
        float Scale = 0.f;
        FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsTouchPointScale="), Scale);
        return Scale;
    }();
    Viewport.bHandheld = PreviewScale > 0.f;
    if (Viewport.bHandheld) Viewport.PixelsPerPoint = FMath::Max(.01f, PreviewScale);
#endif

    Viewport.Points = Pixels / Viewport.PixelsPerPoint;
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
    // Match the insets of the landscape iPhone 16 Pro source reference for the Windows audit.
    if (Viewport.bHandheld && Viewport.Points.X > Viewport.Points.Y &&
        FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestIPhone16ProSafeArea")))
    {
        Viewport.Insets = Viewport.BleedInsets = FMargin(62.f, 0.f, 62.f, 21.f);
        return Viewport;
    }
#endif
#if PLATFORM_IOS
    if (Native.bInsetsValid && Viewport.Points.GetMin() > 0.)
    {
        static float HomeInset = 34.f;
        Viewport.Insets = Viewport.BleedInsets = Native.Insets;
        Viewport.CornerPoints = Native.Corners;
        Viewport.Divisions = Native.Divisions;
        ApplyIOSShape(Viewport, Native.Occlusions, Native.Orientation, HomeInset);
        return Viewport;
    }
#endif
    if (Viewport.bHandheld && FSlateApplication::IsInitialized())
    {
        auto& Slate = FSlateApplication::Get();
        FDisplayMetrics Metrics;
        Slate.GetCachedDisplayMetrics(Metrics);
        const FVector2D DisplayPixels(Metrics.PrimaryDisplayWidth, Metrics.PrimaryDisplayHeight);
        if (DisplayPixels.GetMin() > 0.)
        {
            FMargin SafePixels;
            Slate.GetSafeZoneSize(SafePixels, DisplayPixels);
            const FVector2D ToPoints = Viewport.Points / DisplayPixels;
            Viewport.Insets = FMargin(
                static_cast<float>(SafePixels.Left * ToPoints.X), static_cast<float>(SafePixels.Top * ToPoints.Y),
                static_cast<float>(SafePixels.Right * ToPoints.X), static_cast<float>(SafePixels.Bottom * ToPoints.Y));
        }
    }
    Viewport.BleedInsets = Viewport.Insets;
    return Viewport;
}

void FrontRoomsTouchDisplay::ClaimRightEdge(frontrooms::migration::phoneTouch::Rect Band, float FrameHeight, float UseRow)
{
#if PLATFORM_ANDROID
    if (Band.right <= Band.left || Band.top <= Band.bottom)
    {
        ClearRightEdge();
        return;
    }
    constexpr float MaxHeightDp = 200.f;
    const float Height = FMath::Min(Band.top - Band.bottom, MaxHeightDp);
    const float Foot = FMath::Clamp(UseRow - .5f * Height, Band.bottom, Band.top - Height);
    const float Density = AndroidPixelsPerPoint(FVector2D::ZeroVector);
    AndroidClaimRightEdge(FIntRect(
        FMath::FloorToInt32(Band.left * Density), FMath::FloorToInt32((FrameHeight - Foot - Height) * Density),
        FMath::CeilToInt32(Band.right * Density), FMath::CeilToInt32((FrameHeight - Foot) * Density)));
#elif PLATFORM_IOS
    FrontRoomsIOSDeferRightEdge(Band.right > Band.left && Band.top > Band.bottom);
#endif
}

void FrontRoomsTouchDisplay::ClearRightEdge()
{
#if PLATFORM_ANDROID
    AndroidClaimRightEdge(FIntRect(0, 0, 0, 0));
#elif PLATFORM_IOS
    FrontRoomsIOSDeferRightEdge(false);
#endif
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchDisplayShapeTest, "FrontRooms.Touch.DisplayShape",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchDisplayShapeTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsTouchDisplay;
    float HomeInset = 34.f;
    const auto MakeViewport = [](FVector2D Points, FMargin Insets)
    {
        FrontRoomsTouchDisplay::FViewport View;
        View.Points = Points;
        View.Insets = View.BleedInsets = Insets;
        return View;
    };

    auto Portrait = MakeViewport({466, 678}, FMargin(0, 82, 0, 28));
    ApplyIOSShape(Portrait, {}, 1, HomeInset);
    TestEqual(TEXT("UIKit safe inset stays available for non-bleeding controls"), Portrait.Insets.Top, 82.f);
    TestEqual(TEXT("Outer camera frees its top band for full-bleed phone layout"), Portrait.BleedInsets.Top, 0.f);
    TestEqual(TEXT("A separate home inset survives the camera band"), Portrait.BleedInsets.Bottom, 28.f);
    TestEqual(TEXT("Portrait corners are bottom-left, bottom-right, top-left, top-right"),
        Portrait.CornerPoints, FVector4f(8, 59, 8, 59));
    if (!TestEqual(TEXT("An outer camera is represented exactly once"), Portrait.Cutouts.Num(), 1)) return false;
    TestTrue(TEXT("The measured outer portrait camera is 37 points wide near the top-right"),
        FVector4f(399.67f, 611.67f, 436.67f, 648.67f).Equals(Portrait.Cutouts[0], .01f));

    auto UpsideDown = MakeViewport({466, 678}, FMargin(0, 0, 0, 82));
    ApplyIOSShape(UpsideDown, {}, 2, HomeInset);
    TestEqual(TEXT("A bottom camera keeps the most recent unobscured home inset"), UpsideDown.BleedInsets.Bottom, 28.f);
    TestEqual(TEXT("The hinge-side corners rotate with the outer display"),
        UpsideDown.CornerPoints, FVector4f(59, 8, 59, 8));
    TestTrue(TEXT("The outer camera moves to the lower-left after a 180 degree rotation"),
        UpsideDown.Cutouts.Num() == 1 &&
        FVector4f(29.33f, 29.33f, 66.33f, 66.33f).Equals(UpsideDown.Cutouts[0], .01f));

    auto Landscape = MakeViewport({678, 466}, FMargin(0, 0, 0, 82));
    Landscape.CornerPoints = FVector4f(10, 12, 14, 16);
    const FVector4f CurrentCamera(611.67f, 29.33f, 648.67f, 66.33f);
    ApplyIOSShape(Landscape, {CurrentCamera}, 4, HomeInset);
    TestEqual(TEXT("Active UIKit corners take precedence over device fallback radii"),
        Landscape.CornerPoints, FVector4f(10, 12, 14, 16));
    TestTrue(TEXT("An active outer camera rect suppresses the measured fallback duplicate"),
        Landscape.Cutouts.Num() == 1 && Landscape.Cutouts[0] == CurrentCamera);

    auto Inner = MakeViewport({669, 951}, FMargin(0, 100, 0, 22));
    const FVector4f Camera(300, 886, 350, 930);
    Inner.Divisions.Add(FVector4f(0, 464, 669, 487));
    ApplyIOSShape(Inner, {FVector4f(270, 855, 380, 950), Camera}, 1, HomeInset);
    TestTrue(TEXT("Only the innermost active occlusion becomes a local phone cutout"),
        Inner.Cutouts.Num() == 1 && Inner.Cutouts[0] == Camera);
    TestEqual(TEXT("Inner camera's outer region still explains the removable physical band"), Inner.BleedInsets.Top, 0.f);
    TestEqual(TEXT("An active fold remains a separate division"), Inner.Divisions.Num(), 1);

    auto Other = MakeViewport({390, 844}, FMargin(0, 59, 0, 34));
    ApplyIOSShape(Other, {FVector4f(130, 794, 250, 839)}, 1, HomeInset);
    TestEqual(TEXT("A different phone keeps the authored safe margin"), Other.BleedInsets.Top, 59.f);
    TestEqual(TEXT("Non-Duo receives its one actual local occlusion"), Other.Cutouts.Num(), 1);
#if !PLATFORM_IOS
    TestEqual(TEXT("Desktop settings retain the 17pt baseline"), PreferredBodyPointSize(), 17.f);
#endif
    return !HasAnyErrors();
}
#endif
