#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsPoolReflectionCommandlet.generated.h"

UCLASS()
class UFrontRoomsPoolReflectionCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsPoolReflectionCommandlet();
    virtual int32 Main(const FString& Params) override;
};
