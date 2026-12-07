#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresHubCommandlet.generated.h"

UCLASS()
class UFrontRoomsStructuresHubCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UFrontRoomsStructuresHubCommandlet();
    int32 Main(const FString& Params) override;
};
