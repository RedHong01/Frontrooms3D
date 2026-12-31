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
        TAttribute<FText> DynamicNote;
        /** For a choice that comes and goes. A click on it leaves the focus with the row, which stays. */
        TAttribute<bool> Shown;

        FText Label() const { return DynamicWord.Get(Word); }
        FText Caption() const { return DynamicNote.Get(Note); }
    };

    /** The default of a row that has none: nothing marks a change, and Backspace leaves it alone. */
    constexpr int32 NoDefault = -2;

    /** One value of a list too long to lay out: ‹ value ›. */
    struct FPicker
    {
        FName Tag;
        /** The value, the widest it can be, and the line under it. */
        TAttribute<FText> Value, Widest, Note;
        TFunction<bool(int32)> CanStep;
        TFunction<void(int32)> Step;
    };

    TSharedRef<SWidget> Section(FText Word, TSharedPtr<FFocus> CostColumn = {});
    TSharedRef<SWidget> Segments(TSharedRef<FFocus> Focus, FText Word, TAttribute<FText> Sentence, TArray<FChoice> Choices,
        TAttribute<int32> Default, bool bMono = false, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0);
    TSharedRef<SWidget> Control(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        TSharedRef<SWidget> Body, TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0);
    TSharedRef<SWidget> Switch(FName Tag, TAttribute<bool> Value, FOnClicked Click);
    TSharedRef<SWidget> SwitchRow(TSharedRef<FFocus> Focus, FText Word, TAttribute<FText> Sentence,
        FName ButtonTag, TAttribute<bool> Value, TFunction<void(bool)> Set, bool bDefault = false,
        FText OffNote = {}, FText OnNote = {}, int32 Cost = 0);
    TSharedRef<SWidget> SliderRow(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        FName SliderTag, TArray<FChoice> Stops, TArray<float> Positions, TAttribute<int32> Default,
        TAttribute<EVisibility> Visibility = EVisibility::Visible, int32 Cost = 0);
    TSharedRef<SWidget> PickerRow(TSharedRef<FFocus> Focus, FText Word, TAttribute<FText> Sentence, FPicker Picker,
        TAttribute<EVisibility> Visibility = EVisibility::Visible);
    /** A row that does something. One note, no wider than WidestNote, stands under its choices, and Verb is its word in the prompt line. */
    TSharedRef<SWidget> ActionRow(TSharedRef<FFocus> Focus, TAttribute<FText> Word, TAttribute<FText> Sentence, TArray<FChoice> Choices,
        TAttribute<FText> Note, FText WidestNote, const TCHAR* Verb);
    /** While this is true the row still opens and can be read, but nothing on it changes, and its control is dim. */
    void SetLocked(SWidget& Widget, TAttribute<bool> Locked);
    /** Opens a row and gives it the player's focus, if it does not have them already. */
    void Hold(SWidget& Widget, uint32 User);
    float TargetHeight(const SWidget& Widget);
    void CloseCurrent(FFocus& Focus);
    bool SetExpandedAtCorner(SWidget& Widget, bool bReturnToRow);
    bool ReadPrompt(const SWidget& Widget, FrontRoomsDesktopSettingsPrompt::FState& State);
    FName FocusedPhoneRow(const SWidget& Widget);
    bool FocusedPadPreview(const SWidget& Widget);
    bool StepPhoneRow(SWidget& Widget, FName Row, int32 Direction);
    bool IsExpanded(const SWidget& Widget);
    /** Which of a row's choices is on, or INDEX_NONE. */
    int32 SelectedChoice(const SWidget& Widget);
    bool CloseExpanded(SWidget& Widget);
    void SetDividerTick(SWidget& Widget, float Tick, float CardOpacity);
}
