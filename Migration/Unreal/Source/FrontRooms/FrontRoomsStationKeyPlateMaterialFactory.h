#pragma once

#include "Containers/UnrealString.h"

#if WITH_EDITOR
namespace FrontRoomsStationKeyPlateMaterialFactory
{
    bool Bake(const FString& UnityRoot, FString& Error);
    bool BakeAnnunciator(const FString& UnityRoot, FString& Error);
    bool BakeBusinessHours(const FString& UnityRoot, FString& Error);
    bool BakeWaitingPrints(const FString& UnityRoot, FString& Error);
    bool BakeAlarmZoneCards(const FString& UnityRoot, FString& Error);
    bool BakeSecondarySafetyPlacards(const FString& UnityRoot, FString& Error);
    bool BakeStationPaperFullSwaps(const FString& UnityRoot, FString& Error);
    bool BakeKeyTagNo(const FString& PayloadRoot, FString& Error);
    bool BakeExitSign(const FString& PayloadRoot, FString& Error);
    bool BakeStationPaperZhHans(const FString& UnityRoot, const FString& MipPayload, FString& Error);
}
#endif
