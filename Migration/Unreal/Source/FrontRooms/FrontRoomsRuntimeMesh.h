#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshAttributes.h"

namespace FrontRoomsRuntimeMesh
{
    // Fast-built meshes retain their geometry at runtime, but the Editor-only build
    // does the normal streaming metadata pass. Measure the transient mesh before build.
    inline void PrepareStreaming(UStaticMesh& Mesh, TConstArrayView<const FMeshDescription*> Descriptions)
    {
        struct FSample
        {
            float UnitsPerUV;
            float Weight;
        };

        auto& Materials = Mesh.GetStaticMaterials();
        for (auto& Slot : Materials)
        {
            auto& Info = Slot.UVChannelData;
            Info = FMeshUVChannelInfo(0.f);
            Info.bOverrideDensities = true;
            float WeightedDensity[MAX_TEXCOORDS]{};
            float Weights[MAX_TEXCOORDS]{};

            for (const auto* Desc : Descriptions)
            {
                FStaticMeshConstAttributes Attributes(*Desc);
                const auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
                const auto Position = Attributes.GetVertexPositions();
                const auto UVs = Attributes.GetVertexInstanceUVs();
                const int32 Channels = FMath::Min(UVs.GetNumChannels(), static_cast<int32>(MAX_TEXCOORDS));
                for (const FPolygonGroupID Group : Desc->PolygonGroups().GetElementIDs())
                {
                    if (SlotNames[Group] != Slot.MaterialSlotName) continue;
                    TArray<FSample, TInlineAllocator<16>> Samples[MAX_TEXCOORDS];
                    for (const FTriangleID Triangle : Desc->GetPolygonGroupTriangles(Group))
                    {
                        const auto Vertices = Desc->GetTriangleVertices(Triangle);
                        const auto Corners = Desc->GetTriangleVertexInstances(Triangle);
                        const auto EdgeA = Position[Vertices[1]] - Position[Vertices[0]];
                        const auto EdgeB = Position[Vertices[2]] - Position[Vertices[0]];
                        const float WorldArea = FVector3f::CrossProduct(EdgeA, EdgeB).Size();
                        if (WorldArea <= UE_SMALL_NUMBER) continue;
                        const float Weight = FMath::Sqrt(WorldArea);
                        for (int32 Channel = 0; Channel < Channels; ++Channel)
                        {
                            const auto UV0 = UVs.Get(Corners[0], Channel);
                            const auto UV1 = UVs.Get(Corners[1], Channel) - UV0;
                            const auto UV2 = UVs.Get(Corners[2], Channel) - UV0;
                            const float UVArea = FMath::Abs(UV1.X * UV2.Y - UV1.Y * UV2.X);
                            if (UVArea > UE_SMALL_NUMBER)
                                Samples[Channel].Add({FMath::Sqrt(WorldArea / UVArea), Weight});
                        }
                    }
                    for (int32 Channel = 0; Channel < Channels; ++Channel)
                    {
                        auto& Source = Samples[Channel];
                        Source.Sort([](const FSample& A, const FSample& B) { return A.UnitsPerUV < B.UnitsPerUV; });
                        const int32 Trim = Source.Num() / 10;
                        for (int32 I = Trim; I < Source.Num() - Trim; ++I)
                        {
                            WeightedDensity[Channel] += Source[I].UnitsPerUV * Source[I].Weight;
                            Weights[Channel] += Source[I].Weight;
                        }
                    }
                }
            }
            for (int32 Channel = 0; Channel < MAX_TEXCOORDS; ++Channel)
                if (Weights[Channel] > UE_SMALL_NUMBER)
                    Info.LocalUVDensities[Channel] = WeightedDensity[Channel] / Weights[Channel];
        }
    }
}
