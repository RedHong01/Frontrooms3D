#include "FrontRoomsHighAirView.h"
#include "FrontRoomsAirMotesDraw.h"
#include "FrontRoomsAirPipelines.h"

#include "CommonRenderResources.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "GlobalShader.h"
#include "HAL/IConsoleManager.h"
#include "MeshPassProcessor.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIStaticStates.h"
#include "RHITextureReference.h"
#include "SceneTexturesConfig.h"
#include "ShaderParameterStruct.h"

namespace
{
    TAutoConsoleVariable<float> CVarHaze(TEXT("FrontRooms.Air.Haze"), 1.f,
        TEXT("Thickness of the haze in the rooms, as a multiple of the original's."), ECVF_RenderThreadSafe);

    class FMarchAirPS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FMarchAirPS);
        SHADER_USE_PARAMETER_STRUCT(FMarchAirPS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
            SHADER_PARAMETER(FIntPoint, ColorMin)
            SHADER_PARAMETER(FIntPoint, ColorSize)
            SHADER_PARAMETER(FIntPoint, LowSize)
            SHADER_PARAMETER(FVector3f, MapEye)
            SHADER_PARAMETER(FVector4f, Axes)
            SHADER_PARAMETER(FVector3f, NoiseOrigin)
            SHADER_PARAMETER(float, TimeSeconds)
            SHADER_PARAMETER(float, HazeScale)
            SHADER_PARAMETER(FVector4f, ToneGrid)
            SHADER_PARAMETER(FVector4f, LampGrid)
            SHADER_PARAMETER(FVector3f, SkyRgb)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DeviceDepth)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, RoomTone)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, LampTable)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, WallRows)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CellTable)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, TitleGate)
            SHADER_PARAMETER(uint32, TitleGateOn)
            SHADER_PARAMETER_RDG_TEXTURE(Texture3D, DensityNoise)
            SHADER_PARAMETER_SAMPLER(SamplerState, NoiseWrapLinear)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    class FResolveAirPS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FResolveAirPS);
        SHADER_USE_PARAMETER_STRUCT(FResolveAirPS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
            SHADER_PARAMETER(FIntPoint, ColorMin)
            SHADER_PARAMETER(FIntPoint, ColorSize)
            SHADER_PARAMETER(FIntPoint, LowSize)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DeviceDepth)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneColor)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, MarchTransport)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    IMPLEMENT_GLOBAL_SHADER(FMarchAirPS, "/FrontRoomsAir/FrontRoomsAirMarch.usf", "MainMarch", SF_Pixel);
    IMPLEMENT_GLOBAL_SHADER(FResolveAirPS, "/FrontRoomsAir/FrontRoomsAirResolve.usf", "ResolveAir", SF_Pixel);

    FTextureReferenceRHIRef Reference(UTexture* Texture)
    {
        return Texture ? Texture->TextureReference.TextureReferenceRHI : FTextureReferenceRHIRef{};
    }

    // The same states as FPixelShaderUtils::InitFullscreenPipelineState, which needs a command list.
    void AddFullscreen(FrontRoomsAirRenderer::FPipelineList& List, const FGlobalShaderMap& Shaders, FRHIPixelShader* Pixel,
        EPixelFormat Format)
    {
        FGraphicsPipelineStateInitializer Pipeline;
        Pipeline.BlendState = TStaticBlendState<>::GetRHI();
        Pipeline.RasterizerState = TStaticRasterizerState<>::GetRHI();
        Pipeline.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
        Pipeline.BoundShaderState.VertexDeclarationRHI = GFilterVertexDeclaration.VertexDeclarationRHI;
        Pipeline.BoundShaderState.VertexShaderRHI = TShaderMapRef<FScreenVertexShaderVS>(&Shaders).GetVertexShader();
        Pipeline.BoundShaderState.PixelShaderRHI = Pixel;
        Pipeline.PrimitiveType = PT_TriangleList;
        FGraphicsPipelineRenderTargetsInfo Targets;
        Targets.NumSamples = 1;
        AddRenderTargetInfo(Format, TexCreate_RenderTargetable | TexCreate_ShaderResource, Targets);
        List.Add(Pipeline, Targets);
    }
}

