#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsUICapture.h"

#include "CoreGlobals.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GenerateMips.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIStaticStates.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "StereoRendering.h"
#include "Styling/SlateBrush.h"
#include "Templates/Atomic.h"
#include "TextureResource.h"
#include "UnrealClient.h"

namespace
{
    enum class ECapture { Pending, Recording, Ready, Closed };
    enum class ECaptureTransfer { Unsupported, SDR, ScRGB, PQRec2020 };

    struct FScaleChain
    {
        FIntPoint Extents[6];

        explicit FScaleChain(FIntPoint Frame)
        {
            Extents[0] = FIntPoint(
                FMath::Max(64, int32(FMath::RoundHalfToEven(float(Frame.X) * .5f))),
                FMath::Max(32, int32(FMath::RoundHalfToEven(float(Frame.Y) * .5f))));
            for (int32 I = 1; I <= 3; ++I)
                Extents[I] = FIntPoint(FMath::Max(1, Extents[I - 1].X / 2), FMath::Max(1, Extents[I - 1].Y / 2));
            for (int32 I = 4; I <= 5; ++I) Extents[I] = Extents[I - 1] * 2;
        }
    };

    ECaptureTransfer CaptureTransfer(const FRenderTarget& Target)
    {
        const EDisplayOutputFormat Format = Target.GetDisplayOutputFormat();
        static const auto* Gamma = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TonemapperGamma"));
        if (Format == EDisplayOutputFormat::SDR_sRGB && (!Gamma || Gamma->GetFloat() <= 0.f))
            return ECaptureTransfer::SDR;
#if PLATFORM_WINDOWS
        const float PaperWhite = Target.GetHDRPaperWhiteInNits();
        if (Target.GetSceneHDREnabled() && FMath::IsFinite(PaperWhite) && PaperWhite > 0.f)
        {
            const EDisplayColorGamut Gamut = Target.GetDisplayColorGamut();
            if (Gamut == EDisplayColorGamut::sRGB_D65 &&
                (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB ||
                 Format == EDisplayOutputFormat::HDR_ACES_2000nit_ScRGB))
                return ECaptureTransfer::ScRGB;
            if (Gamut == EDisplayColorGamut::Rec2020_D65 &&
                (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084 ||
                 Format == EDisplayOutputFormat::HDR_ACES_2000nit_ST2084))
                return ECaptureTransfer::PQRec2020;
        }
#endif
        return ECaptureTransfer::Unsupported;
    }

    bool HasPQOutputPass(const FEngineShowFlags& Show)
    {
        // The normal desktop tonemapper writes the device-encoded LUT result. The
        // debug/gamma-only tonemapper does not, even on an HDR viewport.
        return Show.PostProcessing && Show.Tonemapper && !Show.VisualizeDistanceFieldAO &&
            !Show.VisualizeShadingModels && !Show.VisualizeVolumetricCloudConservativeDensity &&
            !Show.VisualizeVolumetricCloudEmptySpaceSkipping && !Show.ShaderComplexity && !Show.VisualizeBuffer;
    }

    FIntRect MatchAspect(FIntRect Rect, FIntPoint Extent)
    {
        const auto Size = Rect.Size();
        const double Aspect = double(Extent.X) / Extent.Y;
        const int32 Width = FMath::Min(Size.X, FMath::Max(1, FMath::RoundToInt(Size.Y * Aspect)));
        const int32 Height = FMath::Min(Size.Y, FMath::Max(1, FMath::RoundToInt(Size.X / Aspect)));
        Rect.Min += FIntPoint(Size.X - Width, Size.Y - Height) / 2;
        Rect.Max = Rect.Min + FIntPoint(Width, Height);
        return Rect;
    }

    FRDGTextureDesc ColorTarget(FIntPoint Extent, bool bSrgb = true)
    {
        const auto Flags = TexCreate_ShaderResource | TexCreate_RenderTargetable;
        return FRDGTextureDesc::Create2D(Extent, PF_B8G8R8A8, FClearValueBinding::None, bSrgb ? Flags | TexCreate_SRGB : Flags);
    }

