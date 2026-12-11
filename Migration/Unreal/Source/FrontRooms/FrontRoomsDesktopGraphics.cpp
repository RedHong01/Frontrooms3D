#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "HDRHelper.h"

#if PLATFORM_WINDOWS
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsTouchDisplay.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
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

        void ApplyDefaultDesktopRate(UGameUserSettings& Settings)
        {
            if (!GConfig || GIsEditor || IsRunningCommandlet() || FrontRoomsTouchDisplay::WantsTouchControls()) return;

            const FString SettingsSection = Settings.GetClass()->GetPathName();
            bool bSavedVSync = false;
            float SavedLimit = 0.f;
            if (GConfig->GetBool(*SettingsSection, TEXT("bUseVSync"), bSavedVSync, GGameUserSettingsIni) ||
                GConfig->GetFloat(*SettingsSection, TEXT("FrameRateLimit"), SavedLimit, GGameUserSettingsIni) ||
                Settings.IsVSyncEnabled() || Settings.GetFrameRateLimit() != 0.f) return;

            const auto* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
            if (VSync && (VSync->GetFlags() & ECVF_SetByMask) <= ECVF_SetByGameSetting)
                WriteRate(Settings, Sync);
        }

        void ApplyDefaultDesktopScreenPercentage(const UGameUserSettings& Settings)
        {
            if (GIsEditor || IsRunningCommandlet() || FrontRoomsTouchDisplay::WantsTouchControls() ||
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

        int32 DesktopLightSelection(ELightDetail Detail)
        {
            auto Values = ReadLightDetails();
            const int32 Saved = DetailPreference(Values, Detail);
            if (Saved != INDEX_NONE) return Saved;

            // A fresh profile inherits the renderer's values without storing an override for any row.
            const auto& Console = IConsoleManager::Get();
            static const auto* Sampling = Console.FindConsoleVariable(AOSampling);
            static const auto* VirtualShadows = Console.FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
            static const auto* ShadowBias = Console.FindConsoleVariable(ShadowBiasLocal);
            static const auto* Bloom = Console.FindConsoleVariable(BloomQuality);
            switch (Detail)
            {
            case ELightDetail::AmbientOcclusion:
                if (Sampling) return Sampling->GetInt() > 1 ? 0 : 1;
                break;
            case ELightDetail::Shadows:
                if (VirtualShadows && VirtualShadows->GetBool() && ShadowBias)
                    return 2 - FMath::Clamp(FMath::RoundToInt(ShadowBias->GetFloat()), 0, 2);
                break;
            case ELightDetail::Bloom:
                if (Bloom && Bloom->GetInt() > 0) return Bloom->GetInt() >= 5 ? 1 : 0;
                break;
            }
            return INDEX_NONE;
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

        bool PresetMatches(const UGameUserSettings& Settings,int32 Preset)
        {
            Scalability::FQualityLevels Levels(false);
            Levels.SetFromSingleQualityLevel(Preset);
            Levels.GlobalIlluminationQuality=FMath::Max(Levels.GlobalIlluminationQuality,2);
            Levels.ShadowQuality=3;
            const auto Scale = PresetScale(Preset);
            auto ActiveLevels = Scalability::GetQualityLevels();
            // Resolution quality can be unset under AUTO. Compare the live viewport's resolved scale separately.
            ActiveLevels.ResolutionQuality = Levels.ResolutionQuality;
            const auto Optics = ReadOptics();
            const auto Expected = PresetLightDetails(Preset);
            return RateMatches(Settings,Sync) && !Settings.IsDynamicResolutionEnabled() &&
                ActiveLevels==Levels && ReadScale(Settings).bFixed==Scale.bFixed &&
                FMath::IsNearlyEqual(DesktopResolutionPercent(), float(Scale.Remembered), .01f) &&
                (Optics.Upscaler==0 || (!Scale.bFixed && Optics.Upscaler==INDEX_NONE)) &&
                DesktopAASelection(Optics)==PresetAA(Preset) &&
                DesktopLightSelection(ELightDetail::AmbientOcclusion)==Expected.AmbientOcclusion &&
                DesktopLightSelection(ELightDetail::Shadows)==Expected.Shadows &&
                DesktopLightSelection(ELightDetail::Bloom)==Expected.Bloom &&
                FrontRoomsProceduralAir::GetQuality()==FrontRoomsProceduralAir::EQuality::High;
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
    }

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
        WriteOptics(Settings, {0, PresetAA(Preset)});
        WriteLightDetails(PresetLightDetails(Preset));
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
        if (auto* Settings = UGameUserSettings::GetGameUserSettings())
        {
            ApplyDefaultDesktopRate(*Settings);
            RestoreSceneHDR();
            ApplyOptics(*Settings);
            ApplyLightDetails(ReadLightDetails());
            ApplyDefaultDesktopScreenPercentage(*Settings);
            IConsoleManager::Get().CallAllConsoleVariableSinks();
        }
    }


    void AppendDesktopRows(UGameUserSettings& Settings, TArray<TSharedRef<SWidget>>& Rows)
    {
        namespace UI = FrontRoomsDesktopSettingsRows;
        const auto Focus = MakeShared<UI::FFocus>();
        const auto Word = [](const TCHAR* Text) { return FText::FromString(Text); };
        const auto Add = [&](const TCHAR* Name, const TCHAR* Sentence, TArray<UI::FChoice> Choices, int32 Default,
            bool bMono = false, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0)
        {
            Rows.Add(UI::Segments(Focus, Word(Name), Word(Sentence), MoveTemp(Choices), Default, bMono, Visibility, Cost));
        };
        Rows.Add(UI::Section(Word(TEXT("PRESET"))));

        TArray<UI::FChoice> Presets;
        constexpr const TCHAR* PresetWords[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("ULTRA"), TEXT("CUSTOM")};
        constexpr const TCHAR* PresetNotes[] = {TEXT("70 %"), TEXT("85 %"), TEXT("100 %"), TEXT("AS HIGH"), TEXT("YOUR MIX")};
        const auto IsPreset = [&Settings](int32 Index)
        {
            // With no saved FrontRooms choice the source starts at ULTRA. Match the
            // actual settings below, including the effective AUTO scale.
            int32 Preset = DefaultPreset;
            if (GConfig) GConfig->GetInt(Section, PresetKey, Preset, GGameUserSettingsIni);
            const bool bCustom = Preset < 0 || Preset > DefaultPreset || !PresetMatches(Settings, Preset);
            return Index == 4 ? bCustom : !bCustom && Index == Preset;
        };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(PresetWords); ++Index)
        {
            const auto OnClick = Index == 4 ? FOnClicked() : FOnClicked::CreateLambda([&Settings, Index, IsPreset]
            {
                if (!IsPreset(Index)) SetPreset(Settings, Index);
                return FReply::Handled();
            });
            const FName Tag = Index == 4 ? FName(TEXT("FrontRooms.Graphics.Custom")) :
                FName(*FString::Printf(TEXT("FrontRooms.Graphics.Quality.%d"), Index));
            Presets.Add({Word(PresetWords[Index]), Word(PresetNotes[Index]), Tag,
                TAttribute<bool>::CreateLambda([IsPreset, Index] { return IsPreset(Index); }), OnClick});
        }
        Add(TEXT("QUALITY"), TEXT("Sets every detail below at once. ULTRA is the game's full look; lower presets keep the frame steady on smaller computers. Change a detail and it reads CUSTOM."),
            MoveTemp(Presets), DefaultPreset);
        Rows.Add(UI::Section(Word(TEXT("DETAIL")), Focus));

        TArray<UI::FChoice> Resolution;
        for (const bool bFixed : {false, true})
        {
            Resolution.Add({Word(bFixed ? TEXT("FIXED") : TEXT("AUTO")), Word(bFixed ? TEXT("50–100 %") : TEXT("100 %")),
                bFixed ? FName(TEXT("FrontRooms.Graphics.Resolution.Fixed")) : FName(TEXT("FrontRooms.Graphics.Resolution.Auto")),
                TAttribute<bool>::CreateLambda([&Settings, bFixed] { return ReadScale(Settings).bFixed == bFixed; }),
                FOnClicked::CreateLambda([&Settings, bFixed]
                {
                    SetScaleOnly(Settings, {bFixed, ReadScale(Settings).Remembered});
                    return FReply::Handled();
                })});
        }
        Add(TEXT("RESOLUTION"), TEXT("AUTO draws at the window's full size. FIXED lets you draw at a share of it."), MoveTemp(Resolution), 0, false, EVisibility::Visible, 3);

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
            TEXT("FrontRooms.Graphics.Resolution.Scale"), MoveTemp(ScaleStops), MoveTemp(ScalePositions), ScaleIntervals,
            TAttribute<EVisibility>::CreateLambda([&Settings]
            {
                return ReadScale(Settings).bFixed ? EVisibility::Visible : EVisibility::Collapsed;
            }), 3));

        const auto AddOptics = [&](bool bUpscaler)
        {
            TArray<UI::FChoice> Choices;
            constexpr const TCHAR* Upscaling[] = {TEXT("SHARP"), TEXT("SOFT")};
            constexpr const TCHAR* UpscaleNotes[] = {TEXT("SHARP FILTER"), TEXT("BILINEAR")};
            constexpr const TCHAR* AA[] = {TEXT("OFF"), TEXT("LOW"), TEXT("HIGH")};
            constexpr const TCHAR* AANotes[] = {TEXT("JAGGED"), TEXT("FXAA"), TEXT("TEMPORAL")};
            for (int32 Index = 0; Index < (bUpscaler ? 2 : 3); ++Index)
            {
                Choices.Add({Word(bUpscaler ? Upscaling[Index] : AA[Index]), Word(bUpscaler ? UpscaleNotes[Index] : AANotes[Index]),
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
                    })});
            }
            Add(bUpscaler ? TEXT("UPSCALING") : TEXT("ANTI-ALIASING"),
                bUpscaler ? TEXT("How the smaller picture is scaled up to the screen. SHARP restores edges; SOFT is a plain, smooth scale.")
                    : TEXT("Smooths jagged edges. LOW uses FXAA and HIGH uses temporal anti-aliasing."),
                MoveTemp(Choices), bUpscaler ? 0 : PresetAA(DefaultPreset), false,
                TAttribute<EVisibility>::CreateLambda([&Settings, bUpscaler]
                {
                    return !bUpscaler || IsScaled(Settings) ? EVisibility::Visible : EVisibility::Collapsed;
                }), bUpscaler ? 0 : 1);
        };
        AddOptics(true);

        TArray<UI::FChoice> Rates;
        constexpr FRate RateValues[] = {{0, true}, {30}, {60}, {120}, {0}};
        constexpr const TCHAR* RateNotes[] = {TEXT("DISPLAY"), TEXT("33 MS"), TEXT("17 MS"), TEXT("8 MS"), TEXT("NO CAP")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(RateValues); ++Index)
        {
            const FRate Rate = RateValues[Index];
            const FText Name = Rate.bVSync ? Word(TEXT("VSYNC")) : Rate.Limit ? FText::AsNumber(Rate.Limit) : Word(TEXT("MAX"));
            const FName Tag = Rate.bVSync ? FName(TEXT("FrontRooms.Graphics.Rate.VSync")) :
                FName(*FString::Printf(TEXT("FrontRooms.Graphics.Rate.%d"), Rate.Limit));
            Rates.Add({Name, Word(RateNotes[Index]), Tag,
                TAttribute<bool>::CreateLambda([&Settings, Rate] { return RateMatches(Settings, Rate); }),
                FOnClicked::CreateLambda([&Settings, Rate]
                {
                    WriteRate(Settings, Rate);
                    Save(Settings);
                    return FReply::Handled();
                })});
        }
        Add(TEXT("FRAME RATE"), TEXT("VSYNC follows the display. A number caps the frame rate; MAX draws as fast as it can."),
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
            TEXT("AO"), 1, AONotes);
        AddLight(ELightDetail::Shadows, TEXT("SHADOWS"),
            TEXT("How sharp shadows are. LOW uses coarser shadow maps, and HIGH preserves their native detail."),
            TEXT("Shadows"), 2, ShadowNotes);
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
            MoveTemp(Air), 1, false, EVisibility::Visible, 2);
        AddLight(ELightDetail::Bloom, TEXT("BLOOM"),
            TEXT("The glow around the tubes and the lit screens. LOW uses a cheaper, slightly blockier glow."),
            TEXT("Bloom"), 1, BloomNotes);
        const bool bSceneHDR = HasSceneHDRScope() && IsSceneHDRBackend();
        if (bSceneHDR)
        {
            const auto SceneHDRRow = UI::SwitchRow(Focus, Word(TEXT("HDR RENDER")),
                Word(TEXT("Renders light with high dynamic range before the film look. OFF is plain SDR.")),
                TEXT("FrontRooms.Graphics.SceneHDRPrototype"),
                TAttribute<bool>::CreateLambda([] { return IsSceneHdrEnabled(); }),
                [](bool bEnabled) { SetSceneHdrEnabled(bEnabled); }, true, Word(TEXT("SDR")), Word(TEXT("FULL RANGE")), 1);
            SceneHDRRow->SetEnabled(TAttribute<bool>::CreateLambda([] { return CanAdjustSceneHdr(); }));
            Rows.Add(SceneHDRRow);
        }
        UI::FChoice Reset{Word(TEXT("RESET")), FText::GetEmpty(), TEXT("FrontRooms.Graphics.Reset"),
            TAttribute<bool>::CreateLambda([] { return FPlatformTime::Seconds() < ResetArmedUntil; }),
            FOnClicked::CreateLambda([&Settings, bSceneHDR]
            {
                const double Now = FPlatformTime::Seconds();
                if (Now < ResetArmedUntil)
                {
                    SetPreset(Settings, DefaultPreset);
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
#else
#include "Misc/App.h"

FrontRoomsDesktopGraphics::FFrameRate FrontRoomsDesktopGraphics::ReadFrameRate()
{
    const double Delta = FApp::GetDeltaTime();
    return {Delta > 0. ? 1. / Delta : 0., 60};
}
#endif
