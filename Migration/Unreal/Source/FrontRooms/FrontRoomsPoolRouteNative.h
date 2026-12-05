#pragma once

#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsPoolRuntimeLibrary.h"

namespace FrontRoomsPoolRoute
{
    bool BuildNativeInterior(const frontrooms::migration::pool::PoolRecipe& Recipe,
        const frontrooms::migration::pool::PoolInitialEdges& Graph, const FFrontRoomsPoolRuntimeLibrary& Library,
        int32 Seed, int32 Variant, int32 ApproachDistance, FPlan& Out, FString& Error);

    bool VerifyNativeInterior(const FPlan& Unity, const FPlan& Native, FString& Error);
}
