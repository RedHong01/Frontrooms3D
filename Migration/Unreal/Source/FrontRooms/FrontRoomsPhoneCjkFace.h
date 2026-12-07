#pragma once

#include "CoreMinimal.h"
#include <string>
#include "../../../UnrealCore/FrontRoomsPhoneCjk.hpp"

namespace FrontRoomsPhoneCjk
{
    bool Supports(FStringView Language);
    std::u16string ToUtf16(FStringView Text);
    // Game thread. The next language change can replace the cached face.
    const frontrooms::migration::phoneCjk::Face& Read(FStringView Language);
}
