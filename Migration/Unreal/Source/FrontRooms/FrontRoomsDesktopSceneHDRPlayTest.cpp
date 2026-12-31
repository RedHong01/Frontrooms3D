#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsViewportAudit.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PixelFormat.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "UnrealClient.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <d3d12.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
    class FFrontRoomsSceneColorObserver final : public FSceneViewExtensionBase
    {
    public:
        FFrontRoomsSceneColorObserver(const FAutoRegister& Register, const FRenderTarget* InTarget)
            : FSceneViewExtensionBase(Register), Target(InTarget) {}

        void SetupViewFamily(FSceneViewFamily&) override {}
        void SetupView(FSceneViewFamily&, FSceneView&) override {}
        void BeginRenderViewFamily(FSceneViewFamily&) override {}

        void PostRenderViewFamily_RenderThread(FRDGBuilder&, FSceneViewFamily& Family) override
        {
            if (Family.RenderTarget != Target || Family.Views.IsEmpty() ||
                Family.Views[0]->bIsSceneCapture || Family.Views[0]->bIsReflectionCapture) return;
            Format.Store(uint32(FSceneTexturesConfig::Get().ColorFormat));
            ++Sequence;
        }

        TAtomic<uint32> Format{PF_Unknown};
        TAtomic<uint32> Sequence{0};

    private:
        const FRenderTarget* const Target;
    };

    TSharedPtr<SWidget> FindWidget(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (!Widget->GetVisibility().IsVisible()) return nullptr;
        if (Widget->GetTag() == Tag) return Widget;
        auto* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
            if (auto Found = FindWidget(Children->GetChildAt(Index), Tag)) return Found;
        return nullptr;
    }

    int32 HDRDisplayCVar()
    {
        const auto* Output = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HDR.EnableHDROutput"));
        return Output ? Output->GetInt() : INDEX_NONE;
    }

    void ReportSceneHDRGate(FAutomationTestBase& Test, const SWidget& Widget, const IConsoleVariable& FormatVariable)
    {
        const auto* Alpha = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PostProcessing.PropagateAlpha"));
        const auto& Format = GPixelFormats[PF_R8G8B8A8];
        constexpr auto Gate = EPixelFormatCapabilities::RenderTarget | EPixelFormatCapabilities::TextureSample |
            EPixelFormatCapabilities::UAV | EPixelFormatCapabilities::TypedUAVStore;
        const bool bD3D12 = GDynamicRHI && RHIGetInterfaceType() == ERHIInterfaceType::D3D12;
        Test.AddInfo(FString::Printf(TEXT("Scene HDR gate: D3D12=%d level=%d enabled=%d pixelSupported=%d caps=0x%08x "
            "missing=0x%08x RT=%d sample=%d UAV=%d typedStore=%d alpha=%d sceneCVar=%d priority=0x%08x."),
            int32(bD3D12), int32(GMaxRHIFeatureLevel), int32(Widget.IsEnabled()), int32(Format.Supported),
            uint32(Format.Capabilities), uint32(Gate & ~Format.Capabilities),
            int32(EnumHasAnyFlags(Format.Capabilities, EPixelFormatCapabilities::RenderTarget)),
            int32(EnumHasAnyFlags(Format.Capabilities, EPixelFormatCapabilities::TextureSample)),
            int32(EnumHasAnyFlags(Format.Capabilities, EPixelFormatCapabilities::UAV)),
            int32(EnumHasAnyFlags(Format.Capabilities, EPixelFormatCapabilities::TypedUAVStore)),
            Alpha ? int32(Alpha->GetBool()) : INDEX_NONE, FormatVariable.GetInt(), uint32(FormatVariable.GetFlags() & ECVF_SetByMask)));
#if PLATFORM_WINDOWS
        if (bD3D12)
        {
            auto* Device = static_cast<ID3D12Device*>(GDynamicRHI->RHIGetNativeDevice());
            if (!Device)
            {
                Test.AddInfo(TEXT("The active DX12 RHI did not return a native device."));
                return;
            }
            for (const auto NativeFormat : {DXGI_FORMAT_R8G8B8A8_TYPELESS, DXGI_FORMAT_R8G8B8A8_UNORM})
            {
                D3D12_FEATURE_DATA_FORMAT_SUPPORT Support{};
                Support.Format = NativeFormat;
                const auto Result = Device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &Support, sizeof(Support));
                Test.AddInfo(FString::Printf(TEXT("Scene HDR D3D12 format %u: hr=0x%08x Support1=0x%08x Support2=0x%08x "
                    "RT=%d sample=%d UAV=%d typedStore=%d."),
                    uint32(NativeFormat), uint32(Result), uint32(Support.Support1), uint32(Support.Support2),
                    int32((Support.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET) != 0),
                    int32((Support.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) != 0),
                    int32((Support.Support1 & D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW) != 0),
                    int32((Support.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE) != 0)));
            }
        }
