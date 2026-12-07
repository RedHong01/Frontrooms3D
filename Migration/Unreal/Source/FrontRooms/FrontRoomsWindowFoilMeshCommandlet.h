#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsWindowFoilMeshCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsWindowFoilMeshCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsWindowFoilMeshCommandlet();
    int32 Main(const FString& Params) override;
};
