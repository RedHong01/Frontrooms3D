#pragma once

class AActor;
class USceneComponent;
class UMaterialInterface;
class UStaticMesh;

namespace FrontRoomsStairDoorPlates
{
    UStaticMesh* ExitPlateSlab(UMaterialInterface& DefaultMaterial);
    bool Mount(AActor& Door, USceneComponent& Hinge, bool bWalkableStair);
}
