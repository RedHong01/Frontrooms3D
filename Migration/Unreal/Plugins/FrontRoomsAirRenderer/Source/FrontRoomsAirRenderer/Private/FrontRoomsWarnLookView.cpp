#include "FrontRoomsWarnLookView.h"

#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Engine/World.h"
#include "FXRenderingUtils.h"
#include "GlobalShader.h"
#include "HAL/IConsoleManager.h"
#include "HDRHelper.h"
#include "MeshPassProcessor.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "ProfilingDebugging/RealtimeGPUProfiler.h"
#include "PSOPrecache.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIStaticStates.h"
#include "RHITextureReference.h"
#include "SceneTexturesConfig.h"
#include "ShaderParameterStruct.h"
#include "StereoRendering.h"
#include "UnrealClient.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "RHIGPUReadback.h"
#endif

DECLARE_GPU_STAT_NAMED(FrontRoomsWarnSquares, TEXT("FrontRooms Warn Squares"));
DECLARE_GPU_STAT_NAMED(FrontRoomsWarnScreen, TEXT("FrontRooms Warn Screen"));

namespace
{
    // As in FrontRoomsWarnLook.ush.
    enum class ETransfer : uint32 { Linear, Srgb, ScRgb, Pq2020, LinearDithered, Unsupported };