#endif
    }

    class FFrontRoomsSceneHDRRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsSceneHDRRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 90.) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop scene HDR proof timed out in stage %d"), Stage));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Client ? Client->GetWindow() : nullptr;
            const auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
            if (!Mode || !Player || !Client->Viewport || !Window || !Settings) return false;
            if (Mode->IsAtTitle())
            {
                const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (Camera && Camera->CanAcceptStart() && Now > NextStart)
                {
                    GameplayTap(*Player, *Client, EKeys::SpaceBar);
                    NextStart = Now + .75;
                }
                return false;
            }
            if (!Mode->GetRuntimeWorld() || !Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn()) return false;
            if (!Probe)
            {
                Probe = FSceneViewExtensions::NewExtension<FFrontRoomsSceneColorObserver>(Client->Viewport);
                bDisplayHDR = Settings->IsHDREnabled();
                DisplayHDRVariable = HDRDisplayCVar();
                PaperWhite = Settings->GetHDRPaperWhiteNits();
                CapturedAt = Now;
                return false;
            }
            if (Stage == 0)
            {
                if (Now - CapturedAt < .5 || Probe->Sequence.Load() < 4) return false;
                GameplayTap(*Player, *Client, EKeys::Escape);
                CapturedAt = Now;
                ++Stage;
                return false;
            }
            if (!Mode->IsCampaignPaused() || !World->IsPaused() || Now - CapturedAt < .45 ||
                Probe->Sequence.Load() < WaitForFrames) return false;

            const auto Widget = FindWidget(Window->GetContent(), TEXT("FrontRooms.Graphics.SceneHDRPrototype"));
            if (!Widget)
            {
                if (FindWidget(Window->GetContent(), TEXT("FrontRooms.Graphics.HDR")))
                {
                    Test.AddError(TEXT("The visible HDR control is the monitor output switch. The scene prototype was not selected."));
                    return true;
                }
                return false;
            }
            if (Widget->GetCachedGeometry().GetLocalSize().GetMin() <= 0.)
            {
                // The display's rows push this one below the first screenful. The page scrolls to the row that has the focus.
                FSlateApplication::Get().SetKeyboardFocus(Widget, EFocusCause::Navigation);
                return false;
            }
            const auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SceneColorFormat"));
            if (!Test.TestNotNull(TEXT("Native scene color format"), CVar)) return true;
            if (!bReportedGate)
            {
                bReportedGate = true;
                ReportSceneHDRGate(Test, *Widget, *CVar);
            }
            if (!Test.TestTrue(TEXT("The real scene color proof runs on native DX12"),
                GDynamicRHI && RHIGetInterfaceType() == ERHIInterfaceType::D3D12)) return true;
            const uint32 Observed = Probe->Format.Load();
            const bool bHDR = Stage != 2;
            Test.TestTrue(TEXT("HDR RENDER preserves native display HDR and its paper-white calibration"),
                Settings->IsHDREnabled() == bDisplayHDR && HDRDisplayCVar() == DisplayHDRVariable &&
                FMath::IsNearlyEqual(Settings->GetHDRPaperWhiteNits(), PaperWhite));
            if (!Test.TestTrue(FString::Printf(TEXT("Actual main DX12 SceneColor for stage %d, format %u and setting %d"),
                    Stage, Observed, CVar->GetInt()),
                    bHDR ? Observed == PF_FloatRGBA && CVar->GetInt() == 4
                         : Observed == PF_R8G8B8A8 && CVar->GetInt() == 0)) return true;

            const int32 Seed = FCString::Atoi(World->URL.GetOption(TEXT("Seed="), TEXT("0")));
            static const TCHAR* Frames[] = {TEXT("scene-hdr-on"), TEXT("scene-hdr-off"), TEXT("scene-hdr-on-restored")};
            if (!Audit.Ready(Test, *Client, Frames[Stage - 1], Seed)) return false;
            if (Stage == 3) return true;
            if (!Test.TestTrue(TEXT("The scene format permission gate enables the actual scene HDR toggle"), Widget->IsEnabled()))
                return true;
            if (!Widget->HasKeyboardFocus() &&
                !FSlateApplication::Get().SetKeyboardFocus(Widget, EFocusCause::Navigation)) return false;
            const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
            const bool bDown = FSlateApplication::Get().ProcessKeyDownEvent(Accept);
            const bool bUp = FSlateApplication::Get().ProcessKeyUpEvent(Accept);
            if (!Test.TestTrue(TEXT("The focused scene HDR checkbox receives Slate Enter down and up"),
                Widget->HasKeyboardFocus() && bDown && bUp)) return true;
            WaitForFrames = Probe->Sequence.Load() + 4;
            CapturedAt = Now;
            ++Stage;
            return false;
        }

    private:
        static void GameplayTap(APlayerController& Player, const UGameViewportClient& Client, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const EInputEvent Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Client.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        const double Deadline;
        TSharedPtr<FFrontRoomsSceneColorObserver, ESPMode::ThreadSafe> Probe;
        FrontRoomsViewportAudit::FFrame Audit;
        double NextStart = 0., CapturedAt = 0.;
        uint32 WaitForFrames = 0;
        int32 Stage = 0;
        float PaperWhite = 0.f;
        int32 DisplayHDRVariable = INDEX_NONE;
        bool bDisplayHDR = false;
        bool bReportedGate = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSceneHDRPlayTest, "FrontRooms.Settings.Play.DesktopSceneHDRPrototype",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSceneHDRPlayTest::RunTest(const FString&)
{
#if PLATFORM_WINDOWS
    if (!TestTrue(TEXT("The active renderer can adjust in-game scene HDR"), FrontRoomsDesktopGraphics::CanAdjustSceneHdr())) return false;
#endif
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsSceneHDRRun>(*this));
    return true;
}

#endif
