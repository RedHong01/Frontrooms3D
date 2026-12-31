#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class FJsonObject;
class FJsonValue;
class UMaterial;
class UTexture2D;

// The one glass graph. Windows, door lites, glass guards, storefronts and prop glass share Shaders/FrontRoomsGlass.ush and
// differ only in the numbers of their source material.
namespace FrontRoomsGlassMaterial
{
    using FScalarSource = TFunctionRef<float(const TCHAR* Property, float Default)>;
    using FColorSource = TFunctionRef<FLinearColor(const TCHAR* Property, FLinearColor Default)>;

    struct FBuild
    {
        // Hand and dust maps; a pane without them only keeps its even film of dust.
        UTexture2D* Grime = nullptr;
        UTexture2D* Relief = nullptr;
        bool bWired = false;
        // Door lites switch to an opaque dark pane when the room behind them is not shown. Unset: no such parameter.
        TOptional<float> Dark;
        // These lites are authored round the middle of their thickness and some leaves are mirrored, so the drawn face is the
        // one on the camera's side of that middle: 0 the local X axis, 1 local Y. Unset: ordinary back-face culling.
        TOptional<int32> MiddleAxis;
        bool bInsideOut = false;
        // The optical test's control draws both faces.
        bool bBothFaces = false;
    };

    void Build(UMaterial& Material, FScalarSource Scalar, FColorSource Color, const FBuild& Options);

    // Part of the bake fingerprint: an edit to the graph refreshes every baked pane.
    const TCHAR* Version();

    // Rewrites every glass material from the source manifest and the two door catalogues.
    bool Generate(const TArray<TSharedPtr<FJsonValue>>& Profiles);
}
#endif