    BEGIN_SHADER_PARAMETER_STRUCT(FWarnPictureParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Encoded)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Picture)
        SHADER_PARAMETER_SAMPLER(SamplerState, PictureSampler)
        SHADER_PARAMETER(FIntPoint, EncodedMin)
        SHADER_PARAMETER(FIntPoint, OutputMin)
        SHADER_PARAMETER(FVector2f, PictureSize)
        SHADER_PARAMETER(uint32, InputTransfer)
        SHADER_PARAMETER(uint32, OutputTransfer)
        SHADER_PARAMETER(float, PaperWhite)
        SHADER_PARAMETER(float, DitherStep)
        SHADER_PARAMETER(uint32, DitherSeed)
        SHADER_PARAMETER(uint32, Between)
        SHADER_PARAMETER(uint32, OverWhite)
        SHADER_PARAMETER(uint32, Warm)
        SHADER_PARAMETER(uint32, Debug)
        SHADER_PARAMETER_TEXTURE(Texture2D, SlotBedN)
        SHADER_PARAMETER_TEXTURE(Texture2D, SlotBedM)
        SHADER_PARAMETER_SAMPLER(SamplerState, SlotBedSampler)
        SHADER_PARAMETER(float, Clock)
    END_SHADER_PARAMETER_STRUCT()

    class FWarnShader : public FGlobalShader
    {
    public:
        FWarnShader() = default;
        FWarnShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer) : FGlobalShader(Initializer) {}

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsPCPlatform(Parameters.Platform) && IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }
    };

    class FWarnDecodePS : public FWarnShader
    {
        DECLARE_GLOBAL_SHADER(FWarnDecodePS);
        SHADER_USE_PARAMETER_STRUCT(FWarnDecodePS, FWarnShader);

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_INCLUDE(FWarnPictureParameters, Common)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    class FWarnSquaresPS : public FWarnShader
    {
        DECLARE_GLOBAL_SHADER(FWarnSquaresPS);
        SHADER_USE_PARAMETER_STRUCT(FWarnSquaresPS, FWarnShader);

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
            SHADER_PARAMETER_STRUCT_INCLUDE(FWarnPictureParameters, Common)
            SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FWarnSquare>, Squares)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DeviceDepth)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CustomDepth)
            SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D<uint2>, CustomStencil)
            SHADER_PARAMETER(FIntPoint, DepthMin)
            SHADER_PARAMETER(FIntPoint, DepthSize)
            SHADER_PARAMETER(FVector2f, Jitter)
            SHADER_PARAMETER(FVector3f, Eye)
            SHADER_PARAMETER(FVector3f, Fwd)
            SHADER_PARAMETER(FVector3f, Right)
            SHADER_PARAMETER(FVector3f, Up)
            SHADER_PARAMETER(FVector3f, MapCorner3)
            SHADER_PARAMETER(FIntPoint, MiddleSquare)
            SHADER_PARAMETER(uint32, HandOn)
            SHADER_PARAMETER(uint32, BodyOn)
            SHADER_PARAMETER(float, BodyLoss)
            SHADER_PARAMETER(FVector4f, PursuerLight)
            SHADER_PARAMETER(float, Reach)
            SHADER_PARAMETER(float, StripHalf)
            SHADER_PARAMETER(float, LinesGap)
            SHADER_PARAMETER(float, Glow)
            SHADER_PARAMETER(float, Wander)
            SHADER_PARAMETER(float, TurnWander)
            SHADER_PARAMETER(float, CoastSize)
            SHADER_PARAMETER(float, OwnEdge)
            SHADER_PARAMETER(float, ColourEdge)
            SHADER_PARAMETER(float, Redraw)
            SHADER_PARAMETER(float, PixelSize)
            SHADER_PARAMETER(float, PrintContrast)
            SHADER_PARAMETER(float, BwContrast)
            SHADER_PARAMETER(float, Grille)
            SHADER_PARAMETER(float, Relief)
            SHADER_PARAMETER(float, Shine)
            SHADER_PARAMETER(float, Breath)
            SHADER_PARAMETER(float, ArrowWhite)
            SHADER_PARAMETER(float, PrintPower)
            SHADER_PARAMETER(float, SnowSize)
            SHADER_PARAMETER(float, SnowRate)
            SHADER_PARAMETER(float, Snow)
            SHADER_PARAMETER(float, SnowCap)
            SHADER_PARAMETER(float, Lines)
            SHADER_PARAMETER(float, BedAxis)
            SHADER_PARAMETER(float, BedTurn)
            SHADER_PARAMETER(float, BwBlack)
            SHADER_PARAMETER(float, BwWhite)
            SHADER_PARAMETER(float, BwPower)
            SHADER_PARAMETER(uint32, BwTuned)
            SHADER_PARAMETER(uint32, SnowOn)
            SHADER_PARAMETER(uint32, Lite)
            SHADER_PARAMETER_TEXTURE(Texture2DArray, PrintFrames)
            SHADER_PARAMETER_TEXTURE(Texture2DArray, CueFrames)
            SHADER_PARAMETER_SAMPLER(SamplerState, PrintSampler)
            SHADER_PARAMETER(FVector4f, PrintST)
            SHADER_PARAMETER(uint32, PrintOn)
            SHADER_PARAMETER(uint32, CueOn)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    class FWarnScreenPS : public FWarnShader
    {
        DECLARE_GLOBAL_SHADER(FWarnScreenPS);
        SHADER_USE_PARAMETER_STRUCT(FWarnScreenPS, FWarnShader);

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_INCLUDE(FWarnPictureParameters, Common)
            SHADER_PARAMETER(float, Age)
            SHADER_PARAMETER(float, AgeTotal)
            SHADER_PARAMETER(float, AgeClimb)
            SHADER_PARAMETER(float, AgeLife)
            SHADER_PARAMETER(float, AgeWander)
            SHADER_PARAMETER(float, AgePixel)
            SHADER_PARAMETER(float, AgeStrength)
            SHADER_PARAMETER(float, AgeColour)
            SHADER_PARAMETER(float, AgeRelief)
            SHADER_PARAMETER(float, AgeDead)
            SHADER_PARAMETER(float, AgeRest)
            SHADER_PARAMETER(float, AgeKeep)
            SHADER_PARAMETER(float, AgeGrille)
            SHADER_PARAMETER(float, AgeLine)
            SHADER_PARAMETER(float, AgeOne)
            SHADER_PARAMETER(float, AgeBw)
            SHADER_PARAMETER_ARRAY(FVector4f, AgeLamps, [4])
            SHADER_PARAMETER(float, TubeNoise)
            SHADER_PARAMETER(float, Bend)
            SHADER_PARAMETER(float, Tube)
            SHADER_PARAMETER(float, PaneCorner)
            SHADER_PARAMETER(float, PaneBow)
            SHADER_PARAMETER(float, PaneMargin)
            SHADER_PARAMETER(float, PaneVig)
            SHADER_PARAMETER(float, PaneGlass)
            SHADER_PARAMETER(float, PaneRim)
            SHADER_PARAMETER(float, PaneMirror)
            SHADER_PARAMETER(float, PaneShadow)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    IMPLEMENT_GLOBAL_SHADER(FWarnDecodePS, "/FrontRoomsAir/FrontRoomsWarnSurface.usf", "DecodePicture", SF_Pixel);
    IMPLEMENT_GLOBAL_SHADER(FWarnSquaresPS, "/FrontRoomsAir/FrontRoomsWarnSurface.usf", "WarnSquares", SF_Pixel);
    IMPLEMENT_GLOBAL_SHADER(FWarnScreenPS, "/FrontRoomsAir/FrontRoomsWarnScreen.usf", "WarnScreen", SF_Pixel);

    // The game prepares only registered graphics pipelines at start. These are the ones FPixelShaderUtils::AddFullscreenPass makes for the
    // draws of the look: between them in linear light, and in every format the tone mapper writes for a window.
    void CollectPipelines(const FSceneTexturesConfig& Config, int32 Collector, TArray<FPSOPrecacheData>& Out)
    {
        FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(Config.ShaderPlatform);
        if (!ShaderMap || !ShaderMap->HasShader(&FWarnSquaresPS::GetStaticType(), 0)) return;
        const auto Add = [&](const TShaderRef<FShader>& Pixel, EPixelFormat Format)
        {
            FRHIPixelShader* PixelShader = static_cast<FRHIPixelShader*>(Pixel.GetRHIShaderBase(SF_Pixel, false));
            TShaderMapRef<FScreenVertexShaderVS> Vertex(ShaderMap);
            FRHIVertexShader* VertexShader = static_cast<FRHIVertexShader*>(Vertex.GetRHIShaderBase(SF_Vertex, false));
            if (!PixelShader || !VertexShader) return;
            FGraphicsPipelineStateInitializer State;
            State.BlendState = TStaticBlendState<>::GetRHI();
            State.RasterizerState = TStaticRasterizerState<>::GetRHI();
            State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
            State.BoundShaderState.VertexDeclarationRHI = GFilterVertexDeclaration.VertexDeclarationRHI;
            State.BoundShaderState.VertexShaderRHI = VertexShader;
            State.BoundShaderState.PixelShaderRHI = PixelShader;
            State.PrimitiveType = PT_TriangleList;
            FGraphicsPipelineRenderTargetsInfo Targets;
            AddRenderTargetInfo(Format, TexCreate_RenderTargetable | TexCreate_ShaderResource, Targets);
            Targets.NumSamples = 1;
            State.StatePrecachePSOHash = RHIComputeStatePrecachePSOHash(State);
            ApplyTargetsInfo(State, Targets);
            FPSOPrecacheData Data;
            Data.bRequired = true;
            Data.Priority = EPSOPrecachePriority::High;
            Data.Type = FPSOPrecacheData::EType::Graphics;
            Data.GraphicsPSOInitializer = State;
#if PSO_PRECACHING_VALIDATE
            Data.PSOCollectorIndex = Collector;
            Data.VertexFactoryType = nullptr;
#endif
            Out.Add(MoveTemp(Data));
        };
        Add(TShaderMapRef<FWarnDecodePS>(ShaderMap), PF_FloatRGBA);
        for (const EPixelFormat Format : {PF_B8G8R8A8, PF_A2B10G10R10, PF_FloatRGBA})
        {
            Add(TShaderMapRef<FWarnSquaresPS>(ShaderMap), Format);
            Add(TShaderMapRef<FWarnScreenPS>(ShaderMap), Format);
        }
    }
    FRegisterGlobalPSOCollectorFunction RegisterPipelines(&CollectPipelines, TEXT("FrontRoomsWarnLook"));

    // What the tone mapper wrote for this target; the same cases as the frozen picture of FrontRoomsCaughtFrost.
    ETransfer TransferOf(const FSceneViewFamily& Family, float& PaperWhite)
    {
        PaperWhite = 1.f;
        if (!Family.RenderTarget) return ETransfer::Unsupported;
        const FRenderTarget& Target = *Family.RenderTarget;
        const EDisplayOutputFormat Format = Target.GetDisplayOutputFormat();
        static const auto* Gamma = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TonemapperGamma"));
        const FEngineShowFlags& Show = Family.EngineShowFlags;
        // The debug and gamma-only tone mappers do not write the display's own encoding.
        if (!Show.PostProcessing || !Show.Tonemapper || Show.VisualizeDistanceFieldAO || Show.VisualizeShadingModels ||
            Show.VisualizeVolumetricCloudConservativeDensity || Show.VisualizeVolumetricCloudEmptySpaceSkipping || Show.ShaderComplexity ||
            Show.VisualizeBuffer) return ETransfer::Unsupported;
        if (Format == EDisplayOutputFormat::SDR_sRGB && (!Gamma || Gamma->GetFloat() <= 0.f)) return ETransfer::Srgb;
        const float Nits = Target.GetHDRPaperWhiteInNits();
        if (!Target.GetSceneHDREnabled() || !FMath::IsFinite(Nits) || Nits <= 0.f) return ETransfer::Unsupported;
        const EDisplayColorGamut Gamut = Target.GetDisplayColorGamut();
        PaperWhite = Nits;
        if (Gamut == EDisplayColorGamut::sRGB_D65 && (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB ||
            Format == EDisplayOutputFormat::HDR_ACES_2000nit_ScRGB)) return ETransfer::ScRgb;
        if (Gamut == EDisplayColorGamut::Rec2020_D65 && (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084 ||
            Format == EDisplayOutputFormat::HDR_ACES_2000nit_ST2084)) return ETransfer::Pq2020;
        return ETransfer::Unsupported;
    }

    // One step of a target, 0 for the float ones.
    float StepOf(EPixelFormat Format)
    {
        switch (Format)
        {
        case PF_B8G8R8A8: case PF_R8G8B8A8: return 1.f / 255.f;
        case PF_A2B10G10R10: return 1.f / 1023.f;
        default: return 0.f;
        }
    }

    // The hardware decodes and encodes a texture with this flag by itself.
    ETransfer Tagged(ETransfer Transfer, const FRDGTexture& Texture, bool bTarget)
    {
        if (Transfer != ETransfer::Srgb || !EnumHasAnyFlags(Texture.Desc.Flags, TexCreate_SRGB)) return Transfer;
        return bTarget ? ETransfer::LinearDithered : ETransfer::Linear;
    }

    FTextureReferenceRHIRef Reference(UTexture* Texture)
    {
        return Texture ? Texture->TextureReference.TextureReferenceRHI : FTextureReferenceRHIRef{};
    }

    FVector3f East(const FVector& V)
    {
        return FVector3f(static_cast<float>(V.Y), static_cast<float>(V.Z), static_cast<float>(V.X));
    }
}