    FScreenPassTexture AsLinearSampleSource(FRDGBuilder& Graph, const FSceneView& View, FScreenPassTexture Camera)
    {
        if (EnumHasAnyFlags(Camera.Texture->Desc.Flags, TexCreate_SRGB)) return Camera;

        // The default SDR tonemapper can put display-encoded bytes in an untagged texture,
        // such as RGB10A2. Raster-copy its own view rectangle before retagging the encoded bytes.
        // Both textures in the bit copy are ours, so this does not need swapchain transfer-src.
        const auto Extent = Camera.ViewRect.Size();
        FRDGTextureRef Encoded = Graph.CreateTexture(ColorTarget(Extent, false), TEXT("FrontRooms.Caught.EncodedSDR"));
        FRDGTextureRef Tagged = Graph.CreateTexture(ColorTarget(Extent), TEXT("FrontRooms.Caught.TaggedSDR"));
        const FScreenPassRenderTarget RawDestination(Encoded, ERenderTargetLoadAction::ENoAction);
        AddDrawTexturePass(Graph, View, Camera, RawDestination);
        AddCopyTexturePass(Graph, Encoded, Tagged);
        return FScreenPassTexture(Tagged);
    }
}

struct FFrontRoomsCaughtFrost::FRequest
{
    TAtomic<ECapture> Status{ECapture::Pending};
    TAtomic<int32> Frames{0};
    FTextureRHIRef Destination;
};

class FFrontRoomsCaughtFrost::FCaptureView final : public FSceneViewExtensionBase
{
public:
    FCaptureView(const FAutoRegister& Register, const TSharedRef<FRequest, ESPMode::ThreadSafe>& InRequest,
        FViewport& InViewport, UWorld& InWorld, FIntPoint InFrame, const FScaleChain& InSizes, FIntPoint InPreview)
        : FSceneViewExtensionBase(Register), Request(InRequest), Viewport(&InViewport), World(&InWorld)
        , Scene(InWorld.Scene), Frame(InFrame), Sizes(InSizes), Preview(InPreview), ArmedFrame(GFrameCounter)
    {}

    int32 GetPriority() const override { return -100; }

    void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
        FPostProcessingPassDelegateArray& Callbacks, bool bEnabled) override
    {
        if (!bEnabled || !View.Family || View.Family->RenderTarget != Viewport || View.Family->Scene != Scene ||
            !View.Family->bIsMainViewFamily || View.Family->FrameCounter < ArmedFrame ||
            (Preview == FIntPoint::ZeroValue && View.Family->FrameCounter > ArmedFrame + 1) ||
            View.Family->Views.Num() != 1 ||
            View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection ||
            IStereoRendering::IsStereoEyeView(View) ||
            CaptureTransfer(*View.Family->RenderTarget) == ECaptureTransfer::Unsupported) return;

        EPostProcessingPass Selected = EPostProcessingPass::Tonemap;
        if (View.AntiAliasingMethod == AAM_FXAA) Selected = EPostProcessingPass::FXAA;
        if (View.AntiAliasingMethod == AAM_SMAA) Selected = EPostProcessingPass::SMAA;
        if (Pass == Selected)
            Callbacks.Add(FPostProcessingPassDelegate::CreateRaw(this, &FCaptureView::CopyCamera));
    }

protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override
    {
        const auto Status = Request->Status.Load();
        const bool bCapture = Preview == FIntPoint::ZeroValue
            ? Status == ECapture::Pending && GFrameCounter <= ArmedFrame + 1
            : Status != ECapture::Closed;
        return bCapture && Context.Viewport == Viewport && World.IsValid() && World.Get() == Context.GetWorld();
    }