void FrontRoomsAirRenderer::ListHighAirPipelines(FPipelineList& List)
{
    const auto* Shaders = GetGlobalShaderMap(List.Textures.ShaderPlatform);
    if (!Shaders || !Shaders->HasShader(&FMarchAirPS::GetStaticType(), 0) || !Shaders->HasShader(&FResolveAirPS::GetStaticType(), 0)) return;
    AddFullscreen(List, *Shaders, TShaderMapRef<FMarchAirPS>(Shaders).GetPixelShader(), PF_FloatRGBA);
    AddFullscreen(List, *Shaders, TShaderMapRef<FResolveAirPS>(Shaders).GetPixelShader(), List.Textures.ColorFormat);
}

namespace FrontRoomsAirRenderer
{
    FHighView::FHighView(const FAutoRegister& Register, UWorld* World)
        : FWorldSceneViewExtension(Register, World)
    {
    }

    bool FHighView::FFrame::IsValid() const
    {
        if (!LampTable || !WallRows || !CellTable) return false;
        if (Haze == EHaze::March) return RoomTone && DensityNoise;
        if (Haze == EHaze::Analytic) return LowWriter && LowComposite;
        return MoteCount > 0;
    }

    void FHighView::Queue(FFrame New)
    {
        const auto Owner = StaticCastSharedRef<FHighView>(AsShared());
        ENQUEUE_RENDER_COMMAND(FrontRoomsHighAirFrame)([Owner, New = MoveTemp(New)](FRHICommandListImmediate&)
        {
            Owner->RenderFrame = New;
        });
    }

    bool FHighView::Publish(const FInputs& New)
    {
        check(IsInGameThread());
        if (!GetWorld() || GetWorld()->GetFeatureLevel() < ERHIFeatureLevel::SM6)
        {
            Clear();
            return false;
        }
        const auto* ShaderMap = GetGlobalShaderMap(GetWorld()->GetFeatureLevel());
        if (New.Haze == EHaze::March && (!ShaderMap || !ShaderMap->HasShader(&FMarchAirPS::GetStaticType(), 0) ||
            !ShaderMap->HasShader(&FResolveAirPS::GetStaticType(), 0)))
        {
            Clear();
            return false;
        }

        FFrame Frame;
        Frame.RoomTone = Reference(New.RoomTone);
        Frame.LampTable = Reference(New.LampTable);
        Frame.WallRows = Reference(New.WallRows);
        Frame.CellTable = Reference(New.CellTable);
        Frame.TitleGate = Reference(New.TitleGate);
        Frame.DensityNoise = Reference(New.DensityNoise);
        Frame.AmbientBeforeAir = New.AmbientBeforeAir;
        Frame.TitleAmbientBeforeAir = New.TitleAmbientBeforeAir;
        Frame.ShadeBeforeAir = New.ShadeBeforeAir;
        Frame.LowWriter = New.LowWriter;
        Frame.LowComposite = New.LowComposite;
        Frame.Haze = New.Haze;
        Frame.OriginCm = New.OriginCm;
        Frame.Axes = New.Axes;
        Frame.ToneGrid = New.ToneGrid;
        Frame.LampGrid = New.LampGrid;
        Frame.Sky = New.Sky;
        Frame.WorldSeconds = New.WorldSeconds;
        Frame.MoteCount = New.MoteCount;
        Frame.bMoteGlints = New.bMoteGlints;
        bEnabled = Frame.IsValid();
        Queue(MoveTemp(Frame));
        return bEnabled;
    }

    void FHighView::Clear()
    {
        check(IsInGameThread());
        if (!bEnabled) return;
        bEnabled = false;
        Queue({});
    }

    FIntPoint FHighView::MarchExtent(FIntPoint ViewSize)
    {
        const auto Scaled = [](int32 Size)
        {
            return FMath::Max(1, FMath::RoundHalfToEven(0.35f * FMath::Max(1, Size)));
        };
        return FIntPoint(Scaled(ViewSize.X), Scaled(ViewSize.Y));
    }

