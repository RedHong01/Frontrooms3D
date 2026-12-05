#pragma once

#include "CoreMinimal.h"

class USceneComponent;
class UStaticMeshComponent;
struct FFrontRoomsDoorDebrisClip;

enum class EFrontRoomsDoorDebrisFamily : uint8
{
    Veneer,
    Steel
};

// Desktop debris in the stationary map hinge frame, in door-local coordinates.
class FFrontRoomsDoorDebris
{
public:
    static int32 ThrowVariant(uint64 EdgeBits, EFrontRoomsDoorDebrisFamily Family = EFrontRoomsDoorDebrisFamily::Veneer);

    bool Start(USceneComponent& StationaryFrame, int32 Motif, int32 Throw, float BurstSign,
        const UStaticMeshComponent* FinishSource = nullptr, bool bSettled = false,
        EFrontRoomsDoorDebrisFamily Family = EFrontRoomsDoorDebrisFamily::Veneer);
    bool Tick(float GameDelta);
    void Reset();

    bool IsPlaying() const;
    int32 PieceCount() const { return Pieces.Num(); }
    UStaticMeshComponent* Strip() const { return StripPiece.Get(); }
    USceneComponent* StripPivot() const { return StripOrigin.Get(); }

private:
    void ApplyPose();

    TSharedPtr<const FFrontRoomsDoorDebrisClip> Clip;
    TWeakObjectPtr<USceneComponent> Frame;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Pieces;
    TWeakObjectPtr<UStaticMeshComponent> StripPiece;
    TWeakObjectPtr<USceneComponent> StripOrigin;
    float Elapsed = 0.f;
    bool bMirrored = false;
};
