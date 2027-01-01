#include "FrontRoomsDesktopControlsSettings.h"
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopSettingsPadInput.h"
#include "FrontRoomsDesktopSettingsPreview.h"
#include "FrontRoomsDesktopSettingsPrompt.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsDisplaySettings.h"
#include "FrontRoomsCampaign.h"

#include "Brushes/SlateNoResource.h"
#include "Containers/Ticker.h"
#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsLanguageSettings.h"
#include "FrontRoomsLanguagePreview.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsLookSettings.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/UserInterfaceSettings.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsThreatReadout.h"
#include "FrontRoomsSettingsPhonePreview.h"
#include "FrontRoomsSoundSettings.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsWindowFocus.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsHandheldSettingsFrame.h"
#include "FrontRoomsHandheldSettingsPreview.h"
#include "FrontRoomsHandheldSettingsPhoneCard.h"
#include "FrontRoomsHandheldGraphics.h"
#include "FrontRoomsHandheldSettingsRows.h"
#include "FrontRoomsTouchHud.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsInput.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"
#include "../../../UnrealCore/FrontRoomsSettingsSheetMotion.hpp"
#include "GameFramework/GameUserSettings.h"
#include "HDRHelper.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr auto Controls = TEXT("FrontRooms.Controls");
    constexpr auto Assist = TEXT("FrontRooms.Assist");
    constexpr auto Comfort = TEXT("FrontRooms.Comfort");
    constexpr auto Phone = TEXT("FrontRooms.Phone");

    EFrontRoomsPhoneScreenTone ReadPhoneScreenTone()
    {
        int32 Value = 0;
        if (GConfig) GConfig->GetInt(Phone, TEXT("Screen"), Value, GGameUserSettingsIni);
        return static_cast<EFrontRoomsPhoneScreenTone>(FMath::Clamp(Value, 0, 2));
    }

    int32 ReadPhoneTextPercent()
    {
        int32 Value = 100;
        if (GConfig && GConfig->GetInt(Phone, TEXT("TextPercent"), Value, GGameUserSettingsIni))
            return FMath::Clamp(Value, 100, 200);
#if PLATFORM_IOS
        return FrontRoomsTouchDisplay::PreferredBodyPointSize() / 17.f > 1.001f ? 200 : 100;
#else
        return 100;
#endif
    }

    bool ReadBool(const TCHAR* Section, const TCHAR* Key, bool bValue = false)
    {
        if (GConfig) GConfig->GetBool(Section, Key, bValue, GGameUserSettingsIni);
        return bValue;
    }

    void SaveBool(const TCHAR* Section, const TCHAR* Key, bool bValue)
    {
        if (!GConfig) return;
        GConfig->SetBool(Section, Key, bValue, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    IConsoleVariable* CameraMotionSetting()
    {
        return IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    }

    int32 SnapCameraMotion(int32 Percent)
    {
        return Percent <= 25 ? 0 : Percent < 75 ? 50 : 100;
    }

    float ReadLookScale()
    {
        float Scale = 1.f;
        if (GConfig) GConfig->GetFloat(Controls, TEXT("LookScale"), Scale, GGameUserSettingsIni);
        return FMath::Clamp(Scale, .5f, 2.f);
    }

    FText SettingsText(const FText& English)
    {
        return FText::FromString(FrontRoomsPhoneText::Translate(English.ToString(), FrontRoomsPhoneText::Language()));
    }

    TSharedRef<SWidget> Label(const FText& Text, int32 Size = 14)
    {
        return SNew(STextBlock).Text_Lambda([Text] { return SettingsText(Text); })
            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size))
            .ColorAndOpacity(FLinearColor(.957f, .945f, .91f));
    }

    using FrontRoomsTouchDisplay::EControlPreference;
    using FrontRoomsTouchDisplay::EGyroLookMode;

    TSharedRef<SWidget> Toggle(const FText& Text, TFunction<bool()> Read, TFunction<void(bool)> Write)
    {
        return SNew(SCheckBox)
            .IsChecked_Lambda([Read] { return Read() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged_Lambda([Write](ECheckBoxState State) { Write(State == ECheckBoxState::Checked); })
            [
                Label(Text)
            ];
    }
}

class SFrontRoomsPauseSettingsPages final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFrontRoomsPauseSettingsPages) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        ChildSlot[SAssignNew(Layers, SOverlay)];
    }

    enum class EOpening { Instant, Desktop, DesktopWithHeader, Handheld };

    void AttachDesktopPicture(const TSharedRef<SWidget>& Widget)
    {
        DesktopPicture = Widget;
        PlaceDesktopPicture(PicturePose, Incoming.bGraphicsPicture);
    }

    void AttachDesktopCorner(const TSharedRef<SWidget>& Corner,
        const TSharedRef<SWidget>& SheetFooter, const TSharedRef<SWidget>& BoardFooter)
    {
        DesktopCorner = Corner;
        DesktopSheetFooter = SheetFooter;
        DesktopBoardFooter = BoardFooter;
        AnimateDesktopDetail(FPlatformTime::Seconds());
    }
    void AttachDesktopPhone(const TSharedRef<SWidget>& Widget) { DesktopPhone = Widget; }
    float DesktopCornerOpacity() const { return CornerOpacity; }
    const auto& DesktopCornerSwap() const { return CornerSwap; }

    bool HasDesktopControlBoard(bool bFold = false)
    {
        return Incoming.DesktopControlBoard && Incoming.DesktopControlBoard(bFold);
    }

    TSharedPtr<SWidget> ActiveControlBoard() const
    {
        using namespace FrontRoomsDesktopControlsSettings;
        for (const auto& Row : Incoming.Rows)
            if (Row.Content && Prompt(*Row.Content) != EPrompt::Closed) return Row.Content;
        return {};
    }

    FrontRoomsDesktopControlsSettings::FDefaultsState ControlDefaults() const
    {
        using namespace FrontRoomsDesktopControlsSettings;
        const auto Board = ActiveControlBoard();
        return Board ? Defaults(*Board) : CornerSwap.IsSet() ? LeavingDefaults : FDefaultsState{};
    }

    using ECorner = FrontRoomsDesktopSettingsPrompt::ECorner;

    void SetDesktopCornerButtons(const TSharedPtr<SButton>& EndRun, const TSharedPtr<SButton>& Resume)
    {
        CornerEnd = EndRun;
        CornerResume = Resume;
    }

    /** Gives the keys back to the first row, unless something on the sheet still has them. */
    void TakeFocus()
    {
        if (bDesktopDeal && Incoming.Panel && !Incoming.Panel->HasFocusedDescendants() && FocusedCorner() == ECorner::None)
            bFocusDesktopSetting = true;
    }

    ECorner FocusedCorner(TOptional<uint32> User = {}) const
    {
        if (!Incoming.Panel || bFocusDesktopSetting) return ECorner::None;
        const auto Focused = [User](const TWeakPtr<SButton>& Control)
        {
            const auto Button = Control.Pin();
            return Button && (User.IsSet() ? Button->HasUserFocus(User.GetValue()).IsSet() : Button->HasAnyUserFocus().IsSet());
        };
        if (Focused(CornerResume)) return ECorner::Resume;
        return Focused(CornerEnd) ? ECorner::EndRun : ECorner::None;
    }

    bool HasLastDesktopRowFocus(uint32 User) const
    {
        const auto Row = LastDesktopSetting();
        return Row && (Row->HasUserFocus(User).IsSet() || Row->HasUserFocusedDescendants(User));
    }

    bool MoveDesktopCorner(uint32 User, FIntPoint Move)
    {
        const auto Focused = FocusedCorner(User);
        auto& Slate = FSlateApplication::Get();
        if (Focused == ECorner::None)
        {
            if (Move.Y <= 0 || !HasLastDesktopRowFocus(User)) return false;
            const auto Last = LastDesktopSetting();
            const auto Resume = CornerResume.Pin();
            if (Resume && FrontRoomsDesktopSettingsRows::SetExpandedAtCorner(*Last, false))
            {
                HasExpandedDesktopRow(true);
                Slate.SetUserFocus(User, Resume, EFocusCause::Navigation);
            }
            return true;
        }

        if (Move.Y < 0)
        {
            if (const auto Last = LastDesktopSetting(); Last && Slate.SetUserFocus(User, Last, EFocusCause::Navigation))
                FrontRoomsDesktopSettingsRows::SetExpandedAtCorner(*Last, true);
        }
        else if (Move.X != 0)
        {
            const auto Button = Move.X < 0 ? CornerEnd.Pin() : CornerResume.Pin();
            if (Button) Slate.SetUserFocus(User, Button, EFocusCause::Navigation);
        }
        return true;
    }

    /** While GRAPHICS asks whether to keep a new screen, nothing else on the sheet answers. */
    bool HoldsDisplayQuestion() const { return Incoming.bGraphicsPicture && FrontRoomsDisplaySettings::IsAsking(); }

    FrontRoomsDesktopSettingsPrompt::FState DesktopPrompt() const
    {
        using namespace FrontRoomsDesktopControlsSettings;
        FrontRoomsDesktopSettingsPrompt::FState State;
        if (HoldsDisplayQuestion())
        {
            FrontRoomsDisplaySettings::ReadPrompt(State);
            return State;
        }
        State.Corner = FocusedCorner();
        if (State.Corner != ECorner::None) return State;
        if (const auto Board = ActiveControlBoard())
        {
            const auto Mode = Prompt(*Board);
            State.bControlBoard = true;
            State.bControlPad = IsControllerBoard(*Board);
            State.bControlListening = Mode == EPrompt::Listening;
            State.bControlSwap = Mode == EPrompt::Swap;
            State.bControlDefaultsEnabled = Defaults(*Board).bEnabled;
            return State;
        }
        for (const auto& Row : Incoming.Rows)
        {
            if (!Row.Content) continue;
            if (FrontRoomsDesktopSettingsRows::ReadPrompt(*Row.Content, State)) return State;
            if (!Row.Content->HasAnyUserFocus().IsSet() && !Row.Content->HasFocusedDescendants()) continue;

            const FName RowTag = Row.Content->GetTag();
            if (RowTag == TEXT("FrontRooms.Pause.Row.Language"))
            {
                State.bLanguageGrid = FrontRoomsLanguageSettings::DesktopExpanded(*Row.Content);
                State.Confirm = FrontRoomsLanguageSettings::DesktopHighlightsOtherLanguage(*Row.Content)
                    ? TEXT("SET") : TEXT("OPEN");
                State.bCanStep = true;
                State.bConfirmEnabled = true;
                return State;
            }
            if (RowTag == TEXT("FrontRooms.Pause.Row.Page"))
            {
                State.Confirm = TEXT("OPEN");
                State.bConfirmEnabled = true;
                return State;
            }
        }
        return State;
    }

    void SetHandheldPreviews(TFunction<FName()> PhoneRow, TFunction<FString()> Language)
    {
        HandheldActiveRow = MoveTemp(PhoneRow);
        HandheldPreviewLanguage = MoveTemp(Language);
    }

    FName CurrentHandheldPhoneRow() const { return HandheldActiveRow ? HandheldActiveRow() : NAME_None; }
    FString CurrentHandheldLanguage() const { return HandheldPreviewLanguage ? HandheldPreviewLanguage() : FString(); }

    bool HasFocusedPadPreview() const
    {
        return Incoming.Rows.ContainsByPredicate([](const FRow& Row)
        {
            return Row.Content && FrontRoomsDesktopSettingsRows::FocusedPadPreview(*Row.Content);
        });
    }

    FName FocusedDesktopPhoneRow() const
    {
        for (const auto& Row : Incoming.Rows)
        {
            if (Row.Content)
            {
                const FName Focused = FrontRoomsDesktopSettingsRows::FocusedPhoneRow(*Row.Content);
                if (!Focused.IsNone()) return Focused;
            }
        }
        return NAME_None;
    }

    bool StepDesktopPhoneRow(FName PhoneRow, int32 Step) const
    {
        for (const auto& Row : Incoming.Rows)
            if (Row.Content && FrontRoomsDesktopSettingsRows::StepPhoneRow(*Row.Content, PhoneRow, Step)) return true;
        return false;
    }

    FString DesktopPreviewLanguage() const
    {
        for (const auto& Row : Incoming.Rows)
        {
            if (!Row.Content) continue;
            FString Code = FrontRoomsLanguageSettings::PreviewLanguage(*Row.Content);
            if (!Code.IsEmpty()) return Code;
        }
        return {};
    }

    bool HasExpandedDesktopRow(bool bFold = false)
    {
        for (const auto& Row : Incoming.Rows)
        {
            if (!Row.Content) continue;
            if (FrontRoomsLanguageSettings::DesktopExpanded(*Row.Content))
                return bFold ? FrontRoomsLanguageSettings::CloseDesktop(*Row.Content) : true;
            if (FrontRoomsDesktopSettingsRows::IsExpanded(*Row.Content))
                return bFold ? FrontRoomsDesktopSettingsRows::CloseExpanded(*Row.Content) : true;
        }
        return false;
    }

    void Deal(const TArray<TSharedRef<SWidget>>& Rows, int32 InDirection, bool bReduceMotion,
        EOpening Opening = EOpening::Instant, TFunction<bool(bool)> DesktopControls = {},
        APlayerController* Player = nullptr, bool bGraphicsPicture = false)
    {
        const double Now = FPlatformTime::Seconds();
        const float Delta = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetDeltaTime() : 0.f;
        if (Incoming.Panel) Apply(Now);
        if (Incoming.bFollowFocus && ActiveControlBoard())
        {
            LeavingDefaults = ControlDefaults();
            CornerSwapAt = frontrooms::migration::settings_sheet::PressTime(Now, Delta);
        }
        PrepareDesktopDeparture();
        if (Outgoing.Panel) Layers->RemoveSlot(Outgoing.Layer.ToSharedRef());
        Outgoing = MoveTemp(Incoming);
        LeavingPicturePose = PicturePose;
        bDesktopDeal = Opening == EOpening::Desktop || Opening == EOpening::DesktopWithHeader;
        bOpeningDeal = bDesktopDeal && !Outgoing.Panel;
        Incoming = {};
        Incoming.DesktopControlBoard = MoveTemp(DesktopControls);
        Incoming.bGraphicsPicture = bGraphicsPicture;
        Incoming.bHandheld = Opening == EOpening::Handheld;
        Incoming.bFollowFocus = Opening == EOpening::Desktop || Opening == EOpening::DesktopWithHeader;
        if (Outgoing.Panel)
        {
            Outgoing.Panel->SetVisibility(EVisibility::HitTestInvisible);
            for (FRow& Row : Outgoing.Rows)
            {
                Row.StartOffset = Row.Offset;
                Row.StartOpacity = Row.Opacity;
                if (bDesktopDeal)
                {
                    Row.ShowFocusRail(false);
                    Row.Set(Row.Offset, Row.Opacity);
                }
            }
        }

        static const FScrollBoxStyle DesktopScroll = FScrollBoxStyle(FCoreStyle::Get().GetWidgetStyle<FScrollBoxStyle>(TEXT("ScrollBox")))
            .SetTopShadowBrush(FSlateNoResource()).SetBottomShadowBrush(FSlateNoResource())
            .SetVerticalScrolledContentPadding(FMargin(0.f));
        const auto Items = SNew(SVerticalBox);
        Incoming.Panel = SNew(SScrollBox)
            .Tag(TEXT("FrontRooms.Pause.SettingsScroll"))
            .Style(bDesktopDeal ? &DesktopScroll : &FCoreStyle::Get().GetWidgetStyle<FScrollBoxStyle>(TEXT("ScrollBox")))
            .Clipping(Opening == EOpening::Handheld ? EWidgetClipping::Inherit : EWidgetClipping::ClipToBounds)
            .ScrollBarVisibility(Opening == EOpening::Instant ? EVisibility::Visible : EVisibility::Collapsed)
            .ConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible)
            .ScrollWhenFocusChanges(Incoming.bFollowFocus ? EScrollWhenFocusChanges::NoScroll : EScrollWhenFocusChanges::InstantScroll)
            .OnUserScrolled_Lambda([this](float Offset)
            {
                Incoming.ScrollTarget = Offset;
                Incoming.ScrollAt = -1.;
            })
            + SScrollBox::Slot().Padding(0.f, Incoming.bFollowFocus ? DesktopListTopPadding : 0.f)[Items];
        for (const auto& Content : Rows)
        {
            auto& Row = Incoming.Rows.AddDefaulted_GetRef();
            Row.Content = Content;
            Row.Widget = SNew(SBox)[Content];
            const FName ContentTag = Content->GetTag();
            const bool bMeasuredHandheld = Incoming.bHandheld &&
                (ContentTag == TEXT("FrontRooms.Pause.HandheldMeasuredRow") || ContentTag == TEXT("FrontRooms.Pause.HandheldSection"));
            const bool bMeasuredDesktop = Opening != EOpening::Handheld &&
                (ContentTag == TEXT("FrontRooms.Pause.Row.Setting") || ContentTag == TEXT("FrontRooms.Pause.Row.Section") ||
                    ContentTag == TEXT("FrontRooms.Pause.Row.Language"));
            const bool bFullWidthDesktop = Opening != EOpening::Handheld &&
                ContentTag == TEXT("FrontRooms.Pause.Row.Page");
            if (bDesktopDeal && (bMeasuredDesktop || bFullWidthDesktop))
            {
                Row.FocusRail = FindSettingsPart(Content, TEXT("FrontRooms.Pause.Row.FocusRail"));
                Row.ShowFocusRail(false);
            }
            if (bMeasuredHandheld)
                Row.HandheldDivider = StaticCastSharedPtr<SImage>(FindSettingsPart(Content, TEXT("FrontRooms.Pause.HandheldDivider")));
            if (bMeasuredDesktop)
            {
                const TWeakObjectPtr<APlayerController> Owner(Player);
                Row.Widget->SetWidthOverride(TAttribute<FOptionalSize>::CreateLambda([Owner]
                {
                    return FOptionalSize(FrontRoomsDesktopSettingsFrame::ListWidth(Owner.Get()));
                }));
            }
            Row.VerticalPadding = bMeasuredHandheld || bMeasuredDesktop || bFullWidthDesktop ? 0.f : 9.f;
            Items->AddSlot().AutoHeight().HAlign(bMeasuredDesktop ? HAlign_Left : HAlign_Fill)
                .Padding(0.f, Row.VerticalPadding)[Row.Widget.ToSharedRef()];
        }
        if (bDesktopDeal)
        {
            Incoming.Layer = SNew(SConstraintCanvas)
                + SConstraintCanvas::Slot().Expose(Incoming.Bounds).Anchors(FAnchors(0.f, 0.f, 1.f, 1.f))
                .Alignment(FVector2D::ZeroVector).Offset(FMargin(0.f))[Incoming.Panel.ToSharedRef()];
        }
        else Incoming.Layer = Incoming.Panel;
        Layers->AddSlot()[Incoming.Layer.ToSharedRef()];

        // On both opening and group changes, the heading shares the first setting's beat.
        HeaderBias = Opening == EOpening::DesktopWithHeader && Rows.Num() > 1 ? 1 : 0;
        const bool bLeadingHandheldSection = Incoming.bHandheld && Rows.Num() > 1 &&
            Rows[0]->GetTag() == TEXT("FrontRooms.Pause.HandheldSection");
        Incoming.HandheldSlotBias = bLeadingHandheldSection ? 1 : 0;
        SlotBias = bDesktopDeal ? HeaderBias : Incoming.HandheldSlotBias;
        Direction = !bOpeningDeal && InDirection < 0 ? -1 : 1;
        bFocusDesktopSetting = bDesktopDeal;
        bReduced = bReduceMotion;
        Stagger = frontrooms::migration::settings_sheet::CardStep(Rows.Num() - 1 - SlotBias, bReduced);
        if (Outgoing.Panel && !Outgoing.bLeavesAsDesktopBoard && !bReduced &&
            (bDesktopDeal || (Incoming.bHandheld && Player)))
            AssignExitBeats(*Items, Player);
        Start = bDesktopDeal || Incoming.bHandheld ? frontrooms::migration::settings_sheet::PressTime(Now, Delta)
            : Outgoing.Panel ? Now : -1.;
        Apply(Now);
        if (bDesktopDeal) AnimateDesktopDetail(Now);
        EnsureTimer();
    }

    void Close(double Now, float Delta, bool bReduceMotion)
    {
        Apply(Now);
        CornerSwapAt = -1.;
        CornerSwap.Reset();
        RemovePage(Outgoing);
        RemovePage(ClosingRows);
        PrepareDesktopDeparture();
        ClosingRows = MoveTemp(Incoming);
        LeavingPicturePose = PicturePose;
        Incoming = {};
        Start = CloseStart = -1.;
        if (!ClosingRows.Panel) return;

        ClosingRows.Panel->SetVisibility(EVisibility::HitTestInvisible);
        ClosingRows.Panel->SetTag(TEXT("FrontRooms.Pause.ClosingSettingsScroll"));
        for (auto& Row : ClosingRows.Rows)
        {
            Row.StartOffset = Row.Offset;
            Row.StartOpacity = Row.Opacity;
            if (ClosingRows.bFollowFocus)
            {
                Row.ShowFocusRail(false);
                Row.Set(Row.Offset, Row.Opacity);
            }
        }
        CloseStart = Now - FMath::Clamp(double(Delta), 0., 1. / 60.);
        CloseSlotBias = ClosingRows.bHandheld ? ClosingRows.HandheldSlotBias : HeaderBias;
        int32 LastSlot = FMath::Max(0, ClosingRows.Rows.Num() - 1 - CloseSlotBias);
        if (ClosingRows.bLeavesAsDesktopBoard) LastSlot = 0;
        else if (ClosingRows.bHandheld || ClosingRows.bFollowFocus)
        {
            LastSlot = 0;
            for (int32 Index = 0; Index < ClosingRows.Rows.Num(); ++Index)
                if (ClosingRows.Rows[Index].StartOpacity > .003f)
                    LastSlot = FMath::Max(LastSlot, Index - CloseSlotBias);
        }
        bCloseReduced = bReduceMotion;
        CloseStep = bCloseReduced ? 0. : FMath::Min(.008, .04 / FMath::Max(1, LastSlot));
        CloseDuration = bCloseReduced ? .06 : .05 + LastSlot * CloseStep;
        ApplyClose(Now);
        EnsureTimer();
    }

    void Tick(const FGeometry& Geometry, double Now, float Delta) override
    {
        SCompoundWidget::Tick(Geometry, Now, Delta);
        FollowFocus(Now);
        if (!bTimerActive) FocusDesktopSetting();
        if (bDesktopDeal) AnimateDesktopDetail(FPlatformTime::Seconds());
    }

    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
    {
        const int32 ChildrenLayer = SCompoundWidget::OnPaint(Args, Geometry, CullingRect, Out, Layer, Style, bParentEnabled);
        if (!bDesktopDeal || Start < 0. || !Incoming.Panel) return ChildrenLayer;

        int32 First = INDEX_NONE;
        float Top = DesktopListTopPadding - Incoming.Panel->GetScrollOffset();
        for (int32 Index = 0; Index < Incoming.Rows.Num(); ++Index)
        {
            const FRow& Row = Incoming.Rows[Index];
            if (Row.Content->GetVisibility() == EVisibility::Collapsed) continue;
            const float Height = Row.Widget->GetDesiredSize().Y + 2.f * Row.VerticalPadding;
            if (Row.FocusRail.IsValid() && Row.Content->GetVisibility().IsVisible())
            {
                if (First == INDEX_NONE) First = Index;
                const bool bFocused = Row.Content->HasAnyUserFocus().IsSet() || Row.Content->HasFocusedDescendants();
                if (bFocused || (bFocusDesktopSetting && Index == First))
                {
                    // The entering sheet waits for its first row; a tab change marks the target on the press frame.
                    namespace Sheet = frontrooms::migration::settings_sheet;
                    const double Age = FPlatformTime::Seconds() - Start;
                    const double Landed = bReduced ? .12 : Sheet::CardEntryDelay +
                        FMath::Max(0, Index - SlotBias) * Stagger + Sheet::CardEntryTravel;
                    if (bOpeningDeal && Index == First && Age < Landed) return ChildrenLayer;
                    const float RailHeight = Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Setting") ? Height : 48.f;
                    const double Y = FMath::Max(0., double(Top));
                    const double Bottom = FMath::Min(Geometry.GetLocalSize().Y, double(Top + RailHeight));
                    if (Bottom <= Y) return ChildrenLayer;
                    FSlateDrawElement::MakeBox(Out, ChildrenLayer + 1,
                        Geometry.ToPaintGeometry(FVector2D(4., Bottom - Y), FSlateLayoutTransform(FVector2D(0., Y))),
                        FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None,
                        FLinearColor(FColor(244, 223, 59)) * Style.GetColorAndOpacityTint());
                    return ChildrenLayer + 1;
                }
            }
            Top += Height;
        }
        return ChildrenLayer;
    }

