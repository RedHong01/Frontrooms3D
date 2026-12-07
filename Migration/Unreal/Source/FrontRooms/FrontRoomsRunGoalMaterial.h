#pragma once

#include "CoreMinimal.h"

class FJsonValue;

namespace FrontRoomsRunGoalMaterial
{
    inline constexpr TCHAR Profile[] = TEXT("RunGoal_Wired");
#if WITH_EDITOR
    bool Generate(const TArray<TSharedPtr<FJsonValue>>& Profiles);
#endif
}
