#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class FJsonObject;

bool TestFrontRoomsReception(const FString& PreviewLevel, FJsonObject& Report);
#endif
