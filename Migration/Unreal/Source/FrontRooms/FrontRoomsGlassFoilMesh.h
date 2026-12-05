#pragma once

#include "FrontRoomsWindowFracture.h"

struct FFrontRoomsGlassFoilLayout
{
    bool bTwoLites = false;
    float PaneFace = 1.f;
    float BlockSide = 1.f;
};

// Clip the authored tape rectangles against each piece's rest-plane UVs.
// The emitted vertices retain the corresponding posed point on that shard.
void AddFrontRoomsGlassFoil(FFrontRoomsGlassMeshData& Mesh, const FFrontRoomsGlassFoilLayout& Layout);
