#include "FrontRoomsDesktopGraphics.h"

#if PLATFORM_WINDOWS
#include "FrontRoomsProceduralAir.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SWindow.h"
#include "Windows/WindowsHWrapper.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsDesktopGraphics
{
    namespace
    {
        constexpr TCHAR Section[] = TEXT("FrontRooms.Graphics");
        constexpr TCHAR ModeKey[] = TEXT("FixedResolution");
        constexpr TCHAR ScaleKey[] = TEXT("FixedRenderScalePercent");
        constexpr int32 ScaleMin = 50;
        constexpr int32 ScaleStep = 5;
        constexpr int32 ScaleMax = 100;
        constexpr int32 ScaleIntervals = (ScaleMax-ScaleMin)/ScaleStep;

        struct FRate
        {
            int32 Limit;
            bool bVSync = false;
        };

        struct FScale
        {
            bool bFixed;
            int32 Remembered;
        };

        const FRate Sync{0,true};

        int32 SnapPercent(float Percent)
        {
            return ScaleMin + ScaleStep*FMath::Clamp(FMath::RoundToInt((Percent-ScaleMin)/ScaleStep),0,ScaleIntervals);
        }

        FScale ReadScale(const UGameUserSettings& Settings)
        {
            const float Percent = Settings.ScalabilityQuality.ResolutionQuality;
            const bool bUsesFixedScale = Percent > 0.f && Percent < ScaleMax;
            FScale Resolved{bUsesFixedScale,bUsesFixedScale ? SnapPercent(Percent) : ScaleMax};
            if (GConfig)
            {
                GConfig->GetBool(Section,ModeKey,Resolved.bFixed,GGameUserSettingsIni);
                GConfig->GetInt(Section,ScaleKey,Resolved.Remembered,GGameUserSettingsIni);
                Resolved.Remembered = SnapPercent(static_cast<float>(Resolved.Remembered));
            }
            return Resolved;
        }

        bool RateMatches(const UGameUserSettings& Settings,FRate Rate)
        {
            return Settings.IsVSyncEnabled()==Rate.bVSync && FMath::IsNearlyEqual(Settings.GetFrameRateLimit(),float(Rate.Limit));
        }

        void WriteRate(UGameUserSettings& Settings,FRate Rate)
        {
            Settings.SetVSyncEnabled(Rate.bVSync);
            Settings.SetFrameRateLimit(static_cast<float>(Rate.Limit));
            auto& Console = IConsoleManager::Get();
            const TCHAR* System = GIsEditor ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings");
            int32 SystemVSync = 0;
            if (!GConfig || !GConfig->GetInt(System,TEXT("r.VSync"),SystemVSync,GEngineIni))
                if (auto* VSync = Console.FindConsoleVariable(TEXT("r.VSync")); VSync &&
                    (VSync->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameSetting)
                    VSync->Set(Rate.bVSync?1:0,ECVF_SetByGameSetting);
            if (auto* FPS = Console.FindConsoleVariable(TEXT("t.MaxFPS")); FPS &&
                (FPS->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameSetting)
                FPS->Set(Settings.GetFrameRateLimit(),ECVF_SetByGameSetting);
        }

        void WriteScale(UGameUserSettings& Settings,FScale Scale,Scalability::FQualityLevels Levels)
        {
            Settings.SetResolutionScaleValueEx(Scale.bFixed ? float(Scale.Remembered) : float(ScaleMax));
            Settings.SetDynamicResolutionEnabled(false);
            GEngine->SetDynamicResolutionUserSetting(false);
            Levels.ResolutionQuality = Settings.ScalabilityQuality.ResolutionQuality;
            Scalability::SetQualityLevels(Levels);
            if (GConfig)
            {
                GConfig->SetBool(Section,ModeKey,Scale.bFixed,GGameUserSettingsIni);
                GConfig->SetInt(Section,ScaleKey,Scale.Remembered,GGameUserSettingsIni);
            }
        }

        void Save(UGameUserSettings& Settings)
        {
            IConsoleManager::Get().CallAllConsoleVariableSinks();
            Settings.SaveSettings();
        }


        struct FOptics
        {
            int32 Upscaler = INDEX_NONE;
            int32 AntiAliasing = INDEX_NONE;
        };

        constexpr TCHAR UpscalerKey[] = TEXT("SpatialUpscaling");
        constexpr TCHAR AntiAliasingKey[] = TEXT("AntiAliasing");
        constexpr int32 NativeSoft = 1;  // Bilinear in UE's primary spatial pass.
        constexpr int32 NativeSharp = 3; // Catmull-Rom in the same pass.

        FOptics ReadOptics()
        {
            FOptics Optics;
            if (GConfig)
            {
                GConfig->GetInt(Section,UpscalerKey,Optics.Upscaler,GGameUserSettingsIni);
                GConfig->GetInt(Section,AntiAliasingKey,Optics.AntiAliasing,GGameUserSettingsIni);
            }
            Optics.Upscaler = FMath::Clamp(Optics.Upscaler,INDEX_NONE,1);
            Optics.AntiAliasing = FMath::Clamp(Optics.AntiAliasing,INDEX_NONE,2);
            return Optics;
        }

        bool IsScaled(const UGameUserSettings& Settings)
        {
            const float Percent = Settings.ScalabilityQuality.ResolutionQuality;
            return Percent > 0.f && Percent < ScaleMax;
        }

        void SetGraphicsVariable(IConsoleVariable* Variable,TOptional<float> Value)
        {
            if (!Variable) return;
            static const FName Tag(TEXT("FrontRooms.DesktopGraphics"));
            if (!Value.IsSet())
            {
                Variable->Unset(ECVF_SetByGameSetting,Tag);
            }
            else if ((Variable->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameSetting)
            {
                Variable->Set(Value.GetValue(),IConsoleVariable::FSetContext(ECVF_SetByGameSetting,Tag));
            }
        }

        void ApplyOptics(const UGameUserSettings& Settings)
        {
            const FOptics Optics = ReadOptics();
            const bool bSpatial = Optics.Upscaler!=INDEX_NONE && IsScaled(Settings);
            auto& Console = IConsoleManager::Get();
            auto* Method = Console.FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
            int32 NativeAA = INDEX_NONE;
            if (Optics.AntiAliasing==INDEX_NONE)
            {
                // Read the engine baseline after releasing our temporary TSR-to-TAA choice.
                SetGraphicsVariable(Method,{});
                if (bSpatial && Method && Method->GetInt()==AAM_TSR)
                    NativeAA = AAM_TemporalAA;
            }
            else
            {
                const EAntiAliasingMethod Methods[] = {AAM_None,AAM_FXAA,bSpatial?AAM_TemporalAA:AAM_TSR};
                NativeAA = Methods[Optics.AntiAliasing];
            }
            if (NativeAA!=INDEX_NONE) SetGraphicsVariable(Method,NativeAA);
            if (bSpatial)
                SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.TemporalAA.Upsampling")),0.f);
            else
                SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.TemporalAA.Upsampling")),{});
            if (bSpatial)
                SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.Upscale.Quality")),Optics.Upscaler==1 ? NativeSoft : NativeSharp);
            else
                SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.Upscale.Quality")),{});
        }

        void WriteOptics(const UGameUserSettings& Settings,FOptics Optics)
        {
            if (GConfig)
            {
                GConfig->SetInt(Section,UpscalerKey,Optics.Upscaler,GGameUserSettingsIni);
                GConfig->SetInt(Section,AntiAliasingKey,Optics.AntiAliasing,GGameUserSettingsIni);
            }
            ApplyOptics(Settings);
        }

        int32 PresetAA(int32 Preset)
        {
            return FMath::Min(Preset,2);
        }

        void AddOpticsRow(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
            TFunctionRef<TSharedRef<SWidget>(const FText&)> Label,bool bUpscaler)
        {
            static const FText UpscaleNames[] = {
                NSLOCTEXT("FrontRooms","GraphicsUpscaleSharp","SHARP"),NSLOCTEXT("FrontRooms","GraphicsUpscaleSoft","SOFT")
            };
            static const FText AANames[] = {
                NSLOCTEXT("FrontRooms","GraphicsAAOff","OFF"),NSLOCTEXT("FrontRooms","GraphicsAALow","LOW"),
                NSLOCTEXT("FrontRooms","GraphicsAAHigh","HIGH")
            };
            const TConstArrayView<FText> Names = bUpscaler ? MakeArrayView(UpscaleNames) : MakeArrayView(AANames);
            const auto Choices = SNew(SVerticalBox).Visibility_Lambda([&Settings,bUpscaler]
            {
                return !bUpscaler || IsScaled(Settings)?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;
            });
            Choices->AddSlot().AutoHeight()
            [
                Label(bUpscaler ? NSLOCTEXT("FrontRooms","GraphicsUpscale","UPSCALING")
                    : NSLOCTEXT("FrontRooms","GraphicsAA","ANTI-ALIASING"))
            ];
            const auto Buttons = SNew(SHorizontalBox);
            for (int32 Index=0; Index<Names.Num(); ++Index)
            {
                const FName Tag(*FString::Printf(TEXT("FrontRooms.Graphics.%s.%d"),
                    bUpscaler?TEXT("Upscale"):TEXT("AA"),Index));
                Buttons->AddSlot().AutoWidth().Padding(0,0,8,0)
                [
                    SNew(SButton).Tag(Tag).Text(Names[Index])
                    .IsEnabled_Lambda([bUpscaler,Index]
                    {
                        const auto Optics = ReadOptics();
                        return (bUpscaler?Optics.Upscaler:Optics.AntiAliasing)!=Index;
                    })
                    .OnClicked_Lambda([&Settings,bUpscaler,Index]
                    {
                        auto Optics = ReadOptics();
                        (bUpscaler?Optics.Upscaler:Optics.AntiAliasing) = Index;
                        WriteOptics(Settings,Optics);
                        Save(Settings);
                        return FReply::Handled();
                    })
                ];
            }
            Choices->AddSlot().AutoHeight()[Buttons];
            Rows.Add(Choices);
        }

        void SetScaleOnly(UGameUserSettings& Settings,FScale Scale)
        {
            WriteScale(Settings,Scale,Scalability::GetQualityLevels());
            ApplyOptics(Settings);
            Save(Settings);
        }


        enum class ELightDetail : uint8 { AmbientOcclusion,Shadows,Bloom };
        struct FLightDetails
        {
            int32 AmbientOcclusion = INDEX_NONE;
            int32 Shadows = INDEX_NONE;
            int32 Bloom = INDEX_NONE;
        };

        constexpr TCHAR AmbientOcclusionKey[] = TEXT("AmbientOcclusion");
        constexpr TCHAR ShadowsKey[] = TEXT("Shadows");
        constexpr TCHAR BloomKey[] = TEXT("Bloom");
        constexpr TCHAR PresetKey[] = TEXT("Preset");
        constexpr TCHAR AOSampling[] = TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.DownsampleFactor");
        constexpr TCHAR ShadowBiasLocal[] = TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal");
        constexpr TCHAR ShadowBiasLocalMoving[] = TEXT("r.Shadow.Virtual.ResolutionLodBiasLocalMoving");
        constexpr TCHAR ShadowBiasDirectional[] = TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional");
        constexpr TCHAR ShadowBiasDirectionalMoving[] = TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving");
        constexpr TCHAR ShadowRayCountLocal[] = TEXT("r.Shadow.Virtual.SMRT.RayCountLocal");
        constexpr TCHAR ShadowRayCountDirectional[] = TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional");
        constexpr TCHAR BloomQuality[] = TEXT("r.BloomQuality");
        constexpr int32 DefaultPreset = 3;

        FLightDetails ReadLightDetails()
        {
            FLightDetails Details;
            if (GConfig)
            {
                GConfig->GetInt(Section,AmbientOcclusionKey,Details.AmbientOcclusion,GGameUserSettingsIni);
                GConfig->GetInt(Section,ShadowsKey,Details.Shadows,GGameUserSettingsIni);
                GConfig->GetInt(Section,BloomKey,Details.Bloom,GGameUserSettingsIni);
            }
            Details.AmbientOcclusion = FMath::Clamp(Details.AmbientOcclusion,INDEX_NONE,1);
            Details.Shadows = FMath::Clamp(Details.Shadows,INDEX_NONE,2);
            Details.Bloom = FMath::Clamp(Details.Bloom,INDEX_NONE,1);
            return Details;
        }

        FLightDetails PresetLightDetails(int32 Preset)
        {
            const int32 High = Preset>=2 ? 1 : 0;
            return {High,FMath::Min(Preset,2),High};
        }

        bool VisibilityAO()
        {
            // Lumen's Irradiance Field tier skips Short Range AO's temporal upsample.
            if (Scalability::GetQualityLevels().GlobalIlluminationQuality<2) return false;
            const auto& Console = IConsoleManager::Get();
            const auto* Method = Console.FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
            const auto* ShortRange = Console.FindConsoleVariable(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO"));
            const auto* Temporal = Console.FindConsoleVariable(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.Temporal"));
            return Method && Method->GetInt()==1 && ShortRange && ShortRange->GetBool() && Temporal && Temporal->GetBool();
        }

        void ApplyLightDetails(FLightDetails Details)
        {
            auto& Console = IConsoleManager::Get();
            const auto Write = [&](const TCHAR* Key,TOptional<float> Value)
            {
                SetGraphicsVariable(Console.FindConsoleVariable(Key),Value);
            };
            if (Details.AmbientOcclusion==INDEX_NONE)
                Write(AOSampling,{});
            else
                Write(AOSampling,Details.AmbientOcclusion==0 ? 2.f : 1.f);

            struct FShadowScale
            {
                float LocalBias;
                float DirectionalBias;
                float RayCount;
            };
            // VSM mip bias +1 halves the selected map resolution. High keeps the project's
            // native directional/local ratio. All levels keep light functions and near shadows.
            constexpr FShadowScale Shadows[] = {{2.f,.5f,2.f},{1.f,-.5f,4.f},{0.f,-1.5f,8.f}};
            if (Details.Shadows==INDEX_NONE)
            {
                for (const TCHAR* Key : {ShadowBiasLocal,ShadowBiasLocalMoving,ShadowBiasDirectional,
                    ShadowBiasDirectionalMoving,ShadowRayCountLocal,ShadowRayCountDirectional})
                    Write(Key,{});
            }
            else
            {
                const auto& Shadow = Shadows[Details.Shadows];
                Write(ShadowBiasLocal,Shadow.LocalBias);
                Write(ShadowBiasLocalMoving,Shadow.LocalBias+1.f);
                Write(ShadowBiasDirectional,Shadow.DirectionalBias);
                Write(ShadowBiasDirectionalMoving,Shadow.DirectionalBias);
                Write(ShadowRayCountLocal,Shadow.RayCount);
                Write(ShadowRayCountDirectional,Shadow.RayCount);
            }

            if (Details.Bloom==INDEX_NONE)
                Write(BloomQuality,{});
            else
                Write(BloomQuality,Details.Bloom==0 ? 4.f : 5.f);
        }

        void WriteLightDetails(FLightDetails Details)
        {
            if (GConfig)
            {
                GConfig->SetInt(Section,AmbientOcclusionKey,Details.AmbientOcclusion,GGameUserSettingsIni);
                GConfig->SetInt(Section,ShadowsKey,Details.Shadows,GGameUserSettingsIni);
                GConfig->SetInt(Section,BloomKey,Details.Bloom,GGameUserSettingsIni);
            }
            ApplyLightDetails(Details);
        }

        int32& DetailPreference(FLightDetails& Details,ELightDetail Detail)
        {
            switch (Detail)
            {
            case ELightDetail::AmbientOcclusion: return Details.AmbientOcclusion;
            case ELightDetail::Shadows: return Details.Shadows;
            case ELightDetail::Bloom: return Details.Bloom;
            }
            checkNoEntry();
            return Details.AmbientOcclusion;
        }

        void AddLightDetailRow(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
            TFunctionRef<TSharedRef<SWidget>(const FText&)> Label,ELightDetail Detail)
        {
            const FText Headings[] = {
                NSLOCTEXT("FrontRooms","GraphicsAO","AMBIENT OCCLUSION"),NSLOCTEXT("FrontRooms","GraphicsShadows","SHADOWS"),
                NSLOCTEXT("FrontRooms","GraphicsBloom","BLOOM")
            };
            constexpr const TCHAR* TagNames[] = {TEXT("AO"),TEXT("Shadows"),TEXT("Bloom")};
            const auto Row = SNew(SVerticalBox).Visibility_Lambda([Detail]
            {
                return Detail!=ELightDetail::AmbientOcclusion || VisibilityAO()
                    ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
            });
            Row->AddSlot().AutoHeight()[Label(Headings[static_cast<int32>(Detail)])];
            const FText Low = NSLOCTEXT("FrontRooms","QualityLow","LOW");
            const FText Medium = NSLOCTEXT("FrontRooms","QualityMedium","MEDIUM");
            const FText High = NSLOCTEXT("FrontRooms","QualityHigh","HIGH");
            const bool bShadows = Detail==ELightDetail::Shadows;
            const auto Buttons = SNew(SHorizontalBox);
            for (int32 Index=0; Index<(bShadows?3:2); ++Index)
            {
                const FText Name = Index==0 ? Low : (bShadows && Index==1 ? Medium : High);
                const FName Tag(*FString::Printf(TEXT("FrontRooms.Graphics.%s.%d"),TagNames[static_cast<int32>(Detail)],Index));
                Buttons->AddSlot().AutoWidth().Padding(0,0,8,0)
                [
                    SNew(SButton).Tag(Tag).Text(Name)
                    .IsEnabled_Lambda([Detail,Index]
                    {
                        auto Details=ReadLightDetails();
                        return DetailPreference(Details,Detail)!=Index;
                    })
                    .OnClicked_Lambda([&Settings,Detail,Index]
                    {
                        auto Details=ReadLightDetails();
                        DetailPreference(Details,Detail)=Index;
                        WriteLightDetails(Details);
                        Save(Settings);
                        return FReply::Handled();
                    })
                ];
            }
            Row->AddSlot().AutoHeight()[Buttons];
            Rows.Add(Row);
        }


        double LastFrameTime = 0.;
        double MeasuredFPS = 0.;
        double ResetArmedUntil = 0.;

        int32 DisplayRefresh()
        {
            const auto Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
            const auto Native = Window ? Window->GetNativeWindow() : nullptr;
            const auto Handle = Native ? static_cast<HWND>(Native->GetOSWindowHandle()) : nullptr;
            static HWND LastWindow = nullptr;
            static double NextPoll = 0.;
            static int32 Refresh = 60;
            const double Now = FPlatformTime::Seconds();
            if (Handle==LastWindow && Now<NextPoll) return Refresh;

            LastWindow = Handle;
            NextPoll = Now+1.;
            Refresh = 60;
            MONITORINFOEXW Info{};
            Info.cbSize = sizeof(Info);
            const HMONITOR Monitor = MonitorFromWindow(Handle,MONITOR_DEFAULTTOPRIMARY);
            DEVMODEW Mode{};
            Mode.dmSize = sizeof(Mode);
            if (Monitor && GetMonitorInfoW(Monitor,&Info) &&
                EnumDisplaySettingsW(Info.szDevice,ENUM_CURRENT_SETTINGS,&Mode) && Mode.dmDisplayFrequency>1)
                Refresh = static_cast<int32>(Mode.dmDisplayFrequency);
            return Refresh;
        }

        int32 FrameTarget(const UGameUserSettings& Settings)
        {
            const auto& Console = IConsoleManager::Get();
            const auto* SyncRate = Console.FindConsoleVariable(TEXT("rhi.SyncInterval"));
            const int32 Period = SyncRate ? FMath::Max(SyncRate->GetInt(),1) : 1;
            if (Settings.IsVSyncEnabled()) return FMath::Max(30,DisplayRefresh())/Period;
            if (Settings.GetFrameRateLimit()>0.f) return FMath::Max(1,FMath::RoundToInt(Settings.GetFrameRateLimit()));
            return FMath::Max(60,DisplayRefresh());
        }

        void AddFrameMeter(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
            TFunctionRef<TSharedRef<SWidget>(const FText&)> Label)
        {
            Rows.Add(Label(NSLOCTEXT("FrontRooms","GraphicsMeasuredFrameRate","FRAME RATE NOW")));
            const auto Readout = SNew(STextBlock).Tag(TEXT("FrontRooms.Graphics.Meter"))
            .Text_Lambda([&Settings]
            {
                FNumberFormattingOptions Decimal;
                Decimal.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
                return FText::Format(NSLOCTEXT("FrontRooms","GraphicsMeasuredValues","{0} FPS  ·  {1} MS  ·  TARGET {2}"),
                    FText::AsNumber(FMath::RoundToInt(MeasuredFPS)),FText::AsNumber(1000./FMath::Max(MeasuredFPS,1.),&Decimal),
                    FText::AsNumber(FrameTarget(Settings)));
            });
            Rows.Add(Readout);
            const auto Dashes = SNew(SHorizontalBox);
            for (int32 Index=0; Index<10; ++Index)
            {
                Dashes->AddSlot().AutoWidth().Padding(0,0,4,0)
                [
                    SNew(SBox).WidthOverride(11.f).HeightOverride(2.f)
                    [
                        SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                        .BorderBackgroundColor_Lambda([&Settings,Index]
                        {
                            const int32 Lit = FMath::Clamp(FMath::RoundToInt(10.*MeasuredFPS/FrameTarget(Settings)),0,10);
                            return FSlateColor(FLinearColor(1.f,1.f,1.f,Index<Lit?1.f:.2f));
                        })
                    ]
                ];
            }
            Rows.Add(Dashes);
        }

        FScale PresetScale(int32 Preset)
        {
            constexpr FScale Presets[] = {{true,70},{true,85},{false,100},{false,100}};
            return Presets[Preset];
        }

        bool PresetMatches(const UGameUserSettings& Settings,int32 Preset)
        {
            Scalability::FQualityLevels Levels(false);
            Levels.SetFromSingleQualityLevel(Preset);
            Levels.GlobalIlluminationQuality=FMath::Max(Levels.GlobalIlluminationQuality,2);
            Levels.ShadowQuality=3;
            const auto Scale = PresetScale(Preset);
            Levels.ResolutionQuality = static_cast<float>(Scale.Remembered);
            const auto Optics = ReadOptics();
            const auto Detail = ReadLightDetails();
            const auto Expected = PresetLightDetails(Preset);
            return Detail.AmbientOcclusion==Expected.AmbientOcclusion && Detail.Shadows==Expected.Shadows &&
                Detail.Bloom==Expected.Bloom && FrontRoomsProceduralAir::GetQuality()==FrontRoomsProceduralAir::EQuality::High &&
                Settings.ScalabilityQuality==Levels && ReadScale(Settings).bFixed==Scale.bFixed &&
                Optics.Upscaler==0 && Optics.AntiAliasing==PresetAA(Preset) &&
                RateMatches(Settings,Sync) && !Settings.IsDynamicResolutionEnabled();
        }

        void SetPreset(UGameUserSettings& Settings,int32 Preset)
        {
            ResetArmedUntil = 0.;
            ApplyLightDetails({});
            SetGraphicsVariable(IConsoleManager::Get().FindConsoleVariable(TEXT("r.Upscale.Quality")),{});
            Settings.SetOverallScalabilityLevel(Preset);
            // Keep the Screen Probe Gather AO path and the light functions/fog provided by the full shadow group.
            Settings.SetGlobalIlluminationQuality(FMath::Max(Settings.GetGlobalIlluminationQuality(),2));
            Settings.SetShadowQuality(3);
            WriteRate(Settings,Sync);
            WriteScale(Settings,PresetScale(Preset),Settings.ScalabilityQuality);
            WriteOptics(Settings,{0,PresetAA(Preset)});
            WriteLightDetails(PresetLightDetails(Preset));
            FrontRoomsProceduralAir::SetQuality(FrontRoomsProceduralAir::EQuality::High);
            if (GConfig) GConfig->SetInt(Section,PresetKey,Preset,GGameUserSettingsIni);
            Save(Settings);
        }
    }


    void SampleFrameTiming()
    {
        const double Now = FPlatformTime::Seconds();
        if (LastFrameTime>0. && Now>LastFrameTime)
        {
            const double Delta = Now-LastFrameTime;
            MeasuredFPS = FMath::Lerp(MeasuredFPS,1./Delta,1.-FMath::Exp(-Delta/.5));
        }
        LastFrameTime = Now;
    }

    void ApplySavedSettings()
    {
        if (auto* Settings = UGameUserSettings::GetGameUserSettings())
        {
            ApplyOptics(*Settings);
            ApplyLightDetails(ReadLightDetails());
            IConsoleManager::Get().CallAllConsoleVariableSinks();
        }
    }

    void AppendQualityRows(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
        TFunctionRef<TSharedRef<SWidget>(const FText&)> Label)
    {
        Rows.Add(Label(NSLOCTEXT("FrontRooms","GraphicsQuality","QUALITY")));
        static const FText Names[] = {
            NSLOCTEXT("FrontRooms","QualityLow","LOW"),NSLOCTEXT("FrontRooms","QualityMedium","MEDIUM"),
            NSLOCTEXT("FrontRooms","QualityHigh","HIGH"),NSLOCTEXT("FrontRooms","QualityUltra","ULTRA")
        };
        const auto Choices = SNew(SHorizontalBox);
        for (int32 Index=0; Index<UE_ARRAY_COUNT(Names); ++Index)
        {
            Choices->AddSlot().AutoWidth().Padding(0,0,8,0)
            [
                SNew(SButton).Tag(FName(*FString::Printf(TEXT("FrontRooms.Graphics.Quality.%d"),Index)))
                .Text(Names[Index])
                .IsEnabled_Lambda([&Settings,Index] { return !PresetMatches(Settings,Index); })
                .OnClicked_Lambda([&Settings,Index] { SetPreset(Settings,Index); return FReply::Handled(); })
            ];
        }
        Choices->AddSlot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(STextBlock).Tag(TEXT("FrontRooms.Graphics.Custom")).Text(NSLOCTEXT("FrontRooms","GraphicsCustom","CUSTOM"))
            .Visibility_Lambda([&Settings]
            {
                int32 Preset = Settings.GetOverallScalabilityLevel();
                if (GConfig) GConfig->GetInt(Section,PresetKey,Preset,GGameUserSettingsIni);
                const bool bCustom = Preset<0 || Preset>DefaultPreset || !PresetMatches(Settings,Preset);
                return bCustom?EVisibility::Visible:EVisibility::Collapsed;
            })
        ];
        Rows.Add(Choices);
        AddFrameMeter(Settings,Rows,Label);
    }

    void AppendPresentationRows(UGameUserSettings& Settings,TArray<TSharedRef<SWidget>>& Rows,
        TFunctionRef<TSharedRef<SWidget>(const FText&)> Label)
    {
        Rows.Add(Label(NSLOCTEXT("FrontRooms","GraphicsResolution","RESOLUTION")));
        const auto Modes = SNew(SHorizontalBox);
        for (const bool bFixed : {false,true})
        {
            Modes->AddSlot().AutoWidth().Padding(0,0,8,0)
            [
                SNew(SButton).Tag(bFixed?TEXT("FrontRooms.Graphics.Resolution.Fixed"):TEXT("FrontRooms.Graphics.Resolution.Auto"))
                .Text(bFixed?NSLOCTEXT("FrontRooms","GraphicsResolutionFixed","FIXED"):NSLOCTEXT("FrontRooms","GraphicsResolutionAuto","AUTO"))
                .IsEnabled_Lambda([&Settings,bFixed]
                {
                    if (ReadScale(Settings).bFixed!=bFixed || Settings.IsDynamicResolutionEnabled()) return true;
                    const float Existing = Settings.ScalabilityQuality.ResolutionQuality;
                    return Existing!=(bFixed ? SnapPercent(Existing) : ScaleMax);
                })
                .OnClicked_Lambda([&Settings,bFixed]
                {
                    SetScaleOnly(Settings,{bFixed,ReadScale(Settings).Remembered});
                    return FReply::Handled();
                })
            ];
        }
        Rows.Add(Modes);

        Rows.Add(SNew(SBox)
            .Visibility_Lambda([&Settings] { return ReadScale(Settings).bFixed?EVisibility::Visible:EVisibility::Collapsed; })
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f)[Label(NSLOCTEXT("FrontRooms","GraphicsRenderScale","RENDER SCALE"))]
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        SNew(STextBlock).Text_Lambda([&Settings]
                        {
                            return FText::Format(NSLOCTEXT("FrontRooms","GraphicsRenderScalePercent","{0}%"),
                                FText::AsNumber(FMath::RoundToInt(Settings.ScalabilityQuality.ResolutionQuality)));
                        })
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SSlider).Tag(TEXT("FrontRooms.Graphics.Resolution.Scale"))
                    .StepSize(1.f/ScaleIntervals).MouseUsesStep(true).RequiresControllerLock(false)
                    .Value_Lambda([&Settings]
                    {
                        return FMath::Clamp((Settings.ScalabilityQuality.ResolutionQuality-ScaleMin)/(ScaleMax-ScaleMin),0.f,1.f);
                    })
                    .OnValueChanged_Lambda([&Settings](float Value)
                    {
                        const int32 Percent = SnapPercent(FMath::Lerp(float(ScaleMin),float(ScaleMax),Value));
                        if (Settings.ScalabilityQuality.ResolutionQuality != Percent || Settings.IsDynamicResolutionEnabled())
                            SetScaleOnly(Settings,{true,Percent});
                    })
                ]
            ]);

        AddOpticsRow(Settings,Rows,Label,true);

        Rows.Add(Label(NSLOCTEXT("FrontRooms","FrameRate","FRAME RATE")));
        const auto Rates = SNew(SHorizontalBox);
        constexpr FRate Steps[] = {{0,true},{30},{60},{120},{0}};
        for (const auto Rate : Steps)
        {
            const FText Text = Rate.bVSync ? NSLOCTEXT("FrontRooms","GraphicsRateVSync","VSYNC")
                : (Rate.Limit ? FText::AsNumber(Rate.Limit) : NSLOCTEXT("FrontRooms","GraphicsRateMax","MAX"));
            const FName Tag = Rate.bVSync ? FName(TEXT("FrontRooms.Graphics.Rate.VSync"))
                : FName(*FString::Printf(TEXT("FrontRooms.Graphics.Rate.%d"),Rate.Limit));
            Rates->AddSlot().AutoWidth().Padding(0,0,8,0)
            [
                SNew(SButton).Tag(Tag).Text(Text)
                .IsEnabled_Lambda([&Settings,Rate] { return !RateMatches(Settings,Rate); })
                .OnClicked_Lambda([&Settings,Rate]
                {
                    WriteRate(Settings,Rate);
                    Save(Settings);
                    return FReply::Handled();
                })
            ];
        }
        Rows.Add(Rates);
        AddOpticsRow(Settings,Rows,Label,false);
        AddLightDetailRow(Settings,Rows,Label,ELightDetail::AmbientOcclusion);
        AddLightDetailRow(Settings,Rows,Label,ELightDetail::Shadows);
        AddLightDetailRow(Settings,Rows,Label,ELightDetail::Bloom);
        Rows.Add(Label(NSLOCTEXT("FrontRooms","GraphicsReset","RESET GRAPHICS")));
        Rows.Add(
            SNew(SButton).Tag(TEXT("FrontRooms.Graphics.Reset"))
            .Text_Lambda([]
            {
                return FPlatformTime::Seconds()<ResetArmedUntil
                    ? NSLOCTEXT("FrontRooms","GraphicsConfirmReset","AGAIN TO RESET")
                    : NSLOCTEXT("FrontRooms","GraphicsResetNow","RESET");
            })
            .OnClicked_Lambda([&Settings]
            {
                const double Now = FPlatformTime::Seconds();
                if (Now<ResetArmedUntil)
                    SetPreset(Settings,DefaultPreset);
                else
                    ResetArmedUntil = Now+3.;
                return FReply::Handled();
            }));
    }
}
#endif
