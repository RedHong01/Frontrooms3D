#include "FrontRoomsRunGritDraw.h"
#include "FrontRoomsAirPipelines.h"

#include "GlobalShader.h"
#include "MeshPassProcessor.h"
#include "PipelineStateCache.h"
#include "RendererInterface.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIStaticStates.h"
#include "SceneRendering.h"
#include "ShaderParameterStruct.h"

namespace
{
    class FFrontRoomsRunGritVS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FFrontRoomsRunGritVS);
        SHADER_USE_PARAMETER_STRUCT(FFrontRoomsRunGritVS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsPCPlatform(Parameters.Platform) && IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER(FMatrix44f, SourceMetresToClip)
            SHADER_PARAMETER(FVector3f, SourceEyeMetres)
            SHADER_PARAMETER(FVector2f, HalfViewSize)
            SHADER_PARAMETER(float, ProjectionY)
            SHADER_PARAMETER(FVector2f, FogDepthProjection)
            SHADER_PARAMETER(float, Clock)
            SHADER_PARAMETER(float, FloorMetres)
            SHADER_PARAMETER(uint32, NumLights)
            SHADER_PARAMETER_ARRAY(FVector4f, AmbientPolynomial, [9])
            SHADER_PARAMETER_ARRAY(FVector4f, LightPosition, [FrontRoomsRunGrit::MaxSceneLights])
            SHADER_PARAMETER_ARRAY(FVector4f, LightDirection, [FrontRoomsRunGrit::MaxSceneLights])
            SHADER_PARAMETER_ARRAY(FVector4f, LightColor, [FrontRoomsRunGrit::MaxSceneLights])
            SHADER_PARAMETER(float, SourceFarMetres)
            SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FRunGritGrain>, Ring)
        END_SHADER_PARAMETER_STRUCT()
    };

    class FFrontRoomsRunGritPS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FFrontRoomsRunGritPS);
        SHADER_USE_PARAMETER_STRUCT(FFrontRoomsRunGritPS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsPCPlatform(Parameters.Platform) && IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
            SHADER_PARAMETER_TEXTURE(Texture2D, GrainAtlas)
            SHADER_PARAMETER_SAMPLER(SamplerState, GrainSampler)
            SHADER_PARAMETER(FVector3f, FogLinearColor)
            SHADER_PARAMETER(FVector2f, FogParameters)
            SHADER_PARAMETER(uint32, FogMode)
        END_SHADER_PARAMETER_STRUCT()
    };

    IMPLEMENT_GLOBAL_SHADER(FFrontRoomsRunGritVS, "/FrontRoomsAir/FrontRoomsRunGrit.usf", "RunGritVS", SF_Vertex);
    IMPLEMENT_GLOBAL_SHADER(FFrontRoomsRunGritPS, "/FrontRoomsAir/FrontRoomsRunGrit.usf", "RunGritPS", SF_Pixel);

    BEGIN_SHADER_PARAMETER_STRUCT(FPassParameters, )
        SHADER_PARAMETER_STRUCT_INCLUDE(FFrontRoomsRunGritVS::FParameters, VS)
        SHADER_PARAMETER_STRUCT_INCLUDE(FFrontRoomsRunGritPS::FParameters, PS)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()

    void SetUpGrit(FGraphicsPipelineStateInitializer& Pipeline, const TShaderMapRef<FFrontRoomsRunGritVS>& Vertex,
        const TShaderMapRef<FFrontRoomsRunGritPS>& Pixel)
    {
        Pipeline.BlendState = TStaticBlendState<CW_RGB,BO_Add,BF_SourceAlpha,BF_InverseSourceAlpha>::GetRHI();
        Pipeline.RasterizerState = TStaticRasterizerState<FM_Solid,CM_None>::GetRHI();
        Pipeline.DepthStencilState = TStaticDepthStencilState<false,CF_DepthNearOrEqual>::GetRHI();
        Pipeline.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
        Pipeline.BoundShaderState.VertexShaderRHI = Vertex.GetVertexShader();
        Pipeline.BoundShaderState.PixelShaderRHI = Pixel.GetPixelShader();
        Pipeline.PrimitiveType = PT_TriangleList;
    }
}

