#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresSP4Commandlet.generated.h"

UCLASS()
class UFrontRoomsStructuresSP4Commandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresSP4Commandlet();
    int32 Main(const FString& Params) override;
};
