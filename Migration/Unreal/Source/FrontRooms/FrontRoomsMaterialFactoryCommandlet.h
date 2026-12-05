#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "FrontRoomsMaterialFactoryCommandlet.generated.h"

/**
 * Applies texture settings, generates Unreal PBR surface assets and binds them
 * to imported mesh slots by their authored names.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsMaterialFactoryCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFrontRoomsMaterialFactoryCommandlet();
    virtual int32 Main(const FString& Params) override;
};
