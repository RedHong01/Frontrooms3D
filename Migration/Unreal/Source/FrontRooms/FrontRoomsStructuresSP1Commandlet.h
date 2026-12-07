#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresSP1Commandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsStructuresSP1Commandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresSP1Commandlet();
    int32 Main(const FString& Params) override;
};
