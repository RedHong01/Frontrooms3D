#pragma once

#include "CoreMinimal.h"
#include "PipelineStateCache.h"
#include "PSOPrecache.h"

struct FSceneTexturesConfig;

/**
 * The passes of this plugin use global shaders, so the engine learns their graphics pipelines only when they are first drawn,
 * and that frame waits for the driver. Every pass lists its pipelines here to have them built while the game starts.
 */
namespace FrontRoomsAirRenderer
{
    struct FPipelineList
    {
        const FSceneTexturesConfig& Textures;
        const int32 Collector;
        TArray<FPSOPrecacheData>& Found;

        void Add(FGraphicsPipelineStateInitializer Pipeline, const FGraphicsPipelineRenderTargetsInfo& Targets);
    };

    void ListHighAirPipelines(FPipelineList& List);
    void ListMotePipelines(FPipelineList& List);
    void ListRunGritPipelines(FPipelineList& List);
}
