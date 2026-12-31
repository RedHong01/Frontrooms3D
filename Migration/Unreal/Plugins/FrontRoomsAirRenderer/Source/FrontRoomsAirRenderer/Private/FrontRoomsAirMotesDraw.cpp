#include "FrontRoomsAirMotesDraw.h"
#include "FrontRoomsAirPipelines.h"

#include "GlobalShader.h"
#include "MeshPassProcessor.h"
#include "PipelineStateCache.h"
#include "RenderGraphBuilder.h"
#include "RHIStaticStates.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "ShaderParameterStruct.h"

namespace
{
    class FFrontRoomsAirMotesVS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FFrontRoomsAirMotesVS);
        SHADER_USE_PARAMETER_STRUCT(FFrontRoomsAirMotesVS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER(FVector3f, EyeMetres)
            SHADER_PARAMETER(float, AirFloorMetres)
            SHADER_PARAMETER(float, TimeSeconds)
            SHADER_PARAMETER(float, ViewHeightPx)
            SHADER_PARAMETER(float, TanHalfVerticalFov)
            SHADER_PARAMETER(FVector4f, LampGrid)
            SHADER_PARAMETER(FMatrix44f, CameraRelativeMapToClip)
            SHADER_PARAMETER(FVector3f, CameraRightMap)
            SHADER_PARAMETER(FVector3f, CameraUpMap)
            SHADER_PARAMETER(FVector3f, CameraForwardMap)
            SHADER_PARAMETER(uint32, GlintsEnabled)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, LampTable)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, WallRows)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CellTable)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, TitleGate)
            SHADER_PARAMETER(uint32, TitleGateOn)
        END_SHADER_PARAMETER_STRUCT()
    };

    class FFrontRoomsAirMotesPS : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FFrontRoomsAirMotesPS);
        SHADER_USE_PARAMETER_STRUCT(FFrontRoomsAirMotesPS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
        {
            return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DeviceDepth)
            SHADER_PARAMETER_STRUCT_INCLUDE(FFrontRoomsAirMotesVS::FParameters, VS)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    IMPLEMENT_GLOBAL_SHADER(FFrontRoomsAirMotesVS, "/FrontRoomsAir/FrontRoomsAirMotes.usf", "MotesVS", SF_Vertex);
    IMPLEMENT_GLOBAL_SHADER(FFrontRoomsAirMotesPS, "/FrontRoomsAir/FrontRoomsAirMotes.usf", "MotesPS", SF_Pixel);

    void SetUpMotes(FGraphicsPipelineStateInitializer& Pipeline, const TShaderMapRef<FFrontRoomsAirMotesVS>& Vertex,
        const TShaderMapRef<FFrontRoomsAirMotesPS>& Pixel)
    {
        Pipeline.BlendState = TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI();
        Pipeline.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
        Pipeline.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
        Pipeline.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
        Pipeline.BoundShaderState.VertexShaderRHI = Vertex.GetVertexShader();
        Pipeline.BoundShaderState.PixelShaderRHI = Pixel.GetPixelShader();
        Pipeline.PrimitiveType = PT_TriangleList;
    }
}

void FrontRoomsAirRenderer::ListMotePipelines(FPipelineList& List)
{
    const auto* GlobalShaders = GetGlobalShaderMap(List.Textures.ShaderPlatform);
    if (!GlobalShaders || !GlobalShaders->HasShader(&FFrontRoomsAirMotesVS::GetStaticType(), 0) ||
        !GlobalShaders->HasShader(&FFrontRoomsAirMotesPS::GetStaticType(), 0)) return;
    FGraphicsPipelineStateInitializer Pipeline;
    SetUpMotes(Pipeline, TShaderMapRef<FFrontRoomsAirMotesVS>(GlobalShaders), TShaderMapRef<FFrontRoomsAirMotesPS>(GlobalShaders));
    FGraphicsPipelineRenderTargetsInfo Targets;
    Targets.NumSamples = 1;
    AddRenderTargetInfo(List.Textures.ColorFormat, TexCreate_RenderTargetable | TexCreate_ShaderResource, Targets);
    List.Add(Pipeline, Targets);
}