void FrontRoomsAirRenderer::ListRunGritPipelines(FPipelineList& List)
{
    const auto* GlobalShaders = GetGlobalShaderMap(List.Textures.ShaderPlatform);
    if (!GlobalShaders || !GlobalShaders->HasShader(&FFrontRoomsRunGritVS::GetStaticType(), 0) ||
        !GlobalShaders->HasShader(&FFrontRoomsRunGritPS::GetStaticType(), 0)) return;
    FGraphicsPipelineStateInitializer Pipeline;
    SetUpGrit(Pipeline, TShaderMapRef<FFrontRoomsRunGritVS>(GlobalShaders), TShaderMapRef<FFrontRoomsRunGritPS>(GlobalShaders));
    FGraphicsPipelineRenderTargetsInfo Targets;
    Targets.NumSamples = 1;
    AddRenderTargetInfo(List.Textures.ColorFormat, List.Textures.ColorCreateFlags, Targets);
    SetupDepthStencilInfo(PF_DepthStencil, List.Textures.DepthCreateFlags, ERenderTargetLoadAction::ELoad,
        ERenderTargetLoadAction::ELoad, FExclusiveDepthStencil::DepthRead_StencilRead, Targets);
    List.Add(Pipeline, Targets);
}

void FrontRoomsRunGrit::FRing::QueueWrite(int32 Destination, TConstArrayView<FGrain> Grains)
{
    check(IsInRenderingThread());
    if (Grains.IsEmpty()) return;
    if (!ensure(Destination >= 0 && Destination < Capacity && Grains.Num() <= Capacity-Destination)) return;
    FWrite& Write = Pending.AddDefaulted_GetRef();
    Write.Destination = Destination;
    Write.Grains.Append(Grains);
}

