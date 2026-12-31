#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class FJsonObject;

/** Headless actor and collision acceptance, with optional deeper rows from the Unity floor oracle. */
bool TestFrontRoomsExit(const FString& PreviewLevel, FJsonObject& Report, const FString& FloorOraclePath = {});
bool TestFrontRoomsVestibule(const FString& FloorOraclePath, FJsonObject& Report);
/** One run in a real map by the current rules, floor by floor on foot: each floor and its Run! room against Unity's rule goldens. */
bool TestFrontRoomsDescent(const FString& GoldenFolder, int32 RunSeed, int32 LastFloor, FJsonObject& Report);
#endif