namespace FrontRoomsAirRenderer
{
    FWarnAge FWarnAge::Make(const FWarnTuning& Tuning, bool bReduceFlashing)
    {
        FWarnAge Age;
        if (bReduceFlashing) return Age;
        Age.Pixel = Tuning.AgePixel;
        Age.Climb = Tuning.AgeClimb;
        Age.Life = Tuning.AgeLife;
        Age.Wander = Tuning.AgeWander;
        Age.Strength = FMath::Max(.001f, Tuning.AgeStrength);
        Age.Colour = Tuning.AgeColour;
        Age.Relief = Tuning.AgeRelief;
        Age.Dead = Tuning.AgeDead;
        Age.Rest = Tuning.AgeRest;
        Age.Keep = Tuning.AgeKeep;
        Age.Grille = Tuning.AgeGrille;
        Age.Line = Tuning.AgeLine;
        Age.One = Tuning.AgeOne;
        Age.Bw = Tuning.AgeBw;
        return Age;
    }

#if WITH_DEV_AUTOMATION_TESTS
    struct FWarnLookView::FReadback
    {
        explicit FReadback(TSharedRef<FPixels, ESPMode::ThreadSafe> Request) : Result(MoveTemp(Request)) {}

        TSharedRef<FPixels, ESPMode::ThreadSafe> Result;
        FRHIGPUTextureReadback Before{TEXT("FrontRooms Warn Before")};
        FRHIGPUTextureReadback After{TEXT("FrontRooms Warn After")};