private:
    static TSharedPtr<SWidget> FindSettingsPart(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (Widget->GetTag() == Tag) return Widget;
        FChildren* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
            if (auto Part = FindSettingsPart(Children->GetChildAt(Index), Tag)) return Part;
        return {};
    }

    struct FRow
    {
        TSharedPtr<SBox> Widget;
        TSharedPtr<SWidget> Content;
        TWeakPtr<SWidget> FocusRail;
        TWeakPtr<SImage> HandheldDivider;
        float Offset = 0.f, Opacity = 1.f;
        float StartOffset = 0.f, StartOpacity = 1.f;
        float VerticalPadding = 0.f;
        TOptional<int32> ExitSlot;

        void ShowFocusRail(bool bShow) const
        {
            if (const auto Rail = FocusRail.Pin())
                Rail->SetVisibility(bShow ? EVisibility::HitTestInvisible : EVisibility::Hidden);
        }

        void Set(float X, float Alpha, float DividerTick = 0.f)
        {
            Offset = X;
            Opacity = Alpha;
            Widget->SetRenderTransform(FSlateRenderTransform(FVector2f(X, 0.f)));
            Widget->SetRenderOpacity(Alpha);
            if (!Content) return;
            if (const auto Divider = HandheldDivider.Pin())
            {
                const float Composite = 1.f - (1.f - .08f * Alpha) * (1.f - DividerTick);
                const float SlateOpacity = FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(Composite);
                constexpr FColor Paper(244, 241, 232);
                Divider->SetColorAndOpacity(FLinearColor::FromSRGBColor(Paper).CopyWithNewOpacity(
                    FMath::Min(1.f, SlateOpacity / FMath::Max(Alpha, .001f))));
            }
            else if (Content->GetTag() == TEXT("FrontRooms.Pause.Row.Language"))
                FrontRoomsLanguageSettings::SetDividerTick(*Content, DividerTick, Alpha);
            else if (Content->GetTag() == TEXT("FrontRooms.Pause.Row.Page"))
                FrontRoomsDesktopControlsSettings::SetDividerTick(*Content, DividerTick, Alpha);
            else FrontRoomsDesktopSettingsRows::SetDividerTick(*Content, DividerTick, Alpha);
        }
    };

    struct FPage
    {
        TSharedPtr<SScrollBox> Panel;
        TSharedPtr<SWidget> Layer;
        SConstraintCanvas::FSlot* Bounds = nullptr;
        TArray<FRow> Rows;
        TFunction<bool(bool)> DesktopControlBoard;
        bool bGraphicsPicture = false;
        bool bFollowFocus = false;
        bool bHandheld = false;
        bool bLeavesAsDesktopBoard = false;
        int32 HandheldSlotBias = 0;
        int32 LastFollowed = INDEX_NONE;
        double ScrollAt = -1.;
        float ScrollFrom = 0.f, ScrollTarget = 0.f;
        float LastTop = 0.f, LastHeight = 0.f, LastView = 0.f, LastContentHeight = 0.f;
    };

    static constexpr float DesktopListTopPadding = 8.f;
    TSharedPtr<SOverlay> Layers;
    FPage Incoming, Outgoing, ClosingRows;
    TWeakPtr<SWidget> DesktopPicture, DesktopCorner, DesktopPhone;
    TWeakPtr<SWidget> DesktopSheetFooter, DesktopBoardFooter;
    bool bShowingControlBoard = false, bShowingDesktopPhone = false;
    double CornerFadeAt = -1., PhoneFadeAt = -1., CornerSwapAt = -1.;
    TOptional<frontrooms::migration::settings_sheet::CornerWords> CornerSwap;
    FrontRoomsDesktopControlsSettings::FDefaultsState LeavingDefaults;
    float CornerOpacity = 1.f;
    TFunction<FName()> HandheldActiveRow;
    TFunction<FString()> HandheldPreviewLanguage;
    frontrooms::migration::settings_sheet::CardPose PicturePose{}, LeavingPicturePose{};

    void PlaceDesktopPicture(frontrooms::migration::settings_sheet::CardPose Pose, bool bInteractive)
    {
        PicturePose = Pose;
        if (const auto Picture = DesktopPicture.Pin())
        {
            Picture->SetRenderOpacity(Pose.alpha);
            Picture->SetRenderTransform(FSlateRenderTransform(FVector2f(Pose.offset, 0.f)));
            Picture->SetVisibility(Pose.alpha <= 0.f ? EVisibility::Collapsed : bInteractive ? EVisibility::Visible : EVisibility::HitTestInvisible);
        }
    }
    void AnimateDesktopDetail(double Now)
    {
        const bool bReducedMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
        const auto Fade = [Now, bReducedMotion](double StartTime, double Duration)
        {
            if (bReducedMotion || StartTime < 0.) return 1.f;
            const float Remaining = 1.f - FMath::Clamp(float((Now - StartTime) / Duration), 0.f, 1.f);
            return 1.f - Remaining * Remaining * Remaining;
        };
        if (Incoming.Panel)
        {
            const bool bHasBoard = ActiveControlBoard().IsValid();
            if (bHasBoard != bShowingControlBoard)
            {
                bShowingControlBoard = bHasBoard;
                if (bHasBoard) CornerSwapAt = -1.;
                CornerFadeAt = CornerSwapAt >= 0. ? -1. : Now + (bHasBoard ? .08 : .10);
            }
        }
        if (CornerSwapAt >= 0.)
        {
            const auto Words = frontrooms::migration::settings_sheet::LeavingMapCorner(Now - CornerSwapAt);
            if (Words.finished) CornerSwapAt = -1.;
            else CornerSwap = Words;
        }
        if (CornerSwapAt < 0.) CornerSwap.Reset();
        if (const auto SheetFooter = DesktopSheetFooter.Pin())
            SheetFooter->SetVisibility(bShowingControlBoard ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible);
        if (const auto BoardFooter = DesktopBoardFooter.Pin())
            BoardFooter->SetVisibility(bShowingControlBoard ? EVisibility::SelfHitTestInvisible :
                CornerSwap.IsSet() ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
        if (const auto Corner = DesktopCorner.Pin())
        {
            CornerOpacity = Fade(CornerFadeAt, .20);
            Corner->SetRenderOpacity(CornerOpacity);
        }
        if (const auto PhoneColumn = DesktopPhone.Pin())
        {
            const bool bHasPhone = !FocusedDesktopPhoneRow().IsNone();
            if (bHasPhone && !bShowingDesktopPhone) PhoneFadeAt = Now;
            bShowingDesktopPhone = bHasPhone;
            PhoneColumn->SetRenderOpacity(Fade(PhoneFadeAt, .16));
        }
    }

    double Start = -1., Stagger = .014, CloseStart = -1., CloseStep = 0., CloseDuration = 0.;
    int32 Direction = 1, HeaderBias = 0, SlotBias = 0, CloseSlotBias = 0;
    bool bReduced = false, bTimerActive = false, bCloseReduced = false;
    bool bFocusDesktopSetting = false, bDesktopDeal = false, bOpeningDeal = false;
    TWeakPtr<SButton> CornerEnd, CornerResume;

    TSharedPtr<SWidget> LastDesktopSetting() const
    {
        if (!Incoming.bFollowFocus || bFocusDesktopSetting || ActiveControlBoard()) return {};
        for (int32 Index = Incoming.Rows.Num() - 1; Index >= 0; --Index)
        {
            const auto& Row = Incoming.Rows[Index].Content;
            if (Row && Row->GetTag() == TEXT("FrontRooms.Pause.Row.Setting") && Row->GetVisibility().IsVisible())
                return Row;
        }
        return {};
    }

    void RemovePage(FPage& Page)
    {
        if (Page.Panel) Layers->RemoveSlot(Page.Layer.ToSharedRef());
        Page = {};
    }

    void EnsureTimer()
    {
        if ((Start < 0. && CloseStart < 0.) || bTimerActive) return;
        bTimerActive = true;
        RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SFrontRoomsPauseSettingsPages::Animate));
    }

    void PrepareDesktopDeparture()
    {
        if (!Incoming.bFollowFocus) return;
        Incoming.Panel->EndInertialScrolling();
        const FVector2D Extent = Incoming.Panel->GetCachedGeometry().GetLocalSize();
        if (Incoming.Bounds && Extent.GetMin() > 0.)
        {
            // Controls uses the full sheet width. Keep that clip while its old cards move over the next page.
            Incoming.Bounds->SetAnchors(FAnchors(0.f, 0.f));
            Incoming.Bounds->SetOffset(FMargin(0.f, 0.f, Extent.X, Extent.Y));
        }
        if (const auto Board = ActiveControlBoard())
        {
            Incoming.bLeavesAsDesktopBoard = true;
            FrontRoomsDesktopControlsSettings::HoldForDeparture(*Board);
        }
    }

    static void PlaceLeavingDesktopBoard(FPage& Page, double Age, double Share, int32 Side, bool bReduceMotion)
    {
        const auto Pose = frontrooms::migration::settings_sheet::LeavingCard(Age, Share, Side, bReduceMotion, {0.f, 1.f, 0.f});
        Page.Panel->SetRenderTransform(FSlateRenderTransform(FVector2f(Pose.offset, 0.f)));
        Page.Panel->SetRenderOpacity(Pose.alpha);
        if (Pose.alpha <= 0.f) Page.Panel->SetVisibility(EVisibility::Hidden);
    }

    void ApplyClose(double Now)
    {
        if (!ClosingRows.Panel) return;
        const double Age = Now - CloseStart;
        if (Age >= CloseDuration)
        {
            if (ClosingRows.bGraphicsPicture) PlaceDesktopPicture({}, false);
            RemovePage(ClosingRows);
            CloseStart = -1.;
            return;
        }

        const double ListWidth = ClosingRows.Panel->GetCachedGeometry().GetLocalSize().X;
        namespace Sheet = frontrooms::migration::settings_sheet;
        const double Share = ClosingRows.bHandheld ? ListWidth / 1026. : Sheet::CardListShare(ListWidth - 24.);
        if (ClosingRows.bGraphicsPicture)
            PlaceDesktopPicture(Sheet::LeavingCard(Age, Share, 1, bCloseReduced, LeavingPicturePose), false);
        if (ClosingRows.bLeavesAsDesktopBoard)
        {
            PlaceLeavingDesktopBoard(ClosingRows, Age, Share, 1, bCloseReduced);
            return;
        }
        for (int32 Index = 0; Index < ClosingRows.Rows.Num(); ++Index)
        {
            auto& Row = ClosingRows.Rows[Index];
            if ((ClosingRows.bHandheld || ClosingRows.bFollowFocus) && Row.StartOpacity <= .003f)
            {
                Row.Set(Row.StartOffset, 0.f);
                continue;
            }
            const double Time = Age - FMath::Max(0, Index - CloseSlotBias) * CloseStep;
            const auto Pose = frontrooms::migration::settings_sheet::LeavingCard(Time, Share, 1, bCloseReduced,
                {Row.StartOffset, Row.StartOpacity, 0.f});
            Row.Set(Pose.offset, Pose.alpha);
        }
    }

    void AssignExitBeats(SWidget& Items, APlayerController* Player)
    {
        const auto& List = Outgoing.Panel->GetCachedGeometry();
        if (List.GetLocalSize().Y <= 0.f) return;

        const float LayoutScale = List.GetAccumulatedLayoutTransform().GetScale();
        float Tolerance = .5f;
        if (Incoming.bHandheld)
        {
            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            Tolerance *= FrontRoomsTouchDisplay::Query({double(Width), double(Height)}).PixelsPerPoint / LayoutScale;
        }
        Items.SlatePrepass(LayoutScale);
        TArray<TPair<double, int32>, TInlineAllocator<24>> EntryBeats;
        double Top = Incoming.bFollowFocus ? DesktopListTopPadding : 0.;
        for (int32 Index = 0; Index < Incoming.Rows.Num(); ++Index)
        {
            const auto& Row = Incoming.Rows[Index];
            if (Row.Content->GetVisibility() == EVisibility::Collapsed) continue;
            EntryBeats.Emplace(Top + Row.VerticalPadding, FMath::Max(0, Index - SlotBias));
            Top += Row.Widget->GetDesiredSize().Y + 2.f * Row.VerticalPadding;
        }

        // A departing card takes the beat of the last new card whose top is at or above its old on-screen top.
        for (auto& Row : Outgoing.Rows)
        {
            const auto& Geometry = Row.Widget->GetCachedGeometry();
            if (Geometry.GetLocalSize().Y <= 0.f) continue;
            const double OldTop = List.AbsoluteToLocal(Geometry.LocalToAbsolute(FVector2D::ZeroVector)).Y;
            int32 Beat = 0;
            for (const auto& Entry : EntryBeats)
            {
                if (Entry.Key > OldTop + Tolerance) break;
                Beat = Entry.Value;
            }
            Row.ExitSlot = Beat;
        }
    }

    void Apply(double Now)
    {
        ApplyClose(Now);
        if (Start < 0.) return;
        const double Age = Now - Start;
        namespace Sheet = frontrooms::migration::settings_sheet;
        const double Duration = bReduced ? .12 : Sheet::CardEntryDelay +
            FMath::Max(Incoming.Rows.Num() - 1 - SlotBias, 0) * Stagger + Sheet::CardDividerDelay + Sheet::CardDividerDuration;
        if (Age >= Duration)
        {
            PlaceDesktopPicture(Incoming.bGraphicsPicture ? Sheet::CardPose{0.f, 1.f, 0.f} : Sheet::CardPose{}, Incoming.bGraphicsPicture);
            for (auto& Row : Incoming.Rows)
            {
                Row.Set(0.f, 1.f);
                Row.ShowFocusRail(true);
            }
            if (Outgoing.Panel) Layers->RemoveSlot(Outgoing.Layer.ToSharedRef());
            Outgoing = {};
            Start = -1.;
            return;
        }

        const double IncomingWidth = Incoming.Panel->GetCachedGeometry().GetLocalSize().X;
        const double OutgoingWidth = Outgoing.Panel ? Outgoing.Panel->GetCachedGeometry().GetLocalSize().X : 0.;
        const auto* Layout = GetCachedGeometry().GetLocalSize().X > 0. ? &GetCachedGeometry() : nullptr;
        const double ListWidth = IncomingWidth > 0. ? IncomingWidth : OutgoingWidth > 0. ? OutgoingWidth
            : Layout ? Layout->GetLocalSize().X : 1026.;
        const double Share = Incoming.bHandheld ? ListWidth / 1026. : Sheet::CardListShare(ListWidth - 24.);
        const auto ArrivingPicture = Sheet::ArrivingCard(Age, 0, Stagger, Share, Direction, bReduced);
        if (Incoming.bGraphicsPicture && (ArrivingPicture.alpha > 0.f || !Outgoing.bGraphicsPicture))
            PlaceDesktopPicture(ArrivingPicture, true);
        else if (Outgoing.bGraphicsPicture)
            PlaceDesktopPicture(Sheet::LeavingCard(Age, Share, -Direction, bReduced, LeavingPicturePose), false);
        else
            PlaceDesktopPicture({}, false);
        for (int32 Index = 0; Index < Incoming.Rows.Num(); ++Index)
        {
            const int32 Slot = FMath::Max(0, Index - SlotBias);
            const auto Pose = Sheet::ArrivingCard(Age, Slot, Stagger, Share, Direction, bReduced);
            Incoming.Rows[Index].Set(Pose.offset, Pose.alpha, Pose.dividerTick);
        }
        if (Outgoing.bLeavesAsDesktopBoard)
        {
            PlaceLeavingDesktopBoard(Outgoing, Age, Share, -Direction, bReduced);
            return;
        }
        for (int32 Index = 0; Index < Outgoing.Rows.Num(); ++Index)
        {
            auto& Row = Outgoing.Rows[Index];
            if ((Outgoing.bHandheld || Outgoing.bFollowFocus) && Row.StartOpacity <= .003f)
            {
                Row.Set(Row.StartOffset, 0.f);
                continue;
            }
            const int32 LastIncomingSlot = FMath::Max(0, Incoming.Rows.Num() - 1 - SlotBias);
            const int32 IncomingSlot = Row.ExitSlot.Get(FMath::Clamp(Index - SlotBias, 0, LastIncomingSlot));
            const double Time = Age - IncomingSlot * Stagger;
            const auto Pose = Sheet::LeavingCard(Time, Share, -Direction, bReduced,
                {Row.StartOffset, Row.StartOpacity, 0.f});
            Row.Set(Pose.offset, Pose.alpha);
        }
    }

    void FollowFocus(double Now)
    {
        auto& Page = Incoming;
        if (!Page.bFollowFocus || !Page.Panel) return;
        const float View = float(Page.Panel->GetCachedGeometry().GetLocalSize().Y);
        if (View <= 0.f) return;
        int32 Focused = INDEX_NONE;
        float Y = DesktopListTopPadding, Top = 0.f, Height = 0.f, PreviousHeight = 0.f;
        for (int32 Index = 0; Index < Page.Rows.Num(); ++Index)
        {
            const auto& Row = Page.Rows[Index];
            if (!Row.Content) continue;
            float TargetHeight = FrontRoomsDesktopSettingsRows::TargetHeight(*Row.Content);
            if (Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Page"))
                TargetHeight = FrontRoomsDesktopControlsSettings::TargetHeight(*Row.Content);
            else if (Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Language"))
                TargetHeight = FrontRoomsLanguageSettings::TargetHeight(*Row.Content);
            const float RowHeight = TargetHeight + 2.f * Row.VerticalPadding;
            if (Row.Content->HasAnyUserFocus().IsSet() || Row.Content->HasFocusedDescendants())
            {
                Focused = Index;
                Top = Y;
                Height = RowHeight;
                if (Index > 0 && Page.Rows[Index - 1].Content && Page.Rows[Index - 1].Content->GetTag() == TEXT("FrontRooms.Pause.Row.Section") &&
                    Height + PreviousHeight <= View)
                {
                    Top -= PreviousHeight;
                    Height += PreviousHeight;
                }
            }
            Y += RowHeight;
            PreviousHeight = RowHeight;
        }
        if (Focused != Page.LastFollowed || !FMath::IsNearlyEqual(Top, Page.LastTop)
            || !FMath::IsNearlyEqual(Height, Page.LastHeight) || !FMath::IsNearlyEqual(View, Page.LastView)
            || !FMath::IsNearlyEqual(Y, Page.LastContentHeight))
        {
            Page.LastFollowed = Focused;
            Page.LastTop = Top;
            Page.LastHeight = Height;
            Page.LastView = View;
            Page.LastContentHeight = Y;
            if (Focused != INDEX_NONE)
            {
                float Target = Page.ScrollTarget;
                if (Top < Target) Target = Top;
                else if (Top + Height > Target + View) Target = FMath::Min(Top, Top + Height - View);
                Target = FMath::Clamp(Target, 0.f, FMath::Max(0.f, Y + DesktopListTopPadding - View));
                if (!FMath::IsNearlyEqual(Target, Page.ScrollTarget))
                {
                    Page.ScrollFrom = Page.Panel->GetScrollOffset();
                    Page.ScrollTarget = Target;
                    Page.ScrollAt = Now;
                }
            }
        }
        if (Page.ScrollAt < 0.) return;
        const float T = bReduced ? 1.f : FMath::Clamp(float(Now - Page.ScrollAt) / .32f, 0.f, 1.f);
        const float Ease = T < .5f ? 4.f * T * T * T : 1.f - FMath::Pow(-2.f * T + 2.f, 3.f) / 2.f;
        Page.Panel->SetScrollOffset(FMath::Lerp(Page.ScrollFrom, Page.ScrollTarget, Ease));
        if (T >= 1.f) Page.ScrollAt = -1.;
    }

    void FocusDesktopSetting()
    {
        if (!bFocusDesktopSetting || !FSlateApplication::IsInitialized()) return;
        for (const auto& Row : Incoming.Rows)
        {
            // The first row may be hidden, as MONITOR is with one screen, and then it cannot take the focus.
            if (Row.Content && Row.Content->GetVisibility().IsVisible() &&
                (Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Setting") ||
                Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Page") ||
                Row.Content->GetTag() == TEXT("FrontRooms.Pause.Row.Language")))
            {
                if (FSlateApplication::Get().SetKeyboardFocus(Row.Content, EFocusCause::SetDirectly))
                    bFocusDesktopSetting = false;
                return;
            }
        }
        bFocusDesktopSetting = false;
    }

    EActiveTimerReturnType Animate(double, float)
    {
        Apply(FPlatformTime::Seconds());
        FocusDesktopSetting();
        bTimerActive = Start >= 0. || CloseStart >= 0.;
        return bTimerActive ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
    }
};

class SFrontRoomsSettingsFrost final : public SImage
{
public:
    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        if (const auto* Brush = GetImageAttribute().Get(); Brush && Brush->GetResourceObject())
            FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), Brush,
                ESlateDrawEffect::IgnoreTextureAlpha, Style.GetColorAndOpacityTint());
        return Layer;
    }
};

