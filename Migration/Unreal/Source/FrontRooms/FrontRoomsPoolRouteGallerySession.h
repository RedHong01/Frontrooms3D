#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontRoomsPoolRouteGallerySession.generated.h"

class UWorld;

UCLASS()
class FRONTROOMS_API UFrontRoomsPoolRouteGallerySession final : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    struct FSelection
    {
        int32 Seed;
        int32 Variant;
        bool bUsesNativeGenerator;
    };

    static UFrontRoomsPoolRouteGallerySession* For(UWorld* World);
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;

    TOptional<FSelection> Selection;

private:
    void MapLoaded(UWorld* World);

    FDelegateHandle MapLoadedHandle;
};
