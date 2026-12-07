#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresSP2Commandlet.generated.h"

UCLASS()
class UFrontRoomsStructuresSP2Commandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresSP2Commandlet();
    int32 Main(const FString& Params) override;
};
