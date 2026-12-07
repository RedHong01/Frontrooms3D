#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresSP6DomeCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsStructuresSP6DomeCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresSP6DomeCommandlet();
    int32 Main(const FString& Params) override;
};