private:
    const TSharedRef<FRequest, ESPMode::ThreadSafe> Request;
    const FViewport* const Viewport;
    const TWeakObjectPtr<UWorld> World;
    const FSceneInterface* const Scene;
    const FIntPoint Frame;
    const FScaleChain Sizes;
    const FIntPoint Preview;
    const uint64 ArmedFrame;

    FScreenPassTexture CopyCamera(FRDGBuilder& Graph, const FSceneView& View,
        const FPostProcessMaterialInputs& Inputs)
    {
        const auto& Destination = Request->Destination;
        const auto Slice = Inputs.GetInput(EPostProcessMaterialInput::SceneColor);
        const auto& ViewOutput = *View.Family->RenderTarget;
        const ECaptureTransfer Transfer = CaptureTransfer(ViewOutput);
        const bool bPQ = Transfer == ECaptureTransfer::PQRec2020;
        const bool bConvertHDR = bPQ || Transfer == ECaptureTransfer::ScRGB;
        if (Transfer == ECaptureTransfer::Unsupported || !Slice.IsValid())
            return Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
        if (bConvertHDR)
        {
            const auto& Desc = Slice.TextureSRV->Desc.Texture->Desc;
            const bool bSupportedFormat = Desc.Format == PF_FloatRGBA || (bPQ && Desc.Format == PF_A2B10G10R10);
            if (!IsD3DPlatform(View.GetShaderPlatform()) || View.GetFeatureLevel() < ERHIFeatureLevel::SM5 ||
                !bSupportedFormat || EnumHasAnyFlags(Desc.Flags, TexCreate_SRGB) ||
                (bPQ && !HasPQOutputPass(View.Family->EngineShowFlags)))
                return Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
        }

        const auto ReadCamera = [&]
        {
            auto Camera = FScreenPassTexture::CopyFromSlice(Graph, Slice);
            return bConvertHDR ? Camera : AsLinearSampleSource(Graph, View, Camera);
        };
        const auto Encoding = bPQ ? FrontRoomsUICapture::ETransfer::PQRec2020 : FrontRoomsUICapture::ETransfer::ScRGB;
        if (Preview != FIntPoint::ZeroValue)
        {
            if (Request->Status.Load() != ECapture::Closed && Destination.IsValid() &&
                Destination->GetSizeXY() == Preview && View.UnscaledViewRect == FIntRect(FIntPoint::ZeroValue, Frame))
            {
                const auto Camera = ReadCamera();
                const auto Input = MatchAspect(Camera.ViewRect, Preview);
                auto* Picture = RegisterExternalTexture(Graph, Destination.GetReference(), TEXT("FrontRooms.Settings.LivePicture"));
                if (bConvertHDR)
                    FrontRoomsUICapture::AddHDRToSlatePass(Graph, View, FScreenPassTexture(Camera.Texture, Input),
                        FScreenPassRenderTarget(Picture, ERenderTargetLoadAction::ENoAction),
                        ViewOutput.GetHDRPaperWhiteInNits(), Encoding);
                else
                    AddDrawTexturePass(Graph, View, Camera.Texture, Picture, Input.Min, Input.Size(),
                        FIntPoint::ZeroValue, Preview, TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI());
                if (Picture->Desc.NumMips > 1) FGenerateMips::Execute(Graph, View.GetFeatureLevel(), Picture);
                Graph.SetTextureAccessFinal(Picture, ERHIAccess::SRVMask);
                Graph.AddPostExecuteCallback([State = Request]
                {
                    auto Pending = ECapture::Pending;
                    State->Status.CompareExchange(Pending, ECapture::Ready);
                    ++State->Frames;
                });
            }
            return Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
        }
        auto Expected = ECapture::Pending;
        // A constrained or resized viewport needs a different aperture; use paper for this capture.
        if (View.UnscaledViewRect == FIntRect(FIntPoint::ZeroValue, Frame) &&
            Destination.IsValid() && Destination->GetSizeXY() == Sizes.Extents[5] &&
            EnumHasAllFlags(Destination->GetDesc().Flags, TexCreate_ShaderResource | TexCreate_SRGB) &&
            Request->Status.CompareExchange(Expected, ECapture::Recording))
        {
            FScreenPassTexture Previous = ReadCamera();
            FRDGTextureRef Frozen = RegisterExternalTexture(Graph, Destination.GetReference(), TEXT("FrontRooms.Caught.Frozen"));
            for (int32 I = 0; I < UE_ARRAY_COUNT(Sizes.Extents); ++I)
            {
                const auto Extent = Sizes.Extents[I];
                const bool bFinal = I == UE_ARRAY_COUNT(Sizes.Extents) - 1;
                FRDGTextureRef Output = bFinal ? Frozen : Graph.CreateTexture(ColorTarget(Extent), TEXT("FrontRooms.Caught.Scale"));
                if (bConvertHDR && I == 0)
                    FrontRoomsUICapture::AddHDRToSlatePass(Graph, View, Previous,
                        FScreenPassRenderTarget(Output, ERenderTargetLoadAction::ENoAction),
                        ViewOutput.GetHDRPaperWhiteInNits(), Encoding);
                else
                    AddDrawTexturePass(Graph, View, Previous.Texture, Output, Previous.ViewRect.Min, Previous.ViewRect.Size(),
                        FIntPoint::ZeroValue, Extent, TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI());
                Previous = FScreenPassTexture(Output);
            }
            Graph.SetTextureAccessFinal(Frozen, ERHIAccess::SRVMask);
            Graph.AddPostExecuteCallback([State = Request]
            {
                auto Recording = ECapture::Recording;
                State->Status.CompareExchange(Recording, ECapture::Ready);
            });
        }
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
    }
};

