#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

class AActor;
class UWorld;

/**
 * One sorted line for every part that stands in the world: meshes, lamps, collision boxes, looks of a zone and the
 * rest, with poses relative to Origin. Two maps are the same when their lists are. Skip leaves out an actor's parts.
 */
TArray<FString> ListFrontRoomsStreamedParts(const UWorld& World, const FTransform& Origin, TFunctionRef<bool(const AActor&)> Skip);

#endif
