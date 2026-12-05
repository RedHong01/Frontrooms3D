#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsRuntimeParityCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsRuntimeParityCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsRuntimeParityCommandlet();
    virtual int32 Main(const FString& Params) override;
};
