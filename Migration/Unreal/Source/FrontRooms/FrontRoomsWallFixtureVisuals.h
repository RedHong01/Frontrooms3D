#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsWallFixturePlan.hpp"

class AActor;
class UFrontRoomsPlayerPhoneComponent;
class UMaterialInterface;
class USceneComponent;

namespace FrontRoomsWallFixtureVisuals
{
    struct FChunkData;

    struct FChunk
    {
        TSharedPtr<FChunkData> Data;
    };

    struct FCounts
    {
        int32 Fixtures = 0;
        int32 ResolvedKits = 0;
        int32 UnavailableKits = 0;
        int32 VisiblePlates = 0;
        int32 VisibleScrews = 0;
        int32 VisibleAttachments = 0;
        int32 RegisteredOutlets = 0;
    };

    /** Builds a render plan in Root's UE centimetres. Owned components are created only when in view range. */
    void Build(FChunk& Chunk, AActor& Owner, USceneComponent& Root, FIntPoint Coordinate,
        TConstArrayView<frontrooms::wallfixture::WallFace> Faces,
        TConstArrayView<frontrooms::wallfixture::Fixture> Fixtures, int32 ExtraCount,
        UMaterialInterface* Level0Wall, UMaterialInterface* OfficeWall);

    /** Both arrays use this chunk's UE-local centimetres. */
    void SetObstacles(FChunk& Chunk, TConstArrayView<FBox> KeepOuts, TConstArrayView<FBox> Occluders);
    bool IsOccludedBy(const FChunk& Target, int32 FixtureIndex, const FChunk& Source, bool bWallUnitOcclusion = true);
    /** False only if no obstacle of Source reaches any fixture of Target: chunks further apart need no closer look. */
    bool MayOcclude(const FChunk& Target, const FChunk& Source);
    FBox LocalOcclusionBounds(const FChunk& Chunk, int32 FixtureIndex);
    FBox LocalOcclusionBounds(const frontrooms::wallfixture::Fixture& Candidate,
        TConstArrayView<frontrooms::wallfixture::WallFace> Faces);
    bool OccludesCandidate(const frontrooms::wallfixture::Fixture& Candidate,
        TConstArrayView<frontrooms::wallfixture::WallFace> Faces, const FTransform& TargetRoot, const FChunk& Source);
    TOptional<FTransform> LocalPose(const FChunk& Chunk, int32 FixtureIndex);

    void Refresh(FChunk& Chunk, FVector Eye, float VerticalFovDegrees, float LodBias,
        TFunctionRef<bool(int32)> IsOccluded, UFrontRoomsPlayerPhoneComponent* Phone, bool bHoldDetail = false);

    FCounts GetCounts(const FChunk& Chunk);
    void Reset(FChunk& Chunk);
}
