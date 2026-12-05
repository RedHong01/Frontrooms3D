#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsPoolRouteCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsPoolRouteCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsPoolRouteCommandlet();
    int32 Main(const FString& Params) override;
};