void FrontRoomsAirRenderer::AddWorldMotes(FRDGBuilder& GraphBuilder, const FSceneView& View, const FMoteDraw& Draw)
{
    const int32 Count = FMath::Clamp(Draw.Count, 0, 20000);
    if (Count == 0 || !Draw.Color.IsValid() || !Draw.SceneDepth || !Draw.LampTable ||
        !Draw.WallRows || !Draw.CellTable || !View.IsPerspectiveProjection()) return;

    const auto* GlobalShaders = GetGlobalShaderMap(View.GetFeatureLevel());
    if (!GlobalShaders || !GlobalShaders->HasShader(&FFrontRoomsAirMotesVS::GetStaticType(), 0) ||
        !GlobalShaders->HasShader(&FFrontRoomsAirMotesPS::GetStaticType(), 0)) return;
    const TShaderMapRef<FFrontRoomsAirMotesVS> Vertex(GlobalShaders);
    const TShaderMapRef<FFrontRoomsAirMotesPS> Pixel(GlobalShaders);
    const FIntRect Viewport = Draw.Color.ViewRect;
    const FVector4f Axes = Draw.Axes;
    const auto ProjectMapVector = [Axes](FVector Dir)
    {
        return FVector3f(Dir.X * Axes.X + Dir.Y * Axes.Y, Dir.Z, Dir.X * Axes.Z + Dir.Y * Axes.W);
    };

    auto* Pass = GraphBuilder.AllocParameters<FFrontRoomsAirMotesPS::FParameters>();
    Pass->View = View.ViewUniformBuffer;
    auto& VS = Pass->VS;
    VS.EyeMetres = Draw.EyeMetres;
    VS.AirFloorMetres = Draw.FloorMetres;
    VS.TimeSeconds = Draw.TimeSeconds;
    VS.ViewHeightPx = static_cast<float>(Viewport.Height());
    VS.TanHalfVerticalFov = 1.f / FMath::Abs(View.ViewMatrices.GetViewToClip().M[1][1]);
    VS.LampGrid = Draw.LampGrid;
    VS.CameraRightMap = ProjectMapVector(View.GetViewRight());
    VS.CameraUpMap = ProjectMapVector(View.GetViewUp());
    VS.CameraForwardMap = ProjectMapVector(View.GetViewDirection());
    VS.GlintsEnabled = Draw.bGlints ? 1u : 0u;
    const FVector TranslatedEye = View.ViewMatrices.GetViewOrigin() + View.ViewMatrices.GetPreViewTranslation();
    const FMatrix MapMetresToTranslated(
        FPlane(100. * Axes.X, 100. * Axes.Y, 0., 0.),
        FPlane(0., 0., 100., 0.),
        FPlane(100. * Axes.Z, 100. * Axes.W, 0., 0.),
        FPlane(TranslatedEye.X, TranslatedEye.Y, TranslatedEye.Z, 1.));
    VS.CameraRelativeMapToClip = FMatrix44f(MapMetresToTranslated * View.ViewMatrices.GetTranslatedWorldToClip());
    VS.LampTable = Draw.LampTable;
    VS.WallRows = Draw.WallRows;
    VS.CellTable = Draw.CellTable;
    VS.TitleGate = Draw.TitleGate ? Draw.TitleGate : Draw.WallRows;
    VS.TitleGateOn = Draw.bTitleGate;
    Pass->DeviceDepth = Draw.SceneDepth;
    Pass->RenderTargets[0] = FRenderTargetBinding(Draw.Color.Texture, ERenderTargetLoadAction::ELoad);

    GraphBuilder.AddPass(RDG_EVENT_NAME("FrontRooms World Motes (%d)", Count), Pass, ERDGPassFlags::Raster,
        [Pass, Viewport, Vertex, Pixel, Count](FRHICommandList& Commands)
        {
            FGraphicsPipelineStateInitializer Pipeline;
            Commands.ApplyCachedRenderTargets(Pipeline);
            SetUpMotes(Pipeline, Vertex, Pixel);
            SetGraphicsPipelineState(Commands, Pipeline, 0);

            Commands.SetViewport(Viewport.Min.X, Viewport.Min.Y, 0.f, Viewport.Max.X, Viewport.Max.Y, 1.f);
            SetShaderParameters(Commands, Vertex, Vertex.GetVertexShader(), Pass->VS);
            SetShaderParameters(Commands, Pixel, Pixel.GetPixelShader(), *Pass);
            Commands.DrawPrimitive(0, Count * 2, 1);
        });
}