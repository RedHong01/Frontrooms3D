#pragma once

#include "FrontRoomsRunGritView.h"
#include "RenderGraphResources.h"
#include "RHIResources.h"

class FPostOpaqueRenderParameters;

namespace FrontRoomsRunGrit
{
    struct FDraw
    {
        FTextureRHIRef Atlas;
        FVector SourceOriginWorldCm = FVector::ZeroVector;
        FVector SourceRightWorld = FVector::RightVector;
        FVector SourceUpWorld = FVector::UpVector;
        FVector SourceForwardWorld = FVector::ForwardVector;
        TConstArrayView<FSphereLight> AdditionalLights;
        TConstArrayView<FVector3f> AmbientPolynomial; // constant, x, y, z, xy, yz, zz, zx, xx-yy
        FVector3f FogLinearColor = FVector3f::ZeroVector;
        FVector2f FogDepthProjection = FVector2f(0,1); // source near plane in metres and far / (far - near)
        FVector2f FogParameters = FVector2f::ZeroVector; // linear z/w terms, or exponential x and 0
        uint32 FogMode = 0; // off, linear, exponential, exponential squared
        float SourceFarMetres = 46.f;
        float FloorMetres = 0.f;
        float Clock = 0.f;
        int32 Count = 0;
    };

    // Render-thread state, one per active opt-in SP7 #4 scene. No per-particle ticks.
    class FRONTROOMSAIRRENDERER_API FRing
    {
    public:
        void QueueWrite(int32 Destination, TConstArrayView<FGrain> Grains);
        void Render(FPostOpaqueRenderParameters& Stage, const FDraw& Draw);

    private:
        struct FWrite
        {
            int32 Destination;
            TArray<FGrain> Grains;
        };
        TArray<FWrite> Pending;
        TRefCountPtr<FRDGPooledBuffer> Buffer;
    };
}
