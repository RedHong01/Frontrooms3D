#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunD9.hpp"

class UPrimitiveComponent;

namespace FrontRoomsRunD9
{
    void Mark(UPrimitiveComponent& Primitive, frontrooms::migration::run_d9::Receiver Class);
    bool PrototypeEnabled();
}
