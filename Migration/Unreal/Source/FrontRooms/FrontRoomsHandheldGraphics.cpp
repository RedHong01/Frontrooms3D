#include "FrontRoomsHandheldGraphics.h"
#include "FrontRoomsHandheldPower.h"

#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsHandheldSettingsFrame.h"
#include "FrontRoomsHandheldSettingsPreview.h"
#include "FrontRoomsHandheldSettingsRows.h"
#include "FrontRoomsProceduralAir.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#if !PLATFORM_WINDOWS
#include "RHI.h"
#include "SceneTexturesConfig.h"
#endif
#include "Misc/ConfigCacheIni.h"

namespace FrontRoomsHandheldGraphics
{
    namespace
    {
        namespace UI = FrontRoomsHandheldSettingsRows;

        constexpr TCHAR Section[] = TEXT("FrontRooms.HandheldGraphics");
        constexpr int32 DefaultPreset = 2, Custom = 4;
        // Settings tabs can rebuild their Slate rows during the same confirmation window.
        double ResetArmedUntil = 0.;

        static FText Word(const TCHAR* Value) { return FText::FromString(Value); }

#if !PLATFORM_WINDOWS
        bool IsMobileSceneHdrEnabled()
        {
            if (!GDynamicRHI) return false;
            EPixelFormat Format = PF_Unknown;
            ETextureCreateFlags Flags = TexCreate_None;
            GetSceneColorFormatAndCreateFlags(GMaxRHIFeatureLevel, false, TexCreate_None, 1, false, Format, Flags);
            return Format == PF_FloatRGBA || Format == PF_FloatR11G11B10 ||
                Format == PF_FloatRGB || Format == PF_A32B32G32R32F;
        }
#endif

        int32 Read(const TCHAR* Key, int32 Default)
        {
            int32 Value = Default;
            if (GConfig) GConfig->GetInt(Section, Key, Value, GGameUserSettingsIni);
            return Value;
        }

        void Write(const TCHAR* Key, int32 Value)
        {
            if (GConfig) GConfig->SetInt(Section, Key, Value, GGameUserSettingsIni);
        }

        int32 AutoRenderScale(const APlayerController& Player, int32 Preset)
        {
            int32 Width = 0, Height = 0;
            Player.GetViewportSize(Width, Height);
            const double Pixels = FMath::Max(1., double(Width) * Height);
            const double Budget = Preset == 0 ? 2000000. : 3200000.;
            return FMath::Clamp(FMath::RoundToInt(20. * FMath::Sqrt(Budget / Pixels)) * 5, 50, 100);
        }

        int32 PresetFor(const UGameUserSettings& Settings)
        {
            return FMath::Clamp(Read(TEXT("Preset"), Settings.GetOverallScalabilityLevel() == 0 ? 0 : DefaultPreset), 0, Custom);
        }

        bool IsFixed() { return Read(TEXT("Fixed"), 0) != 0; }
        int32 FixedScale() { return FMath::Clamp(Read(TEXT("Scale"), 100), 50, 100); }

        void ApplyScale(APlayerController& Player, UGameUserSettings& Settings)
        {
            const int32 Percent = IsFixed() ? FixedScale() : AutoRenderScale(Player, PresetFor(Settings));
            Settings.SetDynamicResolutionEnabled(false);
            Settings.SetResolutionScaleValueEx(float(Percent));
        }

        void SaveDetail(const TWeakObjectPtr<APlayerController>& Owner, UGameUserSettings& Settings)
        {
            Write(TEXT("Preset"), Custom);
            if (auto* Player = Owner.Get()) ApplyScale(*Player, Settings);
            Settings.ApplyNonResolutionSettings();
            Settings.SaveSettings();
        }

