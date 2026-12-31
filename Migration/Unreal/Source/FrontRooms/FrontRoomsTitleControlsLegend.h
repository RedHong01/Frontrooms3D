#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "../../../UnrealCore/FrontRoomsTitlePromptMotion.hpp"

#include <array>

struct FGeometry;
class APlayerController;
class FSlateWindowElementList;

namespace FrontRoomsTitleControlsLegend
{
    enum class EInputDevice : uint8
    {
        KeyboardMouse,
        Xbox,
        PlayStation,
        Nintendo
    };

    FString GetUseKey(EInputDevice Device, const APlayerController* Player = nullptr);
    FString GetBackKey(EInputDevice Device, const APlayerController* Player = nullptr);
    std::array<FString, 5> MakePairs(FStringView Language, EInputDevice Device,
        const APlayerController* Player = nullptr); // Move, look, sprint, slow, use.

    using FMotion = frontrooms::migration::title_prompt::Motion;

    struct FComposition
    {
        std::array<FString, 2> Words;
        FSlateFontInfo Font;
        FMotion::Widths Widths{};
    };

    FComposition Compose(FStringView Language, bool bDoorLesson, EInputDevice Device,
        const APlayerController* Player = nullptr);
    int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FComposition& Composition, const FMotion::Frame& Pose);
    /** One line of the legend, Row line heights under the controls. */
    int32 PaintRow(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FString& Words, const FSlateFontInfo& Font, const frontrooms::migration::title_prompt::Row& Pose, int32 Row);
}
