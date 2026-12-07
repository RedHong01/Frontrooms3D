#pragma once

#include "CoreMinimal.h"

class SWidget;

namespace FrontRoomsLanguageSettings
{
    TSharedRef<SWidget> Create(TFunction<void(const FString&)> OnChoose, TFunction<bool()>* CloseExpanded = nullptr);
}
