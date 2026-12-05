#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsSceneCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsSceneCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsSceneCommandlet();
    virtual int32 Main(const FString& Params) override;
};
