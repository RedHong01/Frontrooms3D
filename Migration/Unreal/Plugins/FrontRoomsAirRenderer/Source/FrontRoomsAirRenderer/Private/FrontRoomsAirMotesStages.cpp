#include "FrontRoomsAirMotesDraw.h"

#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"

namespace FrontRoomsAirRenderer
{
    FScreenPassTexture AddAnalyticThenWorldMotes(FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FPostProcessMaterialInputs& Camera, const UMaterialInterface& LowWriter,
        const UMaterialInterface& LowComposite, const UMaterialInterface* Ambient, FMoteDraw Motes)
    {
        auto Inputs = Camera;
        auto Current = FScreenPassTexture::CopyFromSlice(GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
        if (Ambient)
        {
            Inputs.OverrideOutput = {};
            Current = AddPostProcessMaterialPass(GraphBuilder, View, Inputs, Ambient);
        }
        const auto CurrentSlice = FScreenPassTextureSlice::CreateFromScreenPassTexture(GraphBuilder, Current);
        Inputs.SetInput(EPostProcessMaterialInput::SceneColor, CurrentSlice);

        const FIntPoint Extent = FIntPoint::DivideAndRoundUp(Current.ViewRect.Size(), 4);
        const FIntRect LowRect(FIntPoint::ZeroValue, Extent);
        auto* Radiance = GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(Extent, Current.Texture->Desc.Format,
            FClearValueBinding::None, TexCreate_RenderTargetable | TexCreate_ShaderResource),
            TEXT("FrontRooms.LowAir.Radiance"));

        auto WriterInputs = Inputs;
        WriterInputs.OverrideOutput = FScreenPassRenderTarget(Radiance, LowRect, ERenderTargetLoadAction::ENoAction);
        WriterInputs.bUserSceneTextureOutput = true;
        WriterInputs.bAllowSceneColorInputAsOutput = false;
        AddPostProcessMaterialPass(GraphBuilder, View, WriterInputs, &LowWriter);

        // The existing Low material explicitly binds PostProcessInput0 for SceneColor.
        // Unreal places its first named user texture in the next unoccupied postprocess input.
        Inputs.SetUserSceneTextureInput(EPostProcessMaterialInput::SeparateTranslucency,
            FScreenPassTextureSlice::CreateFromScreenPassTexture(GraphBuilder, FScreenPassTexture(Radiance, LowRect)));
        Inputs.OverrideOutput = Camera.OverrideOutput;
        Inputs.bAllowSceneColorInputAsOutput = false;
        Motes.Color = AddPostProcessMaterialPass(GraphBuilder, View, Inputs, &LowComposite);
        AddWorldMotes(GraphBuilder, View, Motes);
        return Motes.Color;
    }

    FScreenPassTexture AddWorldMotesWithoutHaze(FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FPostProcessMaterialInputs& Camera, FMoteDraw Motes)
    {
        const auto In = Camera.GetInput(EPostProcessMaterialInput::SceneColor);
        Motes.Color = FScreenPassTexture::CopyFromSlice(GraphBuilder, In, Camera.OverrideOutput);
        AddWorldMotes(GraphBuilder, View, Motes);
        return Motes.Color;
    }
}