#pragma once

#include "CoreMinimal.h"

class APlayerController;
class SWidget;

namespace FrontRoomsHandheldSettingsRows
{
    class FGroup;
    struct FOption
    {
        int32 Value;
        FText Name;
        FText Note;
    };
    TSharedRef<FGroup> Make(APlayerController& Player);
    float PointScale(const TSharedRef<FGroup>& Group);
    TFunction<FName()> QueryActiveRow(const TSharedRef<FGroup>& Group);
    TFunction<bool()> BindBack(const TSharedRef<FGroup>& Group);
    void OnRowOpening(const TSharedRef<FGroup>& Group, TFunction<bool()> CloseSibling);
    void OnPhonePreview(const TSharedRef<FGroup>& Group, TFunction<void(FName)> Open);
    TSharedRef<SWidget> ValueLabel(const TSharedRef<FGroup>& Group, FText Name, bool bMono = false);
    TSharedRef<SWidget> Switch(const TSharedRef<FGroup>& Group, TFunction<bool()> Read,
        TFunction<void(bool)> Save, FName Tag = NAME_None, TOptional<bool> Default = {},
        FText OffNote = {}, FText OnNote = {});
    TSharedRef<SWidget> Segments(const TSharedRef<FGroup>& Group, TConstArrayView<FOption> Options,
        TFunction<int32()> Read, TFunction<void(int32)> Save, FName Tag = NAME_None, bool bMono = false, int32 Default = INDEX_NONE);
    TSharedRef<SWidget> Slider(const TSharedRef<FGroup>& Group, TConstArrayView<FOption> Options,
        int32 Default, TFunction<int32()> Read, TFunction<void(int32)> Save, FName Tag = NAME_None);
    TSharedRef<SWidget> Action(const TSharedRef<FGroup>& Group, FText Label, FText ArmedLabel,
        TFunction<bool()> IsArmed, TFunction<void()> Click, FName Tag);
    void SetFrameTrace(const TSharedRef<SWidget>& Meter, const TSharedRef<SWidget>& Trace);
    TSharedRef<SWidget> Header(const TSharedRef<FGroup>& Group, FText Name);
    TSharedRef<SWidget> Row(const TSharedRef<FGroup>& Group, FText Name, FText Description,
        const TSharedRef<SWidget>& Value, float FixedValueWidth = 0.f, FName ActiveTag = NAME_None);
}
