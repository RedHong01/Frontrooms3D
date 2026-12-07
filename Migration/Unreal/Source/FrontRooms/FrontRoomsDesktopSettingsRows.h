#pragma once

#include "CoreMinimal.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"

namespace FrontRoomsDesktopSettingsPrompt { struct FState; }

namespace FrontRoomsDesktopSettingsRows
{
    class SSettingRow;

    struct FFocus
    {
        TWeakPtr<SSettingRow> Row;
        TWeakPtr<SSettingRow> Highlighted;
        TArray<TWeakPtr<SSettingRow>> Order;
        bool bArmed = true;
        FSimpleDelegate BeforeOpen;
    };

    struct FChoice
    {
        FText Word;
        FText Note;
        FName Tag;
        TAttribute<bool> Selected;
        FOnClicked Click;
        TAttribute<FText> DynamicWord;

        FText Label() const { return DynamicWord.Get(Word); }
    };

    TSharedRef<SWidget> Section(FText Word, TSharedPtr<FFocus> CostColumn = {});
    TSharedRef<SWidget> Segments(TSharedRef<FFocus> Focus, FText Word, TAttribute<FText> Sentence, TArray<FChoice> Choices,
        int32 Default, bool bMono = false, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0);
    TSharedRef<SWidget> Control(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        TSharedRef<SWidget> Body, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0);
    TSharedRef<SWidget> Slider(FName Tag, int32 Intervals, TAttribute<float> Value, TAttribute<FText> Text,
        FOnFloatValueChanged Changed);
    TSharedRef<SWidget> Switch(FName Tag, TAttribute<bool> Value, FOnClicked Click);
    TSharedRef<SWidget> SwitchRow(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        FName ButtonTag, TAttribute<bool> Value, TFunction<void(bool)> Set, bool bDefault = false,
        FText OffNote = {}, FText OnNote = {}, int32 Cost = 0);
    TSharedRef<SWidget> SliderRow(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        FName SliderTag, TArray<FChoice> Stops, TArray<float> Positions, int32 Default);
    float TargetHeight(const SWidget& Widget);
    void CloseCurrent(FFocus& Focus);
    bool SetExpandedAtCorner(SWidget& Widget, bool bReturnToRow);
    bool ReadPrompt(const SWidget& Widget, FrontRoomsDesktopSettingsPrompt::FState& State);
    FName FocusedPhoneRow(const SWidget& Widget);
    bool FocusedPadPreview(const SWidget& Widget);
    bool StepPhoneRow(SWidget& Widget, FName Row, int32 Direction);
    bool IsExpanded(const SWidget& Widget);
    bool CloseExpanded(SWidget& Widget);
    void SetDividerTick(SWidget& Widget, float Tick, float CardOpacity);
}
