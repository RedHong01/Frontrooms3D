#pragma once

#include "CoreMinimal.h"

/** The modelled pixels of the black and white look round the pursuer: their relief and their lamps, baked from above. */
namespace FrontRoomsWarnLookAssets
{
    inline constexpr const TCHAR* Names[] = {TEXT("SlotBedN"), TEXT("SlotBedM")};

    /** The texture that was made from Assets/Resources/Rendering/WarnLook/<Name>.png. */
    FString ObjectPath(const TCHAR* Name);
#if WITH_EDITOR
    FString SourcePath(const TCHAR* Name);
    bool Generate();
#endif
}
