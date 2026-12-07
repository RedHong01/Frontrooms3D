#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopSettingsPreview.h"
#include "FrontRoomsTouchDisplay.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Rendering/SlateRenderer.h"
#include "Slate/SceneViewport.h"
#include "TextureResource.h"
#include "Widgets/SWindow.h"

#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <dxgi1_6.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"

UObject* FrontRoomsPauseFrostResourceForTest(const SWidget& Overlay);

namespace
{
    enum class EExpectedOutput { ScRGB, PQ };

    TSharedPtr<SWidget> FindPart(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (!Widget->GetVisibility().IsVisible()) return nullptr;
        if (Widget->GetTag() == Tag) return Widget;
        auto* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
            if (auto Found = FindPart(Children->GetChildAt(Index), Tag)) return Found;
        return nullptr;
    }

    bool VerifyNativeOutput(FAutomationTestBase& Test, FSceneViewport& Viewport, SWindow& Window, EExpectedOutput Expected)
    {
        auto* Renderer = FSlateApplication::Get().GetRenderer();
        const auto NativeWindow = Window.GetNativeWindow();
        auto* NativeViewport = Renderer ? static_cast<FRHIViewport*>(Renderer->GetViewportResource(Window)) : nullptr;
        auto* SwapChain = NativeViewport ? static_cast<IDXGISwapChain1*>(NativeViewport->GetNativeSwapChain()) : nullptr;
        DXGI_SWAP_CHAIN_DESC1 Description{};
        HWND SwapChainWindow = nullptr;
        if (!Test.TestTrue(TEXT("The real game FSceneViewport has a physical HWND and DXGI swap chain bound to that exact window"),
            Viewport.FindWindow().Get() == &Window && NativeWindow && !NativeWindow->IsRenderingOffScreen() &&
            NativeWindow->GetOSWindowHandle() && SwapChain && SUCCEEDED(SwapChain->GetDesc1(&Description)) &&
            SUCCEEDED(SwapChain->GetHwnd(&SwapChainWindow)) && SwapChainWindow == NativeWindow->GetOSWindowHandle()))
            return false;

        const auto Format = Viewport.GetDisplayOutputFormat();
        const auto Gamut = Viewport.GetDisplayColorGamut();
        const float White = Viewport.GetHDRPaperWhiteInNits();
        const auto& RenderTarget = Viewport.GetRenderTargetTexture();
        const int32 RenderFormat = RenderTarget.IsValid() ? int32(RenderTarget->GetFormat()) : int32(PF_Unknown);
        const bool bScRGB = Expected == EExpectedOutput::ScRGB;
        const bool bMatchedEncoding = bScRGB
            ? (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB || Format == EDisplayOutputFormat::HDR_ACES_2000nit_ScRGB)
                && Gamut == EDisplayColorGamut::sRGB_D65 && Description.Format == DXGI_FORMAT_R16G16B16A16_FLOAT
            : (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084 || Format == EDisplayOutputFormat::HDR_ACES_2000nit_ST2084)
                && Gamut == EDisplayColorGamut::Rec2020_D65 && Description.Format == DXGI_FORMAT_R10G10B10A2_UNORM;
        Test.AddInfo(FString::Printf(TEXT("Physical Settings HDR %s: D3D12, viewport device=%d gamut=%d sceneHDR=%d "
            "paperWhite=%.2f peak=%.2f nit, viewport render format=%d, native DXGI format=%u size=%ux%u buffers=%u."),
            bScRGB ? TEXT("scRGB") : TEXT("PQ"), int32(Format), int32(Gamut), int32(Viewport.GetSceneHDREnabled()),
            White, Viewport.GetMaximumLuminanceInNits(), RenderFormat,
            uint32(Description.Format), Description.Width, Description.Height, Description.BufferCount));
        return Test.TestTrue(TEXT("The viewport reports the expected HDR device and gamut and the physical swap chain has its native format"),
            Viewport.GetSceneHDREnabled() && FMath::IsFinite(White) && White > 0.f && bMatchedEncoding &&
            Description.Width > 0 && Description.Height > 0 && Description.BufferCount > 1);
    }

    bool VerifyCapture(FAutomationTestBase& Test, const TCHAR* Label, UTextureRenderTarget2D& Texture)
    {
        auto* Resource = Texture.GameThread_GetRenderTargetResource();
        if (!Test.TestTrue(FString::Printf(TEXT("%s is backed by a real sRGB BGRA8 render target"), Label),
            Resource && Texture.SRGB && Texture.GetFormat() == PF_B8G8R8A8 && Texture.SizeX > 16 && Texture.SizeY > 8))
            return false;

        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags(RCM_UNorm);
        Flags.SetLinearToGamma(false);
        if (!Test.TestTrue(FString::Printf(TEXT("%s can be read back from its GPU target"), Label),
            Resource->ReadPixels(Pixels, Flags) && Pixels.Num() == Texture.SizeX * Texture.SizeY))
            return false;

        double Sum = 0., Square = 0.;
        int32 Darkest = 255, Lightest = 0;
        for (const FColor Pixel : Pixels)
        {
            const int32 Luma = (54 * Pixel.R + 183 * Pixel.G + 19 * Pixel.B) >> 8;
            Sum += Luma;
            Square += Luma * Luma;
            Darkest = FMath::Min(Darkest, Luma);
            Lightest = FMath::Max(Lightest, Luma);
        }
        const double Mean = Sum / Pixels.Num();
        const double Variance = FMath::Max(0., Square / Pixels.Num() - Mean * Mean);
        Test.AddInfo(FString::Printf(TEXT("%s readback: %dx%d, luma min=%d max=%d mean=%.2f variance=%.2f."),
            Label, Texture.SizeX, Texture.SizeY, Darkest, Lightest, Mean, Variance));
        return Test.TestTrue(FString::Printf(TEXT("%s contains a populated camera image"), Label),
            Lightest - Darkest >= 12 && Variance >= 2.);
    }

