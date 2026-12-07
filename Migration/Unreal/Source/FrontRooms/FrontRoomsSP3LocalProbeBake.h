#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
namespace FrontRoomsSP3LocalProbeBake
{
    // Accept only the admitted, reoriented original Unity capture manifest.
    bool Bake(const FString& Manifest, FString& Error, bool bArraysOnly=false);
}
#endif