        void ApplyPreset(APlayerController& Player, UGameUserSettings& Settings, int32 Level)
        {
            Write(TEXT("Preset"), Level);
            Write(TEXT("Fixed"), Level == 3 ? 1 : 0);
            Write(TEXT("Scale"), 100);
            Settings.SetOverallScalabilityLevel(Level);
            Settings.SetFrameRateLimit(Level == 0 ? 30.f : 60.f);
            Settings.SetAntiAliasingQuality(Level);
            Settings.SetShadowQuality(Level);
            Settings.SetPostProcessingQuality(Level);
            ApplyScale(Player, Settings);
#if PLATFORM_WINDOWS
            FrontRoomsDesktopGraphics::ResetDetails(Settings, Level);
#endif
            FrontRoomsProceduralAir::SetQuality(Level == 3 ? FrontRoomsProceduralAir::EQuality::High
                : FrontRoomsProceduralAir::EQuality::Low);
            Settings.ApplyNonResolutionSettings();
            Settings.SaveSettings();
        }

    }

    void Append(APlayerController& Player, UGameUserSettings& Settings, TArray<TSharedRef<SWidget>>& Rows,
        TFunction<bool()>& ChildBack)
    {
        const auto Group = UI::Make(Player);
        ChildBack = UI::BindBack(Group);
        const auto SectionRow = [&](const TCHAR* Name) { Rows.Add(UI::Header(Group, Word(Name))); };
        const auto Add = [&](const TCHAR* Name, const TCHAR* Description, const TSharedRef<SWidget>& Value, FName ActiveTag = NAME_None)
        {
            const auto Result = UI::Row(Group, Word(Name), Word(Description), Value, 0.f, ActiveTag);
            Rows.Add(Result);
            return Result;
        };
        const auto Choice = [&](const TCHAR* Name, const TCHAR* Description, TConstArrayView<UI::FOption> Options,
            TFunction<int32()> ReadValue, TFunction<void(int32)> SetValue, FName Tag, bool bMono = false, int32 Default = INDEX_NONE)
        {
            return Add(Name, Description, UI::Segments(Group, Options, MoveTemp(ReadValue), MoveTemp(SetValue), Tag, bMono, Default));
        };
        SectionRow(TEXT("PRESET"));
        const UI::FOption Presets[] = {{0, Word(TEXT("BATTERY")), Word(TEXT("30 FPS"))},
            {1, Word(TEXT("BALANCED")), Word(TEXT("60 FPS"))}, {2, Word(TEXT("QUALITY")), Word(TEXT("+ AO HIGH"))},
            {3, Word(TEXT("ULTRA")), Word(TEXT("FULL RES"))}, {4, Word(TEXT("CUSTOM")), Word(TEXT("YOUR MIX"))}};
        const TWeakObjectPtr<APlayerController> Owner(&Player);
        const auto SetPreset = [Owner, &Settings](int32 Value)
        {
            if (auto* ActivePlayer = Owner.Get(); ActivePlayer && Value != Custom)
                ApplyPreset(*ActivePlayer, Settings, Value);
        };
        Choice(TEXT("QUALITY"),
            TEXT("Sets every detail at once. BATTERY saves power, BALANCED holds the frame, QUALITY keeps detail, ULTRA draws it all. A change reads CUSTOM."),
            Presets, [&Settings] { return PresetFor(Settings); }, SetPreset, TEXT("FrontRooms.Graphics.Quality"), false, DefaultPreset);
        TSharedPtr<SWidget> FrameTrace;
        const auto Readout = FrontRoomsHandheldSettingsPreview::CreateMeter(TAttribute<float>::CreateLambda([Group]
        {
            return UI::PointScale(Group);
        }), &FrameTrace);
        UI::SetFrameTrace(Readout, FrameTrace.ToSharedRef());
        const auto Meter = Add(TEXT("FRAME RATE NOW"),
            TEXT("The frame rate the game is drawing right now, measured. Every dash lit means it holds its target."),
            Readout, TEXT("FrontRooms.Pause.HandheldGraphics.FrameRateNow"));
        Meter->SetVisibility(TAttribute<EVisibility>::CreateLambda([Owner]
        {
            const auto* ActivePlayer = Owner.Get();
            return ActivePlayer && FrontRoomsHandheldSettingsFrame::WantsHandheldPreview(*ActivePlayer)
                ? EVisibility::Collapsed : EVisibility::Visible;
        }));

        SectionRow(TEXT("DETAIL"));
        const UI::FOption Resolution[] = {{0, Word(TEXT("AUTO")), Word(TEXT("3.2 MPX"))},
            {1, Word(TEXT("FIXED")), Word(TEXT("50–100 %"))}};
        Choice(TEXT("RESOLUTION"),
            TEXT("AUTO draws every screen at about the same number of pixels: less on big displays such as the iPhone Duo's inner one. FIXED lets you set it."),
            Resolution, [] { return int32(IsFixed()); }, [Owner, &Settings](int32 Value)
            {
                Write(TEXT("Fixed"), Value);
                SaveDetail(Owner, Settings);
            }, TEXT("FrontRooms.Graphics.Resolution.Mode"), false, 0);
        TArray<UI::FOption, TInlineAllocator<11>> Scale;
        for (int32 Percent = 50; Percent <= 100; Percent += 5)
            Scale.Add({Percent, FText::AsPercent(Percent / 100.),
                Percent == 50 ? Word(TEXT("SOFTEST")) : Percent == 100 ? Word(TEXT("SHARPEST")) : FText::GetEmpty()});
        const auto ScaleRow = Add(TEXT("RENDER SCALE"),
            TEXT("Draws the picture at this share of the screen, then scales it up. Lower is smoother and softer; text and the HUD stay sharp."),
            UI::Slider(Group, Scale, 100, FixedScale, [Owner, &Settings](int32 Percent)
            {
                Write(TEXT("Scale"), Percent);
                SaveDetail(Owner, Settings);
            }, TEXT("FrontRooms.Graphics.Resolution.Scale")));
        ScaleRow->SetVisibility(TAttribute<EVisibility>::CreateLambda([]
        {
            return IsFixed() ? EVisibility::Visible : EVisibility::Collapsed;
        }));

#if PLATFORM_WINDOWS
        using FDetail = FrontRoomsDesktopGraphics::ERenderDetail;
        const auto BackendDetail = [&](FDetail Detail, const TCHAR* Name, const TCHAR* Description,
            TConstArrayView<UI::FOption> Options, int32 Default, FName Tag)
        {
            return Choice(Name, Description, Options, [Detail, Default]
            {
                const int32 Current = FrontRoomsDesktopGraphics::ReadDetail(Detail);
                return Current >= 0 ? Current : Default;
            }, [Detail, Owner, &Settings](int32 Value)
            {
                FrontRoomsDesktopGraphics::WriteDetail(Settings, Detail, Value);
                SaveDetail(Owner, Settings);
            }, Tag, false, Default);
        };
        const UI::FOption Upscale[] = {{0, Word(TEXT("SHARP")), Word(TEXT("SHARP FILTER"))},
            {1, Word(TEXT("SOFT")), Word(TEXT("BILINEAR"))}};
        const auto UpscaleRow = BackendDetail(FDetail::Upscaling, TEXT("UPSCALING"),
            TEXT("How the smaller picture is scaled up to the screen. SHARP restores edges; SOFT is a plain, smooth scale."),
            Upscale, 0, TEXT("FrontRooms.Graphics.Upscale"));
        UpscaleRow->SetVisibility(TAttribute<EVisibility>::CreateLambda([&Settings]
        {
            const float Amount = Settings.ScalabilityQuality.ResolutionQuality;
            return Amount > 0.f && Amount < 100.f ? EVisibility::Visible : EVisibility::Collapsed;
        }));
#endif
        const bool bHighRefresh = FrontRoomsHandheldPower::SupportsProMotion();
        const UI::FOption SlowRates[] = {{30, Word(TEXT("30 FPS")), Word(TEXT("33 MS"))},
            {60, Word(TEXT("60 FPS")), Word(TEXT("17 MS"))}};
        const UI::FOption FastRates[] = {{30, Word(TEXT("30 FPS")), Word(TEXT("33 MS"))},
            {40, Word(TEXT("40 FPS")), Word(TEXT("25 MS"))}, {60, Word(TEXT("60 FPS")), Word(TEXT("17 MS"))},
            {120, Word(TEXT("120 FPS")), Word(TEXT("8 MS"))}};
        Choice(TEXT("FRAME RATE"), bHighRefresh
                ? TEXT("Higher is smoother but costs battery and heat. 40 FPS is a steady middle step here; iOS drops 120 in Low Power Mode or when hot.")
                : TEXT("30 FPS saves battery and heat; 60 FPS moves more smoothly."),
            bHighRefresh ? MakeArrayView(FastRates) : MakeArrayView(SlowRates),
            [&Settings] { return FrontRoomsHandheldPower::RequestedFrameRate(&Settings); },
            [Owner, &Settings](int32 Value)
            {
                Settings.SetVSyncEnabled(false);
                Settings.SetFrameRateLimit(float(Value));
                SaveDetail(Owner, Settings);
            }, TEXT("FrontRooms.Graphics.Rate"), true, 60);

        const UI::FOption Levels[] = {{0, Word(TEXT("LOW")), Word(TEXT("COARSE"))},
            {1, Word(TEXT("MEDIUM")), Word(TEXT("DETAIL"))}, {2, Word(TEXT("HIGH")), Word(TEXT("FULL"))}};
        const UI::FOption AirModes[] = {{0, Word(TEXT("LOW")), Word(TEXT("STILL"))},
            {1, Word(TEXT("HIGH")), Word(TEXT("DRIFTING"))}};
#if PLATFORM_WINDOWS
        const UI::FOption Edge[] = {{0, Word(TEXT("OFF")), Word(TEXT("JAGGED"))},
            {1, Word(TEXT("LOW")), Word(TEXT("FXAA"))}, {2, Word(TEXT("HIGH")), Word(TEXT("TEMPORAL"))}};
        const UI::FOption AO[] = {{0, Word(TEXT("LOW")), Word(TEXT("HALF"))}, {1, Word(TEXT("HIGH")), Word(TEXT("FULL"))}};
        const UI::FOption Bloom[] = {{0, Word(TEXT("LOW")), Word(TEXT("BLOCKY"))}, {1, Word(TEXT("HIGH")), Word(TEXT("SOFT"))}};
        BackendDetail(FDetail::AntiAliasing, TEXT("ANTI-ALIASING"), TEXT("Smooths jagged edges. LOW uses FXAA and HIGH uses temporal anti-aliasing."),
            Edge, 2, TEXT("FrontRooms.Graphics.AA"));
        if (FrontRoomsDesktopGraphics::CanAdjust(FDetail::AmbientOcclusion))
            BackendDetail(FDetail::AmbientOcclusion, TEXT("AMBIENT OCCLUSION"), TEXT("Soft shading where walls, floors and furniture meet."),
                AO, 1, TEXT("FrontRooms.Graphics.AO"));
        if (FrontRoomsDesktopGraphics::CanAdjust(FDetail::Shadows))
            BackendDetail(FDetail::Shadows, TEXT("SHADOWS"), TEXT("How sharp shadows are and how far they reach. LOW draws coarser shadows that end sooner."),
                Levels, 2, TEXT("FrontRooms.Graphics.Shadows"));
#else
        Choice(TEXT("SHADOWS"), TEXT("How sharp shadows are and how far they reach. LOW draws coarser shadows that end sooner."),
            Levels, [&Settings] { return FMath::Clamp(Settings.GetShadowQuality(), 0, 2); },
            [Owner, &Settings](int32 Value) { Settings.SetShadowQuality(Value); SaveDetail(Owner, Settings); },
            TEXT("FrontRooms.Graphics.Shadows"), false, 2);
#endif
        Choice(TEXT("VOLUMETRIC LIGHT"),
            TEXT("Haze and dust in the lamp light. HIGH traces the haze drifting through the room; LOW draws a cheaper, still haze."),
            AirModes,
            [] { return FrontRoomsProceduralAir::GetQuality() == FrontRoomsProceduralAir::EQuality::High ? 1 : 0; },
            [Owner, &Settings](int32 Value)
            {
                FrontRoomsProceduralAir::SetQuality(Value != 0 ? FrontRoomsProceduralAir::EQuality::High
                    : FrontRoomsProceduralAir::EQuality::Low);
                SaveDetail(Owner, Settings);
            }, TEXT("FrontRooms.Graphics.Air"), false, 0);
#if PLATFORM_WINDOWS
        if (FrontRoomsDesktopGraphics::CanAdjust(FDetail::Bloom))
            BackendDetail(FDetail::Bloom, TEXT("BLOOM"), TEXT("The glow around the tubes and the lit screens. LOW uses a cheaper, slightly blockier glow."),
                Bloom, 1, TEXT("FrontRooms.Graphics.Bloom"));
#endif
#if PLATFORM_WINDOWS
        const auto SceneHDR = UI::Switch(Group, &FrontRoomsDesktopGraphics::IsSceneHdrEnabled,
            &FrontRoomsDesktopGraphics::SetSceneHdrEnabled, TEXT("FrontRooms.Graphics.HDR"), true,
            Word(TEXT("SDR")), Word(TEXT("FULL RANGE")));
        SceneHDR->SetEnabled(TAttribute<bool>::CreateLambda([] { return FrontRoomsDesktopGraphics::CanAdjustSceneHdr(); }));
#else
        const auto SceneHDR = UI::Switch(Group, &IsMobileSceneHdrEnabled, [](bool) {},
            TEXT("FrontRooms.Graphics.HDR"), true, Word(TEXT("SDR")), Word(TEXT("FULL RANGE")));
        SceneHDR->SetEnabled(false);
#endif
        Add(TEXT("HDR RENDER"), TEXT("Renders light with high dynamic range before the film look. OFF is plain SDR."), SceneHDR);
        if (FrontRoomsHandheldPower::SupportsSystemLowPower())
        {
            const UI::FOption Policy[] = {{0, Word(TEXT("FOLLOW")), Word(TEXT("30 FPS·LOW"))},
                {1, Word(TEXT("IGNORE")), Word(TEXT("AS SET"))}};
            Choice(TEXT("LOW POWER MODE"),
                TEXT("FOLLOW: while iOS Low Power Mode is on, the game drops to 30 FPS and LOW. IGNORE keeps your settings."),
                Policy, &FrontRoomsHandheldPower::ReadPolicy, &FrontRoomsHandheldPower::WritePolicy,
                TEXT("FrontRooms.Graphics.LowPower"), false, 0);
        }
        Add(TEXT("RESET GRAPHICS"), TEXT("Puts every graphics row back to this device's default. Press twice to confirm."),
            UI::Action(Group, Word(TEXT("RESET")), Word(TEXT("AGAIN TO RESET")),
                [] { return FPlatformTime::Seconds() < ResetArmedUntil; }, [SetPreset]
                {
                    const double Now = FPlatformTime::Seconds();
                    if (Now < ResetArmedUntil)
                    {
                        ResetArmedUntil = 0.;
                        SetPreset(DefaultPreset);
#if PLATFORM_WINDOWS
                        FrontRoomsDesktopGraphics::SetSceneHdrEnabled(true);
#endif
                    }
                    else ResetArmedUntil = Now + 3.;
                }, TEXT("FrontRooms.Graphics.Reset")));
    }
}