    bool FHighView::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
    {
        return bEnabled && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
    }

    void FHighView::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
        FPostProcessingPassDelegateArray& Callbacks, bool bIsPassEnabled)
    {
        if (Pass == EPostProcessingPass::BeforeDOF && !View.bIsSceneCaptureCube &&
            IsFeatureLevelSupported(View.GetShaderPlatform(), ERHIFeatureLevel::SM6))
        {
            Callbacks.Add(FPostProcessingPassDelegate::CreateRaw(this, &FHighView::Render));
        }
    }

    FScreenPassTexture FHighView::Render(FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FPostProcessMaterialInputs& Inputs)
    {
        if (!RenderFrame.IsValid() || !Inputs.SceneTextures.SceneTextures)
            return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);

        auto AmbientScene = FScreenPassTexture::CopyFromSlice(GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
        const auto ApplyAmbient = [&](const UMaterialInterface* Material)
        {
            if (!Material) return;
            auto AmbientInputs = Inputs;
            AmbientInputs.OverrideOutput = FScreenPassRenderTarget();
            AmbientInputs.SetInput(GraphBuilder, EPostProcessMaterialInput::SceneColor, AmbientScene);
            AmbientScene = AddPostProcessMaterialPass(GraphBuilder, View, AmbientInputs, Material);
        };
        ApplyAmbient(RenderFrame.TitleAmbientBeforeAir);
        ApplyAmbient(RenderFrame.AmbientBeforeAir);
        ApplyAmbient(RenderFrame.ShadeBeforeAir);

        const auto* SceneTextures = Inputs.SceneTextures.SceneTextures->GetContents();
        if (!SceneTextures || !SceneTextures->SceneDepthTexture) return AmbientScene;

        const FVector Location = View.ViewMatrices.GetViewOrigin() - RenderFrame.OriginCm;
        const FVector4f Axes = RenderFrame.Axes;
        const FVector3f Eye = .01f * FVector3f(Location.X * Axes.X + Location.Y * Axes.Y,
            View.ViewMatrices.GetViewOrigin().Z, Location.X * Axes.Z + Location.Y * Axes.W);
        const FTextureRHIRef Lenses = RenderFrame.LampTable->GetReferencedTexture();
        const FTextureRHIRef Walls = RenderFrame.WallRows->GetReferencedTexture();
        const FTextureRHIRef Cells = RenderFrame.CellTable->GetReferencedTexture();
        if (!Lenses || !Walls || !Cells) return AmbientScene;
        auto* LampTable = RegisterExternalTexture(GraphBuilder, Lenses, TEXT("FrontRooms.Air.LampTable"));
        auto* WallRows = RegisterExternalTexture(GraphBuilder, Walls, TEXT("FrontRooms.Air.WallRows"));
        auto* CellTable = RegisterExternalTexture(GraphBuilder, Cells, TEXT("FrontRooms.Air.CellTable"));
        const FTextureRHIRef Gate = RenderFrame.TitleGate ? RenderFrame.TitleGate->GetReferencedTexture() : nullptr;
        auto* TitleGate = Gate ? RegisterExternalTexture(GraphBuilder, Gate, TEXT("FrontRooms.Air.TitleGate")) : WallRows;
        FMoteDraw Motes{
            AmbientScene, SceneTextures->SceneDepthTexture, LampTable, WallRows, CellTable, TitleGate,
            Eye, Axes, RenderFrame.LampGrid, static_cast<float>(RenderFrame.OriginCm.Z * .01),
            RenderFrame.WorldSeconds, RenderFrame.MoteCount, RenderFrame.bMoteGlints, Gate.IsValid()
        };
        if (RenderFrame.Haze == EHaze::Off)
            return AddWorldMotesWithoutHaze(GraphBuilder, View, Inputs, Motes);
        if (RenderFrame.Haze == EHaze::Analytic)
        {
            auto LowInputs = Inputs;
            LowInputs.SetInput(GraphBuilder, EPostProcessMaterialInput::SceneColor, AmbientScene);
            return AddAnalyticThenWorldMotes(GraphBuilder, View, LowInputs,
                *RenderFrame.LowWriter, *RenderFrame.LowComposite, nullptr, Motes);
        }

        const FTextureRHIRef Tone = RenderFrame.RoomTone->GetReferencedTexture();
        const FTextureRHIRef Noise = RenderFrame.DensityNoise->GetReferencedTexture();
        if (!Tone || !Noise || Noise->GetDesc().Dimension != ETextureDimension::Texture3D) return AmbientScene;

        const FIntPoint LowSize = MarchExtent(AmbientScene.ViewRect.Size());
        auto* Transport = GraphBuilder.CreateTexture(
            FRDGTextureDesc::Create2D(LowSize, PF_FloatRGBA, FClearValueBinding::None,
                TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("FrontRooms.HighAir.Transport"));
        const auto* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());

        auto* March = GraphBuilder.AllocParameters<FMarchAirPS::FParameters>();
        March->View = View.ViewUniformBuffer;
        March->ColorMin = AmbientScene.ViewRect.Min;
        March->ColorSize = AmbientScene.ViewRect.Size();
        March->LowSize = LowSize;
        March->MapEye = Eye;
        March->Axes = Axes;
        March->NoiseOrigin = .01f * FVector3f(RenderFrame.OriginCm.X * Axes.X + RenderFrame.OriginCm.Y * Axes.Y,
            0., RenderFrame.OriginCm.X * Axes.Z + RenderFrame.OriginCm.Y * Axes.W);
        March->TimeSeconds = RenderFrame.WorldSeconds;
        March->HazeScale = FMath::Max(CVarHaze.GetValueOnRenderThread(), 0.f);
        March->ToneGrid = RenderFrame.ToneGrid;
        March->LampGrid = RenderFrame.LampGrid;
        March->SkyRgb = RenderFrame.Sky;
        March->DeviceDepth = SceneTextures->SceneDepthTexture;
        March->RoomTone = RegisterExternalTexture(GraphBuilder, Tone, TEXT("FrontRooms.HighAir.RoomTone"));
        March->LampTable = LampTable;
        March->WallRows = WallRows;
        March->CellTable = CellTable;
        March->TitleGate = TitleGate;
        March->TitleGateOn = Gate.IsValid();
        March->DensityNoise = RegisterExternalTexture(GraphBuilder, Noise, TEXT("FrontRooms.HighAir.DensityNoise"));
        March->NoiseWrapLinear = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
        March->RenderTargets[0] = FRenderTargetBinding(Transport, ERenderTargetLoadAction::ENoAction);
        FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap,
            RDG_EVENT_NAME("FrontRooms High Air March %dx%d", LowSize.X, LowSize.Y),
            TShaderMapRef<FMarchAirPS>(ShaderMap), March, FIntRect(FIntPoint::ZeroValue, LowSize));

        FScreenPassRenderTarget Output = Inputs.OverrideOutput;
        if (!Output.IsValid())
            Output = FScreenPassRenderTarget::CreateFromInput(GraphBuilder, AmbientScene, View.GetOverwriteLoadAction(),
                TEXT("FrontRooms.HighAir.SceneColor"));

        auto* Resolve = GraphBuilder.AllocParameters<FResolveAirPS::FParameters>();
        Resolve->View = View.ViewUniformBuffer;
        Resolve->ColorMin = AmbientScene.ViewRect.Min;
        Resolve->ColorSize = AmbientScene.ViewRect.Size();
        Resolve->LowSize = LowSize;
        Resolve->DeviceDepth = SceneTextures->SceneDepthTexture;
        Resolve->SceneColor = AmbientScene.Texture;
        Resolve->MarchTransport = Transport;
        Resolve->RenderTargets[0] = Output.GetRenderTargetBinding();
        FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("FrontRooms High Air Depth Resolve"),
            TShaderMapRef<FResolveAirPS>(ShaderMap), Resolve, Output.ViewRect);
        Motes.Color = Output;
        AddWorldMotes(GraphBuilder, View, Motes);
        return Output;
    }
}