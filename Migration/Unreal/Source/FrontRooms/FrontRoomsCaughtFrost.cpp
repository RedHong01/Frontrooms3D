#include "FrontRoomsCaughtFrost.h"

#include "CoreGlobals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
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

    bool HasDefaultSdrTransfer(const FRenderTarget& Target)
    {
        const auto* Gamma = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TonemapperGamma"));
        return Target.GetDisplayOutputFormat() == EDisplayOutputFormat::SDR_sRGB && (!Gamma || Gamma->GetFloat() <= 0.f);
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
    FTextureRHIRef Destination;
};

class FFrontRoomsCaughtFrost::FCaptureView final : public FSceneViewExtensionBase
{
public:
    FCaptureView(const FAutoRegister& Register, const TSharedRef<FRequest, ESPMode::ThreadSafe>& InRequest,
        FViewport& InViewport, UWorld& InWorld, FIntPoint InFrame, const FScaleChain& InSizes)
        : FSceneViewExtensionBase(Register), Request(InRequest), Viewport(&InViewport), World(&InWorld)
        , Scene(InWorld.Scene), Frame(InFrame), Sizes(InSizes), ArmedFrame(GFrameCounter)
    {}

    int32 GetPriority() const override { return -100; }

    void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
        FPostProcessingPassDelegateArray& Callbacks, bool bEnabled) override
    {
        if (!bEnabled || !View.Family || View.Family->RenderTarget != Viewport || View.Family->Scene != Scene ||
            !View.Family->bIsMainViewFamily || View.Family->FrameCounter < ArmedFrame ||
            View.Family->FrameCounter > ArmedFrame + 1 || View.Family->Views.Num() != 1 ||
            View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection ||
            IStereoRendering::IsStereoEyeView(View) || !HasDefaultSdrTransfer(*View.Family->RenderTarget)) return;

        EPostProcessingPass Selected = EPostProcessingPass::Tonemap;
        if (View.AntiAliasingMethod == AAM_FXAA) Selected = EPostProcessingPass::FXAA;
        if (View.AntiAliasingMethod == AAM_SMAA) Selected = EPostProcessingPass::SMAA;
        if (Pass == Selected)
            Callbacks.Add(FPostProcessingPassDelegate::CreateRaw(this, &FCaptureView::CopyCamera));
    }

protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override
    {
        return Request->Status.Load() == ECapture::Pending && GFrameCounter <= ArmedFrame + 1 &&
            Context.Viewport == Viewport && World.IsValid() && World.Get() == Context.GetWorld();
    }

private:
    const TSharedRef<FRequest, ESPMode::ThreadSafe> Request;
    const FViewport* const Viewport;
    const TWeakObjectPtr<UWorld> World;
    const FSceneInterface* const Scene;
    const FIntPoint Frame;
    const FScaleChain Sizes;
    const uint64 ArmedFrame;

    FScreenPassTexture CopyCamera(FRDGBuilder& Graph, const FSceneView& View,
        const FPostProcessMaterialInputs& Inputs)
    {
        const auto& Destination = Request->Destination;
        const auto Slice = Inputs.GetInput(EPostProcessMaterialInput::SceneColor);
        auto Expected = ECapture::Pending;
        // A constrained or resized viewport needs a different aperture; use paper for this capture.
        if (Slice.IsValid() && View.UnscaledViewRect == FIntRect(FIntPoint::ZeroValue, Frame) &&
            Destination.IsValid() && Destination->GetSizeXY() == Sizes.Extents[5] &&
            EnumHasAllFlags(Destination->GetDesc().Flags, TexCreate_ShaderResource | TexCreate_SRGB) &&
            Request->Status.CompareExchange(Expected, ECapture::Recording))
        {
            FScreenPassTexture Previous = AsLinearSampleSource(Graph, View, FScreenPassTexture::CopyFromSlice(Graph, Slice));
            FRDGTextureRef Frozen = RegisterExternalTexture(Graph, Destination.GetReference(), TEXT("FrontRooms.Caught.Frozen"));
            for (int32 I = 0; I < UE_ARRAY_COUNT(Sizes.Extents); ++I)
            {
                const auto Extent = Sizes.Extents[I];
                const bool bFinal = I == UE_ARRAY_COUNT(Sizes.Extents) - 1;
                FRDGTextureRef Output = bFinal ? Frozen : Graph.CreateTexture(ColorTarget(Extent), TEXT("FrontRooms.Caught.Scale"));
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
    check(IsInGameThread());
    FViewport* Viewport = Client.Viewport;
    const UGameInstance* Instance = Client.GetGameInstance();
    if (!Viewport || !World.Scene || Client.GetWorld() != &World || !Instance || Instance->GetLocalPlayers().Num() != 1 ||
        !FApp::CanEverRender() || !HasDefaultSdrTransfer(*Viewport) || !GPixelFormats[PF_B8G8R8A8].Supported) return {};

    const FIntPoint Frame = Viewport->GetSizeXY();
    if (Frame.X <= 0 || Frame.Y <= 0) return {};
    const FScaleChain Sizes(Frame);
    const FIntPoint Extent = Sizes.Extents[5];

    TSharedPtr<FFrontRoomsCaughtFrost> Frost = MakeShareable(new FFrontRoomsCaughtFrost);
    Frost->Request = MakeShared<FRequest, ESPMode::ThreadSafe>();
    UObject* Outer = GetTransientPackage();
    Frost->Target.Reset(NewObject<UTextureRenderTarget2D>(Outer));
    Frost->Target->RenderTargetFormat = RTF_RGBA8_SRGB;
    Frost->Target->SRGB = true;
    Frost->Target->Filter = TF_Bilinear;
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
        *Viewport, World, Frame, Sizes);
    return Frost;
}

FFrontRoomsCaughtFrost::~FFrontRoomsCaughtFrost() { Cancel(); }

TSharedPtr<const FSlateBrush> FFrontRoomsCaughtFrost::BrushIfReady() const
{
    check(IsInGameThread());
    return Request && Request->Status.Load() == ECapture::Ready ? Brush : nullptr;
}

void FFrontRoomsCaughtFrost::Cancel()
{
    check(IsInGameThread());
    if (Request) Request->Status.Store(ECapture::Closed);
    CaptureView.Reset();
    // The in-flight view and RDG callback share the request (and its RHI reference).
    // Keep the UObject until the UI releases this handle, including previously returned brushes.
}
