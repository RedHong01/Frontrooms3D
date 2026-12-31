#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
namespace frontrooms::migration::glass_fracture { struct Pattern; }

struct FFrontRoomsWindowFractureInput
{
    uint32 Seed = 0;
    FVector2d Impact = FVector2d::ZeroVector;
    double Rotation = 0.0;
    int32 Side = 1;
    float KeyA = 0.f;
    float KeyB = 0.f;

    bool operator==(const FFrontRoomsWindowFractureInput&) const = default;
};

struct FFrontRoomsGlassVertex
{
    float Position[3];
    float Normal[3];
    uint8 Color[4];
    float RestUV[2];
    float GlassKey[4];
};
static_assert(sizeof(FFrontRoomsGlassVertex) == 52);

struct FFrontRoomsGlassMeshData
{
    TArray<FFrontRoomsGlassVertex> Vertices;
    TArray<uint16> Indices;
};


struct FFrontRoomsGlassShard
{
    int32 Id, SideStart, SideCount, FaceStart, FaceCount, HullStart, HullCount, Wave;
    float CenterX, CenterY, CenterZ, CentroidX, CentroidY, Area, Milliseconds, Speed;
};
static_assert(sizeof(FFrontRoomsGlassShard) == 64);
static_assert(sizeof(FVector3f) == 12);
struct FFrontRoomsWindowFractureData
{
    FFrontRoomsGlassMeshData CrackFins;
    FFrontRoomsGlassMeshData SeparatedPane;
    FFrontRoomsGlassMeshData FrameTeeth;
    TArray<FFrontRoomsGlassShard> Shards;
    TArray<FVector3f> ShardHullPoints;
    // Outlines, crater and chips: what the glass powder starts from.
    TSharedPtr<const frontrooms::migration::glass_fracture::Pattern, ESPMode::ThreadSafe> Pattern;
};

// Pure arithmetic, safe on a worker thread. UObject and render state are created
// separately on the game thread when the corresponding crack stage is shown.
TSharedPtr<const FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>
GenerateFrontRoomsWindowFracture(const FFrontRoomsWindowFractureInput& Input);

UStaticMesh* BuildFrontRoomsGlassStage(UObject* Outer, const FFrontRoomsGlassMeshData& Source,
    UMaterialInterface* Glass, UMaterialInterface* Foil = nullptr);
