#pragma once

#include "Containers/UnrealString.h"
#include "Misc/Attribute.h"
#include "Templates/SharedPointer.h"

class SWidget;

namespace FrontRoomsLanguagePreview
{
    TSharedRef<SWidget> Create(TAttribute<FString> Language, TAttribute<float> Width = 576.f,
        TAttribute<float> MaximumHeight = 718.f);
}
