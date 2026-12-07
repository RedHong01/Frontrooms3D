#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "../../../UnrealCore/FrontRoomsGalleryDryHid.hpp"
#include "FrontRoomsStructuresDryHidSession.generated.h"

class UWorld;

namespace FrontRoomsGalleryDryHid = frontrooms::migration::gallery_dry_hid;

UCLASS()
class FRONTROOMS_API UFrontRoomsStructuresDryHidSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;

    // Attach every gallery world, including Hub and districts without dry HID.
    // Pass Fresh only at a standalone entry, and ContinueGallery only for explicit gallery travel.
    bool AttachWorld(UWorld& World, FrontRoomsGalleryDryHid::Entry Entry,
        std::optional<FrontRoomsGalleryDryHid::District> District);
    void SelectBuild(const UWorld& World, FrontRoomsGalleryDryHid::District District,
        FrontRoomsGalleryDryHid::BuildSignature Signature);
    bool Home(const UWorld& World, FrontRoomsGalleryDryHid::District District, bool bShift);
    std::optional<FrontRoomsGalleryDryHid::Frame> TickFor(
        const UWorld& World, FrontRoomsGalleryDryHid::District District, float DeltaSeconds);
    bool SaveLamp(const UWorld& World, FrontRoomsGalleryDryHid::District District,
        FrontRoomsGalleryDryHid::LampId Lamp, const FrontRoomsGalleryDryHid::LampSnapshot& Snapshot);
    std::optional<FrontRoomsGalleryDryHid::LampSnapshot> RestoreLamp(const UWorld& World,
        FrontRoomsGalleryDryHid::District District, FrontRoomsGalleryDryHid::LampId Lamp) const;

private:
    FrontRoomsGalleryDryHid::Session State;
    TWeakObjectPtr<UWorld> Attached;
    FDelegateHandle CleanupHandle;

    void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
    bool Observe(const UWorld& World);
};
