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

    // Reads a recorded throw on a worker before it is needed, and names the pieces it moves.
    static void Prepare(int32 Motif, int32 Throw, EFrontRoomsDoorDebrisFamily Family, TArray<FSoftObjectPath>& Meshes);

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
    float FreeShare(int32 Track, float RadiusCm) const;

    TSharedPtr<const FFrontRoomsDoorDebrisClip> Clip;
    TWeakObjectPtr<USceneComponent> Frame;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Pieces;
    TArray<float> Free;                                // how much of its way over the floor each piece may go
    TWeakObjectPtr<UStaticMeshComponent> StripPiece;
    TWeakObjectPtr<USceneComponent> StripOrigin;
    float Elapsed = 0.f;
    bool bMirrored = false;
};
