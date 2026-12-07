#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStairExitPlate.hpp"

namespace FrontRoomsStairExitPlateData
{
    FString DefaultRoot();

    struct FSource
    {
        frontrooms::migration::stair_exit_plate::Slot Slot;
        TArray<frontrooms::migration::stair_exit_plate::Rgba> Albedo;
        TArray<uint8> Height, Engraving, Atlas;

        // The caller chooses when to run Bake. It only reads owned bytes and has no UObject requirements.
        frontrooms::migration::stair_exit_plate::Art View() const;
        static TOptional<FSource> Load(const FString& Root, const FString& Language, FString& Error);
    };
}
