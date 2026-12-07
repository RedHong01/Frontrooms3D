#pragma once

#include "Components/StaticMeshComponent.h"
#include "FrontRoomsExitSignComponent.generated.h"

UCLASS()
class UFrontRoomsExitSignComponent final : public UStaticMeshComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsExitSignComponent();
    void SetAuthoredKit(FName Kit, UStaticMesh& EnglishMesh);

private:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void RefreshPrints();

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> StockMesh;

    FName KitName;
    FString RequestedLanguage;
};
