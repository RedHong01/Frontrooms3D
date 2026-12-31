#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStairExitPlate.hpp"
#include "../../../UnrealCore/FrontRoomsStairPlateGeometry.hpp"

namespace FrontRoomsStairExitPlateData
{
    using EPlate = frontrooms::migration::stair_plates::Plate;

    FString DefaultRoot();

    // The art of a plate that is made in play. ExitDoor says where the EXIT leads, IdSign and IdSignFar which landing this is,
    // LetterA which stair is behind the door.
    struct FSource
    {
        struct FText
        {
            frontrooms::migration::stair_exit_plate::Slot Slot;
            TArray<uint8> Atlas;
        };
        int32 SheetWidth = 0, SheetHeight = 0;
        float PixelsPerMm = 0;
        TArray<FText> Texts;
        TArray<frontrooms::migration::stair_exit_plate::Rgba> Albedo;
        TArray<uint8> Height, Engraving;

        // The caller chooses when to run Bake. It only reads owned bytes and has no UObject requirements.
        frontrooms::migration::stair_exit_plate::Art View() const;
        static TOptional<FSource> Load(const FString& Root, const FString& Language, EPlate Plate, FString& Error);
    };
}
