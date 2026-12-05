#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "ScreenPass.h"

class FSceneView;
class UMaterialInterface;
struct FPostProcessMaterialInputs;

namespace FrontRoomsAirRenderer
{
    struct FMoteDraw
    {
        FScreenPassTexture Color;
        FRDGTextureRef SceneDepth = nullptr;
        FRDGTextureRef LampTable = nullptr;
        FRDGTextureRef WallRows = nullptr;
        FRDGTextureRef CellTable = nullptr;
        FRDGTextureRef TitleGate = nullptr;
        FVector3f EyeMetres = FVector3f::ZeroVector;
        FVector4f Axes = FVector4f(0.f, 1.f, 1.f, 0.f);
        FVector4f LampGrid = FVector4f::Zero();
        float FloorMetres = 0.f;
        float TimeSeconds = 0.f;
        int32 Count = 3000;
        bool bGlints = true;
        bool bTitleGate = false;
    };

    void AddWorldMotes(FRDGBuilder& GraphBuilder, const FSceneView& View, const FMoteDraw& Draw);
    FScreenPassTexture AddAnalyticThenWorldMotes(FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FPostProcessMaterialInputs& Camera, const UMaterialInterface& LowWriter,
        const UMaterialInterface& LowComposite, const UMaterialInterface* Ambient, FMoteDraw Motes);
    FScreenPassTexture AddWorldMotesWithoutHaze(FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FPostProcessMaterialInputs& Camera, FMoteDraw Motes);
}