    class FPhysicalSettingsHDRRun final : public IAutomationLatentCommand
    {
    public:
        FPhysicalSettingsHDRRun(FAutomationTestBase& InTest, EExpectedOutput InExpected)
            : Test(InTest), Expected(InExpected) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Physical Settings HDR timed out. Opened=%d, paused=%d, frost=%d, picture=%d."),
                    int32(bOpened), int32(bPaused), int32(bSawFrost), int32(bSawPicture)));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Viewport = Client ? Client->GetGameViewport() : nullptr;
            const auto Window = Client ? Client->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport || !Window || !Window->GetNativeWindow()) return false;
            if (!Test.TestTrue(TEXT("The physical output test runs in a separate normal D3D12 game world"),
                World->WorldType == EWorldType::Game && GDynamicRHI && RHIGetInterfaceType() == ERHIInterfaceType::D3D12))
                return true;
            if (Mode->IsAtTitle())
            {
                const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (Camera && Camera->CanAcceptStart() && Now > NextStart)
                {
                    Tap(*Player, *Viewport, EKeys::SpaceBar);
                    NextStart = Now + .75;
                }
                return false;
            }
            if (!Mode->GetRuntimeWorld() || !Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn())
                return false;
            if (!bOpened)
            {
                if (CameraAt == 0.) CameraAt = Now;
                if (Now - CameraAt < 2.) return false;
                if (!VerifyNativeOutput(Test, *Viewport, *Window, Expected)) return true;
                Tap(*Player, *Viewport, EKeys::Escape);
                bOpened = true;
                return false;
            }

            bPaused = Mode->IsCampaignPaused() && World->IsPaused();
            if (!bPaused) return false;
            const auto& Content = Window->GetContent();
            const auto Sheet = FindPart(Content, TEXT("FrontRooms.Pause.DesktopSheet"));
            if (!Sheet) return false;
            if (!Test.TestEqual(TEXT("The actual desktop GRAPHICS tab is selected"), Mode->GetPauseTabForTest(), 0))
                return true;
            auto FrostOwner = FindPart(Content, TEXT("FrontRooms.Pause.Glass.Frost"));
            while (FrostOwner && FrostOwner->GetType() != FName(TEXT("SFrontRoomsPauseOverlay"))) FrostOwner = FrostOwner->GetParentWidget();
            const auto PicturePart = FindPart(Content, TEXT("FrontRooms.Pause.Frame.Picture"));
            auto* Frost = FrostOwner ? Cast<UTextureRenderTarget2D>(FrontRoomsPauseFrostResourceForTest(*FrostOwner)) : nullptr;
            auto* Picture = PicturePart ? Cast<UTextureRenderTarget2D>(FrontRoomsDesktopSettingsPreview::LiveCameraResourceForTest(*PicturePart)) : nullptr;
            bSawFrost = Frost != nullptr;
            bSawPicture = Picture != nullptr;
            if (!Frost || !Picture) return false;

            Test.TestTrue(TEXT("Pause frost and GRAPHICS are distinct UI-owned camera captures"), Frost != Picture);
            VerifyCapture(Test, TEXT("Pause frost"), *Frost);
            VerifyCapture(Test, TEXT("Graphics live picture"), *Picture);
            VerifyNativeOutput(Test, *Viewport, *Window, Expected);
            return true;
        }

    private:
        static void Tap(APlayerController& Player, FSceneViewport& Viewport, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const auto Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(&Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        const EExpectedOutput Expected;
        const double Deadline = FPlatformTime::Seconds() + 60.;
        double CameraAt = 0., NextStart = 0.;
        bool bOpened = false, bPaused = false, bSawFrost = false, bSawPicture = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhysicalSettingsHDRTest, "FrontRooms.Settings.Play.PhysicalHDROutput",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPhysicalSettingsHDRTest::RunTest(const FString&)
{
    FString Requested;
    FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsPhysicalHDROutput="), Requested);
    if (!TestTrue(TEXT("Pass -FrontRoomsPhysicalHDROutput=scRGB or =PQ"), Requested == TEXT("scRGB") || Requested == TEXT("PQ"))
        || !TestTrue(TEXT("A physical test requires a normal D3D12 desktop game window"),
            !FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) &&
            !FParse::Param(FCommandLine::Get(), TEXT("NullRHI")) && !FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;

    const auto Output = Requested == TEXT("PQ") ? EExpectedOutput::PQ : EExpectedOutput::ScRGB;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhysicalSettingsHDRRun>(*this, Output));
    return true;
}

#endif
