#include "FrontRoomsUICapture.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "HDRHelper.h"
#include "Modules/ModuleManager.h"
#include "RenderGraphBuilder.h"
#include "RHIStaticStates.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"

namespace
{
    class FScRGBToSlatePS final : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FScRGBToSlatePS);
        SHADER_USE_PARAMETER_STRUCT(FScRGBToSlatePS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Params)
        {
            return IsD3DPlatform(Params.Platform) && IsFeatureLevelSupported(Params.Platform, ERHIFeatureLevel::SM5);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CameraColor)
            SHADER_PARAMETER_SAMPLER(SamplerState, CameraSampler)
            SHADER_PARAMETER(FVector2f, SampleMin)
            SHADER_PARAMETER(FVector2f, SampleMax)
            SHADER_PARAMETER(float, PaperWhiteNits)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    class FPQToSlatePS final : public FGlobalShader
    {
        DECLARE_GLOBAL_SHADER(FPQToSlatePS);
        SHADER_USE_PARAMETER_STRUCT(FPQToSlatePS, FGlobalShader);

        static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Params)
        {
            return IsD3DPlatform(Params.Platform) && IsFeatureLevelSupported(Params.Platform, ERHIFeatureLevel::SM5);
        }

        BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
            SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CameraColor)
            SHADER_PARAMETER(FIntPoint, CameraExtent)
            SHADER_PARAMETER(FIntPoint, ViewMin)
            SHADER_PARAMETER(FIntPoint, ViewMax)
            SHADER_PARAMETER(float, PaperWhiteNits)
            SHADER_PARAMETER(FVector3f, ToRed)
            SHADER_PARAMETER(FVector3f, ToGreen)
            SHADER_PARAMETER(FVector3f, ToBlue)
            RENDER_TARGET_BINDING_SLOTS()
        END_SHADER_PARAMETER_STRUCT()
    };

    IMPLEMENT_GLOBAL_SHADER(FScRGBToSlatePS, "/Project/FrontRoomsScRGBToSlate.usf", "MainPS", SF_Pixel);
    IMPLEMENT_GLOBAL_SHADER(FPQToSlatePS, "/Project/FrontRoomsPQToSlate.usf", "MainPS", SF_Pixel);
}

void FrontRoomsUICapture::AddHDRToSlatePass(FRDGBuilder& Graph, const FSceneView& View,
    const FScreenPassTexture& Input, const FScreenPassRenderTarget& Output, float PaperWhiteNits, ETransfer Transfer)
{
    const FScreenPassTextureViewport InputViewport(Input);
    const FScreenPassTextureViewport OutputViewport(Output);
    const FScreenPassViewInfo ViewInfo(View);
    auto* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    if (Transfer == ETransfer::PQRec2020)
    {
        static const FMatrix44f ToSRGB = XYZToGamutMatrix(EDisplayColorGamut::sRGB_D65)
            * GamutToXYZMatrix(EDisplayColorGamut::Rec2020_D65);
        auto* Parameters = Graph.AllocParameters<FPQToSlatePS::FParameters>();
        Parameters->CameraColor = Input.Texture;
        Parameters->CameraExtent = InputViewport.Extent;
        Parameters->ViewMin = Input.ViewRect.Min;
        Parameters->ViewMax = Input.ViewRect.Max - FIntPoint(1, 1);
        Parameters->PaperWhiteNits = PaperWhiteNits;
        Parameters->ToRed = ToSRGB.GetScaledAxis(EAxis::X);
        Parameters->ToGreen = ToSRGB.GetScaledAxis(EAxis::Y);
        Parameters->ToBlue = ToSRGB.GetScaledAxis(EAxis::Z);
        Parameters->RenderTargets[0] = Output.GetRenderTargetBinding();
        const TShaderMapRef<FPQToSlatePS> Shader(ShaderMap);
        AddDrawScreenPass(Graph, RDG_EVENT_NAME("FrontRooms PQ to Settings"),
            ViewInfo, OutputViewport, InputViewport, Shader, Parameters);
        return;
    }

    const auto InputParameters = GetScreenPassTextureViewportParameters(InputViewport);
    auto* Parameters = Graph.AllocParameters<FScRGBToSlatePS::FParameters>();
    Parameters->CameraColor = Input.Texture;
    Parameters->CameraSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters->SampleMin = InputParameters.UVViewportBilinearMin;
    Parameters->SampleMax = InputParameters.UVViewportBilinearMax;
    Parameters->PaperWhiteNits = PaperWhiteNits;
    Parameters->RenderTargets[0] = Output.GetRenderTargetBinding();
    const TShaderMapRef<FScRGBToSlatePS> Shader(ShaderMap);
    AddDrawScreenPass(Graph, RDG_EVENT_NAME("FrontRooms ScRGB to Settings"),
        ViewInfo, OutputViewport, InputViewport, Shader, Parameters);
}

IMPLEMENT_MODULE(FDefaultModuleImpl, FrontRoomsUICapture)