TSharedPtr<FFrontRoomsCaughtFrost> FFrontRoomsCaughtFrost::Arm(UGameViewportClient& Client, UWorld& World)
{
    return ArmCapture(Client, World, FIntPoint::ZeroValue);
}

TSharedPtr<FFrontRoomsCaughtFrost> FFrontRoomsCaughtFrost::ArmSettingsPreview(
    UGameViewportClient& Client, UWorld& World, FIntPoint Picture)
{
    if (Picture.X <= 0 || Picture.Y <= 0) return nullptr;
    return ArmCapture(Client, World, Picture);
}

TSharedPtr<FFrontRoomsCaughtFrost> FFrontRoomsCaughtFrost::ArmLive(
    UGameViewportClient& Client, UWorld& World, FIntPoint Picture, bool bMips)
{
    if (Picture.X <= 0 || Picture.Y <= 0) return nullptr;
    return ArmCapture(Client, World, Picture, bMips);
}

TSharedPtr<FFrontRoomsCaughtFrost> FFrontRoomsCaughtFrost::ArmCapture(
    UGameViewportClient& Client, UWorld& World, FIntPoint PreviewSize, bool bMips)
{
    check(IsInGameThread());
    FViewport* Viewport = Client.Viewport;
    const UGameInstance* Instance = Client.GetGameInstance();
    if (!Viewport || !World.Scene || Client.GetWorld() != &World || !Instance || Instance->GetLocalPlayers().Num() != 1 ||
        !FApp::CanEverRender() || CaptureTransfer(*Viewport) == ECaptureTransfer::Unsupported ||
        !GPixelFormats[PF_B8G8R8A8].Supported) return {};

    const FIntPoint Frame = Viewport->GetSizeXY();
    if (Frame.X <= 0 || Frame.Y <= 0) return {};
    const FScaleChain Sizes(Frame);
    const FIntPoint Extent = PreviewSize == FIntPoint::ZeroValue ? Sizes.Extents[5] : PreviewSize;

    TSharedPtr<FFrontRoomsCaughtFrost> Frost = MakeShareable(new FFrontRoomsCaughtFrost);
    Frost->Request = MakeShared<FRequest, ESPMode::ThreadSafe>();
    UObject* Outer = GetTransientPackage();
    Frost->Target.Reset(NewObject<UTextureRenderTarget2D>(Outer));
    Frost->Target->RenderTargetFormat = RTF_RGBA8_SRGB;
    Frost->Target->SRGB = true;
    Frost->Target->Filter = bMips ? TF_Trilinear : TF_Bilinear;
    Frost->Target->bAutoGenerateMips = bMips;
    Frost->Target->AddressX = TA_Clamp;
    Frost->Target->AddressY = TA_Clamp;
    Frost->Target->InitCustomFormat(Extent.X, Extent.Y, PF_B8G8R8A8, false);
    Frost->Target->UpdateResourceImmediate(false);
    const auto* Output = Frost->Target->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(FrontRoomsCaughtFrostTarget)([State = Frost->Request, Output](FRHICommandListImmediate&)
    {
        if (Output && State->Status.Load() == ECapture::Pending)
            State->Destination = Output->GetRenderTargetTexture();
    });
    Frost->Brush = MakeShared<FSlateBrush>();
    Frost->Brush->DrawAs = ESlateBrushDrawType::Image;
    Frost->Brush->SetResourceObject(Frost->Target.Get());
    Frost->Brush->SetImageSize(FVector2D(Extent.X, Extent.Y));
    Frost->CaptureView = FSceneViewExtensions::NewExtension<FCaptureView>(Frost->Request.ToSharedRef(),
        *Viewport, World, Frame, Sizes, PreviewSize);
    return Frost;
}

FFrontRoomsCaughtFrost::~FFrontRoomsCaughtFrost() { Cancel(); }

TSharedPtr<const FSlateBrush> FFrontRoomsCaughtFrost::BrushIfReady() const
{
    check(IsInGameThread());
    return Request && Request->Status.Load() == ECapture::Ready ? Brush : nullptr;
}

int32 FFrontRoomsCaughtFrost::FramesTaken() const { return Request ? Request->Frames.Load() : 0; }

void FFrontRoomsCaughtFrost::Cancel()
{
    check(IsInGameThread());
    if (Request) Request->Status.Store(ECapture::Closed);
    CaptureView.Reset();
    // The in-flight view and RDG callback share the request (and its RHI reference).
    // Keep the UObject until the UI releases this handle, including previously returned brushes.
}
