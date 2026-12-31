#pragma once

#include "../../../UnrealCore/FrontRoomsStairPlateGeometry.hpp"

class AActor;
class USceneComponent;
class UMaterialInterface;
class UStaticMesh;

namespace FrontRoomsStairDoorPlates
{
    // The slab a plate of this kind is cut from. One mesh for every plate of the same size.
    UStaticMesh* PlateSlab(frontrooms::migration::stair_plates::Plate Kind, UMaterialInterface& DefaultMaterial);
    bool Mount(AActor& Door, USceneComponent& Hinge, bool bWalkableStair);
}
