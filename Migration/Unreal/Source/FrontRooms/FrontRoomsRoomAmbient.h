#pragma once

#include "Engine/BlendableInterface.h"
#include "Engine/Scene.h"
#include "FrontRoomsGrade.h"
#include "Interfaces/Interface_PostProcessVolume.h"
#include "Subsystems/WorldSubsystem.h"
#include "FrontRoomsRoomAmbient.generated.h"

class ISceneViewExtension;
class UTextureCube;

namespace FrontRoomsRoomAmbient
{
    /** The colours of the source's pool rooms, and those its display scenes ask for. */
    enum class ESet : uint8
    {
        None, Level0, PoolClub, PoolHall, PoolLevel, PoolDark,
        DisplayPool, DisplayPoolNight, DisplayPoolDark, Run, RunTripped, RunRed, Count
    };

    /** Light from above, from the side and from below, linear. */
    struct FColours
    {
        FLinearColor Sky, Side, Ground;
    };
    const FColours& ColoursOf(ESet Set);

    /** How much of a set is seen. */
    struct FShare
    {
        ESet Set;
        float Amount;
    };
    using FMix = TArray<FShare, TInlineAllocator<4>>;

    /** The colours of the scene itself. A world shows none before one of its scenes asks. */
    void Want(const UWorld* World, ESet Set);

    /**
     * A pool room has the colours of its zone, which the camera blends into as it does into the room's look. They were tuned with
     * lamps the display rooms do not have; there a multiple of them makes up for it.
     */
    void AddRoom(UFrontRoomsGradeVolume& Room, FrontRoomsGrade::EZone Zone, bool bDisplay);
}

/**
 * The source has no bounced light. What its lamps do not reach is lit with three colours, one from above, one from the side and one
 * from below, for the whole picture at once. The pools and the display rooms show them while no light is traced. The bounce of the
 * traced lamps takes their place and leaves the same rest of them as in the campaign (FrontRooms.Ambient.LitShare).
 *
 * The campaign adds this light to the finished picture. Here it is the engine's own ambient light, which comes before the water:
 * the tiles of a basin have it, and so has what the water mirrors.
 */
UCLASS()
class UFrontRoomsRoomAmbient final : public UWorldSubsystem, public IInterface_PostProcessVolume, public IBlendableInterface
{
    GENERATED_BODY()

public:
    void Want(FrontRoomsRoomAmbient::ESet Set);
    void AddRoom(UFrontRoomsGradeVolume& Room, FrontRoomsGrade::EZone Zone, bool bDisplay);

    /** What a camera at this point shows. */
    FrontRoomsRoomAmbient::FMix At(const FVector& Point) const;

    void Deinitialize() override;
    FPostProcessVolumeProperties GetProperties() const override;
    bool EncompassesPoint(FVector, float, float*) override { return true; }
#if DEBUG_POST_PROCESS_VOLUME_ENABLE
    FString GetDebugName() const override { return GetName(); }
#endif
    void OverrideBlendableSettings(FSceneView& View, float Weight) const override;

private:
    struct FRoom
    {
        TWeakObjectPtr<UFrontRoomsGradeVolume> Box;
        FrontRoomsRoomAmbient::ESet Set;
        float Priority;
        bool bDisplay;
    };
    TArray<FRoom> Rooms;
    FrontRoomsRoomAmbient::ESet Scene = FrontRoomsRoomAmbient::ESet::None;
    FPostProcessSettings Settings;
    TSharedPtr<ISceneViewExtension, ESPMode::ThreadSafe> Exposure;

    /** The light of every set, by the way a surface faces. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextureCube>> Cubes;
};
