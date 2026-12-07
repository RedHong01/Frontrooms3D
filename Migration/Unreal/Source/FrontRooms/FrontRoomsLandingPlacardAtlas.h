#pragma once

#include "CoreMinimal.h"

class AActor;
class UTexture;
class UTexture2D;

namespace FrontRoomsLandingPlacardAtlas
{
    // Entry is the Unity Resources path from the landing sheet. Keep the returned texture in the consuming MID.
    // Missing language data or a failed atlas admission returns Base. Only the transient copy receives texel writes.
    UTexture* Compose(AActor& Owner, UTexture2D& Base, FStringView Language, const FString& Entry);
}
