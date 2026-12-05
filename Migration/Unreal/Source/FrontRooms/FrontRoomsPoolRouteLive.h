#pragma once

#include "FrontRoomsPoolRoutePlan.h"

namespace FrontRoomsPoolRoute
{
    bool BuildNativeScene4(const FString& LibraryJson, const FString& CatalogJson, int32 Requested,
        FPlan& A, FPlan& B, int32& Attempts, FString& Error);

    bool VerifyNativeScene4(const FPlan& Unity, const FPlan& Native, FString& Error);
}