void FrontRoomsRunGrit::FRing::Render(FPostOpaqueRenderParameters& Stage, const FDraw& Draw)
{
    check(IsInRenderingThread());
    if (!Stage.GraphBuilder || !Stage.View || !Stage.ColorTexture || !Stage.DepthTexture ||
        !Draw.Atlas.IsValid() || Stage.ViewportRect.IsEmpty() || Stage.ColorTexture->Desc.NumSamples != 1 ||
        Stage.DepthTexture->Desc.NumSamples != 1 || !Stage.View->IsPerspectiveProjection() ||
        Stage.View->GetFeatureLevel() < ERHIFeatureLevel::SM6) return;

    const auto* GlobalShaders = GetGlobalShaderMap(Stage.View->GetFeatureLevel());
    if (!GlobalShaders || !GlobalShaders->HasShader(&FFrontRoomsRunGritVS::GetStaticType(), 0) ||
        !GlobalShaders->HasShader(&FFrontRoomsRunGritPS::GetStaticType(), 0)) return;

    if (EnumHasAnyFlags(Draw.Atlas->GetDesc().Flags,TexCreate_SRGB)) return;

    const int32 Count = FMath::Clamp(Draw.Count,0,Capacity);
    if (!Count && Pending.IsEmpty()) return;
    FRDGBuilder& Graph = *Stage.GraphBuilder;
    FRDGBufferRef Ring;
    if (Buffer.IsValid())
    {
        Ring = Graph.RegisterExternalBuffer(Buffer);
    }
    else
    {
        if (Pending.IsEmpty()) return;
        Ring = Graph.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FGrain),Capacity), TEXT("FrontRooms Run Grit Ring"));
        Buffer = Graph.ConvertToExternalBuffer(Ring);
    }

    for (const FWrite& Write : Pending)
    {
        const uint64 Bytes = Write.Grains.Num() * sizeof(FGrain);
        FRDGBufferRef Upload = CreateStructuredBuffer(Graph,TEXT("FrontRooms Run Grit Course"),sizeof(FGrain),
            Write.Grains.Num(),Write.Grains.GetData(),Bytes);
        AddCopyBufferPass(Graph,Ring,Write.Destination*sizeof(FGrain),Upload,0,Bytes);
    }
    Pending.Reset();
    if (!Count) return;

    const FSceneView& View = *Stage.View;
    const FIntRect Rect = Stage.ViewportRect;
    const TShaderMapRef<FFrontRoomsRunGritVS> Vertex(GlobalShaders);
    const TShaderMapRef<FFrontRoomsRunGritPS> Pixel(GlobalShaders);
    auto* Pass = Graph.AllocParameters<FPassParameters>();
    auto& VS = Pass->VS;
    auto& PS = Pass->PS;
    const FVector EyeWorld = View.ViewMatrices.GetViewOrigin();
    const FVector SourceEye = (EyeWorld-Draw.SourceOriginWorldCm)*.01;
    const FVector TranslatedEye = EyeWorld+View.ViewMatrices.GetPreViewTranslation();
    const FMatrix SourceMap(
        FPlane(Draw.SourceRightWorld*100.,0.),
        FPlane(Draw.SourceUpWorld*100.,0.),
        FPlane(Draw.SourceForwardWorld*100.,0.),
        FPlane(TranslatedEye,1.));
    VS.SourceMetresToClip = FMatrix44f(SourceMap*View.ViewMatrices.GetTranslatedWorldToClip());
    VS.SourceEyeMetres = FVector3f(SourceEye | Draw.SourceRightWorld,SourceEye | Draw.SourceUpWorld,SourceEye | Draw.SourceForwardWorld);
    VS.HalfViewSize = FVector2f(static_cast<float>(Rect.Width()),static_cast<float>(Rect.Height()))*.5f;
    VS.ProjectionY = static_cast<float>(FMath::Abs(View.ViewMatrices.GetViewToClip().M[1][1]));
    VS.FogDepthProjection = Draw.FogDepthProjection;
    VS.Clock = Draw.Clock;
    VS.FloorMetres = Draw.FloorMetres;
    VS.SourceFarMetres = Draw.SourceFarMetres;
    VS.Ring = Graph.CreateSRV(FRDGBufferSRVDesc(Ring));
    for (int32 Index=0; Index<9; ++Index)
    {
        const FVector3f C = Draw.AmbientPolynomial.IsValidIndex(Index) ? Draw.AmbientPolynomial[Index] : FVector3f::ZeroVector;
        VS.AmbientPolynomial[Index] = FVector4f(C,0);
    }
    const int32 NumLights = FMath::Min(Draw.AdditionalLights.Num(),MaxSceneLights);
    VS.NumLights = NumLights;
    for (int32 Index=0; Index<MaxSceneLights; ++Index)
    {
        if (Index < NumLights)
        {
            const FSphereLight& L = Draw.AdditionalLights[Index];
            VS.LightPosition[Index] = FVector4f(L.PositionMetres,L.InverseRangeSquared);
            VS.LightDirection[Index] = FVector4f(L.Forward,L.ConeScale);
            VS.LightColor[Index] = FVector4f(L.LinearColor,L.ConeOffset);
        }
        else
        {
            VS.LightPosition[Index] = FVector4f(0,0,0,0);
            VS.LightDirection[Index] = FVector4f(0,0,0,0);
            VS.LightColor[Index] = FVector4f(0,0,0,0);
        }
    }

    PS.View = View.ViewUniformBuffer;
    PS.GrainAtlas = Draw.Atlas;
    PS.GrainSampler = TStaticSamplerState<SF_Bilinear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
    PS.FogParameters = Draw.FogParameters;
    PS.FogLinearColor = Draw.FogLinearColor;
    PS.FogMode = Draw.FogMode;
    Pass->RenderTargets[0] = FRenderTargetBinding(Stage.ColorTexture,ERenderTargetLoadAction::ELoad);
    const bool bHasStencil = Stage.DepthTexture->Desc.Format == PF_DepthStencil;
    Pass->RenderTargets.DepthStencil = FDepthStencilBinding(Stage.DepthTexture,
        ERenderTargetLoadAction::ELoad,bHasStencil ? ERenderTargetLoadAction::ELoad : ERenderTargetLoadAction::ENoAction,
        bHasStencil ? FExclusiveDepthStencil::DepthRead_StencilRead : FExclusiveDepthStencil::DepthRead_StencilNop);
    Graph.AddPass(RDG_EVENT_NAME("FrontRooms Run Grit (%d)",Count),Pass,ERDGPassFlags::Raster,
        [Pass,Vertex,Pixel,Rect,Count](FRHICommandList& Commands)
        {
            FGraphicsPipelineStateInitializer Pipeline;
            Commands.ApplyCachedRenderTargets(Pipeline);
            SetUpGrit(Pipeline,Vertex,Pixel);
            SetGraphicsPipelineState(Commands,Pipeline,0);
            Commands.SetViewport(Rect.Min.X,Rect.Min.Y,0.f,Rect.Max.X,Rect.Max.Y,1.f);
            SetShaderParameters(Commands,Vertex,Vertex.GetVertexShader(),Pass->VS);
            SetShaderParameters(Commands,Pixel,Pixel.GetPixelShader(),Pass->PS);
            Commands.DrawPrimitive(0,Count*2,1);
        });
}
