#pragma once

class AActor;
class USceneComponent;

namespace FrontRoomsStructuresSP1Tower
{
    // Mount the original dry tower relative to the SP1 district. The hall owns the surrounding slabs.
    bool Mount(AActor& Owner,USceneComponent& Root);
}

namespace FrontRoomsStructuresSP1Spine
{
    // Mount the source dry supports. The existing slide code owns the four low tunnel blocks.
    bool Mount(AActor& Owner,USceneComponent& Root);
}

namespace FrontRoomsStructuresSP1EastCourt
{
    // Mount the original dry east arm and T4 solid basin profile without changing water.
    bool Mount(AActor& Owner,USceneComponent& Root);
}
