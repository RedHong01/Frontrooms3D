#pragma once

#include "Containers/StringView.h"

class UStaticMeshComponent;

namespace FrontRoomsPhoneCardPrint
{
    bool Apply(UStaticMeshComponent& Card, FStringView Language);
    void Follow(UStaticMeshComponent& Card, FString& AppliedLanguage);
#if WITH_EDITOR
    bool Bake(const FString& UnityRoot, FString& Error);
#endif
}