        bool Complete()
        {
            if (!Before.IsReady() || !After.IsReady()) return false;
            Copy(Before, Result->Before);
            Copy(After, Result->After);
            Result->Ready.Store(true);
            return true;
        }

        void Copy(FRHIGPUTextureReadback& From, TArray64<uint8>& To) const
        {
            const int64 Bytes = GPixelFormats[Result->Format].BlockBytes, Row = Result->Size.X * Bytes;
            int32 Pitch = 0;
            const uint8* Raw = static_cast<const uint8*>(From.Lock(Pitch));
            if (!Raw) return;
            To.SetNumUninitialized(Row * Result->Size.Y);
            for (int32 Y = 0; Y < Result->Size.Y; ++Y) FMemory::Memcpy(To.GetData() + Y * Row, Raw + Y * Pitch * Bytes, Row);
            From.Unlock();
        }
    };
#endif

    FWarnLookView::FWarnLookView(const FAutoRegister& Register, UWorld* World)
        : FWorldSceneViewExtension(Register, World)
    {
    }

    void FWarnLookView::Queue(TSharedPtr<FFrame, ESPMode::ThreadSafe> New)
    {
        const auto Owner = StaticCastSharedRef<FWarnLookView>(AsShared());
        ENQUEUE_RENDER_COMMAND(FrontRoomsWarnLookFrame)([Owner, New = MoveTemp(New)](FRHICommandListImmediate&) mutable
        {
            Owner->RenderFrame = MoveTemp(New);
        });
    }

    bool FWarnLookView::Publish(FWarnLook New)
    {
        check(IsInGameThread());
        const UWorld* Place = GetWorld();
        const auto* ShaderMap = Place && Place->GetFeatureLevel() >= ERHIFeatureLevel::SM6 ? GetGlobalShaderMap(Place->GetFeatureLevel()) : nullptr;
        const bool bSquares = New.Squares.Num() == FWarnLook::Side * FWarnLook::Side;
        if (!ShaderMap || !ShaderMap->HasShader(&FWarnDecodePS::GetStaticType(), 0) || !ShaderMap->HasShader(&FWarnSquaresPS::GetStaticType(), 0) ||
            !ShaderMap->HasShader(&FWarnScreenPS::GetStaticType(), 0) || !New.BedN || !New.BedM || (!bSquares && !New.Squares.IsEmpty()))
        {
            Clear();
            return false;
        }

        auto Frame = MakeShared<FFrame, ESPMode::ThreadSafe>();
        Frame->BedN = Reference(New.BedN);
        Frame->BedM = Reference(New.BedM);
        Frame->Print = Reference(New.Print);
        Frame->Cue = Reference(New.Cue);
#if !UE_BUILD_SHIPPING
        Frame->Instead = Reference(New.Instead);
#endif
        for (const FWarnSquare& Square : New.Squares)
        {
            // A square turns below the reach + 4; until then nothing of it can be seen.
            if (Square.Number >= New.Tuning.Reach + 3.99f || Square.Cell.X == MIN_int32) continue;
            const double Ceiling = (Square.LampCeiling >> 16) / 65535. * 8.;
            const FVector Middle((New.MapCorner.Z + (Square.Cell.Y + .5) * 3.) * 100., (New.MapCorner.X + (Square.Cell.X + .5) * 3.) * 100.,
                (New.MapCorner.Y + .5 * Ceiling) * 100.);
            Frame->Boxes.Add(FBox::BuildAABB(Middle, FVector(300., 300., (Ceiling + .4) * 50.)));
        }
        Frame->Look = MoveTemp(New);
        Frame->bValid = true;
        bEnabled = Frame->Look.bWarm || Frame->Look.HasScreen() || !Frame->Boxes.IsEmpty();
        Queue(bEnabled ? Frame : TSharedPtr<FFrame, ESPMode::ThreadSafe>());
        return true;
    }

