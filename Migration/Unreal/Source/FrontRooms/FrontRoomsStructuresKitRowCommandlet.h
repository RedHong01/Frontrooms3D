#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsStructuresKitRowCommandlet.generated.h"

UCLASS()
class UFrontRoomsStructuresKitRowCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsStructuresKitRowCommandlet();
    int32 Main(const FString& Params) override;
};
