#include "FrontRoomsWindowFracture.h"
#include "FrontRoomsGlassPane.h"
#include "FrontRoomsRuntimeMesh.h"
#include "../../../UnrealCore/FrontRoomsGlassFractureMesh.hpp"
#include "../../../UnrealCore/FrontRoomsWindow.hpp"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "StaticMeshAttributes.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsGlass, Log, All);

namespace
{
    namespace Glass = frontrooms::migration::glass_fracture;
    static_assert(sizeof(Glass::Vertex) == sizeof(FFrontRoomsGlassVertex) &&
        offsetof(Glass::Vertex, color) == offsetof(FFrontRoomsGlassVertex, Color) &&
        offsetof(Glass::Vertex, key) == offsetof(FFrontRoomsGlassVertex, GlassKey));

    void CopyStage(const std::vector<Glass::Vertex>& Vertices, const std::vector<uint16>& Indices, FFrontRoomsGlassMeshData& Data)
    {
        Data.Vertices.Append(reinterpret_cast<const FFrontRoomsGlassVertex*>(Vertices.data()), static_cast<int32>(Vertices.size()));
        Data.Indices.Append(Indices.data(), static_cast<int32>(Indices.size()));
    }

    FVector3f MapAxes(const float (&Unity)[3])
    {
        return FVector3f(Unity[2], Unity[0], Unity[1]);
    }
}

TSharedPtr<const FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>
GenerateFrontRoomsWindowFracture(const FFrontRoomsWindowFractureInput& Input)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GenerateFrontRoomsWindowFracture);
    auto Pattern = MakeShared<Glass::Pattern, ESPMode::ThreadSafe>();
    if (!Glass::Generator(Input.Seed, Input.Impact.X, Input.Impact.Y, Input.Rotation, Input.Side).Run(*Pattern))
    {
        UE_LOG(LogFrontRoomsGlass, Error, TEXT("No crack pattern fits the strike with seed %u at %s."), Input.Seed, *Input.Impact.ToString());
        return {};
    }
    const Glass::Stages Stages = Glass::Mesher(*Pattern, Input.KeyA, Input.KeyB).Build();
    if (Stages.pane.vertices.size() > MAX_uint16) return {};

    auto Data = MakeShared<FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>();
    CopyStage(Stages.cracks.vertices, Stages.cracks.indices, Data->CrackFins);
    CopyStage(Stages.pane.vertices, Stages.pane.indices, Data->SeparatedPane);
    CopyStage(Stages.pane.vertices, Stages.teeth, Data->FrameTeeth);
    Data->Shards.Reserve(static_cast<int32>(Stages.shards.size()));
    for (const Glass::Shard& Shard : Stages.shards)
    {
        const Glass::Piece& Piece = Pattern->pieces[Shard.piece];
        Data->Shards.Add({Shard.piece, Shard.sideStart, Shard.sideCount, Shard.faceStart, Shard.faceCount, Shard.hullStart, Shard.hullCount,
            Piece.wave, Shard.centre[0], Shard.centre[1], Shard.centre[2], static_cast<float>(Piece.centre.x), static_cast<float>(Piece.centre.y),
            static_cast<float>(Piece.area), static_cast<float>(Piece.milliseconds), static_cast<float>(Piece.speed)});
    }
    for (const auto& Point : Stages.hulls) Data->ShardHullPoints.Emplace(Point[0], Point[1], Point[2]);
    Data->Pattern = Pattern;
    return Data;
}

