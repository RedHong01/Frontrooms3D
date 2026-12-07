#pragma once

#if WITH_EDITOR
#include "CoreMinimal.h"

struct FSoftObjectPath;
class UTexture2D;

namespace FrontRoomsPrintAssets
{
    bool Generate();
    UTexture2D* CommitAuthored2DMips(const UTexture2D& Stock, const FSoftObjectPath& Destination,
        const TArray64<uint8>& BgraMips, int32 NumMips, const FString& Identity, FString& Error);
}
#endif