class SFrontRoomsPauseOverlay final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFrontRoomsPauseOverlay) : _AnimateDesktop(false) {}
        SLATE_ARGUMENT(bool, AnimateDesktop)
        SLATE_ARGUMENT(TSharedPtr<FFrontRoomsCaughtFrost>, Frost)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, Body)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, Header)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, Footer)
        SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, HandheldPlayer)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, HandheldHitRegion)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, HandheldPrompt)
        SLATE_ARGUMENT(TFunction<void(float)>, SetHandheldPhoneColumnOpacity)
        SLATE_ARGUMENT(TSharedPtr<SWidget>, FullscreenPreview)
        SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, DesktopPreviewPlayer)
        SLATE_ARGUMENT(TFunction<void(FName, int32)>, StepDesktopPhonePeek)
        SLATE_EVENT(FOnKeyDown, OnDesktopPreviewKey)
        SLATE_ARGUMENT(TFunction<void(int32)>, StepDesktopTab)
        SLATE_ARGUMENT(TWeakPtr<SFrontRoomsPauseSettingsPages>, DesktopSettingsPages)
        SLATE_EVENT(FOnClicked, DesktopCornerEnd)
        SLATE_EVENT(FOnClicked, DesktopCornerResume)
        SLATE_EVENT(FOnKeyDown, OnDesktopBackKey)
        SLATE_EVENT(FSimpleDelegate, OnHandheldResume)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        bDesktop = Args._AnimateDesktop;
        Frost = Args._Frost;
        Header = Args._Header;
        Footer = Args._Footer;
        Body = Args._Body;
        BodyRestVisibility = Body->GetVisibility();
        HandheldPlayer = Args._HandheldPlayer;
        HandheldHitRegion = Args._HandheldHitRegion;
        HandheldPrompt = Args._HandheldPrompt;
        SetHandheldPhoneColumnOpacity = Args._SetHandheldPhoneColumnOpacity;
        FullscreenPreview = Args._FullscreenPreview;
        OnDesktopPreviewKey = Args._OnDesktopPreviewKey;
        StepDesktopTab = Args._StepDesktopTab;
        DesktopSettingsPages = Args._DesktopSettingsPages;
        DesktopCornerEnd = Args._DesktopCornerEnd;
        DesktopCornerResume = Args._DesktopCornerResume;
        OnDesktopBackKey = Args._OnDesktopBackKey;
        OnHandheldResume = Args._OnHandheldResume;
        DesktopPreviewPlayer = Args._DesktopPreviewPlayer;
        StepDesktopPhonePeek = Args._StepDesktopPhonePeek;
        if (bDesktop && StepDesktopPhonePeek && FSlateApplication::IsInitialized())
        {
            DesktopPhonePad = MakeShared<FFrontRoomsDesktopSettingsPadInput>();
            auto& Slate = FSlateApplication::Get();
            Slate.RegisterInputPreProcessor(DesktopPhonePad);
            Slate.OnApplicationActivationStateChanged().AddSP(DesktopPhonePad.ToSharedRef(), &FFrontRoomsDesktopSettingsPadInput::OnActivationChanged);
        }
        const FLinearColor Ink(FColor(14, 14, 13));

        const bool bFullSheet = bDesktop || HandheldHitRegion.IsValid();
        TSharedPtr<SOverlay> OverlayLayers;
        ChildSlot
        [
            SAssignNew(OverlayLayers, SOverlay)
            + SOverlay::Slot()
            [
                SAssignNew(FrostImage, SFrontRoomsSettingsFrost)
                .Visibility(EVisibility::HitTestInvisible)
                .Tag(TEXT("FrontRooms.Pause.Glass.Frost"))
            ]
            + SOverlay::Slot()
            [
                SAssignNew(Veil, SBorder)
                .Visibility(EVisibility::HitTestInvisible)
                .Tag(TEXT("FrontRooms.Pause.Glass.Veil"))
                .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(Ink)
            ]
            + SOverlay::Slot()
            [
                SNew(SBorder).Tag(TEXT("FrontRooms.Pause.HandheldScrim"))
                    .Visibility(HandheldHitRegion ? EVisibility::Visible : EVisibility::Collapsed)
                    .BorderImage(FCoreStyle::Get().GetBrush(TEXT("NoBrush"))).Padding(0.f)
            ]
            + SOverlay::Slot().Expose(BodySlot).HAlign(bFullSheet ? HAlign_Fill : HAlign_Center)
                .VAlign(bFullSheet ? VAlign_Fill : VAlign_Center).Padding(bFullSheet ? 0.f : 24.f)
            [
                Body.ToSharedRef()
            ]
        ];
        if (FullscreenPreview)
        {
            FullscreenPreview->SetVisibility(EVisibility::Collapsed);
            OverlayLayers->AddSlot()[FullscreenPreview.ToSharedRef()];
        }

    }

    ~SFrontRoomsPauseOverlay() override
    {
        if (!DesktopPhonePad || !FSlateApplication::IsInitialized()) return;
        auto& Slate = FSlateApplication::Get();
        Slate.OnApplicationActivationStateChanged().RemoveAll(DesktopPhonePad.Get());
        Slate.UnregisterInputPreProcessor(DesktopPhonePad);
    }

#if WITH_DEV_AUTOMATION_TESTS
    UObject* FrostResourceForTest() const
    {
        return FrozenBrush ? FrozenBrush->GetResourceObject() : nullptr;
    }
#endif

    void SetHandheldChildBack(TFunction<bool()> Back, TFunction<bool()> BindCapturing = {})
    {
        HandheldChildBack = MoveTemp(Back);
        HandheldBindCapturing = MoveTemp(BindCapturing);
    }

    bool SupportsKeyboardFocus() const override { return OnHandheldResume.IsBound() || FullscreenPreview.IsValid(); }
    bool HasPeek() const { return bPeeking; }
    FName PeekPhoneRow() const { return PreviewedPhoneRow; }

    bool IsObservedDesktopPhoneDPad(const FKey& Key) const
    {
        return HasDesktopPhonePad() && DesktopPhonePad->ObservedDPadPress(DesktopPhonePadUser.GetValue(), Key);
    }

    void SetPeek(bool bInPeek, FName PhoneRow = NAME_None)
    {
        if (!FullscreenPreview || bPeeking == bInPeek) return;
        const double Now = FPlatformTime::Seconds();
        bPeeking = bInPeek;
        if (bInPeek || !UsesHandheldMotion()) PreviewedPhoneRow = PhoneRow;
        if (UsesHandheldMotion())
        {
            PeekFrom = PeekOpacity;
            PeekAt = Now;
            PeekDuration = FrontRoomsTouchDisplay::PrefersReducedMotion() ? .108 : (bPeeking ? .22 : .16);
            Body->SetVisibility(bPeeking ? EVisibility::HitTestInvisible : BodyRestVisibility);
            Apply(Now);
            EnsureTimer();
        }
        else
        {
            Body->SetVisibility(bPeeking ? EVisibility::Collapsed : BodyRestVisibility);
            FrostImage->SetVisibility(bPeeking ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
            Veil->SetVisibility(bPeeking ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
            FullscreenPreview->SetVisibility(bPeeking ? EVisibility::Visible : EVisibility::Collapsed);
        }
        if (!FSlateApplication::IsInitialized()) return;
        auto& Slate = FSlateApplication::Get();
        if (bPeeking)
        {
            BeforePeek = Slate.GetKeyboardFocusedWidget();
            if (DesktopPhonePad && !PreviewedPhoneRow.IsNone())
            {
                const auto* Player = DesktopPreviewPlayer.Get();
                const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
                const int32 User = Local ? Slate.GetUserIndexForPlatformUser(Local->GetPlatformUserId()).Get(0) : 0;
                DesktopPhonePadUser = uint32(User);
                if (const auto PadSlateUser = Slate.GetUser(User)) BeforePhonePadPeek = PadSlateUser->GetFocusedWidget();
                DesktopPhonePad->Synchronize(DesktopPhonePadUser.GetValue());
                Slate.SetUserFocus(User, AsShared(), EFocusCause::SetDirectly);
                EnsureTimer();
            }
            Slate.SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly);
        }
        else
        {
            if (DesktopPhonePadUser.IsSet())
            {
                const uint32 User = DesktopPhonePadUser.GetValue();
                DesktopPhonePad->Synchronize(User);
                DesktopPhonePadUser.Reset();
                if (const auto Before = BeforePhonePadPeek.Pin()) Slate.SetUserFocus(User, Before, EFocusCause::SetDirectly);
                BeforePhonePadPeek.Reset();
            }
            if (const auto Before = BeforePeek.Pin()) Slate.SetKeyboardFocus(Before, EFocusCause::SetDirectly);
            BeforePeek.Reset();
        }
    }

    void Tick(const FGeometry& Geometry, double Now, float Delta) override
    {
        SCompoundWidget::Tick(Geometry, Now, Delta);
        const auto Pages = DesktopSettingsPages.Pin();
        const auto* Player = DesktopPreviewPlayer.Get();
        const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
        if (!DesktopPhonePad || !Pages || !Local || bPeeking || Motion.IsClosing()) return;
        auto& Slate = FSlateApplication::Get();
        const uint32 User = Slate.GetUserIndexForPlatformUser(Local->GetPlatformUserId()).Get(0);
        if (Pages->HoldsDisplayQuestion())
        {
            FrontRoomsDisplaySettings::HoldFocus(User);
            return;
        }
        const FIntPoint Move = DesktopPhonePad->Read(User, FPlatformTime::Seconds(), Slate.IsActive() && HasUserFocusedDescendants(User));
        if (Move != FIntPoint::ZeroValue) Pages->MoveDesktopCorner(User, Move);
    }

    FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
    {
        if (!bPeeking && !Motion.IsClosing())
        {
            const FReply Answer = OnDisplayQuestionKey(Event);
            if (Answer.IsEventHandled()) return Answer;
            const FReply Corner = OnDesktopCornerKey(Geometry, Event);
            if (Corner.IsEventHandled()) return Corner;
        }
        if (HandheldBindCapturing && HandheldBindCapturing())
            return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        if (HasDesktopPhonePad() && Event.GetUserIndex() == DesktopPhonePadUser.GetValue() &&
            FFrontRoomsDesktopSettingsPadInput::IsDirectionKey(Event.GetKey())) return FReply::Handled();
        if (OnDesktopPreviewKey.IsBound() && !Event.IsRepeat())
        {
            const auto Reply = OnDesktopPreviewKey.Execute(Geometry, Event);
            if (Reply.IsEventHandled()) return Reply;
        }
        if (!OnHandheldResume.IsBound()) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        const FKey Key = Event.GetKey();
        const bool bPadFace = Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_FaceButton_Bottom;
        bool bPadBack = false;
        if (bPadFace)
        {
            const auto Device = FrontRoomsTitleDevice(HandheldPlayer.Get(), EFrontRoomsTitleInput::Gamepad);
            bPadBack = Key == (Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo
                ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right);
        }

        const bool bClose = Key == EKeys::Android_Back || Key == EKeys::Escape || Key == EKeys::O ||
            Key == EKeys::Gamepad_Special_Right;
        if (bPeeking && (bPadFace || bClose || Key == EKeys::SpaceBar || Key == EKeys::Enter ||
            Key == EKeys::Gamepad_FaceButton_Top))
        {
            if (!Event.IsRepeat()) SetPeek(false);
            return FReply::Handled();
        }
        if (!bPadBack && !bClose) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        if (Event.IsRepeat()) return FReply::Handled();

        if (bPadBack && HandheldChildBack && HandheldChildBack())
        {
            FSlateApplication::Get().SetUserFocus(Event.GetUserIndex(), AsShared(), EFocusCause::SetDirectly);
            return FReply::Handled();
        }
        if (Key.IsGamepadKey())
            if (auto* Controller = Cast<AFrontRoomsCampaignController>(HandheldPlayer.Get())) Controller->SuppressSettingsPadRelease(Key);
        ResumeFromHandheld(bPadBack);
        return FReply::Handled();
    }

    FReply OnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event) override
    {
        if (HasDesktopPhonePad() && Event.GetUserIndex() == DesktopPhonePadUser.GetValue() &&
            FFrontRoomsDesktopSettingsPadInput::IsStickAxis(Event.GetKey())) return FReply::Handled();
        if (!bPeeking && !Motion.IsClosing() && DesktopPhonePad && FFrontRoomsDesktopSettingsPadInput::IsStickAxis(Event.GetKey()))
        {
            if (const auto Pages = DesktopSettingsPages.Pin())
            {
                const bool bCorner = Pages->FocusedCorner(Event.GetUserIndex()) != SFrontRoomsPauseSettingsPages::ECorner::None;
                const bool bDownPastLast = Event.GetKey() == EKeys::Gamepad_LeftY && Event.GetAnalogValue() < -.5f &&
                    Pages->HasLastDesktopRowFocus(Event.GetUserIndex());
                if (bCorner || bDownPastLast) return FReply::Handled();
            }
        }
        return SCompoundWidget::OnAnalogValueChanged(Geometry, Event);
    }

    FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
    {
        if (!bPeeking && !Motion.IsClosing() && !Event.IsRepeat() &&
            (Event.GetKey() == EKeys::Down || Event.GetKey() == EKeys::S))
        {
            if (const auto Pages = DesktopSettingsPages.Pin(); Pages && Pages->MoveDesktopCorner(Event.GetUserIndex(), {0, 1}))
                return FReply::Handled();
        }
        if (Event.GetKey() == EKeys::Tab && StepDesktopTab)
        {
            if (!Event.IsRepeat()) StepDesktopTab(1);
            return FReply::Handled();
        }
        if (OnDesktopBackKey.IsBound()) return OnDesktopBackKey.Execute(Geometry, Event);
        return SCompoundWidget::OnKeyDown(Geometry, Event);
    }

    FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        const auto Pages = DesktopSettingsPages.Pin();
        const bool bHeld = Pages && !Motion.IsClosing() && Pages->HoldsDisplayQuestion();
        return bHeld && !FrontRoomsDisplaySettings::AllowsClick(Event) ? FReply::Handled() :
            SCompoundWidget::OnPreviewMouseButtonDown(Geometry, Event);
    }

    FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (bPeeking)
        {
            if (PeekFinger) return FReply::Handled();
            PeekFinger = Event.GetPointerIndex();
            return FReply::Handled().CaptureMouse(AsShared());
        }
        return BeginShadeTap(Geometry, Event);
    }

    FReply OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return MoveShadeTap(Geometry, Event);
    }

    FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (bPeeking)
        {
            if (!PeekFinger || *PeekFinger != Event.GetPointerIndex()) return FReply::Handled();
            PeekFinger.Reset();
            SetPeek(false);
            return FReply::Handled().ReleaseMouseCapture();
        }
        return EndShadeTap(Geometry, Event);
    }

    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (bPeeking && Event.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            SetPeek(false);
            return FReply::Handled();
        }
        return Event.GetEffectingButton() == EKeys::LeftMouseButton ? BeginShadeTap(Geometry, Event) : FReply::Unhandled();
    }

    FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return MoveShadeTap(Geometry, Event);
    }

    FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return Event.GetEffectingButton() == EKeys::LeftMouseButton ? EndShadeTap(Geometry, Event) : FReply::Unhandled();
    }

    void OnMouseCaptureLost(const FCaptureLostEvent&) override
    {
        ShadePointer.Reset();
    }

    bool UsesDesktopMotion() const { return bDesktop; }
    bool UsesHandheldMotion() const { return HandheldHitRegion.IsValid(); }
    bool IsClosing() const { return Motion.IsClosing(); }

    void Open(bool bReduced)
    {
        const double Now = FPlatformTime::Seconds();
        Motion.Open(Now, Delta(), bReduced);
        Closed.Unbind();
        SetVisibility(EVisibility::Visible);
        if (!bDesktop) BodySlot->AttachWidget(Body.ToSharedRef());
        Apply(Now);
        EnsureTimer();
    }

    void Close(double Now, bool bReduced, FSimpleDelegate OnClosed)
    {
        Motion.Close(Now, Delta(), bReduced);
        Closed = MoveTemp(OnClosed);
        SetVisibility(EVisibility::HitTestInvisible);
        if (!bDesktop)
        {
            // Retain the authored handheld close animation with all children already hit-test invisible.
            if (!UsesHandheldMotion()) BodySlot->DetachWidget();
            const auto Pointer = MoveTemp(ShadePointer);
            ShadePointer.Reset();
            if (Pointer && FSlateApplication::IsInitialized())
                if (const auto User = FSlateApplication::Get().GetUser(int32(Pointer->User));
                    User && User->DoesWidgetHaveCapture(AsShared(), Pointer->Index))
                    User->ReleaseCapture(Pointer->Index);
        }
        Apply(Now);
        EnsureTimer();
    }

    static float Delta()
    {
        return FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetDeltaTime() : 0.f;
    }

