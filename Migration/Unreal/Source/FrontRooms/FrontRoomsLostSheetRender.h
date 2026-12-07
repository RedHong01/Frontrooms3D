#pragma once

#include "CoreMinimal.h"
#include "Tasks/Task.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsLostSheetPrintBc1.hpp"

class UTexture2D;

namespace FrontRoomsLostSheetRender
{
    namespace Paper = frontrooms::migration::lost_sheet_print;
    struct FAtlasData;
    TSharedPtr<const FAtlasData, ESPMode::ThreadSafe> LoadAtlas();

    struct FSheetKey
    {
        uint64 Token = 0;
        FIntPoint OwnerChunk = FIntPoint::ZeroValue;
        int32 OwnerRevision = 0;
        bool operator==(const FSheetKey&) const = default;
    };

    struct FTextureData
    {
        int32 Width = 0, Height = 0;
        std::vector<size_t> Offsets;
        std::vector<uint8> Bytes;
    };

    struct FTextures
    {
        FTextureData Print;
        FTextureData Glow;
        bool bBC1 = false;
    };

    struct FUploaded
    {
        TStrongObjectPtr<UTexture2D> Print;
        TStrongObjectPtr<UTexture2D> Glow;
    };

    enum class ECompletion : uint8 { Idle, Painting, Dropped, Failed, Ready };

    // Owned by the lost-help component, never captured by its worker. The
    // consumed key must still name the intended mount and current chunk revision.
    class FPrintJob
    {
    public:
        bool Begin(const FSheetKey& Key, const Paper::Plan& Plan, TSharedRef<const FAtlasData, ESPMode::ThreadSafe> Atlas,
            int32 Tier, bool bUseBC1);
        void Invalidate();
        ECompletion Consume(const FSheetKey& CurrentKey, FTextures& Result);

    private:
        FSheetKey Key;
        UE::Tasks::TTask<TUniquePtr<FTextures>> Task;
        bool bDiscard = false;
    };

    bool DesktopBC1Available();
    bool Upload(const FTextures& Data, FUploaded& Textures);
}