    void FWarnLookView::Clear()
    {
        check(IsInGameThread());
        if (!bEnabled) return;
        bEnabled = false;
        Queue({});
    }

    bool FWarnLookView::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
    {
        return bEnabled && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
    }

    bool FWarnLookView::SquaresInView(const FSceneView& View) const
    {
        const FConvexVolume& Frustum = View.GetCullingFrustum();
        return RenderFrame->Boxes.ContainsByPredicate([&](const FBox& Box) { return Frustum.IntersectBox(Box.GetCenter(), Box.GetExtent()); });
    }

    void FWarnLookView::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
        FPostProcessingPassDelegateArray& Callbacks, bool bIsPassEnabled)
    {
        // The last slot before the phone's layer and the frozen picture, behind the smoothing of edges: the look's pixels stay sharp.
        EPostProcessingPass Selected = EPostProcessingPass::Tonemap;
        if (View.AntiAliasingMethod == AAM_FXAA) Selected = EPostProcessingPass::FXAA;
        if (View.AntiAliasingMethod == AAM_SMAA) Selected = EPostProcessingPass::SMAA;
        if (!bIsPassEnabled || Pass != Selected || !RenderFrame || !RenderFrame->bValid || !View.Family || !View.Family->bIsMainViewFamily ||
            View.Family->Views.Num() != 1 || View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection ||
            IStereoRendering::IsStereoEyeView(View) || !View.IsPerspectiveProjection() ||
            !IsFeatureLevelSupported(View.GetShaderPlatform(), ERHIFeatureLevel::SM6)) return;
        if (!RenderFrame->Look.bWarm && !RenderFrame->Look.HasScreen() && !SquaresInView(View)) return;
        float PaperWhite;
        if (TransferOf(*View.Family, PaperWhite) == ETransfer::Unsupported)
        {
            static bool bTold = false;
            if (!bTold) UE_LOG(LogTemp, Warning, TEXT("FrontRooms warn look: this display encoding is not known, the look is not drawn."));
            bTold = true;
            return;
        }
        Callbacks.Add(FPostProcessingPassDelegate::CreateRaw(this, &FWarnLookView::Render));
    }

    FScreenPassTexture FWarnLookView::Render(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
    {
        const FScreenPassTexture In = FScreenPassTexture::CopyFromSlice(GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
        const FSceneTextureUniformParameters* Scene = Inputs.SceneTextures.SceneTextures ? Inputs.SceneTextures.SceneTextures->GetContents() : nullptr;
        const auto Bed = [](const FTextureReferenceRHIRef& Reference) -> FRHITexture*
        {
            return Reference ? Reference->GetReferencedTexture() : nullptr;
        };
        FRHITexture* BedN = RenderFrame ? Bed(RenderFrame->BedN) : nullptr;
        FRHITexture* BedM = RenderFrame ? Bed(RenderFrame->BedM) : nullptr;
        float PaperWhite;
        const ETransfer Transfer = TransferOf(*View.Family, PaperWhite);
        if (!In.IsValid() || !Scene || !Scene->SceneDepthTexture || !BedN || !BedM || Transfer == ETransfer::Unsupported)
            return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);

        const FWarnLook& Look = RenderFrame->Look;
        const FWarnTuning& Tuning = Look.Tuning;
        const bool bSquares = Look.bWarm || (!Look.Squares.IsEmpty() && SquaresInView(View));
        // The map of the squares' states is looked at without the screen in front of it.
        const bool bScreen = Look.bWarm || (Look.HasScreen() && Look.Debug != 1);
        if (!bSquares && !bScreen) return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);

        FScreenPassRenderTarget Out = Inputs.OverrideOutput;
        if (!Out.IsValid())
            Out = FScreenPassRenderTarget::CreateFromInput(GraphBuilder, In, View.GetOverwriteLoadAction(), TEXT("FrontRooms.Warn.Picture"));
        const FIntPoint Size = In.ViewRect.Size();
        const auto* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
        const auto LinearTarget = [&](const TCHAR* Name)
        {
            return GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(Size, PF_FloatRGBA, FClearValueBinding::None,
                TexCreate_RenderTargetable | TexCreate_ShaderResource), Name);
        };

        const bool bHdr = Transfer != ETransfer::Srgb;
        // The steps from a lamp's light to its grille are shares of white: on a brighter white they would be larger in candela.
        const float Share = bHdr ? FMath::Min(1.f, 200.f / PaperWhite) : 1.f;
        FWarnPictureParameters Common;
        Common.Encoded = In.Texture;
        Common.Picture = In.Texture;
        Common.PictureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
        Common.EncodedMin = In.ViewRect.Min;
        Common.OutputMin = FIntPoint::ZeroValue;
        Common.PictureSize = FVector2f(Size);
        Common.InputTransfer = static_cast<uint32>(Tagged(Transfer, *In.Texture, false));
        Common.OutputTransfer = static_cast<uint32>(Tagged(Transfer, *Out.Texture, true));
        Common.PaperWhite = PaperWhite;
        Common.DitherStep = StepOf(Out.Texture->Desc.Format);
        Common.DitherSeed = View.Family->FrameNumber % 1024u;
        Common.Between = 0;
        Common.OverWhite = bHdr;
        Common.Warm = Look.bWarm;
        Common.Debug = Look.Debug;
        Common.SlotBedN = BedN;
        Common.SlotBedM = BedM;
        Common.SlotBedSampler = TStaticSamplerState<SF_Trilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
        Common.Clock = Look.Clock;
        if (FRHITexture* Instead = Bed(RenderFrame->Instead); Instead && Instead->GetSizeXY() == Size && !bHdr)
        {
            const FRDGTextureRef Other = RegisterExternalTexture(GraphBuilder, Instead, TEXT("FrontRooms.Warn.Instead"));
            Common.Encoded = Other;
            Common.Picture = Other;
            Common.EncodedMin = FIntPoint::ZeroValue;
            Common.InputTransfer = static_cast<uint32>(Tagged(Transfer, *Other, false));
        }

        const auto Decode = [&]()
        {
            FRDGTextureRef Linear = LinearTarget(TEXT("FrontRooms.Warn.Decoded"));
            auto* Pass = GraphBuilder.AllocParameters<FWarnDecodePS::FParameters>();
            Pass->Common = Common;
            Pass->RenderTargets[0] = FRenderTargetBinding(Linear, ERenderTargetLoadAction::ENoAction);
            FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("Decode"), TShaderMapRef<FWarnDecodePS>(ShaderMap), Pass,
                FIntRect(FIntPoint::ZeroValue, Size));
            Common.Picture = Linear;
        };

        const FVector Eye = View.ViewMatrices.GetViewOrigin() * .01;
        if (bSquares)
        {
            RDG_EVENT_SCOPE_STAT(GraphBuilder, FrontRoomsWarnSquares, "FrontRooms Warn Squares");
            Decode();
            const FMatrix Projection = View.ViewMatrices.ComputeProjectionNoAAMatrix();
            const FIntRect DepthRect = UE::FXRenderingUtils::GetRawViewRectUnsafe(View);
            const bool bMasks = Scene->CustomDepthTexture && Scene->CustomStencilTexture &&
                Scene->CustomDepthTexture->Desc.Extent == Scene->SceneDepthTexture->Desc.Extent;
            FRHITexture* Print = Bed(RenderFrame->Print);
            FRHITexture* Cue = Bed(RenderFrame->Cue);

            auto* Pass = GraphBuilder.AllocParameters<FWarnSquaresPS::FParameters>();
            Pass->View = View.ViewUniformBuffer;
            Pass->Common = Common;
            Pass->Common.Between = bScreen;
            Pass->Common.OutputMin = bScreen ? FIntPoint::ZeroValue : Out.ViewRect.Min;
            static const FWarnSquare Real;
            const bool bTable = !Look.Squares.IsEmpty();
            Pass->Squares = GraphBuilder.CreateSRV(FRDGBufferSRVDesc(CreateStructuredBuffer(GraphBuilder, TEXT("FrontRooms.Warn.Squares"),
                sizeof(FWarnSquare), bTable ? Look.Squares.Num() : 1, bTable ? Look.Squares.GetData() : &Real,
                bTable ? Look.Squares.NumBytes() : sizeof(FWarnSquare))));
            Pass->DeviceDepth = Scene->SceneDepthTexture;
            Pass->CustomDepth = Scene->CustomDepthTexture;
            Pass->CustomStencil = Scene->CustomStencilTexture;
            Pass->DepthMin = DepthRect.Min;
            Pass->DepthSize = DepthRect.Size();
            Pass->Jitter = FVector2f(View.ViewMatrices.GetTemporalAAJitter());
            Pass->Eye = East(Eye);
            Pass->Fwd = East(View.GetViewDirection());
            Pass->Right = East(View.GetViewRight() / Projection.M[0][0]);
            Pass->Up = East(View.GetViewUp() / Projection.M[1][1]);
            Pass->MapCorner3 = Look.MapCorner;
            Pass->MiddleSquare = Look.MiddleSquare;
            Pass->HandOn = bMasks;
            Pass->BodyOn = bMasks && Look.PursuerLoss > 0.f;
            Pass->BodyLoss = Look.PursuerLoss;
            Pass->PursuerLight = Look.PursuerLight;
            Pass->Reach = Tuning.Reach;
            Pass->StripHalf = .5f * Tuning.StripWidth;
            Pass->LinesGap = Tuning.LinesGap;
            Pass->Glow = Tuning.Glow;
            Pass->Wander = Tuning.Wander;
            Pass->TurnWander = Tuning.TurnWander;
            Pass->CoastSize = FMath::Max(.05f, Tuning.CoastSize);
            Pass->OwnEdge = FMath::Clamp(-1.f + 2.f * Tuning.OwnShare, -1.f, 1.f);
            Pass->ColourEdge = FMath::Clamp(-1.f + 2.f * (Tuning.OwnShare + Tuning.ColourShare), Pass->OwnEdge, 1.f);
            Pass->Redraw = Tuning.Redraw;
            Pass->PixelSize = FMath::Clamp(Tuning.PixelSize, 5.f, 300.f) * .001f;
            Pass->PrintContrast = Tuning.PrintContrast;
            Pass->BwContrast = Tuning.BwContrast;
            Pass->Grille = Tuning.Grille * Share;
            Pass->Relief = Look.bLite ? 0.f : Tuning.Relief;
            Pass->Shine = Tuning.Shine;
            Pass->Breath = Tuning.Breath;
            Pass->ArrowWhite = Tuning.ArrowWhite;
            Pass->PrintPower = FMath::Loge(FMath::Clamp(Tuning.PrintWhite, .01f, .9f)) / FMath::Loge(.4690416f);
            Pass->SnowSize = FMath::Max(1.f, Tuning.SnowSize);
            Pass->SnowRate = FMath::Clamp(Tuning.SnowRate, 1.f, 60.f);
            Pass->Snow = Tuning.Snow;
            Pass->SnowCap = .02f * Share;
            Pass->Lines = Tuning.Lines;
            Pass->BedAxis = Look.BedAxis;
            Pass->BedTurn = Look.BedTurn;
            Pass->BwBlack = Tuning.BwBlack;
            Pass->BwWhite = Tuning.BwWhite;
            Pass->BwPower = 1.f / FMath::Max(.1f, Tuning.BwMid);
            Pass->BwTuned = FMath::Abs(Tuning.BwBlack) + FMath::Abs(Tuning.BwWhite - 1.f) + FMath::Abs(Tuning.BwMid - 1.f) > 1e-4f;
            Pass->SnowOn = !Look.bReduceFlashing;
            Pass->Lite = Look.bLite;
            Pass->PrintFrames = Print ? Print : GBlackArrayTexture->TextureRHI.GetReference();
            Pass->CueFrames = Cue ? Cue : GBlackArrayTexture->TextureRHI.GetReference();
            Pass->PrintSampler = TStaticSamplerState<SF_AnisotropicLinear, AM_Wrap, AM_Wrap, AM_Clamp, 0, 16>::GetRHI();
            Pass->PrintST = Look.PrintST;
            Pass->PrintOn = Print != nullptr;
            Pass->CueOn = Print && Cue;
            FRDGTextureRef Between = bScreen ? LinearTarget(TEXT("FrontRooms.Warn.Between")) : nullptr;
            Pass->RenderTargets[0] = Between ? FRenderTargetBinding(Between, ERenderTargetLoadAction::ENoAction) : Out.GetRenderTargetBinding();
            FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("Squares %dx%d", Size.X, Size.Y),
                TShaderMapRef<FWarnSquaresPS>(ShaderMap), Pass, Between ? FIntRect(FIntPoint::ZeroValue, Size) : Out.ViewRect);
            if (Between) Common.Picture = Between;
        }
        if (bScreen)
        {
            RDG_EVENT_SCOPE_STAT(GraphBuilder, FrontRoomsWarnScreen, "FrontRooms Warn Screen");
            if (!bSquares) Decode();
            const FWarnAge Age = FWarnAge::Make(Tuning, Look.bReduceFlashing);
            auto* Pass = GraphBuilder.AllocParameters<FWarnScreenPS::FParameters>();
            Pass->Common = Common;
            Pass->Common.OutputMin = Out.ViewRect.Min;
            Pass->Age = Look.Age > 0.f ? Look.Age : -1.f;
            Pass->AgeTotal = Age.Total();
            Pass->AgeClimb = Age.Climb;
            Pass->AgeLife = Age.Life;
            Pass->AgeWander = Age.Wander;
            Pass->AgePixel = Age.Pixel;
            Pass->AgeStrength = Age.Strength;
            Pass->AgeColour = Age.Colour;
            Pass->AgeRelief = Age.Relief;
            Pass->AgeDead = Age.Dead;
            Pass->AgeRest = Age.Rest;
            Pass->AgeKeep = Age.Keep;
            Pass->AgeGrille = Age.Grille * Share;
            Pass->AgeLine = Age.Line;
            Pass->AgeOne = Age.One;
            Pass->AgeBw = Age.Bw;
            for (int32 Index = 0; Index < 4; ++Index)
            {
                // The glass turns toward a lamp behind the player as toward one before him.
                const FVector4f Lamp = Look.Lamps[Index];
                Pass->AgeLamps[Index] = FVector4f::Zero();
                if (Lamp.W <= 0.f) continue;
                const FVector To = FVector(Lamp.Z, Lamp.X, Lamp.Y) - Eye;
                FVector Way(To | View.GetViewRight(), To | View.GetViewUp(), To | View.GetViewDirection());
                Way.Z = .30 * Way.Size() + .20 * FMath::Abs(Way.Z);
                Pass->AgeLamps[Index] = FVector4f(FVector3f(Way.GetSafeNormal()), Lamp.W);
            }
            Pass->TubeNoise = Tuning.TubeNoise;
            Pass->Bend = Look.Bend;
            Pass->Tube = Look.Tube;
            Pass->PaneCorner = Tuning.PaneCorner;
            Pass->PaneBow = Tuning.PaneBow;
            Pass->PaneMargin = Tuning.PaneMargin;
            Pass->PaneVig = Tuning.PaneVig;
            Pass->PaneGlass = Tuning.PaneGlass;
            Pass->PaneRim = Tuning.PaneRim;
            Pass->PaneMirror = Tuning.PaneMirror;
            Pass->PaneShadow = Tuning.PaneShadow;
            Pass->RenderTargets[0] = Out.GetRenderTargetBinding();
            FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("Screen %dx%d", Size.X, Size.Y),
                TShaderMapRef<FWarnScreenPS>(ShaderMap), Pass, Out.ViewRect);
        }
        ++Drawn;
        if (Look.bWarm) ++Warmed;
