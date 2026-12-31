#include "FrontRoomsAirPipelines.h"

#include "DynamicRHI.h"
#include "MeshPassProcessor.h"
#include "SceneTexturesConfig.h"

void FrontRoomsAirRenderer::FPipelineList::Add(FGraphicsPipelineStateInitializer Pipeline, const FGraphicsPipelineRenderTargetsInfo& Targets)
{
    Pipeline.StatePrecachePSOHash = RHIComputeStatePrecachePSOHash(Pipeline);
    ApplyTargetsInfo(Pipeline, Targets);
    FPSOPrecacheData& Data = Found.AddDefaulted_GetRef();
    Data.bRequired = true;
    Data.Type = FPSOPrecacheData::EType::Graphics;
    Data.GraphicsPSOInitializer = Pipeline;
#if PSO_PRECACHING_VALIDATE
    Data.PSOCollectorIndex = Collector;
    Data.VertexFactoryType = nullptr;
#endif
}

namespace FrontRoomsAirRenderer
{
    void ListPipelines(const FSceneTexturesConfig& Textures, int32 Collector, TArray<FPSOPrecacheData>& Found)
    {
        if (!IsFeatureLevelSupported(Textures.ShaderPlatform, ERHIFeatureLevel::SM6)) return;
        FPipelineList List{Textures, Collector, Found};
        ListHighAirPipelines(List);
        ListMotePipelines(List);
        ListRunGritPipelines(List);
    }

    // The engine has room for eight of these in all, so the plugin takes one for all its passes. Editor programs never
    // build pipelines ahead, and there every module would count the entries of the shared table for itself.
#if IS_MONOLITHIC
    FRegisterGlobalPSOCollectorFunction RegisterPipelines(&ListPipelines, TEXT("FrontRoomsAirPSOCollector"));
#endif
}
