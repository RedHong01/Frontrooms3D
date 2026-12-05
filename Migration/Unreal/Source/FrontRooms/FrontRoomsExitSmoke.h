#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class FJsonObject;

/** Headless actor and collision acceptance, with optional deeper rows from the Unity floor oracle. */
bool TestFrontRoomsExit(const FString& PreviewLevel, FJsonObject& Report, const FString& FloorOraclePath = {});
bool TestFrontRoomsVestibule(const FString& FloorOraclePath, FJsonObject& Report);
#endif