UStaticMesh* BuildFrontRoomsGlassStage(UObject* Outer, const FFrontRoomsGlassMeshData& Source,
    UMaterialInterface* Glass, UMaterialInterface* Foil)
{
    if (Source.Indices.IsEmpty()) return nullptr;

    FMeshDescription Description;
    FStaticMeshAttributes Attributes(Description);
    Attributes.Register();
    auto Positions = Attributes.GetVertexPositions();
    auto Normals = Attributes.GetVertexInstanceNormals();
    auto Tangents = Attributes.GetVertexInstanceTangents();
    auto Signs = Attributes.GetVertexInstanceBinormalSigns();
    using frontrooms::migration::WindowUnits;
    auto Colors = Attributes.GetVertexInstanceColors();
    auto UVs = Attributes.GetVertexInstanceUVs();
    auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
    UVs.SetNumChannels(4);

    TArray<FStaticMaterial> Materials;
    TArray<FVertexInstanceID> Instances;
    Instances.Init(FVertexInstanceID(INDEX_NONE), Source.Vertices.Num());
    for (const uint16 Index : Source.Indices)
    {
        if (Instances[Index].GetValue() != INDEX_NONE) continue;
        const FFrontRoomsGlassVertex& Authored = Source.Vertices[Index];
        const FVertexID Vertex = Description.CreateVertex();
        const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
        Instances[Index] = Instance;
        Positions[Vertex] = MapAxes(Authored.Position) * 100.f;
        const FVector3f Normal = MapAxes(Authored.Normal).GetSafeNormal();
        Normals[Instance] = Normal;
        const FVector3f Along = FVector3f::RightVector - Normal.Y * Normal;
        Tangents[Instance] = Along.GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
        Signs[Instance] = 1.f;
        // The builder writes sRGB bytes; decoding them here first hands the shader the authored numbers.
        Colors[Instance] = FVector4f(FLinearColor(FColor(Authored.Color[0], Authored.Color[1], Authored.Color[2], Authored.Color[3])));
        // Every piece keeps its place on the whole pane, so the grime and the glass's own wave run on through the cracks.
        // The alarm foil is not glass: it uses an ordinary 0-1 coordinate.
        const int32 Kind = static_cast<int32>(Authored.GlassKey[3]);
        const bool bFoil = Kind == 4;
        UVs.Set(Instance, 0, bFoil ? FVector2f(.5f + Authored.RestUV[0] / WindowUnits::SlabWidth, .5f - Authored.RestUV[1] / WindowUnits::SlabHeight)
            : FVector2f(WindowUnits::SlabWidth * .5f, WindowUnits::SlabHeight * .5f));
        UVs.Set(Instance, 1, FVector2f(Authored.RestUV[0], Authored.RestUV[1]));
        UVs.Set(Instance, 2, FVector2f(Authored.GlassKey[0], Authored.GlassKey[1]));
        UVs.Set(Instance, 3, bFoil ? FVector2f::ZeroVector : FVector2f(WindowUnits::PaneCenterHeight,
            FrontRoomsGlassPane::FaceCode(static_cast<FrontRoomsGlassPane::EFace>(Kind), false, false)));
    }

    FPolygonGroupID FaceGroup(INDEX_NONE);
    FPolygonGroupID EdgeGroup(INDEX_NONE);
    FPolygonGroupID FoilGroup(INDEX_NONE);
    const auto EnsureGroup = [&](int32 Kind)
    {
        const bool bEdge = Kind != 0;
        const bool bFoil = Kind == 4;
        FPolygonGroupID& Group = bFoil ? FoilGroup : bEdge ? EdgeGroup : FaceGroup;
        if (Group.GetValue() != INDEX_NONE) return Group;
        Group = Description.CreatePolygonGroup();
        const FName Slot(bFoil ? TEXT("WindowFoil") : bEdge ? TEXT("GlassFractureEdge") : TEXT("GlassFace"));
        SlotNames[Group] = Slot;
        Materials.Emplace(bFoil && Foil ? Foil : Glass, Slot);
#if WITH_EDITORONLY_DATA
        Materials.Last().ImportedMaterialSlotName = Slot;
#endif
        return Group;
    };
    for (int32 First = 0; First < Source.Indices.Num(); First += 3)
    {
        const uint16 A = Source.Indices[First];
        const uint16 B = Source.Indices[First + 1];
        const uint16 C = Source.Indices[First + 2];
        if (A == B || A == C || B == C) continue;
        const int32 Kind = static_cast<int32>(Source.Vertices[A].GlassKey[3]);
        const FVertexInstanceID Corners[] = {Instances[A], Instances[C], Instances[B]};
        Description.CreateTriangle(EnsureGroup(Kind), MakeArrayView(Corners));
    }

    if (Description.Triangles().Num() == 0) return nullptr;
    UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
    Mesh->SetStaticMaterials(Materials);
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild = true;
    Params.bBuildSimpleCollision = false;
    Params.bCommitMeshDescription = false;
    Params.bMarkPackageDirty = false;
    // The pane's random keys are whole numbers in the thousands; half floats would give each piece another pane's grime.
    Params.PerLODOverrides.AddDefaulted_GetRef().bUseFullPrecisionUVs = true;
    FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
    if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
    // The window blocks movement with its pane collider. Only the moving
    // shards supply an additional body, using their own authored convex hulls.
    UBodySetup* Body = Mesh->GetBodySetup();
    Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
    Body->bNeverNeedsCookedCollisionData = true;
    return Mesh;
}