private:
    struct FShadePointer
    {
        uint32 User = 0;
        uint32 Index = 0;
        bool bTouch = false;
        bool bKept = true;
        FVector2D Start;
        FVector2D PointsPerSlate;
    };

    bool OwnsShadeTap(const FPointerEvent& Event) const
    {
        return ShadePointer && ShadePointer->User == Event.GetUserIndex() && ShadePointer->Index == Event.GetPointerIndex() &&
            ShadePointer->bTouch == Event.IsTouchEvent();
    }

    bool OutsideSheet(FVector2D ScreenPosition) const
    {
        const FGeometry& Sheet = (HandheldHitRegion ? HandheldHitRegion : Body)->GetCachedGeometry();
        return Sheet.GetLocalSize().GetMin() > 0. && !Sheet.IsUnderLocation(ScreenPosition);
    }

    FReply BeginShadeTap(const FGeometry& Geometry, const FPointerEvent& Event)
    {
        const auto Position = Event.GetScreenSpacePosition();
        if (!OnHandheldResume.IsBound() || !OutsideSheet(Position)) return FReply::Unhandled();
        if (ShadePointer) return FReply::Handled();
        const auto* Player = HandheldPlayer.Get();
        const auto Size = Geometry.GetLocalSize();
        if (!Player || Size.GetMin() <= 0.) return FReply::Handled();
        int32 Width = 0, Height = 0;
        Player->GetViewportSize(Width, Height);
        const auto View = FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
        if (View.Points.GetMin() <= 0.) return FReply::Handled();
        ShadePointer = FShadePointer{Event.GetUserIndex(), Event.GetPointerIndex(), Event.IsTouchEvent(),
            true, Geometry.AbsoluteToLocal(Position), View.Points / Size};
        return FReply::Handled().CaptureMouse(AsShared());
    }

    bool ShadeTapKept(const FGeometry& Geometry, const FPointerEvent& Event) const
    {
        const auto Position = Event.GetScreenSpacePosition();
        const auto Delta = (Geometry.AbsoluteToLocal(Position) - ShadePointer->Start) * ShadePointer->PointsPerSlate;
        return frontrooms::migration::handheldSettingsInput::ShadeTapKept(OutsideSheet(Position), Delta.X, Delta.Y);
    }

    FReply MoveShadeTap(const FGeometry& Geometry, const FPointerEvent& Event)
    {
        if (!OwnsShadeTap(Event)) return FReply::Unhandled();
        ShadePointer->bKept = ShadeTapKept(Geometry, Event);
        return FReply::Handled();
    }

    FReply EndShadeTap(const FGeometry& Geometry, const FPointerEvent& Event)
    {
        if (!OwnsShadeTap(Event)) return FReply::Unhandled();
        const bool bResume = ShadePointer->bKept && ShadeTapKept(Geometry, Event);
        ShadePointer.Reset();
        if (bResume) ResumeFromHandheld(true);
        return FReply::Handled().ReleaseMouseCapture();
    }

    void ResumeFromHandheld(bool bConfirmHaptic)
    {
        if (bConfirmHaptic)
            if (const auto* Player = HandheldPlayer.Get())
                FrontRoomsMobileHaptics::Play(Player->GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
        OnHandheldResume.ExecuteIfBound();
    }

    void Apply(double Now)
    {
        if (Frost && !FrozenBrush)
        {
            FrozenBrush = Frost->BrushIfReady();
            if (FrozenBrush) FrostImage->SetImage(FrozenBrush.Get());
        }
        const auto Pose = Motion.Read(Now, FrozenBrush.IsValid());
        if (Frost && !FrozenBrush && Pose.glass >= 1.f) Frost.Reset();
        if (FullscreenPreview && UsesHandheldMotion())
        {
            const float T = PeekDuration > 0. ? FMath::Clamp(float((Now - PeekAt) / PeekDuration), 0.f, 1.f) : 1.f;
            const float Ease = bPeeking ? 1.f - FMath::Pow(1.f - T, 3.f) : T * T * T;
            PeekOpacity = FMath::Lerp(PeekFrom, bPeeking ? 1.f : 0.f, Ease);
            if (!bPeeking && T >= 1.f) PreviewedPhoneRow = NAME_None;
            Body->SetRenderOpacity(1.f - PeekOpacity);
            FullscreenPreview->SetRenderOpacity(PeekOpacity);
            const EVisibility PeekVisibility = bPeeking ? EVisibility::SelfHitTestInvisible : EVisibility::HitTestInvisible;
            FullscreenPreview->SetVisibility(PeekOpacity > .001f ? PeekVisibility : EVisibility::Collapsed);
            UpdateHandheldPhoneColumn(Now);
        }
        FrostImage->SetRenderOpacity(Pose.frost * (1.f - PeekOpacity));
        Veil->SetRenderOpacity(Pose.veil * (1.f - PeekOpacity));
        if (bDesktop || UsesHandheldMotion())
        {
            Header->SetRenderOpacity(Pose.chrome);
            Footer->SetRenderOpacity(Pose.chrome);
            if (HandheldPrompt) HandheldPrompt->SetRenderOpacity(Pose.chrome);
            if (HandheldHitRegion) HandheldHitRegion->SetRenderOpacity((1.f - Pose.glass) * Pose.chrome);
        }
    }

    void UpdateHandheldPhoneColumn(double Now)
    {
        if (!SetHandheldPhoneColumnOpacity) return;

        // The handset and its live picture belong to the sheet again once its full-screen layer is gone.
        const bool bFullscreenOwnsPhone = PeekOpacity > .001f && !PreviewedPhoneRow.IsNone();
        if (bFullscreenOwnsPhone)
        {
            PhoneColumnReturnedAt = -1.;
        }
        else if (bFullscreenOwnedPhone && !FrontRoomsTouchDisplay::PrefersReducedMotion())
        {
            PhoneColumnReturnedAt = Now;
        }
        bFullscreenOwnedPhone = bFullscreenOwnsPhone;

        constexpr double ColumnFadeSeconds = .16;
        const float T = PhoneColumnReturnedAt < 0. ? 1.f :
            FMath::Clamp(float((Now - PhoneColumnReturnedAt) / ColumnFadeSeconds), 0.f, 1.f);
        if (T >= 1.f) PhoneColumnReturnedAt = -1.;
        SetHandheldPhoneColumnOpacity(bFullscreenOwnsPhone ? 0.f : 1.f - FMath::Pow(1.f - T, 3.f));
    }

    FReply OnDisplayQuestionKey(const FKeyEvent& Event)
    {
        const auto Pages = DesktopSettingsPages.Pin();
        if (!Pages || !Pages->HoldsDisplayQuestion()) return FReply::Unhandled();
        const FKey Key = Event.GetKey();
        const bool bNintendo = FrontRoomsTitleDevice(DesktopPreviewPlayer.Get(), EFrontRoomsTitleInput::Gamepad) ==
            FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
        const auto Use = FrontRoomsDisplaySettings::UseKey(Event,
            bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom,
            bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right);
        if (Use == FrontRoomsDisplaySettings::EKeyUse::ClosesSheet)
        {
            if (Key.IsGamepadKey())
                if (auto* Controller = Cast<AFrontRoomsCampaignController>(DesktopPreviewPlayer.Get()))
                    Controller->SuppressSettingsPadRelease(Key);
            if (DesktopCornerResume.IsBound()) DesktopCornerResume.Execute();
        }
        return FReply::Handled();
    }

    FReply OnDesktopCornerKey(const FGeometry& Geometry, const FKeyEvent& Event)
    {
        using ECorner = SFrontRoomsPauseSettingsPages::ECorner;
        const auto Pages = DesktopSettingsPages.Pin();
        if (!Pages) return FReply::Unhandled();

        const uint32 User = Event.GetUserIndex();
        const FKey Key = Event.GetKey();
        const ECorner Corner = Pages->FocusedCorner(User);
        if (Corner == ECorner::None)
        {
            if ((Key == EKeys::Down || Key == EKeys::S) && Pages->HasLastDesktopRowFocus(User))
            {
                if (!Event.IsRepeat()) Pages->MoveDesktopCorner(User, {0, 1});
                return FReply::Handled();
            }
            // The existing input processor records the real controller events before Slate navigates.
            const bool bDown = Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down;
            return bDown && DesktopPhonePad && Pages->HasLastDesktopRowFocus(User) ? FReply::Handled() : FReply::Unhandled();
        }
        if (FFrontRoomsDesktopSettingsPadInput::IsDirectionKey(Key)) return FReply::Handled();
        if (Event.IsRepeat()) return FReply::Handled();

        const int32 X = Key == EKeys::Left || Key == EKeys::A ? -1 : Key == EKeys::Right || Key == EKeys::D ? 1 : 0;
        if (X || Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Down || Key == EKeys::S)
        {
            Pages->MoveDesktopCorner(User, {X, Key == EKeys::Up || Key == EKeys::W ? -1 : 0});
            return FReply::Handled();
        }
        if (Key == EKeys::Q || Key == EKeys::E || Key == EKeys::Tab ||
            Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)
        {
            if (StepDesktopTab) StepDesktopTab(Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder ? -1 : 1);
            return FReply::Handled();
        }

        const auto* Player = DesktopPreviewPlayer.Get();
        const auto Device = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad);
        const bool bNintendo = Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
        const FKey Accept = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
        const FKey Back = bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
        if ((Key == Back || Key == EKeys::Escape) && OnDesktopBackKey.IsBound())
            return OnDesktopBackKey.Execute(Geometry, Event);
        if (Key == Accept || Key == EKeys::Enter)
        {
            if (Key.IsGamepadKey())
                if (auto* Controller = Cast<AFrontRoomsCampaignController>(DesktopPreviewPlayer.Get()))
                    Controller->SuppressSettingsPadRelease(Key);
            const auto& Click = Corner == ECorner::Resume ? DesktopCornerResume : DesktopCornerEnd;
            return Click.IsBound() ? Click.Execute() : FReply::Handled();
        }
        if (Key == EKeys::SpaceBar || Key == EKeys::BackSpace || Key == EKeys::Delete ||
            Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top)
            return FReply::Handled();
        return FReply::Unhandled();
    }

    bool HasDesktopPhonePad() const
    {
        return bPeeking && DesktopPhonePadUser.IsSet() && !PreviewedPhoneRow.IsNone() &&
            !Motion.IsClosing() && FullscreenPreview && FullscreenPreview->GetVisibility().IsVisible();
    }

    void EnsureTimer()
    {
        if (bTimerActive) return;
        bTimerActive = true;
        RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SFrontRoomsPauseOverlay::Animate));
    }

    EActiveTimerReturnType Animate(double, float)
    {
        const double Now = FPlatformTime::Seconds();
        Apply(Now);
        if (HasDesktopPhonePad())
        {
            const uint32 User = DesktopPhonePadUser.GetValue();
            const auto& Slate = FSlateApplication::Get();
            const FIntPoint Move = DesktopPhonePad->Read(User, Now, Slate.IsActive() && HasUserFocus(User).IsSet());
            if (Move != FIntPoint::ZeroValue) StepDesktopPhonePeek(PreviewedPhoneRow, Move.X != 0 ? Move.X : Move.Y);
            return EActiveTimerReturnType::Continue;
        }
        if (Motion.IsAnimating(Now) || Now - PeekAt < PeekDuration || PhoneColumnReturnedAt >= 0.)
            return EActiveTimerReturnType::Continue;

        bTimerActive = false;
        if (Motion.IsClosing())
        {
            TWeakPtr<SFrontRoomsPauseOverlay> WeakOverlay = SharedThis(this);
            // Detach after Slate's paint traversal and let a reopen cancel a scheduled close.
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                [WeakOverlay, Completed = MoveTemp(Closed)](float) mutable
                {
                    const auto Overlay = WeakOverlay.Pin();
                    if (Overlay && Overlay->Motion.IsClosing() && !Overlay->Motion.IsAnimating(FPlatformTime::Seconds()))
                        Completed.ExecuteIfBound();
                    return false;
                }));
        }
        return EActiveTimerReturnType::Stop;
    }

    frontrooms::migration::settings_sheet::Motion Motion;
    TSharedPtr<FFrontRoomsCaughtFrost> Frost;
    TSharedPtr<const FSlateBrush> FrozenBrush;
    TSharedPtr<SImage> FrostImage;
    TSharedPtr<SBorder> Veil;
    TSharedPtr<SWidget> Header, Footer, Body;
    TSharedPtr<SWidget> HandheldHitRegion, HandheldPrompt, FullscreenPreview;
    TFunction<void(float)> SetHandheldPhoneColumnOpacity;
    TWeakPtr<SWidget> BeforePeek, BeforePhonePadPeek;
    TWeakObjectPtr<APlayerController> DesktopPreviewPlayer;
    TSharedPtr<FFrontRoomsDesktopSettingsPadInput> DesktopPhonePad;
    TOptional<uint32> DesktopPhonePadUser;
    TFunction<void(FName, int32)> StepDesktopPhonePeek;
    FOnKeyDown OnDesktopPreviewKey, OnDesktopBackKey;
    TFunction<void(int32)> StepDesktopTab;
    TWeakPtr<SFrontRoomsPauseSettingsPages> DesktopSettingsPages;
    FOnClicked DesktopCornerEnd, DesktopCornerResume;
    double PeekAt = 0., PeekDuration = 0., PhoneColumnReturnedAt = -1.;
    bool bFullscreenOwnedPhone = false;
    float PeekFrom = 0.f, PeekOpacity = 0.f;
    EVisibility BodyRestVisibility = EVisibility::Visible;
    TOptional<uint32> PeekFinger;
    FName PreviewedPhoneRow;
    bool bPeeking = false;
    SOverlay::FOverlaySlot* BodySlot = nullptr;
    TWeakObjectPtr<APlayerController> HandheldPlayer;
    TOptional<FShadePointer> ShadePointer;
    TFunction<bool()> HandheldChildBack;
    TFunction<bool()> HandheldBindCapturing;
    FSimpleDelegate OnHandheldResume, Closed;
    bool bDesktop = false, bTimerActive = false;
};

#if WITH_DEV_AUTOMATION_TESTS
UObject* FrontRoomsPauseFrostResourceForTest(const SWidget& Overlay)
{
    return static_cast<const SFrontRoomsPauseOverlay&>(Overlay).FrostResourceForTest();
}
#endif

void AFrontRoomsCampaignController::PreviousSettingsTab()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>()) Mode->StepSettingsTab(*this, -1);
}

void AFrontRoomsCampaignController::NextSettingsTab()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>()) Mode->StepSettingsTab(*this, 1);
}

void AFrontRoomsCampaignController::UpdateForceFeedback(IInputInterface* Input, const int32 ControllerId)
{
    // Being caught pauses the world, which stops the engine's own effects; the game's pulses run on, as in the original.
    FrontRoomsMobileHaptics::DrivePad(GetWorld(), ForceFeedbackValues);
    Super::UpdateForceFeedback(Input, ControllerId);
}

void AFrontRoomsCampaignMode::StepSettingsTab(APlayerController& Player, int32 Direction)
{
    const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
    if (!bCampaignPaused || (Overlay && Overlay->HasPeek())) return;
    constexpr int32 Count = 4;
    ShowPauseOverlay(Player, (PauseTab + Direction + Count) % Count, Direction);
}

void AFrontRoomsCampaignMode::LoadCameraMotionPreference()
{
    int32 Percent = 100;
    if (auto* Setting = CameraMotionSetting(); Setting && GConfig &&
        GConfig->GetInt(Comfort, TEXT("CameraMotion"), Percent, GGameUserSettingsIni))
        Setting->Set(SnapCameraMotion(Percent) * .01f, ECVF_SetByGameSetting);
}

void AFrontRoomsCampaignMode::LoadPlayerPreferences()
{
    SetSoundCaptions(ReadBool(Assist, TEXT("Captions")));
    if (auto* Player = GetWorld()->GetFirstPlayerController())
        if (auto* Walker = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn()))
        {
            // A finger keeps its own speed and direction; the desktop's rows name the device they turn.
            using namespace FrontRoomsLookPreferences;
            const bool bTouch = FrontRoomsTouchDisplay::WantsTouchControls();
            Walker->ApplyControlPreferences(bTouch ? ReadLookScale() : MouseScale(),
                bTouch ? ReadBool(Controls, TEXT("InvertLook")) : Get(EChoice::InvertMouse) != 0,
                ReadBool(Comfort, TEXT("TapToBreak")));
        }
    if (auto* Runtime = GetRuntimeWorld())
    {
        auto& Handset = *Runtime->GetPhone();
        Handset.SetHoldToRaise(ReadBool(Assist, TEXT("HoldToRaise")));
        Handset.SetScreenTone(ReadPhoneScreenTone());
        Handset.SetPhoneByTap(ReadBool(Controls, TEXT("PhoneByTap")));
        Handset.SetTextPercent(ReadPhoneTextPercent());
        Handset.SetScreenPreferences(ReadBool(Phone, TEXT("ReduceEffects")), ReadBool(Phone, TEXT("MapArrow"), true));
    }
    UpdateRelayReadout();
}

