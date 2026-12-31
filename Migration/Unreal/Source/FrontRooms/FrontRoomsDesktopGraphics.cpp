#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "HDRHelper.h"

#if PLATFORM_WINDOWS
#include "FrontRoomsDisplaySettings.h"
#include "FrontRoomsGraphicsLevels.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsTouchDisplay.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformTime.h"
#include "Widgets/SWindow.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <d3d12.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#if WITH_EDITOR
#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Engine/World.h"
#endif
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "LegacyScreenPercentageDriver.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Scalability.h"
#include "SceneTexturesConfig.h"

namespace FrontRoomsDesktopGraphics
{
    namespace
    {
        namespace Levels = FrontRoomsGraphicsLevels;

        constexpr TCHAR Section[] = TEXT("FrontRooms.Graphics");
        constexpr TCHAR ModeKey[] = TEXT("FixedResolution");
        constexpr TCHAR ScaleKey[] = TEXT("FixedRenderScalePercent");
        constexpr int32 ScaleMin = 50;
        constexpr int32 ScaleStep = 5;
        constexpr int32 ScaleMax = 100;
        constexpr int32 ScaleIntervals = (ScaleMax-ScaleMin)/ScaleStep;

        struct FScale
        {
            bool bFixed;
            int32 Remembered;
        };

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

        void SetGraphicsVariable(IConsoleVariable* Variable,TOptional<float> Value);
        int32 DisplayRefresh();

        int32 ReadInt(const TCHAR* Key,int32 Missing)
        {
            int32 Value = Missing;
            return GConfig && GConfig->GetInt(Section,Key,Value,GGameUserSettingsIni) ? Value : Missing;
        }

        void WriteInt(const TCHAR* Key,int32 Value)
        {
            if (GConfig) GConfig->SetInt(Section,Key,Value,GGameUserSettingsIni);
        }

        constexpr TCHAR RateKey[] = TEXT("FrameRate");

        /** FRAME RATE and VSYNC. The rate is a number of frames, FollowDisplay or NoCap. */
        struct FPace
        {
            int32 Rate = FrontRoomsDisplayRules::FollowDisplay;
            bool bVSync = true;
        };

        FPace ReadPace(const UGameUserSettings& Settings)
        {
            // Before VSYNC had a row of its own, the engine's two values were all that was saved.
            const bool bVSync = Settings.IsVSyncEnabled();
            const int32 Limit = FMath::RoundToInt(Settings.GetFrameRateLimit());
            const int32 Old = bVSync ? FrontRoomsDisplayRules::FollowDisplay : Limit>0 ? Limit : FrontRoomsDisplayRules::NoCap;
            return {ReadInt(RateKey,Old),bVSync};
        }

        FrontRoomsDisplayRules::FPacing Pacing(const UGameUserSettings& Settings)
        {
            const auto Pace = ReadPace(Settings);
            return FrontRoomsDisplayRules::Pace(Pace.bVSync,Pace.Rate,DisplayRefresh());
        }

        int32 PacedRefresh = 0;