#if WITH_DEV_AUTOMATION_TESTS
        if (Wanted && !Reading && In.Texture->Desc.Format == Out.Texture->Desc.Format)
        {
            Reading = MakeShared<FReadback, ESPMode::ThreadSafe>(Wanted.ToSharedRef());
            Wanted.Reset();
            Reading->Result->Size = Size;
            Reading->Result->Format = In.Texture->Desc.Format;
            const auto Rect = [](const FIntRect& View) { return FResolveRect(View.Min.X, View.Min.Y, View.Max.X, View.Max.Y); };
            AddEnqueueCopyPass(GraphBuilder, &Reading->Before, In.Texture, Rect(In.ViewRect));
            AddEnqueueCopyPass(GraphBuilder, &Reading->After, Out.Texture, Rect(Out.ViewRect));
        }
#endif
        return Out;
    }

#if WITH_DEV_AUTOMATION_TESTS
    FLinearColor FWarnLookView::FPixels::Value(const TArray64<uint8>& Picture, FIntPoint Pixel) const
    {
        const int64 At = (int64(Pixel.Y) * Size.X + Pixel.X) * GPixelFormats[Format].BlockBytes;
        if (!Picture.IsValidIndex(At + GPixelFormats[Format].BlockBytes - 1)) return FLinearColor(-1.f, -1.f, -1.f, -1.f);
        const uint8* Raw = Picture.GetData() + At;
        if (Format == PF_FloatRGBA) return reinterpret_cast<const FFloat16Color*>(Raw)->GetFloats();
        if (Format == PF_B8G8R8A8) return FLinearColor(Raw[2] / 255.f, Raw[1] / 255.f, Raw[0] / 255.f, Raw[3] / 255.f);
        if (Format == PF_R8G8B8A8) return FLinearColor(Raw[0] / 255.f, Raw[1] / 255.f, Raw[2] / 255.f, Raw[3] / 255.f);
        const uint32 Bits = *reinterpret_cast<const uint32*>(Raw);
        return FLinearColor((Bits & 1023) / 1023.f, ((Bits >> 10) & 1023) / 1023.f, ((Bits >> 20) & 1023) / 1023.f, (Bits >> 30) / 3.f);
    }

    bool FWarnLookView::FPixels::IsSame(FIntPoint Pixel) const
    {
        const int64 Bytes = GPixelFormats[Format].BlockBytes, At = (int64(Pixel.Y) * Size.X + Pixel.X) * Bytes;
        return Before.IsValidIndex(At + Bytes - 1) && After.IsValidIndex(At + Bytes - 1) &&
            FMemory::Memcmp(Before.GetData() + At, After.GetData() + At, Bytes) == 0;
    }

    TSharedRef<FWarnLookView::FPixels, ESPMode::ThreadSafe> FWarnLookView::RequestPixels()
    {
        check(IsInGameThread());
        auto Request = MakeShared<FPixels, ESPMode::ThreadSafe>();
        const auto Owner = StaticCastSharedRef<FWarnLookView>(AsShared());
        ENQUEUE_RENDER_COMMAND(RequestFrontRoomsWarnPixels)([Owner, Request](FRHICommandListImmediate&) { Owner->Wanted = Request; });
        return Request;
    }

    void FWarnLookView::PollPixels()
    {
        const auto Owner = StaticCastSharedRef<FWarnLookView>(AsShared());
        ENQUEUE_RENDER_COMMAND(PollFrontRoomsWarnPixels)([Owner](FRHICommandListImmediate&)
        {
            if (Owner->Reading && Owner->Reading->Complete()) Owner->Reading.Reset();
        });
    }
#endif
}
