#pragma once

#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"

class AActor;
class UDynamicMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMeshComponent;

enum class EFrontRoomsStairMeshUse : uint8
{
    Solid,      // casts shadows
    Paint,      // lies on a wall: no shadow of its own
    ThinTrim,   // a few millimetres: rays go through to the wall behind it
};

/**
 * Painted block, bands, pipe and small hardware of the stairwell.
 * Points are Unity shell metres (X across, Y up, Z from the maze into the stair). UVs are metres on each face measured
 * from the shell's own origin, so block courses run on from part to part and stay put when the stair moves up a floor.
 */
class FFrontRoomsStairMesh
{
public:
    FFrontRoomsStairMesh();

    void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Normal);
    void Box(const FVector& Centre, const FVector& Size);
    void Cylinder(const FVector& From, const FVector& To, double Radius, int32 Sides);

    /** Hands the triangles over to a new component on the stair's own lighting channel. */
    UDynamicMeshComponent* Mount(AActor& Owner, USceneComponent& Parent, UMaterialInterface* Surface, FName Tag,
        EFrontRoomsStairMeshUse Use, TArray<TWeakObjectPtr<USceneComponent>>& Parts);

private:
    int32 Corner(const FVector& Position, const FVector& Normal, const FVector& Along, const FVector2D& Metres);
    void Triangle(int32 A, int32 B, int32 C, const FVector& Normal);

    UE::Geometry::FDynamicMesh3 Mesh;
};

/** An imported finish by its Unity name. The stair's own copy comes first: it does not wear by map position. */
UMaterialInterface* FindFrontRoomsStairSurface(const TCHAR* Name);

/** An imported kit in the stair's own finishes and lighting channel, or null if it was never imported. */
UStaticMeshComponent* MountFrontRoomsStairKit(AActor& Owner, USceneComponent& Parent, const TCHAR* Name,
    const FTransform& Pose, FName Tag, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