namespace
{
    TOptional<FrontRoomsSettingsPhonePreview::FState> ReadSettingsPhonePreview(FName Row,
        const UFrontRoomsPlayerPhoneComponent* Handset, bool bFullscreen)
    {
        using namespace FrontRoomsSettingsPhonePreview;
        if (Row.IsNone()) return {};
        FState State;
        if (Row == TEXT("FrontRooms.Pause.PhoneTextSize")) State.Subject = ESubject::TextSize;
        else if (Row == TEXT("FrontRooms.Pause.PhoneScreen")) State.Subject = ESubject::Screen;
        else if (Row == TEXT("FrontRooms.Pause.PhoneMapArrow")) State.Subject = ESubject::MapArrow;
        else return {};
        State.TextPercent = ReadPhoneTextPercent();
        const auto Tone = ReadPhoneScreenTone();
        State.bDark = Tone == EFrontRoomsPhoneScreenTone::Dark ||
            (Tone == EFrontRoomsPhoneScreenTone::Auto && Handset && Handset->IsScreenDark(false));
        State.bMapArrow = ReadBool(Phone, TEXT("MapArrow"), true);
        State.bUseRaisedBody = bFullscreen && Handset && Handset->IsRaised() && !Handset->IsDocked() && Handset->GetLift() >= .999f;
        return State;
    }
}

bool AFrontRoomsCampaignMode::HandleDesktopSettingsPreviewKey(FKey Key)
{
    if (!bCampaignPaused || FrontRoomsTouchDisplay::WantsTouchControls()) return false;
    const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
    if (!Overlay || !Overlay->UsesDesktopMotion() || Overlay->IsClosing()) return false;
    const FName PhoneRow = Overlay->HasPeek() ? Overlay->PeekPhoneRow() : PauseSettingsPages ?
        PauseSettingsPages->FocusedDesktopPhoneRow() : NAME_None;
    if (PauseTab != 0 && PhoneRow.IsNone() && !Overlay->HasPeek()) return false;
    if (Overlay->HasPeek() && !PhoneRow.IsNone() && PauseSettingsPages)
    {
        // Retain the direct viewport key path when no Slate D-pad event has been observed.
        if (Overlay->IsObservedDesktopPhoneDPad(Key)) return true;
        // The original preview steps backward with left or up, forward with right or down.
        const bool bEarlier = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Up || Key == EKeys::W ||
            Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Up;
        const bool bLater = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Down || Key == EKeys::S ||
            Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_DPad_Down;
        if (bEarlier || bLater) return PauseSettingsPages->StepDesktopPhoneRow(PhoneRow, bEarlier ? -1 : 1);
    }
    const auto Device = FrontRoomsTitleDevice(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr, EFrontRoomsTitleInput::Gamepad);
    const FKey PadConfirm = Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo ?
        EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
    const bool bPreview = Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Top ||
        (Key == PadConfirm && PauseSettingsPages && PauseSettingsPages->HasFocusedPadPreview());
    const bool bDismiss = Key == EKeys::Escape || Key == EKeys::Enter ||
        Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_FaceButton_Bottom;
    if (!bPreview && !(Overlay->HasPeek() && bDismiss)) return false;
    Overlay->SetPeek(!Overlay->HasPeek(), Overlay->HasPeek() ? NAME_None : PhoneRow);
    return true;
}

void AFrontRoomsCampaignMode::ToggleCampaignPause(APlayerController& Player)
{
    if (!bStarted || bCaught) return;
    if (bCampaignPaused)
    {
        const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
        if (Overlay && Overlay->HasPeek())
        {
            Overlay->SetPeek(false);
            return;
        }
        // An open question about the screen never folds. Closing the sheet answers it.
        if (PauseSettingsPages && !PauseSettingsPages->HoldsDisplayQuestion() &&
            (PauseSettingsPages->HasDesktopControlBoard(true) || PauseSettingsPages->HasExpandedDesktopRow(true))) return;
        FrontRoomsDisplaySettings::CloseSheet();
        bCampaignPaused = false;
        if (Overlay && PauseSettingsPages)
        {
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const double Now = FPlatformTime::Seconds();
            if (Overlay->UsesDesktopMotion() || Overlay->UsesHandheldMotion())
                PauseSettingsPages->Close(Now, SFrontRoomsPauseOverlay::Delta(), bReduced);
            Overlay->Close(Now, bReduced, FSimpleDelegate::CreateWeakLambda(this, [this]
            {
                if (!bCampaignPaused) RemovePauseOverlay();
            }));
        }
        else RemovePauseOverlay();
        Player.SetPause(false);
        UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), false);
        Player.SetIgnoreMoveInput(false);
        Player.SetIgnoreLookInput(false);
        Player.bShowMouseCursor = false;
        Player.SetInputMode(FInputModeGameOnly());
        return;
    }

    if (UGameplayStatics::IsGamePaused(this) || !Player.SetPause(true)) return;
    bCampaignPaused = true;
    if (auto* Runtime = GetRuntimeWorld()) Runtime->GetPhone()->EndMapCall();
    UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), true);
    Player.SetIgnoreMoveInput(true);
    Player.SetIgnoreLookInput(true);
    Player.bShowMouseCursor = true;
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    ShowPauseOverlay(Player, PauseTab);
}

void AFrontRoomsCampaignMode::FollowWindow()
{
    auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Player) return;
    const bool bAway = FrontRoomsWindowFocus::IsAway();
    // As in the original, another program in front pauses the run. A close-up holds the world by itself and stays open.
    if (bAway && bStarted && !bCaught && !bCampaignPaused) ToggleCampaignPause(*Player);
    // With the window the game's viewport takes back the mouse and the keys that it had, although the sheet lies over it now.
    if (bWindowWasAway && !bAway && bCampaignPaused && PauseSettingsPages)
    {
        Player->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        PauseSettingsPages->TakeFocus();
    }
    bWindowWasAway = bAway;
}

void AFrontRoomsCampaignMode::RemovePauseOverlay()
{
    FrontRoomsDisplaySettings::CloseSheet();
    if (PauseOverlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(PauseOverlay.ToSharedRef());
    PauseOverlay.Reset();
    PauseSettingsPages.Reset();
}

void AFrontRoomsCampaignMode::EndCampaignFromPause(APlayerController& Player)
{
    const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
    if (!bCampaignPaused || (Overlay && Overlay->HasPeek()) ||
        (PauseSettingsPages && PauseSettingsPages->HasDesktopControlBoard())) return;
    RemovePauseOverlay();
    bCampaignPaused = false;
    Player.SetPause(false);
    UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), false);
    Player.SetIgnoreMoveInput(false);
    Player.SetIgnoreLookInput(false);
    const FString Options = bHasFixedSeed ? FString::Printf(TEXT("Seed=%d"), PreviewSeed) : FString{};
    UGameplayStatics::OpenLevelBySoftObjectPtr(this,
        TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview.Level0_CampaignPreview"))),
        true, Options);
}

