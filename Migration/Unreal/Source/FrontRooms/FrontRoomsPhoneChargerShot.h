#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontRoomsPhoneChargerShot.generated.h"

class APlayerController;
class UCameraComponent;
class UFrontRoomsPlayerPhoneComponent;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** The first native charger close-up belongs to the game launch, across run resets. */
UCLASS()
class UFrontRoomsPhoneChargerTeaching : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    bool bPresented = false;
};

UCLASS()
class FRONTROOMS_API UFrontRoomsPhoneChargerShotComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsPhoneChargerShotComponent();

    bool BeginShot(UFrontRoomsPlayerPhoneComponent* Phone, UCameraComponent* Camera,
        APlayerController* Player, const FTransform& AuthoredDeskPose, float MotionTimeScale = 1.0f);
    void TickShot(float RealDelta);
    bool TryCloseShot();
    void ShutdownShot();
    bool IsReading() const;
    bool IsPresenting() const { return Phase != EShotPhase::Idle; }

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    enum class EShotPhase : uint8 { Idle, Opening, Reading, Pocketing };

    UPROPERTY()
    TObjectPtr<UStaticMesh> SetMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> FoundCardMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CardMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> HeldPlastic;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> SetPart;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> CardPart;

    FString CardPrintLanguage;

    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> SourcePhone;
    TWeakObjectPtr<UCameraComponent> ViewCamera;
    TWeakObjectPtr<APlayerController> ViewPlayer;
    FTransform DeskPose;
    FTransform SetStart;
    FTransform CardStart;
    FTransform FoundCard;
    FVector SetCentre = FVector::ZeroVector;
    FVector CardFace = FVector::ZeroVector;
    FQuat CardBasis = FQuat::Identity;
    EShotPhase Phase = EShotPhase::Idle;
    float Time = 0.0f;
    float ReadAge = 0.0f;
    float EnterDuration = 0.0f;
    float MotionScale = 1.0f;
    float SavedFov = 90.0f;
    float SavedFirstPersonFov = 90.0f;
    float PocketFromFov = 90.0f;
    float PocketFromFirstPersonFov = 90.0f;
    double CardDistance = 0.0;

    void UpdateOpening();
    void UpdatePocket();
    double Aspect() const;
    UStaticMeshComponent* MakePart(UStaticMesh* Asset, UCameraComponent& Camera) const;
};