        void ApplyPace(UGameUserSettings& Settings,FPace Pace)
        {
            PacedRefresh = DisplayRefresh();
            const auto Pacing = FrontRoomsDisplayRules::Pace(Pace.bVSync,Pace.Rate,PacedRefresh);
            Settings.SetVSyncEnabled(Pace.bVSync);
            Settings.SetFrameRateLimit(static_cast<float>(Pacing.Limit));
            auto& Console = IConsoleManager::Get();
            const TCHAR* System = GIsEditor ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings");
            int32 SystemVSync = 0;
            if (!GConfig || !GConfig->GetInt(System,TEXT("r.VSync"),SystemVSync,GEngineIni))
                if (auto* VSync = Console.FindConsoleVariable(TEXT("r.VSync")); VSync &&
                    (VSync->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameSetting)
                    VSync->Set(Pace.bVSync?1:0,ECVF_SetByGameSetting);
            if (auto* FPS = Console.FindConsoleVariable(TEXT("t.MaxFPS")); FPS &&
                (FPS->GetFlags()&ECVF_SetByMask)<=ECVF_SetByGameSetting)
                FPS->Set(Settings.GetFrameRateLimit(),ECVF_SetByGameSetting);
            SetGraphicsVariable(Console.FindConsoleVariable(TEXT("rhi.SyncInterval")),
                Pacing.Interval>1 ? TOptional<float>(float(Pacing.Interval)) : TOptional<float>());
        }

        void WritePace(UGameUserSettings& Settings,FPace Pace)
        {
            WriteInt(RateKey,Pace.Rate);
            ApplyPace(Settings,Pace);
        }

        void ApplySavedPace(UGameUserSettings& Settings)
        {
            if (!GConfig || FrontRoomsTouchDisplay::WantsTouchControls()) return;

            const FString SettingsSection = Settings.GetClass()->GetPathName();
            bool bSavedVSync = false;
            float SavedLimit = 0.f;
            const bool bSaved = GConfig->GetBool(*SettingsSection, TEXT("bUseVSync"), bSavedVSync, GGameUserSettingsIni) ||
                GConfig->GetFloat(*SettingsSection, TEXT("FrameRateLimit"), SavedLimit, GGameUserSettingsIni) ||
                Settings.IsVSyncEnabled() || Settings.GetFrameRateLimit() != 0.f;
            if (bSaved)
            {
                ApplyPace(Settings, ReadPace(Settings));
                return;
            }

            const auto* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
            if (VSync && (VSync->GetFlags() & ECVF_SetByMask) <= ECVF_SetByGameSetting)
                ApplyPace(Settings, {});
        }

        void ApplyDefaultDesktopScreenPercentage(const UGameUserSettings& Settings)
        {
            if (FrontRoomsTouchDisplay::WantsTouchControls() ||
                Settings.IsDynamicResolutionEnabled() || ReadScale(Settings).bFixed) return;

            auto& Console = IConsoleManager::Get();
            auto* Mode = Console.FindConsoleVariable(TEXT("r.ScreenPercentage.Default.Desktop.Mode"));
            const auto* ManualDefault = Console.FindConsoleVariable(TEXT("r.ScreenPercentage.Default"));
            const auto* ExplicitScale = Console.FindConsoleVariable(TEXT("r.ScreenPercentage"));
            if (!Mode || !ManualDefault || !ExplicitScale ||
                (Mode->GetFlags() & ECVF_SetByMask) != ECVF_SetByConstructor ||
                (ManualDefault->GetFlags() & ECVF_SetByMask) != ECVF_SetByConstructor ||
                Mode->GetInt() != int32(EScreenPercentageMode::BasedOnDisplayResolution) ||
                ExplicitScale->GetFloat() > 0.f || ManualDefault->GetFloat() != float(ScaleMax)) return;

            // Desktop AUTO uses the original renderer's full-resolution scale. Positive manual scales still take priority.
            static const FName Tag(TEXT("FrontRooms.DesktopGraphics.AutoResolution"));
            Mode->Set(int32(EScreenPercentageMode::Manual), IConsoleVariable::FSetContext(ECVF_SetByGameSetting, Tag));
        }

        void WriteScale(UGameUserSettings& Settings,FScale Scale,Scalability::FQualityLevels Groups)
        {
            Settings.SetResolutionScaleValueEx(Scale.bFixed ? float(Scale.Remembered) : float(ScaleMax));
            Settings.SetDynamicResolutionEnabled(false);
            GEngine->SetDynamicResolutionUserSetting(false);
            Groups.ResolutionQuality = Settings.ScalabilityQuality.ResolutionQuality;
            Scalability::SetQualityLevels(Groups);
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

        int32 DesktopAASelection(const FOptics& Optics)
        {
            if (Optics.AntiAliasing != INDEX_NONE) return Optics.AntiAliasing;
            static const auto* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
            if (!Method) return INDEX_NONE;
            switch (Method->GetInt())
            {
            case AAM_None: return 0;
            case AAM_FXAA: return 1;
            case AAM_TemporalAA:
            case AAM_TSR: return 2;
            default: return INDEX_NONE;
            }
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

        constexpr TCHAR SceneHDRKey[] = TEXT("SceneHDREnabled");
        const FName SceneHDRTag(TEXT("FrontRooms.DesktopGraphics.SceneHDR"));
        const FName SceneHDRPIETag(TEXT("FrontRooms.DesktopGraphics.SceneHDR.PIE"));
        TOptional<EConsoleVariableFlags> SceneSDROverride;
        bool bSceneHDRPIE = false;

        bool HasSceneHDRScope()
        {
            return (!GIsEditor || bSceneHDRPIE) && !IsRunningCommandlet();
        }

        bool IsSceneHDRBackend()
        {
            return GDynamicRHI && RHIGetInterfaceType() == ERHIInterfaceType::D3D12 &&
                GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM5;
        }

        IConsoleVariable* SceneColorFormatVariable()
        {
            static auto* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SceneColorFormat"));
            return Variable;
        }

        bool SupportsWritableSDRSceneColor()
        {
            const auto& Format = GPixelFormats[PF_R8G8B8A8];
            constexpr auto Required = EPixelFormatCapabilities::RenderTarget | EPixelFormatCapabilities::TextureSample |
                EPixelFormatCapabilities::UAV | EPixelFormatCapabilities::TypedUAVStore;
            if (!Format.Supported) return false;
            const auto Missing = Required & ~Format.Capabilities;
            if (Missing == EPixelFormatCapabilities::None) return true;
            if (Missing != EPixelFormatCapabilities::RenderTarget) return false;

            // D3D12 reports the render target bit for the typed RTV that the renderer actually creates.
            // The engine's PF_R8G8B8A8 capability entry queries that bit on the typeless resource.
            auto* Device = static_cast<ID3D12Device*>(GDynamicRHI->RHIGetNativeDevice());
            if (!Device) return false;
            static ID3D12Device* CapabilityDevice = nullptr;
            static bool bTypedRTV = false;
            if (CapabilityDevice != Device)
            {
                D3D12_FEATURE_DATA_FORMAT_SUPPORT Support{};
                Support.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                const HRESULT Result = Device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &Support, sizeof(Support));
                constexpr auto RequiredView = D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_RENDER_TARGET |
                    D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE | D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW;
                bTypedRTV = SUCCEEDED(Result) && (Support.Support1 & RequiredView) == RequiredView &&
                    (Support.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE) != 0;
                CapabilityDevice = Device;
            }
            return bTypedRTV;
        }

        bool CanSwitchSceneHDR()
        {
            if (!HasSceneHDRScope() || !IsSceneHDRBackend()) return false;
            static const auto* Alpha = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PostProcessing.PropagateAlpha"));
            const auto* Variable = SceneColorFormatVariable();
            if (!Alpha || Alpha->GetBool() || !Variable) return false;
            const auto Priority = Variable->GetFlags() & ECVF_SetByMask;
            const bool bOwnCurrentValue = SceneSDROverride.IsSet() && Priority == *SceneSDROverride && Variable->GetInt() == 0;
            return (Priority < ECVF_SetByGameSetting || bOwnCurrentValue) && SupportsWritableSDRSceneColor();
        }

        EPixelFormat MainSceneColorFormat()
        {
            EPixelFormat Format = PF_Unknown;
            ETextureCreateFlags Flags = TexCreate_None;
            static const auto* Alpha = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PostProcessing.PropagateAlpha"));
            GetSceneColorFormatAndCreateFlags(GMaxRHIFeatureLevel, Alpha && Alpha->GetBool(), TexCreate_None,
                1, false, Format, Flags);
            return Format;
        }

        bool IsSceneHDREnabled()
        {
            const EPixelFormat Format = MainSceneColorFormat();
            return Format != PF_R8G8B8A8 && Format != PF_A2B10G10R10;
        }

        void ClearSceneSDROverride()
        {
            if (!SceneSDROverride.IsSet()) return;
            if (auto* Variable = SceneColorFormatVariable())
            {
                const EConsoleVariableFlags Priority = *SceneSDROverride;
                // PIE uses an array priority. Removing this tag preserves other editor preview overrides.
                Variable->Unset(Priority, Priority == ECVF_SetByPreview ? SceneHDRPIETag : SceneHDRTag);
                IConsoleManager::Get().CallAllConsoleVariableSinks();
            }
            SceneSDROverride.Reset();
        }

        bool ApplySceneHDR(bool bEnabled)
        {
            if (!CanSwitchSceneHDR()) return false;
            if (bEnabled)
            {
                ClearSceneSDROverride();
            }
            else if (!SceneSDROverride.IsSet())
            {
                auto* Variable = SceneColorFormatVariable();
                const EConsoleVariableFlags Priority = bSceneHDRPIE ? ECVF_SetByPreview : ECVF_SetByGameSetting;
                Variable->Set(0, IConsoleVariable::FSetContext(Priority, bSceneHDRPIE ? SceneHDRPIETag : SceneHDRTag));
                if ((Variable->GetFlags() & ECVF_SetByMask) != Priority || Variable->GetInt() != 0) return false;
                SceneSDROverride = Priority;
                IConsoleManager::Get().CallAllConsoleVariableSinks();
            }

            const EPixelFormat Format = MainSceneColorFormat();
            UE_LOG(LogTemp, Display, TEXT("FrontRooms scene HDR RENDER requested %s; resolved main scene format %s."),
                bEnabled ? TEXT("ON") : TEXT("OFF"), GPixelFormats[Format].Name);
            const bool bApplied = IsSceneHDREnabled() == bEnabled;
            if (!bApplied && !bEnabled) ClearSceneSDROverride();
            return bApplied;
        }

        void RestoreSceneHDR()
        {
            if (!CanSwitchSceneHDR() || !GConfig) return;
            bool bEnabled = true;
            GConfig->GetBool(Section, SceneHDRKey, bEnabled, GGameUserSettingsIni);
            ApplySceneHDR(bEnabled);
        }

        void SaveSceneHDR(bool bEnabled)
        {
            if (!GConfig || !ApplySceneHDR(bEnabled)) return;
            GConfig->SetBool(Section, SceneHDRKey, bEnabled, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }

        void ApplyOptics(const UGameUserSettings& Settings)
        {
            const FOptics Optics = ReadOptics();
            const bool bScaled = IsScaled(Settings);
            // Temporal anti-aliasing builds the full picture from several smaller ones, so below 100 percent it is the sharp
            // upscaler as well. Only SOFT, and the two plain kinds of smoothing, draw a small picture and stretch it.
            const bool bTemporal = Optics.AntiAliasing==INDEX_NONE || Optics.AntiAliasing==2;
            const bool bStretched = bScaled && Optics.Upscaler!=INDEX_NONE && (Optics.Upscaler==1 || !bTemporal);
            auto& Console = IConsoleManager::Get();
            auto* Method = Console.FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
            int32 NativeAA = INDEX_NONE;
            if (Optics.AntiAliasing==INDEX_NONE)
            {
                // Read the engine baseline after releasing our temporary TSR-to-TAA choice.
                SetGraphicsVariable(Method,{});
                if (bStretched && Method && Method->GetInt()==AAM_TSR)
                    NativeAA = AAM_TemporalAA;
            }
            else
            {
                const EAntiAliasingMethod Methods[] = {AAM_None,AAM_FXAA,bStretched?AAM_TemporalAA:AAM_TSR};
                NativeAA = Methods[Optics.AntiAliasing];
            }
            if (NativeAA!=INDEX_NONE) SetGraphicsVariable(Method,NativeAA);
            SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.TemporalAA.Upsampling")),
                bStretched ? TOptional<float>(0.f) : TOptional<float>());
            SetGraphicsVariable(Console.FindConsoleVariable(TEXT("r.Upscale.Quality")),
                bStretched ? TOptional<float>(float(Optics.Upscaler==1 ? NativeSoft : NativeSharp)) : TOptional<float>());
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

        // A level's render scale goes with the size of the window, until the player picks one.
        constexpr TCHAR FollowKey[] = TEXT("ScaleFollowsLevel");

        /** AUTO is AUTO, whatever scale FIXED would come back with. */
        bool IsSameScale(FScale One,FScale Other)
        {
            return One.bFixed==Other.bFixed && (!One.bFixed || One.Remembered==Other.Remembered);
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
        constexpr TCHAR BloomQuality[] = TEXT("r.BloomQuality");

        /** The level under the rows: the last one picked, by the player or by the game itself. A changed row keeps it. */
        int32 BaseLevel()
        {
            const int32 Level = ReadInt(PresetKey,INDEX_NONE);
            return Level>=Levels::Low && Level<=Levels::Ultra ? Level : Levels::Ultra;
        }

        constexpr TCHAR TracingKey[] = TEXT("RayTracing");

        /** Whether the light is traced: what the player said, or else what this computer is good at. */
        bool IsTraced()
        {
            const int32 Choice = ReadInt(TracingKey,INDEX_NONE);
            return Levels::CanTrace() && (Choice==INDEX_NONE ? Levels::TracesByDefault() : Choice!=0);
        }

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
            const auto& Rows = Levels::Rows(Preset);
            return {Rows.AmbientOcclusion,Rows.Shadows,Rows.Bloom};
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

        /** The rows as they are applied: one that nobody has touched shows what the level under it says. */
        FLightDetails ResolvedLightDetails(FLightDetails Details)
        {
            const auto Level = PresetLightDetails(BaseLevel());
            if (Details.AmbientOcclusion==INDEX_NONE) Details.AmbientOcclusion = Level.AmbientOcclusion;
            if (Details.Shadows==INDEX_NONE) Details.Shadows = Level.Shadows;
            if (Details.Bloom==INDEX_NONE) Details.Bloom = Level.Bloom;
            return Details;
        }

        void ApplyLightDetails(FLightDetails Details)
        {
            Details = ResolvedLightDetails(Details);
            auto& Console = IConsoleManager::Get();
            const auto Write = [&Console](const TCHAR* Key,TOptional<float> Value)
            {
                SetGraphicsVariable(Console.FindConsoleVariable(Key),Value);
            };
            Write(AOSampling,Details.AmbientOcclusion==0 ? 2.f : 1.f);
            Write(BloomQuality,Details.Bloom==0 ? 4.f : 5.f);
            Levels::ApplyLight(IsTraced(),Details.Shadows,Write);
        }

        /** The half of a level that no row stands for: the engine's own quality groups. */
        void ApplyGroups(UGameUserSettings& Settings)
        {
            auto Groups = Levels::Groups(BaseLevel(),IsTraced());
            Groups.ResolutionQuality = Settings.ScalabilityQuality.ResolutionQuality;
            Settings.ScalabilityQuality = Groups;
            Scalability::SetQualityLevels(Groups);
        }

        void SetTraced(UGameUserSettings& Settings,bool bTraced)
        {
            WriteInt(TracingKey,bTraced==Levels::TracesByDefault() ? INDEX_NONE : int32(bTraced));
            ApplyGroups(Settings);
            ApplyLightDetails(ReadLightDetails());
            Save(Settings);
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

        int32 DesktopLightSelection(ELightDetail Detail)
        {
            auto Values = ResolvedLightDetails(ReadLightDetails());
            return DetailPreference(Values, Detail);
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
            return Pacing(Settings).Target;
        }

#if WITH_DEV_AUTOMATION_TESTS
        TOptional<FIntPoint> WindowForTest;
#endif

        /** The size of the game's picture. Zero while there is none. */
        FIntPoint WindowSize()
        {
#if WITH_DEV_AUTOMATION_TESTS
            if (WindowForTest) return *WindowForTest;
#endif
            const auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            const FIntPoint Size = Client && Client->Viewport ? Client->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
            return Size.X>0 && Size.Y>0 ? Size : FIntPoint::ZeroValue;
        }

        FScale PresetScale(int32 Preset)
        {
            const FIntPoint Window = WindowSize();
            const int32 Scale = Levels::Scale(Preset,double(Window.X)*Window.Y*1e-6);
            return {Scale<ScaleMax,Scale};
        }

        /** The player's choice. One that is the level's own anyway leaves the level as it was. */
        void SetScaleOnly(UGameUserSettings& Settings,FScale Scale)
        {
            WriteInt(FollowKey,int32(IsSameScale(Scale,PresetScale(BaseLevel()))));
            WriteScale(Settings,Scale,Scalability::GetQualityLevels());
            ApplyOptics(Settings);
            Save(Settings);
        }

        FrontRoomsProceduralAir::EQuality PresetAir(int32 Preset)
        {
            return Levels::Rows(Preset).bDriftingAir ? FrontRoomsProceduralAir::EQuality::High : FrontRoomsProceduralAir::EQuality::Low;
        }

        float DesktopResolutionPercent()
        {
            const auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (!Client || !Client->Viewport)
            {
                const auto* Screen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
                return Screen ? Screen->GetFloat() : 0.f;
            }

            const auto Size = Client->Viewport->GetSizeXY();
            if (Size.X <= 0 || Size.Y <= 0) return 0.f;

            // Use the game's static screen percentage path, including UE's automatic 0% scalability setting.
            FStaticResolutionFractionHeuristic Scale;
            Scale.Settings.PullRunTimeRenderingSettings(EViewStatusForScreenPercentage::Desktop);
            Scale.TotalDisplayedPixelCount = Size.X * Size.Y;
            Scale.DPIScale = Client->GetDPIScale();
            static const auto* Secondary = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SecondaryScreenPercentage.GameViewport"));
            const float SecondaryPercent = Secondary ? Secondary->GetFloat() : 0.f;
            Scale.SecondaryViewFraction = SecondaryPercent > 0.f ? FMath::Min(1.f, SecondaryPercent / 100.f)
                : Client->GetDPIDerivedResolutionFraction();
            return 100.f * Scale.ResolveResolutionFraction();
        }

        /** The size of the picture at a share of the window, for RENDER RESOLUTION's notes. */
        FString PixelsDrawn(int32 Percent)
        {
            const FIntPoint Size = WindowSize();
            if (Size.X==0) return {};
            return FrontRoomsDisplayRules::SizeWord({FMath::RoundToInt32(Size.X*Percent*.01),FMath::RoundToInt32(Size.Y*Percent*.01)});
        }

        bool PresetMatches(const UGameUserSettings& Settings,int32 Preset)
        {
            const auto Scale = PresetScale(Preset);
            const auto Groups = Levels::Groups(Preset,IsTraced());
            auto ActiveGroups = Scalability::GetQualityLevels();
            // Resolution quality can be unset under AUTO. Compare the live viewport's resolved scale separately.
            ActiveGroups.ResolutionQuality = Groups.ResolutionQuality;
            const auto Optics = ReadOptics();
            const auto Expected = PresetLightDetails(Preset);
            return ReadPace(Settings).Rate==FrontRoomsDisplayRules::FollowDisplay && !Settings.IsDynamicResolutionEnabled() &&
                ActiveGroups==Groups && IsTraced()==Levels::TracesByDefault() && ReadScale(Settings).bFixed==Scale.bFixed &&
                FMath::IsNearlyEqual(DesktopResolutionPercent(), float(Scale.Remembered), .01f) &&
                (Optics.Upscaler==0 || (!Scale.bFixed && Optics.Upscaler==INDEX_NONE)) &&
                DesktopAASelection(Optics)==Levels::Rows(Preset).AntiAliasing &&
                DesktopLightSelection(ELightDetail::AmbientOcclusion)==Expected.AmbientOcclusion &&
                DesktopLightSelection(ELightDetail::Shadows)==Expected.Shadows &&
                DesktopLightSelection(ELightDetail::Bloom)==Expected.Bloom &&
                FrontRoomsProceduralAir::GetQuality()==PresetAir(Preset);
        }

        // Which contents of the levels wrote the saved rows, and whether the game picked the level or the player did.
        constexpr TCHAR EditionKey[] = TEXT("PresetEdition");
        constexpr TCHAR ChosenKey[] = TEXT("PresetChosenByGame");
        constexpr int32 Edition = 2;

        void WriteLevel(UGameUserSettings& Settings,int32 Preset,bool bByGame)
        {
            ResetArmedUntil = 0.;
            WriteInt(PresetKey,Preset);
            WriteInt(EditionKey,Edition);
            WriteInt(ChosenKey,int32(bByGame));
            WriteInt(TracingKey,INDEX_NONE);
            ApplyGroups(Settings);
            WriteOptics(Settings,{0,Levels::Rows(Preset).AntiAliasing});
            WriteLightDetails(PresetLightDetails(Preset));
        }

        void SetPreset(UGameUserSettings& Settings,int32 Preset,bool bByGame=false)
        {
            WriteLevel(Settings,Preset,bByGame);
            WriteInt(FollowKey,1);
            WriteScale(Settings,PresetScale(Preset),Settings.ScalabilityQuality);
            ApplyOptics(Settings);
            FrontRoomsProceduralAir::SetQuality(PresetAir(Preset));
            Save(Settings);
        }

        FIntPoint FollowedWindow = FIntPoint::ZeroValue;

        /** Nothing is saved here: a display on trial may still be taken back, and the next start looks at its own window anyway. */
        void FollowWindow(UGameUserSettings& Settings)
        {
            if (GIsEditor || ReadInt(FollowKey,0)==0 || FrontRoomsTouchDisplay::WantsTouchControls()) return;
            const FScale Level = PresetScale(BaseLevel());
            if (IsSameScale(ReadScale(Settings),Level)) return;
            WriteScale(Settings,Level,Scalability::GetQualityLevels());
            ApplyOptics(Settings);
        }

        /** True when the saved rows are the ones a level wrote before its contents were measured. A mix of the player's own is not. */
        bool HasFirstEditionRows(const UGameUserSettings& Settings,int32 Preset)
        {
            struct FOld
            {
                int32 Scale;
                int32 AntiAliasing;
                int32 AmbientOcclusion;
                int32 Shadows;
                int32 Bloom;
            };
            constexpr FOld Rows[] = {{70,0,0,0,0},{85,1,0,1,0},{100,2,1,2,1},{100,2,1,2,1}};
            const FOld& Old = Rows[Preset];
            const auto Scale = ReadScale(Settings);
            const auto Optics = ReadOptics();
            const auto Details = ReadLightDetails();
            return Scale.bFixed==(Old.Scale<ScaleMax) && (!Scale.bFixed || Scale.Remembered==Old.Scale) &&
                Optics.Upscaler==0 && Optics.AntiAliasing==Old.AntiAliasing && Details.AmbientOcclusion==Old.AmbientOcclusion &&
                Details.Shadows==Old.Shadows && Details.Bloom==Old.Bloom &&
                FrontRoomsProceduralAir::GetQuality()==FrontRoomsProceduralAir::EQuality::High;
        }

        /** True while no row has been changed since the level wrote them all. */
        bool HasLevelRows(int32 Preset)
        {
            const auto Optics = ReadOptics();
            const auto Details = ReadLightDetails();
            const auto Own = PresetLightDetails(Preset);
            return ReadInt(FollowKey,0)!=0 && ReadInt(TracingKey,INDEX_NONE)==INDEX_NONE && Optics.Upscaler==0 &&
                Optics.AntiAliasing==Levels::Rows(Preset).AntiAliasing && Details.AmbientOcclusion==Own.AmbientOcclusion &&
                Details.Shadows==Own.Shadows && Details.Bloom==Own.Bloom && FrontRoomsProceduralAir::GetQuality()==PresetAir(Preset);
        }

        /** Writes a level where a first start, another graphics card or new contents of the saved level ask for it. */
        bool RenewPreset(UGameUserSettings& Settings)
        {
            if (!GConfig || FrontRoomsTouchDisplay::WantsTouchControls()) return false;

            const int32 Saved = ReadInt(PresetKey,INDEX_NONE);
            if (Saved<Levels::Low || Saved>Levels::Ultra)
            {
                for (const TCHAR* Key : {ModeKey,ScaleKey,UpscalerKey,AntiAliasingKey,AmbientOcclusionKey,ShadowsKey,BloomKey,TracingKey})
                    if (FString Row; GConfig->GetString(Section,Key,Row,GGameUserSettingsIni)) return false;
                if (!Levels::IsMeasured()) return false;
                SetPreset(Settings,Levels::Default(),true);
                return true;
            }
            if (Levels::IsNewCard() && Levels::IsMeasured() && ReadInt(ChosenKey,0)!=0 && HasLevelRows(Saved))
            {
                SetPreset(Settings,Levels::Default(),true);
                return true;
            }
            if (ReadInt(EditionKey,1)<Edition)
            {
                if (HasFirstEditionRows(Settings,Saved))
                {
                    SetPreset(Settings,Saved);
                    return true;
                }
                // The player's own mix. It is looked at only once, or a later change that happens to match would lose its rows.
                WriteInt(EditionKey,Edition);
            }
            return false;
        }

#if !UE_BUILD_SHIPPING
        /** What two of the page's rows do, for measurements and pictures without the page. */
        FAutoConsoleCommand LevelCommand(TEXT("FrontRooms.Graphics.Level"),
            TEXT("Picks a QUALITY level like the settings page: 0 LOW to 3 ULTRA, then 0 or 1 for RAY TRACING."),
            FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
            {
                auto* Settings = UGameUserSettings::GetGameUserSettings();
                if (!Settings || Args.IsEmpty()) return;
                SetPreset(*Settings,FMath::Clamp(FCString::Atoi(*Args[0]),Levels::Low,Levels::Ultra));
                if (Args.Num()>1) SetTraced(*Settings,FCString::Atoi(*Args[1])!=0);
            }));
#endif
    }


    FFrameRate ReadFrameRate()
    {
        const auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
        return {MeasuredFPS, Settings ? FMath::Max(1, FrameTarget(*Settings)) : 60};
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

        // Another screen, or another refresh rate of the same one: a cap counts its refreshes.
        if (PacedRefresh && PacedRefresh!=DisplayRefresh())
            if (auto* Settings = UGameUserSettings::GetGameUserSettings()) ApplyPace(*Settings,ReadPace(*Settings));

        if (const FIntPoint Window = WindowSize(); Window.X>0 && Window!=FollowedWindow)
        {
            FollowedWindow = Window;
            if (auto* Settings = UGameUserSettings::GetGameUserSettings()) FollowWindow(*Settings);
        }
    }

#if WITH_DEV_AUTOMATION_TESTS
    void SetWindowForTest(TOptional<FIntPoint> Size) { WindowForTest = Size; }
#endif

    bool CanAdjust(ERenderDetail Detail)
    {
        return Detail != ERenderDetail::AmbientOcclusion || VisibilityAO();
    }

    int32 ReadDetail(ERenderDetail Detail)
    {
        if (Detail == ERenderDetail::Upscaling) return ReadOptics().Upscaler;
        if (Detail == ERenderDetail::AntiAliasing) return ReadOptics().AntiAliasing;
        auto Lighting = ReadLightDetails();
        const auto Kind = Detail == ERenderDetail::AmbientOcclusion ? ELightDetail::AmbientOcclusion
            : Detail == ERenderDetail::Shadows ? ELightDetail::Shadows : ELightDetail::Bloom;
        return DetailPreference(Lighting, Kind);
    }

    void WriteDetail(UGameUserSettings& Settings, ERenderDetail Detail, int32 Value)
    {
        if (Detail == ERenderDetail::Upscaling || Detail == ERenderDetail::AntiAliasing)
        {
            auto Optics = ReadOptics();
            (Detail == ERenderDetail::Upscaling ? Optics.Upscaler : Optics.AntiAliasing) = Value;
            WriteOptics(Settings, Optics);
            return;
        }
        auto Lighting = ReadLightDetails();
        const auto Kind = Detail == ERenderDetail::AmbientOcclusion ? ELightDetail::AmbientOcclusion
            : Detail == ERenderDetail::Shadows ? ELightDetail::Shadows : ELightDetail::Bloom;
        DetailPreference(Lighting, Kind) = Value;
        WriteLightDetails(Lighting);
    }

    void ResetDetails(UGameUserSettings& Settings, int32 Preset)
    {
        WriteLevel(Settings, Preset, false);
    }

    bool CanAdjustSceneHdr() { return CanSwitchSceneHDR(); }

    bool IsSceneHdrEnabled() { return GDynamicRHI && IsSceneHDREnabled(); }

    void SetSceneHdrEnabled(bool bEnabled) { SaveSceneHDR(bEnabled); }

#if WITH_EDITOR
    void BeginSceneHDRPIE(bool bSimulating)
    {
        const UWorld* World = GEditor ? GEditor->PlayWorld : nullptr;
        if (bSimulating || !World || World->WorldType != EWorldType::PIE ||
            World->GetFeatureLevel() < ERHIFeatureLevel::SM5) return;
        bSceneHDRPIE = true;
        RestoreSceneHDR();
    }

    void EndSceneHDRPIE(bool)
    {
        if (!bSceneHDRPIE) return;
        bSceneHDRPIE = false;
        ClearSceneSDROverride();
    }
#endif

    void ApplySavedSettings()
    {
        // The editor keeps its own quality settings.
        auto* Settings = UGameUserSettings::GetGameUserSettings();
        if (!Settings || GIsEditor || IsRunningCommandlet()) return;

        Levels::Measure();
        ApplySavedPace(*Settings);
        RestoreSceneHDR();
        if (!RenewPreset(*Settings))
        {
            ApplyGroups(*Settings);
            ApplyOptics(*Settings);
            ApplyLightDetails(ReadLightDetails());
        }
        ApplyDefaultDesktopScreenPercentage(*Settings);
        IConsoleManager::Get().CallAllConsoleVariableSinks();
        FrontRoomsDisplaySettings::Start();
    }


    void AppendDesktopRows(UGameUserSettings& Settings, TArray<TSharedRef<SWidget>>& Rows)
    {
        namespace UI = FrontRoomsDesktopSettingsRows;
        const auto Focus = MakeShared<UI::FFocus>();
        const auto Word = [](const TCHAR* Text) { return FText::FromString(Text); };
        const auto Add = [&](const TCHAR* Name, const TCHAR* Sentence, TArray<UI::FChoice> Choices, TAttribute<int32> Default,
            bool bMono = false, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0)
        {
            Rows.Add(UI::Segments(Focus, Word(Name), Word(Sentence), MoveTemp(Choices), Default, bMono, Visibility, Cost));
        };
        FrontRoomsDisplaySettings::AppendRows(Focus, Rows);
        Rows.Add(UI::Section(Word(TEXT("PRESET"))));

        TArray<UI::FChoice> Presets;
        constexpr const TCHAR* PresetWords[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("ULTRA"), TEXT("CUSTOM")};
        constexpr const TCHAR* PresetNotes[] = {TEXT("70 %"), TEXT("85 %"), TEXT("100 %"), TEXT("FULL LOOK"), TEXT("YOUR MIX")};
        const int32 DefaultLevel = Levels::Default();
        const auto& Standard = Levels::Rows(DefaultLevel);
        const auto IsPreset = [&Settings](int32 Index)
        {
            const int32 Preset = BaseLevel();
            const bool bCustom = !PresetMatches(Settings, Preset);
            return Index == 4 ? bCustom : !bCustom && Index == Preset;
        };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(PresetWords); ++Index)
        {
            const auto OnClick = Index == 4 ? FOnClicked() : FOnClicked::CreateLambda([&Settings, Index, IsPreset]
            {
                if (!IsPreset(Index))
                {
                    WritePace(Settings, {FrontRoomsDisplayRules::FollowDisplay, Settings.IsVSyncEnabled()});
                    SetPreset(Settings, Index);
                }
                return FReply::Handled();
            });
            const FName Tag = Index == 4 ? FName(TEXT("FrontRooms.Graphics.Custom")) :
                FName(*FString::Printf(TEXT("FrontRooms.Graphics.Quality.%d"), Index));
            UI::FChoice Choice{Word(PresetWords[Index]), Word(PresetNotes[Index]), Tag,
                TAttribute<bool>::CreateLambda([IsPreset, Index] { return IsPreset(Index); }), OnClick};
            if (Index < Levels::Ultra)
                Choice.DynamicNote = TAttribute<FText>::CreateLambda([Index]
                {
                    return FText::FromString(FString::Printf(TEXT("%d %%"), PresetScale(Index).Remembered));
                });
            Presets.Add(MoveTemp(Choice));
        }
        Add(TEXT("QUALITY"), TEXT("Sets every detail below at once. ULTRA is the game's full look; lower presets keep the frame steady on smaller computers. Change a detail and it reads CUSTOM."),
            MoveTemp(Presets), DefaultLevel);
        Rows.Add(UI::Section(Word(TEXT("DETAIL")), Focus));

        TArray<UI::FChoice> Resolution;
        for (const bool bFixed : {false, true})
        {
            const auto DrawnPixels = TAttribute<FText>::CreateLambda([&Settings, bFixed]
            {
                return FText::FromString(PixelsDrawn(bFixed ? ReadScale(Settings).Remembered : ScaleMax));
            });
            Resolution.Add({Word(bFixed ? TEXT("FIXED") : TEXT("AUTO")), FText::GetEmpty(),
                bFixed ? FName(TEXT("FrontRooms.Graphics.Resolution.Fixed")) : FName(TEXT("FrontRooms.Graphics.Resolution.Auto")),
                TAttribute<bool>::CreateLambda([&Settings, bFixed] { return ReadScale(Settings).bFixed == bFixed; }),
                FOnClicked::CreateLambda([&Settings, bFixed]
                {
                    SetScaleOnly(Settings, {bFixed, ReadScale(Settings).Remembered});
                    return FReply::Handled();
                }), {}, DrawnPixels});
        }
        Add(TEXT("RENDER RESOLUTION"), TEXT("AUTO draws at the window's full size. FIXED lets you draw at a share of it."),
            MoveTemp(Resolution), TAttribute<int32>::CreateLambda([DefaultLevel] { return PresetScale(DefaultLevel).bFixed ? 1 : 0; }),
            false, EVisibility::Visible, 3);

        TArray<UI::FChoice> ScaleStops;
        TArray<float> ScalePositions;
        for (int32 Index = 0; Index <= ScaleIntervals; ++Index)
        {
            const int32 Percent = ScaleMin + Index * ScaleStep;
            const FText Note = Index == 0 ? Word(TEXT("SOFTEST")) : Index == ScaleIntervals ? Word(TEXT("SHARPEST")) : FText::GetEmpty();
            ScaleStops.Add({
                FText::FromString(FString::Printf(TEXT("%d%%"), Percent)), Note, NAME_None,
                TAttribute<bool>::CreateLambda([&Settings, Percent] { return ReadScale(Settings).Remembered == Percent; }),
                FOnClicked::CreateLambda([&Settings, Percent]
                {
                    if (Settings.ScalabilityQuality.ResolutionQuality != Percent || Settings.IsDynamicResolutionEnabled())
                        SetScaleOnly(Settings, {true, Percent});
                    return FReply::Handled();
                })});
            ScalePositions.Add(float(Index) / ScaleIntervals);
        }
        Rows.Add(UI::SliderRow(Focus, Word(TEXT("RENDER SCALE")),
            Word(TEXT("Draws the picture at this share of the screen, then scales it up. Lower is smoother and softer; text and the HUD stay sharp.")),
            TEXT("FrontRooms.Graphics.Resolution.Scale"), MoveTemp(ScaleStops), MoveTemp(ScalePositions),
            TAttribute<int32>::CreateLambda([DefaultLevel] { return (PresetScale(DefaultLevel).Remembered - ScaleMin) / ScaleStep; }),
            TAttribute<EVisibility>::CreateLambda([&Settings]
            {
                return ReadScale(Settings).bFixed ? EVisibility::Visible : EVisibility::Collapsed;
            }), 3));

        const auto AddOptics = [&](bool bUpscaler)
        {
            TArray<UI::FChoice> Choices;
            constexpr const TCHAR* Upscaling[] = {TEXT("SHARP"), TEXT("SOFT")};
            constexpr const TCHAR* UpscaleNotes[] = {TEXT("BICUBIC"), TEXT("BILINEAR")};
            constexpr const TCHAR* AA[] = {TEXT("OFF"), TEXT("LOW"), TEXT("HIGH")};
            constexpr const TCHAR* AANotes[] = {TEXT("JAGGED"), TEXT("FXAA"), TEXT("TEMPORAL")};
            for (int32 Index = 0; Index < (bUpscaler ? 2 : 3); ++Index)
            {
                UI::FChoice Choice{Word(bUpscaler ? Upscaling[Index] : AA[Index]), Word(bUpscaler ? UpscaleNotes[Index] : AANotes[Index]),
                    FName(*FString::Printf(TEXT("FrontRooms.Graphics.%s.%d"), bUpscaler ? TEXT("Upscale") : TEXT("AA"), Index)),
                    TAttribute<bool>::CreateLambda([bUpscaler, Index]
                    {
                        const auto Optics = ReadOptics();
                        return (bUpscaler ? Optics.Upscaler : DesktopAASelection(Optics)) == Index;
                    }),
                    FOnClicked::CreateLambda([&Settings, bUpscaler, Index]
                    {
                        auto Optics = ReadOptics();
                        (bUpscaler ? Optics.Upscaler : Optics.AntiAliasing) = Index;
                        WriteOptics(Settings, Optics);
                        Save(Settings);
                        return FReply::Handled();
                    })};
                if (bUpscaler && Index == 0)
                    Choice.DynamicNote = TAttribute<FText>::CreateLambda([]
                    {
                        return FText::FromString(DesktopAASelection(ReadOptics()) == 2 ? TEXT("TSR") : TEXT("BICUBIC"));
                    });
                Choices.Add(MoveTemp(Choice));
            }
            Add(bUpscaler ? TEXT("UPSCALING") : TEXT("ANTI-ALIASING"),
                bUpscaler ? TEXT("How the smaller picture is scaled up to the screen. SHARP restores edges; SOFT is a plain, smooth scale.")
                    : TEXT("Smooths jagged edges. LOW uses FXAA and HIGH uses temporal anti-aliasing."),
                MoveTemp(Choices), bUpscaler ? 0 : Standard.AntiAliasing, false,
                TAttribute<EVisibility>::CreateLambda([&Settings, bUpscaler]
                {
                    return !bUpscaler || IsScaled(Settings) ? EVisibility::Visible : EVisibility::Collapsed;
                }), bUpscaler ? 0 : 1);
        };
        AddOptics(true);

        Rows.Add(UI::SwitchRow(Focus, Word(TEXT("VSYNC")),
            Word(TEXT("ON waits for the screen, so the picture never tears. OFF sends each frame out as soon as it is drawn: a little less delay, but a line may tear across the picture.")),
            TEXT("FrontRooms.Graphics.VSync"), TAttribute<bool>::CreateLambda([&Settings] { return Settings.IsVSyncEnabled(); }),
            [&Settings](bool bOn)
            {
                WritePace(Settings, {ReadPace(Settings).Rate, bOn});
                Save(Settings);
            }, true, Word(TEXT("MAY TEAR")), Word(TEXT("NO TEARING"))));

        TArray<UI::FChoice> Rates;
        constexpr int32 RateValues[] = {FrontRoomsDisplayRules::FollowDisplay, 30, 60, 120, FrontRoomsDisplayRules::NoCap};
        constexpr const TCHAR* RateNotes[] = {TEXT(""), TEXT("33 MS"), TEXT("17 MS"), TEXT("8 MS"), TEXT("")};
        constexpr const TCHAR* RateTags[] = {TEXT("FrontRooms.Graphics.Rate.Display"), TEXT("FrontRooms.Graphics.Rate.30"),
            TEXT("FrontRooms.Graphics.Rate.60"), TEXT("FrontRooms.Graphics.Rate.120"), TEXT("FrontRooms.Graphics.Rate.Max")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(RateValues); ++Index)
        {
            const int32 Rate = RateValues[Index];
            UI::FChoice Choice{Rate > 0 ? FText::AsNumber(Rate) : Word(Index == 0 ? TEXT("DISPLAY") : TEXT("MAX")),
                Word(RateNotes[Index]), RateTags[Index],
                TAttribute<bool>::CreateLambda([&Settings, Rate] { return ReadPace(Settings).Rate == Rate; }),
                FOnClicked::CreateLambda([&Settings, Rate]
                {
                    WritePace(Settings, {Rate, Settings.IsVSyncEnabled()});
                    Save(Settings);
                    return FReply::Handled();
                })};
            if (Rate == FrontRoomsDisplayRules::FollowDisplay)
                Choice.DynamicNote = TAttribute<FText>::CreateLambda([] { return FText::FromString(FString::Printf(TEXT("%d HZ"), DisplayRefresh())); });
            if (Rate == FrontRoomsDisplayRules::NoCap)
                Choice.DynamicNote = TAttribute<FText>::CreateLambda([&Settings]
                {
                    return FText::FromString(Settings.IsVSyncEnabled() ? TEXT("VSYNC") : TEXT("NO CAP"));
                });
            Rates.Add(MoveTemp(Choice));
        }
        Add(TEXT("FRAME RATE"), TEXT("DISPLAY matches the screen's refresh. A number caps the frame rate; MAX draws as fast as it can while VSYNC is off."),
            MoveTemp(Rates), 0, true);
        AddOptics(false);

        const auto AddLight = [&](ELightDetail Detail, const TCHAR* Name, const TCHAR* Sentence, const TCHAR* Tag,
            int32 Default, TConstArrayView<const TCHAR*> Notes)
        {
            TArray<UI::FChoice> Choices;
            for (int32 Index = 0; Index < Notes.Num(); ++Index)
            {
                const TCHAR* Choice = Index == 0 ? TEXT("LOW") : Notes.Num() == 3 && Index == 1 ? TEXT("MEDIUM") : TEXT("HIGH");
                Choices.Add({Word(Choice), Word(Notes[Index]),
                    FName(*FString::Printf(TEXT("FrontRooms.Graphics.%s.%d"), Tag, Index)),
                    TAttribute<bool>::CreateLambda([Detail, Index]
                    {
                        return DesktopLightSelection(Detail) == Index;
                    }),
                    FOnClicked::CreateLambda([&Settings, Detail, Index]
                    {
                        auto Values = ReadLightDetails();
                        DetailPreference(Values, Detail) = Index;
                        WriteLightDetails(Values);
                        Save(Settings);
                        return FReply::Handled();
                    })});
            }
            Add(Name, Sentence, MoveTemp(Choices), Default, false, TAttribute<EVisibility>::CreateLambda([Detail]
            {
                return Detail != ELightDetail::AmbientOcclusion || VisibilityAO() ? EVisibility::Visible : EVisibility::Collapsed;
            }), 1);
        };

        const TCHAR* AONotes[] {TEXT("HALF"), TEXT("FULL")};
        const TCHAR* ShadowNotes[] {TEXT("COARSE"), TEXT("DETAIL"), TEXT("FULL")};
        const TCHAR* BloomNotes[] {TEXT("BLOCKY"), TEXT("SOFT")};
        AddLight(ELightDetail::AmbientOcclusion, TEXT("AMBIENT OCCLUSION"),
            TEXT("Soft shading where walls, floors and furniture meet. LOW draws it at half resolution."),
            TEXT("AO"), Standard.AmbientOcclusion, AONotes);
        AddLight(ELightDetail::Shadows, TEXT("SHADOWS"),
            TEXT("How sharp shadows are. LOW draws them coarser, HIGH in full detail."),
            TEXT("Shadows"), Standard.Shadows, ShadowNotes);
        const auto Tracing = UI::SwitchRow(Focus, Word(TEXT("RAY TRACING")),
            Word(Levels::CanTrace()
                ? TEXT("ON traces the lamps' light through the rooms: soft shadows, light off the walls, true reflections. OFF paints that light instead. Which is faster depends on the card.")
                : TEXT("This graphics card does not trace light, so the game paints it.")),
            TEXT("FrontRooms.Graphics.RayTracing"), TAttribute<bool>::CreateLambda([] { return IsTraced(); }),
            [&Settings](bool bOn) { SetTraced(Settings, bOn); }, Levels::TracesByDefault(),
            Word(TEXT("PAINTED")), Word(TEXT("TRACED")), 2);
        UI::SetLocked(*Tracing, !Levels::CanTrace());
        Rows.Add(Tracing);
        TArray<UI::FChoice> Air;
        for (const int32 Index : {0, 1})
        {
            const auto Mode = Index == 0 ? FrontRoomsProceduralAir::EQuality::Low : FrontRoomsProceduralAir::EQuality::High;
            Air.Add({Word(Index == 0 ? TEXT("LOW") : TEXT("HIGH")), Word(Index == 0 ? TEXT("STILL") : TEXT("DRIFTING")),
                FName(*FString::Printf(TEXT("FrontRooms.Graphics.Air.%d"), Index)),
                TAttribute<bool>::CreateLambda([Mode] { return FrontRoomsProceduralAir::GetQuality() == Mode; }),
                FOnClicked::CreateLambda([Mode]
                {
                    FrontRoomsProceduralAir::SetQuality(Mode);
                    return FReply::Handled();
                })});
        }
        Add(TEXT("VOLUMETRIC LIGHT"), TEXT("Haze and dust in the lamp light. HIGH traces the haze drifting through the room; LOW draws a cheaper, still haze."),
            MoveTemp(Air), Standard.bDriftingAir ? 1 : 0, false, EVisibility::Visible, 2);
        AddLight(ELightDetail::Bloom, TEXT("BLOOM"),
            TEXT("The glow around the tubes and the lit screens. LOW uses a cheaper, slightly blockier glow."),
            TEXT("Bloom"), Standard.Bloom, BloomNotes);
        const bool bSceneHDR = HasSceneHDRScope() && IsSceneHDRBackend();
        if (bSceneHDR)
        {
            const auto SceneHDRRow = UI::SwitchRow(Focus, Word(TEXT("HDR RENDER")),
                Word(TEXT("Renders light with high dynamic range before the film look. OFF is plain SDR.")),
                TEXT("FrontRooms.Graphics.SceneHDRPrototype"),
                TAttribute<bool>::CreateLambda([] { return IsSceneHdrEnabled(); }),
                [](bool bEnabled) { SetSceneHdrEnabled(bEnabled); }, true, Word(TEXT("SDR")), Word(TEXT("FULL RANGE")), 1);
            UI::SetLocked(*SceneHDRRow, TAttribute<bool>::CreateLambda([] { return !CanAdjustSceneHdr(); }));
            Rows.Add(SceneHDRRow);
        }
        UI::FChoice Reset{Word(TEXT("RESET")), FText::GetEmpty(), TEXT("FrontRooms.Graphics.Reset"),
            TAttribute<bool>::CreateLambda([] { return FPlatformTime::Seconds() < ResetArmedUntil; }),
            FOnClicked::CreateLambda([&Settings, bSceneHDR]
            {
                const double Now = FPlatformTime::Seconds();
                if (Now < ResetArmedUntil)
                {
                    WritePace(Settings, {});
                    SetPreset(Settings, Levels::Default(), true);
                    if (bSceneHDR) SetSceneHdrEnabled(true);
                }
                else ResetArmedUntil = Now + 3.;
                return FReply::Handled();
            })};
        Reset.DynamicWord = TAttribute<FText>::CreateLambda([]
        {
            return FPlatformTime::Seconds() < ResetArmedUntil ? FText::FromString(TEXT("AGAIN TO RESET")) : FText::FromString(TEXT("RESET"));
        });
        Add(TEXT("RESET GRAPHICS"), TEXT("Puts every graphics row back to this device's default. Press twice to confirm."),
            {MoveTemp(Reset)}, INDEX_NONE);
    }
}
#else
#include "Misc/App.h"

FrontRoomsDesktopGraphics::FFrameRate FrontRoomsDesktopGraphics::ReadFrameRate()
{
    const double Delta = FApp::GetDeltaTime();
    return {Delta > 0. ? 1. / Delta : 0., 60};
}
#endif