void AFrontRoomsCampaignMode::ShowPauseOverlay(APlayerController& Player, int32 Tab, int32 Direction)
{
    if (!GEngine || !GEngine->GameViewport) return;
    const auto Existing = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
    const bool bReopening = Existing && Existing->IsClosing();
    if (PauseSettingsPages && Tab == PauseTab && !bReopening) return;
    if (!Existing || bReopening) FrontRoomsDisplaySettings::OpenSheet();
    const int32 Side = Direction != 0 ? Direction : Tab - PauseTab;
    PauseTab = Tab;
    TWeakObjectPtr<APlayerController> PausedPlayer(&Player);
    const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls();
    TFunction<bool()> HandheldChildBack;
    TFunction<bool()> HandheldBindCapturing;
    TFunction<FName()> ActiveHandheldRow;
    TFunction<FString()> PreviewHandheldLanguage;
    TFunction<bool(bool)> DesktopControls;
    TArray<TSharedRef<SWidget>> SettingsRows;
    const auto AddRow = [&SettingsRows](TSharedRef<SWidget> Widget)
    {
        SettingsRows.Add(MoveTemp(Widget));
    };
    UGameUserSettings* Quality = UGameUserSettings::GetGameUserSettings();
#if PLATFORM_WINDOWS
    if (Tab == 0 && Quality && !bHandheld)
        FrontRoomsDesktopGraphics::AppendDesktopRows(*Quality, SettingsRows);
    else
#endif
    if (Tab == 0 && Quality && bHandheld)
        FrontRoomsHandheldGraphics::Append(Player, *Quality, SettingsRows, HandheldChildBack);
    else if (Tab == 0 && Quality)
    {
        AddRow(Label(NSLOCTEXT("FrontRooms", "GraphicsQuality", "QUALITY")));
        static const FText Names[] = {
            NSLOCTEXT("FrontRooms", "QualityLow", "LOW"), NSLOCTEXT("FrontRooms", "QualityMedium", "MEDIUM"),
            NSLOCTEXT("FrontRooms", "QualityHigh", "HIGH"), NSLOCTEXT("FrontRooms", "QualityUltra", "ULTRA")
        };
        TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Choices->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(Names[Index])
                .IsEnabled_Lambda([Quality, Index] { return Quality->GetOverallScalabilityLevel() != Index; })
                .OnClicked_Lambda([Quality, Index]
                {
                    Quality->SetOverallScalabilityLevel(Index);
                    Quality->ApplyNonResolutionSettings();
                    Quality->SaveSettings();
                    return FReply::Handled();
                })
            ];
        }
        AddRow(Choices);
        AddRow(Label(NSLOCTEXT("FrontRooms", "MazeAirQuality", "VOLUMETRIC LIGHT")));
        const FText AirNames[] = {NSLOCTEXT("FrontRooms", "MazeAirLow", "LOW"),
            NSLOCTEXT("FrontRooms", "MazeAirHigh", "HIGH")};
        TSharedRef<SHorizontalBox> AirChoices = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(AirNames); ++Index)
        {
            const auto Mode = Index == 0 ? FrontRoomsProceduralAir::EQuality::Low : FrontRoomsProceduralAir::EQuality::High;
            AirChoices->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(AirNames[Index])
                .IsEnabled_Lambda([Mode] { return FrontRoomsProceduralAir::GetQuality() != Mode; })
                .OnClicked_Lambda([Mode]
                {
                    FrontRoomsProceduralAir::SetQuality(Mode);
                    return FReply::Handled();
                })
            ];
        }
        AddRow(AirChoices);
        AddRow(Label(NSLOCTEXT("FrontRooms", "FrameRate", "FRAME RATE")));
        TSharedRef<SHorizontalBox> Rates = SNew(SHorizontalBox);
        for (const int32 Limit : {30, 60, 120, 0})
        {
            Rates->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(Limit ? FText::AsNumber(Limit) : NSLOCTEXT("FrontRooms", "FrameRateUnlimited", "UNLIMITED"))
                .IsEnabled_Lambda([Quality, Limit] { return !FMath::IsNearlyEqual(Quality->GetFrameRateLimit(), float(Limit)); })
                .OnClicked_Lambda([Quality, Limit]
                {
                    Quality->SetFrameRateLimit(float(Limit));
                    Quality->ApplyNonResolutionSettings();
                    Quality->SaveSettings();
                    return FReply::Handled();
                })
            ];
        }
        AddRow(Rates);
        if (IsHDRAllowed() && Quality->SupportsHDRDisplayOutput())
        {
            const TWeakObjectPtr<UGameUserSettings> Display(Quality);
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "GraphicsHDR", "HDR DISPLAY"),
                [Display] { return Display.IsValid() && Display->IsHDREnabled(); },
                [Display](bool bOn)
                {
                    if (auto* Settings = Display.Get())
                    {
                        Settings->EnableHDRDisplayOutput(bOn, Settings->GetMaximumHDRDisplayNits());
                        Settings->SaveSettings();
                    }
                }));
        }
    }
    else if (bHandheld && (Tab == 1 || Tab == 3))
    {
        using namespace FrontRoomsHandheldSettingsRows;
        const auto Group = Make(Player);
        ActiveHandheldRow = QueryActiveRow(Group);
        OnPhonePreview(Group, [this](FName PhoneRow)
        {
            const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
            if (bCampaignPaused && Overlay && !Overlay->IsClosing()) Overlay->SetPeek(true, PhoneRow);
        });
        const auto CloseRow = BindBack(Group);
        HandheldChildBack = CloseRow;
        const auto W = [](const TCHAR* Text) { return FText::FromString(Text); };
        const auto Setting = [&](const TCHAR* Name, const TCHAR* Description, const TSharedRef<SWidget>& Value, FName Active = NAME_None)
        {
            AddRow(Row(Group, W(Name), W(Description), Value, 0.f, Active));
        };
        const auto* Runtime = GetRuntimeWorld();
        const auto* Handset = Runtime ? Runtime->GetPhone() : nullptr;
        const bool bPhone = Handset != nullptr;
        const auto UpdatePhone = [this](const TCHAR* Key, int32 Value)
        {
            if (!GConfig) return;
            GConfig->SetInt(Phone, Key, Value, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            LoadPlayerPreferences();
        };
        if (Tab == 1)
        {
            const FOption Motion[] = {{0, W(TEXT("OFF")), W(TEXT("STILL"))},
                {50, W(TEXT("50%")), W(TEXT("HALF"))}, {100, W(TEXT("100%")), W(TEXT("FULL"))}};
            Setting(TEXT("CAMERA MOTION"),
                TEXT("How much close-ups, shakes and dips move the camera. OFF keeps the view still; everything still happens."),
                Slider(Group, Motion, FrontRoomsTouchDisplay::PrefersReducedMotion() ? 0 : 100, []
                {
                    const auto* CVar = CameraMotionSetting();
                    return CVar ? FMath::RoundToInt(CVar->GetFloat() * 100.f) : 100;
                }, [this](int32 Value)
                {
                    if (!GConfig) return;
                    GConfig->SetInt(Comfort, TEXT("CameraMotion"), Value, GGameUserSettingsIni);
                    GConfig->Flush(false, GGameUserSettingsIni);
                    LoadCameraMotionPreference();
                }, TEXT("FrontRooms.Motion.Slider")), TEXT("FrontRooms.Pause.CameraMotion"));
            Setting(TEXT("REDUCE FLASHING"), bPhone
                ? TEXT("Lamp strobes become soft dips, dead tubes stop blinking and the phone's low warning dims smoothly. It reduces flashing; some bright changes remain.")
                : TEXT("Lamp strobes become soft dips and dead tubes stop blinking. It reduces flashing; some bright changes remain."),
                Switch(Group, FrontRoomsProceduralLighting::GetReduceFlashing, FrontRoomsProceduralLighting::SetReduceFlashing,
                    TEXT("FrontRooms.Pause.ReduceFlashing"), false, W(TEXT("STROBES")), W(TEXT("SOFT DIPS"))));
            if (bPhone)
            {
                AddRow(Header(Group, W(TEXT("PHONE"))));
                int32 Width = 0, Height = 0;
                Player.GetViewportSize(Width, Height);
                if (Width > 0 && Height > 0)
                {
                    using namespace frontrooms::migration::phoneMotion;
                    const bool bCjk = FrontRoomsPhoneCjk::Supports(FrontRoomsPhoneText::Language());
                    const auto Steps = TextSizeSteps(FrontRoomsTouchDisplay::PhoneViewport({double(Width), double(Height)}), bCjk);
                    if (Steps.count > 1)
                    {
                        TArray<FOption, TInlineAllocator<8>> Options;
                        const bool bDoubles = Steps.doubleTypeFrom > 0;
                        for (int32 Index = 0; Index < Steps.count; ++Index)
                        {
                            const int32 Percent = Steps.values[Index];
                            const FText Name = bDoubles && Index == Steps.count - 1 ? W(TEXT("LARGE"))
                                : Steps.count == 2 && Percent == 100 ? W(TEXT("STANDARD")) : FText::AsPercent(Percent / 100.);
                            const auto Lines = bDoubles ? W(Index == Steps.count - 1 ? TEXT("5 LINES") : TEXT("10 LINES")) : FText::GetEmpty();
                            Options.Add({Percent, Name, Lines});
                        }
                        const auto Read = [Steps] { return Steps.values[Steps.IndexFor(ReadPhoneTextPercent())]; };
                        const auto Save = [UpdatePhone](int32 Value) { UpdatePhone(TEXT("TextPercent"), Value); };
                        const FName Tag(TEXT("FrontRooms.Pause.PhoneTextSize"));
                        Setting(TEXT("PHONE TEXT SIZE"), bDoubles
                            ? TEXT("Makes the phone's words larger. LARGE doubles the letters, so half as many lines fit. Long pages scroll.")
                            : TEXT("Makes the phone's screen and everything on it larger. Long pages scroll."),
                            bDoubles && Steps.count == 2 ? Segments(Group, Options, Read, Save, Tag, false, 100)
                                : Slider(Group, Options, 100, Read, Save, Tag), Tag);
                    }
                }
                const FOption Screen[] = {{0, W(TEXT("AUTO")), W(TEXT("BY LAMPS"))},
                    {1, W(TEXT("LIGHT")), W(TEXT("BRIGHT"))}, {2, W(TEXT("DARK")), W(TEXT("BLACK"))}};
                Setting(TEXT("PHONE SCREEN"),
                    TEXT("AUTO turns the screen dark when the room's lamps are off. LIGHT or DARK keeps one look in every room."),
                    Segments(Group, Screen, [] { return static_cast<int32>(ReadPhoneScreenTone()); },
                        [UpdatePhone](int32 Value) { UpdatePhone(TEXT("Screen"), Value); }, TEXT("FrontRooms.Pause.PhoneScreen"), false, 0),
                    TEXT("FrontRooms.Pause.PhoneScreen"));
                Setting(TEXT("REDUCE SCREEN EFFECTS"),
                    TEXT("Takes the glare off the phone's screen. The low-battery warning is one soft dim, the charging bar stands still and the screen fades between light and dark."),
                    Switch(Group, [] { return ReadBool(Phone, TEXT("ReduceEffects")); },
                        [this](bool bOn) { SaveBool(Phone, TEXT("ReduceEffects"), bOn); LoadPlayerPreferences(); },
                        TEXT("FrontRooms.Pause.ReduceScreenEffects"), false, W(TEXT("FULL LOOK")), W(TEXT("PLAIN"))));
            }
        }
        else
        {
            TFunction<bool()> CloseLanguage;
            AddRow(FrontRoomsLanguageSettings::Create([this](const FString& Code)
            {
                if (!GConfig) return;
                GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Code, GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
                LoadPlayerPreferences();
            }, &CloseLanguage, [Group] { return PointScale(Group); },
                FSimpleDelegate::CreateLambda([CloseRow] { CloseRow(); }), &PreviewHandheldLanguage));
            OnRowOpening(Group, CloseLanguage);
            HandheldChildBack = [CloseLanguage, CloseRow] { return CloseLanguage() || CloseRow(); };
            Setting(TEXT("CAPTIONS"), TEXT("Captions for its steps and the other sounds that matter, with where each one comes from."),
                Switch(Group, [this] { return bSoundCaptions; },
                    [this](bool bOn) { SaveBool(Assist, TEXT("Captions"), bOn); SetSoundCaptions(bOn); },
                    TEXT("FrontRooms.Pause.Captions"), false, {}, W(TEXT("SOUNDS THAT HUNT YOU"))));
            Setting(TEXT("THREAT READOUT"),
                TEXT("Shows what hunts you, its state, its distance and its tier, on the HUD. The tier rises as you explore. An assist; off by default."),
                Switch(Group, [] { return ReadBool(Assist, TEXT("RelayReadout")); },
                    [this](bool bOn) { SaveBool(Assist, TEXT("RelayReadout"), bOn); UpdateRelayReadout(); },
                    TEXT("FrontRooms.Pause.ThreatReadout"), false, {}, W(TEXT("STATE · DISTANCE · TIER"))));
            if (bPhone)
                Setting(TEXT("PHONE MAP ARROW"),
                    TEXT("Adds an arrow to your room on the phone's map, showing which way you face. On by default."),
                    Switch(Group, [] { return ReadBool(Phone, TEXT("MapArrow"), true); },
                        [this](bool bOn) { SaveBool(Phone, TEXT("MapArrow"), bOn); LoadPlayerPreferences(); },
                        TEXT("FrontRooms.Pause.PhoneMapArrow"), true, {}, W(TEXT("YOUR FACING"))),
                    TEXT("FrontRooms.Pause.PhoneMapArrow"));
        }
    }
    else if (Tab == 1 && !bHandheld)
    {
        namespace UI = FrontRoomsDesktopSettingsRows;
        const auto Focus = MakeShared<UI::FFocus>();
        const auto W = [](const TCHAR* Text) { return FText::FromString(Text); };
        const auto Assign = [this](const TCHAR* Section, const TCHAR* Key, int32 At)
        {
            if (!GConfig) return;
            GConfig->SetInt(Section, Key, At, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            if (Section == Comfort) LoadCameraMotionPreference();
            else LoadPlayerPreferences();
        };

        TArray<UI::FChoice> Motion;
        const TCHAR* MotionNotes[] = {TEXT("STILL"), TEXT("HALF"), TEXT("FULL")};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(MotionNotes); ++Index)
        {
            const int32 Percent = Index * 50;
            Motion.Add({Percent ? W(Percent == 50 ? TEXT("50%") : TEXT("100%")) : W(TEXT("OFF")),
                W(MotionNotes[Index]), NAME_None,
                TAttribute<bool>::CreateLambda([Percent]
                {
                    const auto* Setting = CameraMotionSetting();
                    return Setting && FMath::RoundToInt(100.f * Setting->GetFloat()) == Percent;
                }),
                FOnClicked::CreateLambda([Assign, Percent]
                {
                    Assign(Comfort, TEXT("CameraMotion"), Percent);
                    return FReply::Handled();
                })});
        }
        AddRow(UI::SliderRow(Focus, W(TEXT("CAMERA MOTION")),
            W(TEXT("How much close-ups, shakes and dips move the camera. OFF keeps the view still; everything still happens.")),
            TEXT("FrontRooms.Pause.CameraMotion"), MoveTemp(Motion), {0.f, .5f, 1.f}, 2));
        AddRow(UI::SwitchRow(Focus, W(TEXT("REDUCE FLASHING")),
            W(TEXT("Lamp strobes become soft dips, dead tubes stop blinking and the phone's low warning dims smoothly. It reduces flashing; some bright changes remain.")),
            TEXT("FrontRooms.Pause.ReduceFlashing"), TAttribute<bool>::CreateLambda([] { return FrontRoomsProceduralLighting::GetReduceFlashing(); }),
            FrontRoomsProceduralLighting::SetReduceFlashing, false, W(TEXT("STROBES")), W(TEXT("SOFT DIPS"))));

        FrontRoomsSoundSettings::Append(*GetWorld(), Focus, SettingsRows);

        AddRow(UI::Section(W(TEXT("PHONE"))));
        int32 Width = 0, Height = 0;
        Player.GetViewportSize(Width, Height);
        if (Width > 0 && Height > 0)
        {
            using namespace frontrooms::migration::phoneMotion;
            const bool bCjk = FrontRoomsPhoneCjk::Supports(FrontRoomsPhoneText::Language());
            const auto Steps = TextSizeSteps(FrontRoomsTouchDisplay::PhoneViewport({double(Width), double(Height)}), bCjk);
            if (Steps.count > 1)
            {
                const bool bLarge = Steps.doubleTypeFrom > 0;
                const bool bSegments = bLarge && Steps.count == 2;
                TArray<UI::FChoice> SizeOptions;
                TArray<float> Positions;
                for (int32 Index = 0; Index < Steps.count; ++Index)
                {
                    const int32 Value = Steps.values[Index];
                    const bool bLast = Index == Steps.count - 1;
                    FText Size = bLarge && bLast ? W(TEXT("LARGE")) : bSegments ? W(TEXT("STANDARD")) : FText::AsPercent(Value / 100.);
                    FText Note;
                    if (bSegments) Note = W(bLast ? TEXT("5 LINES") : TEXT("10 LINES"));
                    else if (!Index) Note = W(TEXT("STANDARD"));
                    else if (bLast) Note = W(bLarge ? TEXT("5 LINES") : TEXT("DOUBLE"));
                    SizeOptions.Add({Size, Note, NAME_None,
                        TAttribute<bool>::CreateLambda([Steps, Index] { return Steps.IndexFor(ReadPhoneTextPercent()) == Index; }),
                        FOnClicked::CreateLambda([Assign, Value]
                        {
                            Assign(Phone, TEXT("TextPercent"), Value);
                            return FReply::Handled();
                        })});
                    Positions.Add(float(Value - Steps.values[0]) / (Steps.values[Steps.count - 1] - Steps.values[0]));
                }
                const FText Name = W(TEXT("PHONE TEXT SIZE"));
                const FText Sentence = W(bLarge
                    ? TEXT("Makes the phone's words larger. LARGE doubles the letters, so half as many lines fit. Long pages scroll.")
                    : TEXT("Makes the phone's screen and everything on it larger. Long pages scroll."));
                const int32 Default = Steps.IndexFor(100);
                const auto Row = bSegments ? UI::Segments(Focus, Name, Sentence, MoveTemp(SizeOptions), Default)
                    : UI::SliderRow(Focus, Name, Sentence, TEXT("FrontRooms.Pause.PhoneTextSize"),
                        MoveTemp(SizeOptions), MoveTemp(Positions), Default);
                AddRow(Row);
            }
        }

        const TCHAR* Tones[] = {TEXT("AUTO"), TEXT("LIGHT"), TEXT("DARK")};
        const TCHAR* ToneNotes[] = {TEXT("BY LAMPS"), TEXT("BRIGHT"), TEXT("BLACK")};
        TArray<UI::FChoice> ScreenChoices;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tones); ++Index)
            ScreenChoices.Add({W(Tones[Index]), W(ToneNotes[Index]), NAME_None,
                TAttribute<bool>::CreateLambda([Index] { return EFrontRoomsPhoneScreenTone(Index) == ReadPhoneScreenTone(); }),
                FOnClicked::CreateLambda([Assign, Index]
                {
                    Assign(Phone, TEXT("Screen"), Index);
                    return FReply::Handled();
                })});
        AddRow(UI::Segments(Focus, W(TEXT("PHONE SCREEN")),
            W(TEXT("AUTO turns the screen dark when the room's lamps are off. LIGHT or DARK keeps one look in every room.")),
            MoveTemp(ScreenChoices), 0));
        AddRow(UI::SwitchRow(Focus, W(TEXT("REDUCE SCREEN EFFECTS")),
            W(TEXT("Takes the glare off the phone's screen. The low-battery warning is one soft dim, the charging bar stands still and the screen fades between light and dark.")),
            TEXT("FrontRooms.Pause.PhoneReduceEffects"), TAttribute<bool>::CreateLambda([] { return ReadBool(Phone, TEXT("ReduceEffects")); }),
            [this](bool bOn) { SaveBool(Phone, TEXT("ReduceEffects"), bOn); LoadPlayerPreferences(); },
            false, W(TEXT("FULL LOOK")), W(TEXT("PLAIN"))));
    }
    else if (Tab == 1)
    {
        AddRow(Label(NSLOCTEXT("FrontRooms", "CameraMotion", "CAMERA MOTION")));
        TSharedRef<SHorizontalBox> MotionStops = SNew(SHorizontalBox);
        for (const int32 Percent : {0, 50, 100})
        {
            MotionStops->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton).Tag(FName(*FString::Printf(TEXT("FrontRooms.Motion.%d"), Percent)))
                .Text_Lambda([Percent]
                {
                    return Percent ? FText::AsPercent(Percent * .01) : SettingsText(NSLOCTEXT("FrontRooms", "MotionOff", "OFF"));
                })
                .IsEnabled_Lambda([Percent]
                {
                    const auto* Setting = CameraMotionSetting();
                    return Setting && !FMath::IsNearlyEqual(Setting->GetFloat(), Percent * .01f);
                })
                .OnClicked_Lambda([this, Percent]
                {
                    if (GConfig)
                    {
                        GConfig->SetInt(Comfort, TEXT("CameraMotion"), Percent, GGameUserSettingsIni);
                        GConfig->Flush(false, GGameUserSettingsIni);
                        LoadCameraMotionPreference();
                    }
                    return FReply::Handled();
                })
            ];
        }
        AddRow(MotionStops);
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "ReduceFlashing", "REDUCE FLASHING"),
            FrontRoomsProceduralLighting::GetReduceFlashing, FrontRoomsProceduralLighting::SetReduceFlashing));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "TapToBreak", "TAP TO BREAK GLASS"),
            [] { return ReadBool(Comfort, TEXT("TapToBreak")); },
            [this](bool bOn) { SaveBool(Comfort, TEXT("TapToBreak"), bOn); LoadPlayerPreferences(); }));
        AddRow(Label(NSLOCTEXT("FrontRooms", "PhoneTextSize", "PHONE TEXT SIZE")));
        int32 Width = 0, Height = 0;
        Player.GetViewportSize(Width, Height);
        if (Width > 0 && Height > 0)
        {
            using namespace frontrooms::migration::phoneMotion;
            const bool bCjk = FrontRoomsPhoneCjk::Supports(FrontRoomsPhoneText::Language());
            const auto Steps = TextSizeSteps(FrontRoomsTouchDisplay::PhoneViewport({double(Width), double(Height)}), bCjk);
            TSharedRef<SHorizontalBox> SizeOptions = SNew(SHorizontalBox);
            for (int32 Index = 0; Index < Steps.count; ++Index)
            {
                const int32 Value = Steps.values[Index];
                const bool bLarge = Index == Steps.count - 1 && Steps.doubleTypeFrom > 0;
                const FText Size = bLarge ? NSLOCTEXT("FrontRooms", "PhoneLarge", "LARGE")
                    : Steps.count == 2 && Value == 100 ? NSLOCTEXT("FrontRooms", "PhoneStandard", "STANDARD")
                    : FText::AsPercent(Value / 100.);
                SizeOptions->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
                [
                    SNew(SButton).Text(Size)
                    .IsEnabled_Lambda([Steps, Index] { return Index != Steps.IndexFor(ReadPhoneTextPercent()); })
                    .OnClicked_Lambda([this, Value]
                    {
                        if (GConfig)
                        {
                            GConfig->SetInt(Phone, TEXT("TextPercent"), Value, GGameUserSettingsIni);
                            GConfig->Flush(false, GGameUserSettingsIni);
                            LoadPlayerPreferences();
                        }
                        return FReply::Handled();
                    })
                ];
            }
            AddRow(SizeOptions);
        }
        AddRow(Label(NSLOCTEXT("FrontRooms", "PhoneScreen", "PHONE SCREEN")));
        static const FText ScreenTones[] = {
            NSLOCTEXT("FrontRooms", "PhoneAuto", "AUTO"), NSLOCTEXT("FrontRooms", "PhoneLight", "LIGHT"),
            NSLOCTEXT("FrontRooms", "PhoneDark", "DARK")
        };
        TSharedRef<SHorizontalBox> Tones = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(ScreenTones); ++Index)
        {
            Tones->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton).Text_Lambda([Index] { return SettingsText(ScreenTones[Index]); })
                .IsEnabled_Lambda([Index] { return EFrontRoomsPhoneScreenTone(Index) != ReadPhoneScreenTone(); })
                .OnClicked_Lambda([this, Index]
                {
                    if (GConfig)
                    {
                        GConfig->SetInt(Phone, TEXT("Screen"), Index, GGameUserSettingsIni);
                        GConfig->Flush(false, GGameUserSettingsIni);
                        LoadPlayerPreferences();
                    }
                    return FReply::Handled();
                })
            ];
        }
        AddRow(Tones);
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "PhoneReduceEffects", "REDUCE SCREEN EFFECTS"),
            [] { return ReadBool(Phone, TEXT("ReduceEffects")); },
            [this](bool bOn) { SaveBool(Phone, TEXT("ReduceEffects"), bOn); LoadPlayerPreferences(); }));
    }
    else if (Tab == 2 && bHandheld)
    {
        using namespace FrontRoomsHandheldSettingsRows;
        const auto Group = Make(Player);
        HandheldChildBack = BindBack(Group);
        const auto W = [](const TCHAR* Words) { return FText::FromString(Words); };
        const auto Section = [&](const TCHAR* Name) { AddRow(Header(Group, W(Name))); };
        const auto Setting = [&](const TCHAR* Name, const TCHAR* Description, TSharedRef<SWidget> Value)
        {
            AddRow(Row(Group, W(Name), W(Description), Value));
        };
        const auto Preference = [&](EControlPreference Key, TConstArrayView<FOption> Options, FName Tag)
        {
            return Segments(Group, Options,
                [Key] { return FrontRoomsTouchDisplay::ControlPreference(Key); },
                [Key](int32 Value) { FrontRoomsTouchDisplay::SaveControlPreference(Key, Value); }, Tag, false, 1);
        };
        const auto Percent = [&](EControlPreference Key, TConstArrayView<int32> Stops, int32 Default, FName Tag)
        {
            TArray<FOption, TInlineAllocator<5>> Options;
            for (const int32 Stop : Stops)
            {
                FText Note;
                if (Key == EControlPreference::LookSpeed)
                {
                    if (Stop == 60) Note = W(TEXT("0.12°"));
                    else if (Stop == 100) Note = W(TEXT("0.20° PER PT"));
                    else if (Stop == 150) Note = W(TEXT("0.30°"));
                }
                Options.Add({Stop, FText::AsPercent(Stop / 100.), Note});
            }
            return Slider(Group, Options, Default,
                [Key] { return FrontRoomsTouchDisplay::ControlPreference(Key); },
                [Key](int32 Value) { FrontRoomsTouchDisplay::SaveControlPreference(Key, Value); }, Tag);
        };
        const auto Word = [&](const TCHAR* Name, const TCHAR* Value, const TCHAR* Description)
        {
            Setting(Name, Description, ValueLabel(Group, W(Value), true));
        };
        const auto ToggleSwitch = [&](const TCHAR* Name, const TCHAR* Description,
            TFunction<bool()> Read, TFunction<void(bool)> Save, FName Tag = NAME_None,
            bool bDefault = false, FText OffNote = {}, FText OnNote = {})
        {
            Setting(Name, Description, Switch(Group, MoveTemp(Read), MoveTemp(Save), Tag,
                bDefault, MoveTemp(OffNote), MoveTemp(OnNote)));
        };

        const auto* Runtime = GetRuntimeWorld();
        const auto* Handset = Runtime ? Runtime->GetPhone() : nullptr;
        const bool bPhone = Handset != nullptr;
        const bool bBody = Runtime && Runtime->bBodyDoors;
        using External = FrontRoomsDesktopControlsSettings::EExternalDevice;
        const auto FoldRow = BindBack(Group);
        auto Input = FrontRoomsDesktopControlsSettings::MakeHandheld(Player,
            TAttribute<float>::CreateLambda([Group] { return PointScale(Group); }),
            TAttribute<bool>::CreateLambda([] { return ReadBool(Comfort, TEXT("TapToBreak")); }),
            bBody, FSimpleDelegate::CreateLambda([FoldRow] { FoldRow(); }));
        HandheldBindCapturing = Input.Capturing;
        if (Input.CloseController)
        {
            OnRowOpening(Group, Input.CloseController);
            HandheldChildBack = [CloseMap = Input.CloseController, FoldRow] { return CloseMap() || FoldRow(); };
        }
        const auto AddExternal = [&](External Device)
        {
            if (Device == External::Keyboard && !Input.Keys.IsEmpty())
            {
                AddRow(Header(Group, Input.KeyboardHeading));
                for (const auto& Key : Input.Keys)
                {
                    const bool bCanChange = Key.Editor.IsValid();
                    AddRow(Row(Group, Key.Name, bCanChange
                            ? W(TEXT("Choose it, then press the key you want for it."))
                            : FText::GetEmpty(),
                        bCanChange ? Key.Editor.ToSharedRef() : ValueLabel(Group, Key.Value, true)));
                }
            }
            else if (Device == External::Controller && Input.Controller)
            {
                AddRow(Header(Group, Input.ControllerHeading));
                AddRow(Input.Controller.ToSharedRef());
            }
        };
        AddExternal(Input.First);
        Section(TEXT("GESTURES"));
        Word(TEXT("MOVE"), TEXT("STICK"), TEXT("Push the stick to walk; past its ring you run."));
        Word(TEXT("LOOK"), TEXT("DRAG"), TEXT("Drag on the look side of the screen to turn your head."));
        Word(bBody ? TEXT("SLOW · QUIET STEPS") : TEXT("SLOW · UNHEARD"), TEXT("INSIDE THE RING"),
            bBody ? TEXT("Slow footsteps are not heard. Doors still make a sound.") :
            TEXT("Keep the stick inside its ring: you walk slowly, and slow steps are not heard."));
        Word(bBody ? TEXT("DOORS") : TEXT("USE · DOOR"), bBody ? TEXT("BODY") : TEXT("USE"),
            bBody ? TEXT("Walk into a door to push it. Turn, aim at the door and step back to pull it shut. USE only unlocks.") :
            TEXT("Tap USE, or the door itself, to open it."));
        if (bPhone)
            Word(TEXT("PHONE"), TEXT("SWIPE"), TEXT("Swipe in from the right edge to bring the phone. Push it to the right to put it aside."));

        Section(TEXT("LOOK"));
        Setting(TEXT("LOOK SPEED"), TEXT("How far the view turns for each point you drag. 100% turns 0.20° per point."),
            Percent(EControlPreference::LookSpeed, FrontRoomsTouchDisplay::LookSpeedStops, 100,
                TEXT("FrontRooms.Pause.TouchLookSpeed")));
        ToggleSwitch(TEXT("INVERT LOOK"), TEXT("Dragging up looks down."),
            [] { return ReadBool(Controls, TEXT("InvertLook")); },
            [this](bool bOn) { SaveBool(Controls, TEXT("InvertLook"), bOn); LoadPlayerPreferences(); },
            NAME_None, false, W(TEXT("DRAG UP · LOOK UP")), W(TEXT("DRAG UP · LOOK DOWN")));
        if (FrontRoomsTouchDisplay::GyroLookPreference().IsSet())
        {
            const FOption Options[] = {
                {static_cast<int32>(EGyroLookMode::Off), W(TEXT("OFF"))},
                {static_cast<int32>(EGyroLookMode::WhileTouching), W(TEXT("WHILE TOUCHING")), W(TEXT("FINGER DOWN"))},
                {static_cast<int32>(EGyroLookMode::Always), W(TEXT("ALWAYS")), W(TEXT("ANY TIME"))}
            };
            Setting(TEXT("GYRO LOOK"), TEXT("Turn by tilting the phone: only while a finger is on the screen, or always."),
                Segments(Group, Options,
                    [] { return static_cast<int32>(FrontRoomsTouchDisplay::GyroLookPreference().Get(EGyroLookMode::Off)); },
                    [](int32 Value) { FrontRoomsTouchDisplay::SaveGyroLookPreference(static_cast<EGyroLookMode>(Value)); },
                    TEXT("FrontRooms.Pause.TouchGyro"), false, 0));
        }

        Section(TEXT("MOVE"));
        Setting(TEXT("STICK"), TEXT("FLOATING starts the stick where your thumb lands; FIXED keeps it in one place."),
            Preference(EControlPreference::FloatingStick, {{1, W(TEXT("FLOATING")), W(TEXT("UNDER THUMB"))}, {0, W(TEXT("FIXED")), W(TEXT("ONE SPOT"))}},
                TEXT("FrontRooms.Pause.TouchStick")));
        Setting(TEXT("RUN"), TEXT("STICK: push past the ring to run. BUTTON: a RUN button above the stick."),
            Preference(EControlPreference::RunWithStick, {{1, W(TEXT("STICK")), W(TEXT("PUSH OUT"))}, {0, W(TEXT("BUTTON")), W(TEXT("OVER STICK"))}},
                TEXT("FrontRooms.Pause.TouchRun")));
        const FOption Break[] = {{0, W(TEXT("HOLD USE")), W(TEXT("HELD DOWN"))}, {1, W(TEXT("TAP USE")), W(TEXT("+0.35 S"))}};
        Setting(TEXT("BREAK GLASS"), TEXT("HOLD keeps USE down to break a pane. TAP banks a little progress per tap, never faster than holding."),
            Segments(Group, Break,
                [] { return int32(ReadBool(Comfort, TEXT("TapToBreak"))); },
                [this](int32 Value) { SaveBool(Comfort, TEXT("TapToBreak"), Value != 0); LoadPlayerPreferences(); },
                    TEXT("FrontRooms.Pause.TouchBreakGlass"), false, 0));
        if (bPhone)
        {
            const FOption Raise[] = {{0, W(TEXT("TOGGLE")), W(TEXT("STAYS UP"))}, {1, W(TEXT("HOLD")), W(TEXT("IF HELD"))}};
            Setting(TEXT("RAISE PHONE"),
                TEXT("TOGGLE: swipe in from the right edge to bring the phone, push it right to put it aside. HOLD: it stays up only while your thumb holds it in."),
                Segments(Group, Raise,
                    [] { return int32(ReadBool(Assist, TEXT("HoldToRaise"))); },
                    [this](int32 Value) { SaveBool(Assist, TEXT("HoldToRaise"), Value != 0); LoadPlayerPreferences(); },
                    TEXT("FrontRooms.Pause.TouchRaise"), false, 0));
            ToggleSwitch(TEXT("PHONE BY TAP"), TEXT("A tap on the groove at the right edge brings the phone; a tap on its plastic puts it away."),
                [] { return ReadBool(Controls, TEXT("PhoneByTap")); },
                [this](bool bOn) { SaveBool(Controls, TEXT("PhoneByTap"), bOn); LoadPlayerPreferences(); });
        }

        if (auto* Local = Player.GetLocalPlayer())
        {
            const TWeakObjectPtr<UFrontRoomsPhoneHintOverlaySubsystem> Hints(
                Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>());
            if (Hints.IsValid())
            {
                ToggleSwitch(TEXT("STICK HINTS"), TEXT("Words on the stick that teach the walk and the run. ON shows them again."),
                    [Hints] { const auto* Settings = Hints.Get(); return Settings && Settings->StickHintsOn(); },
                    [Hints](bool bOn) { if (auto* Settings = Hints.Get()) Settings->SetStickHintsEnabled(bOn); },
                    TEXT("FrontRooms.Pause.StickHints"), true, {}, W(TEXT("WORDS ON THE STICK")));
                if (bPhone)
                    ToggleSwitch(TEXT("PHONE HINTS"),
                        TEXT("Words beside the raised phone that name its keys, when you play with a keyboard or a pad. On touch, the marks that show where the phone comes back and how to put it away. ON shows them again."),
                        [Hints] { const auto* Settings = Hints.Get(); return Settings && Settings->PhoneHintsOn(); },
                        [Hints](bool bOn) { if (auto* Settings = Hints.Get()) Settings->SetPhoneHintsEnabled(bOn); },
                        TEXT("FrontRooms.Pause.PhoneHints"), true, {}, W(TEXT("KEYS BESIDE THE PHONE")));
            }
        }
        Section(TEXT("LAYOUT"));
        Setting(TEXT("CONTROLS SIZE"), TEXT("The size of the stick, USE and the buttons."),
            Percent(EControlPreference::Scale, FrontRoomsTouchDisplay::SizeStops, 100, TEXT("FrontRooms.Pause.TouchSize")));
        Setting(TEXT("CONTROLS OPACITY"), TEXT("How solid the empty controls look. A control that carries a word stays solid."),
            Percent(EControlPreference::Opacity, FrontRoomsTouchDisplay::OpacityStops, 34, TEXT("FrontRooms.Pause.TouchOpacity")));
        if (FrontRoomsMobileHaptics::PreferencesAvailable())
        {
            Section(TEXT("HAPTICS"));
            ToggleSwitch(TEXT("GAMEPLAY"), TEXT("Vibration for doors, glass, being seen and being caught."),
                [] { return FrontRoomsMobileHaptics::IsEnabled(true); },
                [this](bool bOn)
                {
                    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                    FrontRoomsMobileHaptics::SetEnabled(true, bOn);
                }, NAME_None, true);
            ToggleSwitch(TEXT("CONTROLS"), TEXT("Vibration for the run click, USE and menu presses."),
                [] { return FrontRoomsMobileHaptics::IsEnabled(false); },
                [this](bool bOn)
                {
                    FrontRoomsMobileHaptics::SetEnabled(false, bOn);
                    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                }, NAME_None, true);
        }
        for (const auto Device : {External::Controller, External::Keyboard})
            if (Device != Input.First) AddExternal(Device);
    }
    else if (Tab == 2)
    {
        namespace UI = FrontRoomsDesktopSettingsRows;
        const auto Focus = MakeShared<UI::FFocus>();
        const auto W = [](const TCHAR* Text) { return FText::FromString(Text); };
        const auto* Runtime = GetRuntimeWorld();
        const auto TapToBreak = TAttribute<bool>::CreateLambda([] { return ReadBool(Comfort, TEXT("TapToBreak")); });
        AddRow(UI::Section(W(TEXT("KEYS"))));
        auto ControlBoards = FrontRoomsDesktopControlsSettings::Make(Player, TapToBreak, Runtime && Runtime->bBodyDoors,
            FSimpleDelegate::CreateLambda([Weak = TWeakPtr<UI::FFocus>(Focus)]
            {
                if (const auto Group = Weak.Pin()) UI::CloseCurrent(*Group);
            }));
        for (auto& Row : ControlBoards.Rows) AddRow(MoveTemp(Row));
        DesktopControls = MoveTemp(ControlBoards.HasOpenBoard);
        Focus->BeforeOpen = FSimpleDelegate::CreateLambda([CloseBoard = DesktopControls]
        {
            if (CloseBoard) CloseBoard(true);
        });

        const auto UseWord = [PausedPlayer](FStringView Pattern)
        {
            const FString Use = FrontRoomsDesktopControlsSettings::UseLabel(PausedPlayer.Get());
            return FText::FromString(FrontRoomsPhoneText::Format(Pattern, Use, FrontRoomsPhoneText::Language()));
        };
        TArray<UI::FChoice> BreakModes;
        TArray<UI::FChoice> RaiseModes;
        for (const bool bAlternate : {false, true})
        {
            const FName BreakTag = bAlternate ? TEXT("FrontRooms.Pause.BreakGlass.Tap") : TEXT("FrontRooms.Pause.BreakGlass.Hold");
            BreakModes.Add({FText::GetEmpty(), W(bAlternate ? TEXT("+0.35 S") : TEXT("HELD DOWN")), BreakTag,
                TAttribute<bool>::CreateLambda([TapToBreak, bAlternate] { return TapToBreak.Get() == bAlternate; }),
                FOnClicked::CreateLambda([this, bAlternate]
                {
                    SaveBool(Comfort, TEXT("TapToBreak"), bAlternate);
                    LoadPlayerPreferences();
                    return FReply::Handled();
                }),
                TAttribute<FText>::CreateLambda([UseWord, bAlternate]
                {
                    return UseWord(bAlternate ? TEXTVIEW("TAP {0}") : TEXTVIEW("HOLD {0}"));
                })});
            RaiseModes.Add({W(bAlternate ? TEXT("HOLD") : TEXT("TOGGLE")), W(bAlternate ? TEXT("IF HELD") : TEXT("STAYS UP")), NAME_None,
                TAttribute<bool>::CreateLambda([bAlternate] { return ReadBool(Assist, TEXT("HoldToRaise")) == bAlternate; }),
                FOnClicked::CreateLambda([this, bAlternate]
                {
                    SaveBool(Assist, TEXT("HoldToRaise"), bAlternate);
                    LoadPlayerPreferences();
                    return FReply::Handled();
                })});
        }
        AddRow(UI::Segments(Focus, W(TEXT("BREAK GLASS")), TAttribute<FText>::CreateLambda([UseWord]
            {
                return UseWord(TEXTVIEW("HOLD keeps {0} down to break a pane. TAP banks a little progress per tap, never faster than holding."));
            }), MoveTemp(BreakModes), 0));
        AddRow(UI::Segments(Focus, W(TEXT("RAISE PHONE")), TAttribute<FText>::CreateLambda([PausedPlayer]
            {
                const FString Key = FrontRoomsDesktopControlsSettings::PhoneLabel(PausedPlayer.Get());
                return FText::FromString(FrontRoomsPhoneText::Format(
                    TEXTVIEW("TOGGLE: {0} raises the phone, {0} again lowers it. HOLD: it stays up only while you hold {0}."),
                    Key, FrontRoomsPhoneText::Language()));
            }), MoveTemp(RaiseModes), 0));
        if (auto* Local = Player.GetLocalPlayer())
        {
            const TWeakObjectPtr<UFrontRoomsPhoneHintOverlaySubsystem> Hints(Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>());
            if (Hints.IsValid())
                AddRow(UI::SwitchRow(Focus, W(TEXT("PHONE HINTS")),
                    W(TEXT("Words beside the raised phone that name its keys, when you play with a keyboard or a pad. ON shows them again.")),
                    TEXT("FrontRooms.Pause.PhoneHints"),
                    TAttribute<bool>::CreateLambda([Hints] { const auto* Settings = Hints.Get(); return Settings && Settings->PhoneHintsOn(); }),
                    [Hints](bool bOn) { if (auto* Settings = Hints.Get()) Settings->SetPhoneHintsEnabled(bOn); },
                    true, {}, W(TEXT("KEYS BESIDE THE PHONE"))));
        }
        FrontRoomsLookSettings::Append(Focus,
            FSimpleDelegate::CreateUObject(this, &AFrontRoomsCampaignMode::LoadPlayerPreferences), SettingsRows);
    }
    else
    {

        const auto ChooseLanguage = [this](const FString& Code)
        {
            if (!GConfig) return;
            GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Code, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            LoadPlayerPreferences();
        };
        if (!bHandheld)
        {
            namespace UI = FrontRoomsDesktopSettingsRows;
            const auto Focus = MakeShared<UI::FFocus>();
            const auto LanguageRow = FrontRoomsLanguageSettings::CreateDesktop(Player, ChooseLanguage,
                FSimpleDelegate::CreateLambda([Weak = TWeakPtr<UI::FFocus>(Focus)]
                {
                    if (const auto Group = Weak.Pin()) UI::CloseCurrent(*Group);
                }));
            AddRow(LanguageRow);
            const auto W = [](const TCHAR* Text) { return FText::FromString(Text); };
            AddRow(UI::SwitchRow(Focus, W(TEXT("CAPTIONS")),
                W(TEXT("Captions for its steps and the other sounds that matter, with where each one comes from.")),
                TEXT("FrontRooms.Pause.Captions"), TAttribute<bool>::CreateLambda([this] { return bSoundCaptions; }),
                [this](bool bOn) { SaveBool(Assist, TEXT("Captions"), bOn); SetSoundCaptions(bOn); },
                false, {}, W(TEXT("SOUNDS THAT HUNT YOU"))));
            AddRow(UI::SwitchRow(Focus, W(TEXT("THREAT READOUT")),
                W(TEXT("Shows what hunts you, its state, its distance and its tier, on the HUD. The tier rises as you explore. An assist; off by default.")),
                TEXT("FrontRooms.Pause.ThreatReadout"), TAttribute<bool>::CreateLambda([] { return ReadBool(Assist, TEXT("RelayReadout")); }),
                [this](bool bOn) { SaveBool(Assist, TEXT("RelayReadout"), bOn); UpdateRelayReadout(); },
                false, {}, W(TEXT("STATE · DISTANCE · TIER"))));
            AddRow(UI::SwitchRow(Focus, W(TEXT("PHONE MAP ARROW")),
                W(TEXT("Adds an arrow to your room on the phone's map, showing which way you face. On by default.")),
                TEXT("FrontRooms.Pause.PhoneMapArrow"), TAttribute<bool>::CreateLambda([] { return ReadBool(Phone, TEXT("MapArrow"), true); }),
                [this](bool bOn) { SaveBool(Phone, TEXT("MapArrow"), bOn); LoadPlayerPreferences(); },
                true, {}, W(TEXT("YOUR FACING"))));
        }
        else
        {
            AddRow(FrontRoomsLanguageSettings::Create(ChooseLanguage, &HandheldChildBack));
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "Captions", "CAPTIONS"),
                [this] { return bSoundCaptions; },
                [this](bool bOn) { SaveBool(Assist, TEXT("Captions"), bOn); SetSoundCaptions(bOn); }));
            auto ThreatReadout = Toggle(NSLOCTEXT("FrontRooms", "ThreatReadout", "THREAT READOUT"),
                [] { return ReadBool(Assist, TEXT("RelayReadout")); },
                [this](bool bOn) { SaveBool(Assist, TEXT("RelayReadout"), bOn); UpdateRelayReadout(); });
            ThreatReadout->SetTag(FName(TEXT("FrontRooms.Pause.ThreatReadout")));
            AddRow(MoveTemp(ThreatReadout));
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "PhoneMapArrow", "PHONE MAP ARROW"),
                [] { return ReadBool(Phone, TEXT("MapArrow"), true); },
                [this](bool bOn) { SaveBool(Phone, TEXT("MapArrow"), bOn); LoadPlayerPreferences(); }));
        }
    }

    const bool bReduceMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
    using EOpening = SFrontRoomsPauseSettingsPages::EOpening;
    EOpening Opening = bHandheld ? EOpening::Handheld : EOpening::Instant;
    if (!bHandheld)
    {
        const bool bLeadingHeader = (Tab == 0 && Quality) || Tab == 2;
        Opening = bLeadingHeader ? EOpening::DesktopWithHeader : EOpening::Desktop;
    }
    if (PauseSettingsPages)
    {
        PauseSettingsPages->Deal(SettingsRows, Side, bReduceMotion, Opening, MoveTemp(DesktopControls), &Player, !bHandheld && Tab == 0);
        if (bHandheld)
        {
            PauseSettingsPages->SetHandheldPreviews(MoveTemp(ActiveHandheldRow), MoveTemp(PreviewHandheldLanguage));
            if (Existing) Existing->SetHandheldChildBack(MoveTemp(HandheldChildBack), MoveTemp(HandheldBindCapturing));
        }
        if (bReopening)
        {
            Existing->Open(bReduceMotion);
            if (bHandheld)
                Player.SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Existing).SetHideCursorDuringCapture(false));
        }
        return;
    }

    SAssignNew(PauseSettingsPages, SFrontRoomsPauseSettingsPages);
    PauseSettingsPages->Deal(SettingsRows, Side, bReduceMotion, Opening, MoveTemp(DesktopControls), &Player, !bHandheld && Tab == 0);

    if (bHandheld)
    {
        PauseSettingsPages->SetHandheldPreviews(MoveTemp(ActiveHandheldRow), MoveTemp(PreviewHandheldLanguage));
        using FPhoneState = FrontRoomsSettingsPhonePreview::FState;
        const auto ReadPreview = [this](FName PhoneRow, bool bFullscreen)
        {
            const auto* Runtime = GetRuntimeWorld();
            return ReadSettingsPhonePreview(PhoneRow, Runtime ? Runtime->GetPhone() : nullptr, bFullscreen);
        };
        const auto HandsetColumn = TAttribute<TOptional<FPhoneState>>::CreateLambda([this, ReadPreview]
        {
            return ReadPreview(PauseSettingsPages ? PauseSettingsPages->CurrentHandheldPhoneRow() : NAME_None, false);
        });
        const auto LanguageColumn = TAttribute<FString>::CreateLambda([this]
        {
            return PauseSettingsPages ? PauseSettingsPages->CurrentHandheldLanguage() : FString();
        });
        const auto HandsetFullscreen = TAttribute<TOptional<FPhoneState>>::CreateLambda([this, ReadPreview]
        {
            const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
            return ReadPreview(Overlay ? Overlay->PeekPhoneRow() : NAME_None, true);
        });
        const auto CardState = TAttribute<TOptional<FrontRoomsHandheldSettingsPhoneCard::FState>>::CreateLambda([this, HandsetFullscreen]
        {
            const auto State = HandsetFullscreen.Get();
            if (!State) return TOptional<FrontRoomsHandheldSettingsPhoneCard::FState>();
            const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
            return TOptional<FrontRoomsHandheldSettingsPhoneCard::FState>({*State, static_cast<int32>(ReadPhoneScreenTone()), Overlay && Overlay->HasPeek()});
        });
        const auto SelectPhoneValue = FrontRoomsHandheldSettingsPhoneCard::FOnSelect::CreateWeakLambda(this, [this](int32 Value)
        {
            const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
            if (!Overlay || !Overlay->HasPeek() || !GConfig) return;
            const FName Row = Overlay->PeekPhoneRow();
            if (Row == TEXT("FrontRooms.Pause.PhoneMapArrow")) SaveBool(Phone, TEXT("MapArrow"), Value != 0);
            else
            {
                const TCHAR* Field = Row == TEXT("FrontRooms.Pause.PhoneTextSize") ? TEXT("TextPercent") : TEXT("Screen");
                GConfig->SetInt(Phone, Field, Value, GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
            }
            LoadPlayerPreferences();
        });
        const auto Fullscreen = SNew(SOverlay).Tag(TEXT("FrontRooms.Pause.HandheldFullscreen"))
            .Visibility(EVisibility::SelfHitTestInvisible)
            + SOverlay::Slot()
            [
                SNew(SBox).Visibility_Lambda([HandsetFullscreen]
                {
                    return HandsetFullscreen.Get().IsSet() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
                })[FrontRoomsHandheldSettingsPreview::CreatePeek(Player)]
            ]
            + SOverlay::Slot()[FrontRoomsSettingsPhonePreview::Create(Player, HandsetFullscreen)]
            + SOverlay::Slot()[FrontRoomsHandheldSettingsPhoneCard::Create(Player, CardState, SelectPhoneValue)];
        const auto End = FSimpleDelegate::CreateWeakLambda(this, [this, PausedPlayer]
        {
            if (!PausedPlayer.IsValid()) return;
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            EndCampaignFromPause(*PausedPlayer);
        });
        const auto Resume = FSimpleDelegate::CreateWeakLambda(this, [this, PausedPlayer]
        {
            if (!PausedPlayer.IsValid()) return;
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            ToggleCampaignPause(*PausedPlayer);
        });
        const auto Frame = FrontRoomsHandheldSettingsFrame::Make(Player, PauseSettingsPages.ToSharedRef(),
            [this] { return PauseTab; },
            [this, PausedPlayer](int32 Index)
            {
                if (!PausedPlayer.IsValid()) return;
                FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                ShowPauseOverlay(*PausedPlayer, Index);
            }, End, Resume, FSimpleDelegate::CreateWeakLambda(this, [this]
            {
                const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
                if (bCampaignPaused && Overlay && !Overlay->IsClosing())
                {
                    const FName Row = PauseSettingsPages ? PauseSettingsPages->CurrentHandheldPhoneRow() : NAME_None;
                    if (PauseTab == 0 || !Row.IsNone()) Overlay->SetPeek(true, Row);
                }
            }), {HandsetColumn, LanguageColumn});
        const auto Frost = Player.IsLocalController() && Player.GetViewTarget()
            ? FFrontRoomsCaughtFrost::Arm(*GEngine->GameViewport, *GetWorld()) : nullptr;
        const auto Overlay = SNew(SFrontRoomsPauseOverlay)
            .AnimateDesktop(false).Frost(Frost).Header(Frame.Header).Footer(Frame.Actions).Body(Frame.Body)
            .HandheldPlayer(PausedPlayer).HandheldHitRegion(Frame.Sheet).HandheldPrompt(Frame.Prompt)
            .SetHandheldPhoneColumnOpacity(Frame.SetPhoneColumnOpacity)
            .FullscreenPreview(Fullscreen)
            .OnHandheldResume(FSimpleDelegate::CreateWeakLambda(this, [this, PausedPlayer]
            {
                if (PausedPlayer.IsValid() && bCampaignPaused) ToggleCampaignPause(*PausedPlayer);
            }));
        PauseOverlay = Overlay;
        Overlay->Open(bReduceMotion);
        GEngine->GameViewport->AddViewportWidgetContent(Overlay, 55);
        Overlay->SetTag(TEXT("FrontRooms.Pause.HandheldSheet"));
        Overlay->SetHandheldChildBack(MoveTemp(HandheldChildBack), MoveTemp(HandheldBindCapturing));
        Player.SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Overlay).SetHideCursorDuringCapture(false));
        return;
    }

    static const FText Tabs[] = {
        NSLOCTEXT("FrontRooms", "GraphicsTab", "GRAPHICS"), NSLOCTEXT("FrontRooms", "ComfortTab", "COMFORT"),
        NSLOCTEXT("FrontRooms", "ControlsTab", "CONTROLS"), NSLOCTEXT("FrontRooms", "AssistTab", "ASSIST")
    };
    const bool bDesktop = Opening != EOpening::Instant;
    const auto PickTab = [this, PausedPlayer](int32 Index)
    {
        if (PausedPlayer.IsValid())
        {
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            ShowPauseOverlay(*PausedPlayer, Index);
        }
    };
    const auto TabStrip = [&]() -> TSharedRef<SWidget>
    {
        if (bDesktop)
        {
            return FrontRoomsDesktopSettingsFrame::MakeTabs(Player, Tabs,
                TAttribute<int32>::CreateLambda([this] { return PauseTab; }), PickTab);
        }
        auto Strip = SNew(SHorizontalBox).Tag(TEXT("FrontRooms.Pause.Frame.Tabs"));
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tabs); ++Index)
        {
            Strip->AddSlot().FillWidth(1.f).Padding(0, 0, 6, 0)
            [
                SNew(SButton).Text_Lambda([Index] { return SettingsText(Tabs[Index]); })
                    .IsEnabled_Lambda([this, Index] { return Index != PauseTab; })
                    .OnClicked_Lambda([PickTab, Index] { PickTab(Index); return FReply::Handled(); })
            ];
        }
        return Strip;
    }();

    const auto EndText = TAttribute<FText>::CreateLambda([]
    {
        return SettingsText(NSLOCTEXT("FrontRooms", "EndRun", "END RUN"));
    });
    const auto ResumeText = TAttribute<FText>::CreateLambda([]
    {
        return SettingsText(NSLOCTEXT("FrontRooms", "Resume", "RESUME"));
    });
    const auto End = FOnClicked::CreateLambda([this, PausedPlayer]
    {
        if (PausedPlayer.IsValid())
        {
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            if (PauseSettingsPages) PauseSettingsPages->HasDesktopControlBoard(true);
            EndCampaignFromPause(*PausedPlayer);
        }
        return FReply::Handled();
    });
    const auto Resume = FOnClicked::CreateLambda([this, PausedPlayer]
    {
        if (PausedPlayer.IsValid())
        {
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            if (PauseSettingsPages)
            {
                // What Escape folds first, one press on RESUME closes with the sheet.
                PauseSettingsPages->HasDesktopControlBoard(true);
                PauseSettingsPages->HasExpandedDesktopRow(true);
            }
            ToggleCampaignPause(*PausedPlayer);
        }
        return FReply::Handled();
    });
    const auto ReadDefaults = [this]
    {
        return PauseSettingsPages ? PauseSettingsPages->ControlDefaults() : FrontRoomsDesktopControlsSettings::FDefaultsState{};
    };
    const auto BackText = TAttribute<FText>::CreateLambda([] { return SettingsText(FText::FromString(TEXT("BACK"))); });
    const auto DefaultsWidth = TAttribute<FText>::CreateLambda([] { return SettingsText(FText::FromString(TEXT("DEFAULTS?"))); });
    const auto CornerFade = [this, ReadDefaults, EndText, ResumeText, BackText, DefaultsWidth](bool bBoard, bool bLeft, bool bEdge)
    {
        return TAttribute<float>::CreateLambda([this, ReadDefaults, EndText, ResumeText, BackText, DefaultsWidth, bBoard, bLeft, bEdge]
        {
            using FrontRoomsDesktopSettingsFrame::KeylineWidth;
            const float Word = bBoard && bLeft && !ReadDefaults().bEnabled ? .4f : 1.f;
            const auto Swap = PauseSettingsPages ? PauseSettingsPages->DesktopCornerSwap() :
                TOptional<frontrooms::migration::settings_sheet::CornerWords>{};
            if (!Swap) return bEdge ? 1.f : Word;

            const float BackWidth = KeylineWidth(BackText.Get());
            const float ResumeWidth = KeylineWidth(ResumeText.Get());
            const bool bSameRight = FMath::Abs(BackWidth - ResumeWidth) < .5f;
            const bool bSharedEdge = bSameRight && (!bLeft ||
                FMath::Abs(KeylineWidth(DefaultsWidth.Get()) - KeylineWidth(EndText.Get())) < .5f);
            if (bEdge && bSharedEdge) return bBoard ? 0.f : 1.f;
            const float Alpha = bBoard ? Swap->board : Swap->sheet;
            return bEdge ? Alpha : Word * Alpha;
        });
    };
    const auto FooterButton = [bDesktop, CornerFade](TAttribute<FText> Text, FOnClicked Click,
        TSharedPtr<SButton>& Target, FName ButtonTag, bool bLeft) -> TSharedRef<SWidget>
    {
        if (bDesktop)
            return FrontRoomsDesktopSettingsFrame::KeylineButton(MoveTemp(Text), MoveTemp(Click), {},
                CornerFade(false, bLeft, false), true, &Target, ButtonTag, CornerFade(false, bLeft, true));
        return SNew(SButton).Text(MoveTemp(Text)).OnClicked(MoveTemp(Click));
    };
    TSharedPtr<SButton> CornerEndButton, CornerResumeButton;
    const auto MainFooter = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, bDesktop ? 12.f : 10.f, 0.f)
        [
            FooterButton(EndText, End, CornerEndButton, TEXT("FrontRooms.Pause.Frame.EndRun"), true)
        ]
        + SHorizontalBox::Slot().AutoWidth()
        [
            FooterButton(ResumeText, Resume, CornerResumeButton, TEXT("FrontRooms.Pause.Frame.Resume"), false)
        ];
    if (bDesktop) PauseSettingsPages->SetDesktopCornerButtons(CornerEndButton, CornerResumeButton);
    const auto SheetFooter = SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible)[MainFooter];
    const auto FooterContents = SNew(SOverlay).Tag(TEXT("FrontRooms.Pause.Frame.FooterContents"))
        + SOverlay::Slot().HAlign(HAlign_Right)[SheetFooter];
    if (bDesktop)
    {
        const auto DefaultsText = TAttribute<FText>::CreateLambda([ReadDefaults]
        {
            return SettingsText(FText::FromString(ReadDefaults().bConfirming ? TEXT("DEFAULTS?") : TEXT("DEFAULTS")));
        });

        const auto DefaultsClick = FOnClicked::CreateLambda([this]
        {
            if (PauseSettingsPages)
                if (const auto Board = PauseSettingsPages->ActiveControlBoard()) FrontRoomsDesktopControlsSettings::PressDefaults(*Board);
            return FReply::Handled();
        });
        const auto Back = FOnClicked::CreateLambda([this]
        {
            using namespace FrontRoomsDesktopControlsSettings;
            if (PauseSettingsPages)
                if (const auto Board = PauseSettingsPages->ActiveControlBoard(); Board && Prompt(*Board) == EPrompt::Board)
                    PauseSettingsPages->HasDesktopControlBoard(true);
            return FReply::Handled();
        });

        const auto BoardFooter = SNew(SHorizontalBox).Tag(TEXT("FrontRooms.Pause.Frame.BoardFooter"))
            .Visibility(EVisibility::Collapsed)
            + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
            [
                SNew(SBox).Tag(TEXT("FrontRooms.Pause.Frame.BoardDefaults"))
                [FrontRoomsDesktopSettingsFrame::KeylineButton(DefaultsText, DefaultsClick, DefaultsWidth,
                    CornerFade(true, true, false), false, nullptr, NAME_None, CornerFade(true, true, true))]
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SBox).Tag(TEXT("FrontRooms.Pause.Frame.BoardBack"))
                [FrontRoomsDesktopSettingsFrame::KeylineButton(BackText, Back, {},
                    CornerFade(true, false, false), false, nullptr, NAME_None, CornerFade(true, false, true))]
            ];
        FooterContents->AddSlot().HAlign(HAlign_Right)[BoardFooter];
        PauseSettingsPages->AttachDesktopCorner(FooterContents, SheetFooter, BoardFooter);
    }

    const auto Footer = SNew(SBox).Tag(TEXT("FrontRooms.Pause.Frame.Footer"))[FooterContents];

    const auto Body = [&]() -> TSharedRef<SWidget>
    {
        if (bDesktop)
        {
            const auto Picture = FrontRoomsDesktopSettingsPreview::Create(*GEngine->GameViewport, *GetWorld(), Player,
                TAttribute<bool>::CreateLambda([this]
                {
                    const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
                    return !Overlay || !Overlay->HasPeek();
                }),
                FSimpleDelegate::CreateWeakLambda(this, [this] { HandleDesktopSettingsPreviewKey(EKeys::SpaceBar); }));
            PauseSettingsPages->AttachDesktopPicture(Picture);
            const auto Language = TAttribute<FString>::CreateLambda([this]
            {
                return PauseSettingsPages ? PauseSettingsPages->DesktopPreviewLanguage() : FString();
            });
            const auto PhoneState = TAttribute<TOptional<FrontRoomsSettingsPhonePreview::FState>>::CreateLambda([this]
            {
                const auto* Runtime = GetRuntimeWorld();
                return ReadSettingsPhonePreview(PauseSettingsPages ? PauseSettingsPages->FocusedDesktopPhoneRow() : NAME_None,
                    Runtime ? Runtime->GetPhone() : nullptr, false);
            });
            const auto HasPhone = TAttribute<bool>::CreateLambda([PhoneState] { return PhoneState.Get().IsSet(); });
            const auto PhoneColumn = SNew(SOverlay).Tag(TEXT("FrontRooms.Pause.Frame.PhoneColumn"))
                .Visibility(EVisibility::SelfHitTestInvisible)
                + SOverlay::Slot()
                [
                    FrontRoomsDesktopSettingsPreview::Create(*GEngine->GameViewport, *GetWorld(), Player, HasPhone,
                        FSimpleDelegate::CreateWeakLambda(this, [this] { HandleDesktopSettingsPreviewKey(EKeys::SpaceBar); }), false)
                ]
                + SOverlay::Slot().VAlign(VAlign_Top)
                [
                    SNew(SBox).HeightOverride(324.f).Visibility(EVisibility::HitTestInvisible)
                    [FrontRoomsSettingsPhonePreview::Create(Player, PhoneState)]
                ];
            PauseSettingsPages->AttachDesktopPhone(PhoneColumn);
            const auto Column = SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
                + SOverlay::Slot()[Picture]
                + SOverlay::Slot()[PhoneColumn]
                + SOverlay::Slot()[FrontRoomsLanguagePreview::Create(Language)];
            return FrontRoomsDesktopSettingsFrame::Make(Player,
                TAttribute<bool>::CreateLambda([this] { return PauseTab == 2; }),
                TabStrip, PauseSettingsPages.ToSharedRef(), Footer, Column,
                FrontRoomsDesktopSettingsPrompt::Create(Player,
                    TAttribute<FrontRoomsDesktopSettingsPrompt::FState>::CreateLambda([this]
                    {
                        return PauseSettingsPages ? PauseSettingsPages->DesktopPrompt() : FrontRoomsDesktopSettingsPrompt::FState{};
                    }),
                    TAttribute<bool>::CreateLambda([this, HasPhone] { return PauseTab == 0 || HasPhone.Get(false); }),
                    TAttribute<float>::CreateLambda([this, TabStrip]
                    {
                        return TabStrip->GetRenderOpacity() * (PauseSettingsPages ? PauseSettingsPages->DesktopCornerOpacity() : 1.f);
                    })),
                TAttribute<bool>::CreateLambda([Language] { return !Language.Get().IsEmpty(); }));
        }
        return SNew(SBox).MinDesiredHeight(290.f)
            .WidthOverride_Lambda([this, PausedPlayer]
            {
                const float Desired = PauseTab == 3 ? 900.f : 600.f;
                int32 Width = 0, Height = 0;
                if (PausedPlayer.IsValid()) PausedPlayer->GetViewportSize(Width, Height);
                if (Width <= 0 || Height <= 0) return FOptionalSize(Desired);
                const float Dpi = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(FIntPoint(Width, Height));
                return FOptionalSize(FMath::Clamp(Width / FMath::Max(Dpi, .25f) - 48.f, 340.f, Desired));
            })
            .MaxDesiredHeight_Lambda([PausedPlayer]
            {
                const auto* Local = PausedPlayer.IsValid() ? PausedPlayer->GetLocalPlayer() : nullptr;
                const auto* Client = Local ? Local->ViewportClient.Get() : nullptr;
                const auto View = Client ? Client->GetGameViewportWidget() : nullptr;
                const float Height = View ? View->GetCachedGeometry().GetLocalSize().Y : 0.f;
                return Height > 0.f ? FOptionalSize(FMath::Max(0.f, Height - 48.f)) : FOptionalSize();
            })
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)[TabStrip]
                + SVerticalBox::Slot().FillHeight(1.f)[PauseSettingsPages.ToSharedRef()]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Footer]
            ];
    }();
    const auto Frost = (bDesktop || bHandheld) && Player.IsLocalController() && Player.GetViewTarget()
        ? FFrontRoomsCaughtFrost::Arm(*GEngine->GameViewport, *GetWorld()) : nullptr;
    FSimpleDelegate OnHandheldResume;
    if (bHandheld)
        OnHandheldResume = FSimpleDelegate::CreateWeakLambda(this, [this, PausedPlayer]
        {
            if (PausedPlayer.IsValid() && bCampaignPaused) ToggleCampaignPause(*PausedPlayer);
        });
    TSharedPtr<SWidget> DesktopFullscreenPreview;
    if (bDesktop)
    {
        const auto PhoneState = TAttribute<TOptional<FrontRoomsSettingsPhonePreview::FState>>::CreateLambda([this]
        {
            const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
            const auto* Runtime = GetRuntimeWorld();
            return ReadSettingsPhonePreview(Overlay ? Overlay->PeekPhoneRow() : NAME_None,
                Runtime ? Runtime->GetPhone() : nullptr, true);
        });
        DesktopFullscreenPreview = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
            + SOverlay::Slot()[FrontRoomsSettingsPhonePreview::Create(Player, PhoneState)]
            + SOverlay::Slot()[FrontRoomsDesktopSettingsPreview::CreatePeek(
                TAttribute<bool>::CreateLambda([PhoneState] { return !PhoneState.Get().IsSet(); }))]
            + SOverlay::Slot()[FrontRoomsDesktopSettingsPrompt::CreatePeek(Player,
                TAttribute<bool>::CreateLambda([PhoneState] { return PhoneState.Get().IsSet(); }))];
    }
    const auto Overlay = SNew(SFrontRoomsPauseOverlay)
        .AnimateDesktop(bDesktop)
        .Frost(Frost)
        .Header(TabStrip)
        .Footer(Footer)
        .Body(Body)
        .FullscreenPreview(MoveTemp(DesktopFullscreenPreview))
        .DesktopPreviewPlayer(PausedPlayer)
        .StepDesktopPhonePeek([WeakMode = TWeakObjectPtr<AFrontRoomsCampaignMode>(this)](FName Row, int32 Direction)
        {
            if (const auto* Mode = WeakMode.Get(); Mode && Mode->bCampaignPaused && Mode->PauseSettingsPages)
                Mode->PauseSettingsPages->StepDesktopPhoneRow(Row, Direction);
        })
        .OnDesktopPreviewKey(FOnKeyDown::CreateWeakLambda(this, [this](const FGeometry&, const FKeyEvent& Event)
        {
            return HandleDesktopSettingsPreviewKey(Event.GetKey()) ? FReply::Handled() : FReply::Unhandled();
        }))
        .DesktopSettingsPages(bDesktop ? TWeakPtr<SFrontRoomsPauseSettingsPages>(PauseSettingsPages) : TWeakPtr<SFrontRoomsPauseSettingsPages>())
        .DesktopCornerEnd(bDesktop ? End : FOnClicked())
        .DesktopCornerResume(bDesktop ? Resume : FOnClicked())
        .StepDesktopTab(bDesktop ? TFunction<void(int32)>([WeakMode = TWeakObjectPtr<AFrontRoomsCampaignMode>(this), PausedPlayer](int32 Direction)
        {
            if (auto* Mode = WeakMode.Get(); Mode && PausedPlayer.IsValid()) Mode->StepSettingsTab(*PausedPlayer, Direction);
        }) : TFunction<void(int32)>())
        .OnDesktopBackKey(FOnKeyDown::CreateWeakLambda(this, [this, PausedPlayer](const FGeometry&, const FKeyEvent& Event)
        {
            if (!PausedPlayer.IsValid()) return FReply::Unhandled();
            const auto Device = FrontRoomsTitleDevice(PausedPlayer.Get(), EFrontRoomsTitleInput::Gamepad);
            const FKey Back = Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo ?
                EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
            const bool bPadBack = Event.GetKey() == Back;
            const bool bCornerEscape = Event.GetKey() == EKeys::Escape && PauseSettingsPages &&
                PauseSettingsPages->FocusedCorner(Event.GetUserIndex()) != SFrontRoomsPauseSettingsPages::ECorner::None;
            if (!bPadBack && !bCornerEscape) return FReply::Unhandled();
            if (!Event.IsRepeat())
            {
                if (bPadBack)
                    if (auto* Controller = Cast<AFrontRoomsCampaignController>(PausedPlayer.Get())) Controller->SuppressSettingsPadRelease(Back);
                ToggleCampaignPause(*PausedPlayer);
            }
            return FReply::Handled();
        }))
        .HandheldPlayer(bHandheld ? PausedPlayer : TWeakObjectPtr<APlayerController>())
        .OnHandheldResume(MoveTemp(OnHandheldResume));
    PauseOverlay = Overlay;
    Overlay->Open(bReduceMotion);
    GEngine->GameViewport->AddViewportWidgetContent(Overlay, 55);
    if (bHandheld)
    {
        Overlay->SetTag(TEXT("FrontRooms.Pause.HandheldSheet"));
        Overlay->SetHandheldChildBack(MoveTemp(HandheldChildBack), MoveTemp(HandheldBindCapturing));
        Player.SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Overlay).SetHideCursorDuringCapture(false));
    }
}

void AFrontRoomsCampaignMode::UpdateRelayReadout()
{
    if (!GEngine || !GEngine->GameViewport) return;
    if (!ReadBool(Assist, TEXT("RelayReadout")))
    {
        if (RelayReadout) GEngine->GameViewport->RemoveViewportWidgetContent(RelayReadout.ToSharedRef());
        RelayReadout.Reset();
        return;
    }
    if (RelayReadout) return;

    RelayReadout = FrontRoomsThreatReadout::Make(*this, TAttribute<bool>::CreateLambda(
        [Mode = TWeakObjectPtr<AFrontRoomsCampaignMode>(this)]
        {
            // Play and inspection count as gameplay HUD phases, including the phone's reader hold.
            const auto* Campaign = Mode.Get();
            return Campaign && Campaign->bStarted && !Campaign->bCaught && !Campaign->bCampaignPaused;
        }));
    GEngine->GameViewport->AddViewportWidgetContent(RelayReadout.ToSharedRef(), 1);
}
