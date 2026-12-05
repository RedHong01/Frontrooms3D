#pragma once

#include "Commandlets/Commandlet.h"
#include "FrontRoomsTitleDoorProbeCommandlet.generated.h"

UCLASS()
class FRONTROOMS_API UFrontRoomsTitleDoorProbeCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsTitleDoorProbeCommandlet();
    int32 Main(const FString& Params) override;
};
