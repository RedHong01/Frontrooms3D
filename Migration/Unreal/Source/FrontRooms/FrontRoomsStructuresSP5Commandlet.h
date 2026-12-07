#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresSP5Commandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsStructuresSP5Commandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresSP5Commandlet();
    int32 Main(const FString& Params) override;
};