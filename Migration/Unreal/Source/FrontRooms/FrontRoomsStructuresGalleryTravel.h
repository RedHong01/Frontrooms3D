#pragma once

#include "CoreMinimal.h"
#include <cstdint>

class ACharacter;
class APlayerController;
class APawn;
class UInputComponent;
class UWorld;
class UFrontRoomsStructuresDryHidSession;
namespace frontrooms::migration::gallery_dry_hid { enum class District : std::uint8_t; }

namespace FrontRoomsStructuresGallery
{
    inline constexpr const TCHAR* HubPath=TEXT("/Game/FrontRooms/UnityMapped/Structures_Hub");
    const TCHAR* DistrictPath(int32 Key);
    bool HasDistrict(int32 Key);
    bool Open(UWorld& World,int32 Key,bool bNumberedEntry=false);
    bool AssetsToday(const UWorld& World);
    UFrontRoomsStructuresDryHidSession* DryHidSession(UWorld& World, frontrooms::migration::gallery_dry_hid::District District);
    bool GameLampModes(const UWorld& World);
    bool LampModeRequested(const APlayerController& Player);
    bool NumberedArrival(const UWorld& World);
    bool NumberedTravelRequested(const APlayerController& Player);
    uint32 SP7StudyMemory(const UWorld& World);
    bool IsRelayBody(const ACharacter& Walker);
    bool CanFitRelayBody(const ACharacter& Walker);
    void RestoreRelayArrival(ACharacter& Walker,TFunctionRef<bool()> ApplyBody,bool bHub=false);
    bool MetricsVisible(const UWorld& World);
    bool SP7ReduceFlashing(const UWorld& World);
    void SetSP7ReduceFlashing(UWorld& World,bool bEnabled);
    void BindTravelInput(UInputComponent& Input,APawn& Pawn);
}
