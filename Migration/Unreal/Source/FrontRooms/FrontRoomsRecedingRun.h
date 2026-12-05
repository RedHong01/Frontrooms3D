#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontRoomsRunRecedeArt.h"
#include "FrontRoomsRunRestack.h"
#include "../../../UnrealCore/FrontRoomsRunRecedeState.hpp"
#include "FrontRoomsRecedingRun.generated.h"

class UBoxComponent;
class USceneComponent;

// The optional Run! mechanism. Attach a goal leaf to the head instead of moving the entire corridor.
UCLASS()
class FRONTROOMS_API AFrontRoomsRecedingRun : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsRecedingRun();
    bool Build();
    void UsePhoneStrips(bool bEnabled) { if (!Motion) bPhoneStrips = bEnabled; }

    const frontrooms::migration::run_recede::Motion* GetMotion() const
    {
        return Motion ? &*Motion : nullptr;
    }
    frontrooms::migration::run_recede::Record SaveMotion() const;
    void RestoreMotion(frontrooms::migration::run_recede::Record Save);

    DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCue, frontrooms::migration::run_recede::Cue, int32, FVector);
    FOnCue OnCue;

    USceneComponent* GetGoalMount() const { return Assembly.DoorMount(); }
    USceneComponent* GetLampMount() const { return Assembly.LampMount(); }
    bool IsRestackVisible() const { return Restack.IsVisible(); }
    int32 RestackPieceCount() const { return Restack.NumPieces(); }

protected:
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> CorridorRoot;

    UPROPERTY(EditAnywhere, Category = "Run")
    float FirstLineMeters = 27.f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float FinalLineMeters = 42.f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float HalfWidthMeters = 1.42f;

    UPROPERTY(EditAnywhere, Category = "Run")
    float HeightMeters = 2.9f;

    UPROPERTY(EditAnywhere, Category = "Run")
    bool bRestackTiming = true;

    UPROPERTY(EditAnywhere, Category = "Run")
    bool bPhoneStrips = false;

    // The project's Run! B default has a 1 m goal opening with a 2.10 m head.
    static constexpr float DoorHalfCm = 50.f;
    static constexpr float DoorHeadCm = 210.f;
    static constexpr float WallHalfCm = 8.f;

    void AddWallCollision(FVector Center, FVector Extent);
    void ApplyMotion(TOptional<FVector> Eye = {});

    run_recede_art::FAssembly Assembly;
    FFrontRoomsRunRestack Restack;
    std::optional<frontrooms::migration::run_recede::Motion> Motion;
};
