#include "FrontRoomsDesktopControlsSettings.h"
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsCampaign.h"

#include "Containers/Ticker.h"
#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsLanguageSettings.h"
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
#include "FrontRoomsTouchDisplay.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsInput.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"
#include "../../../UnrealCore/FrontRoomsSettingsSheetMotion.hpp"
#include "GameFramework/GameUserSettings.h"
#include "HDRHelper.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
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

    bool ReadBool(const TCHAR* Section, const TCHAR* Key)
    {
        bool bValue = false;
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

    struct FTouchChoice
    {
        int32 Value;
        FText Label;
        FText Note;
    };

    TSharedRef<SWidget> TouchChoices(TConstArrayView<FTouchChoice> Choices, FName Tag,
        TFunction<int32()> Read, TFunction<void(int32)> Save)
    {
        const auto Row = SNew(SHorizontalBox).Tag(Tag);
        for (const auto& Choice : Choices)
        {
            const int32 Value = Choice.Value;
            const auto Button = SNew(SButton)
                .Tag(FName(*FString::Printf(TEXT("%s.%d"), *Tag.ToString(), Value)))
                .Text_Lambda([Label = Choice.Label] { return SettingsText(Label); })
                .IsEnabled_Lambda([Read, Value] { return Read() != Value; })
                .OnClicked_Lambda([Save, Value]
                {
                    Save(Value);
                    return FReply::Handled();
                });
            if (!Choice.Note.IsEmpty())
            {
                Button->SetContent(
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Label(Choice.Label)]
                    + SVerticalBox::Slot().AutoHeight()[Label(Choice.Note, 11)]);
            }
            Row->AddSlot().AutoWidth().Padding(0, 0, 8, 0)[Button];
        }
        return Row;
    }

    TSharedRef<SWidget> TouchModeChoices(EControlPreference Setting, const FText& First, const FText& Second, FName Tag)
    {
        return TouchChoices({{1, First, FText::GetEmpty()}, {0, Second, FText::GetEmpty()}}, Tag,
            [Setting] { return FrontRoomsTouchDisplay::ControlPreference(Setting); },
            [Setting](int32 Value) { FrontRoomsTouchDisplay::SaveControlPreference(Setting, Value); });
    }

    TSharedRef<SWidget> TouchPercentSlider(EControlPreference Setting, TConstArrayView<int32> Stops, FName Tag)
    {
        const float Last = float(Stops.Num() - 1);
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SNew(SSlider).Tag(Tag).StepSize(1.f / Last).MouseUsesStep(true)
                .Value_Lambda([Setting, Stops, Last]
                {
                    const int32 Index = Stops.Find(FrontRoomsTouchDisplay::ControlPreference(Setting));
                    return FMath::Max(0, Index) / Last;
                })
                .OnValueChanged_Lambda([Setting, Stops, Last](float Position)
                {
                    const int32 Index = FMath::Clamp(FMath::RoundToInt(Position * Last), 0, Stops.Num() - 1);
                    FrontRoomsTouchDisplay::SaveControlPreference(Setting, Stops[Index]);
                })
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
            [
                SNew(STextBlock).Text_Lambda([Setting]
                {
                    return FText::AsPercent(FrontRoomsTouchDisplay::ControlPreference(Setting) / 100.);
                })
            ];
    }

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

    enum class EOpening { Instant, Desktop, DesktopWithHeader };

    bool HasDesktopControlBoard(bool bFold = false)
    {
        return Incoming.DesktopControlBoard && Incoming.DesktopControlBoard(bFold);
    }

    void Deal(const TArray<TSharedRef<SWidget>>& Rows, int32 InDirection, bool bReduceMotion,
        EOpening Opening = EOpening::Instant, TFunction<bool(bool)> DesktopControls = {})
    {
        const double Now = FPlatformTime::Seconds();
        if (Incoming.Panel) Apply(Now);
        if (Outgoing.Panel) Layers->RemoveSlot(Outgoing.Panel.ToSharedRef());
        Outgoing = MoveTemp(Incoming);
        Incoming = {};
        Incoming.DesktopControlBoard = MoveTemp(DesktopControls);
        if (Outgoing.Panel)
        {
            Outgoing.Panel->SetVisibility(EVisibility::HitTestInvisible);
            for (FRow& Row : Outgoing.Rows)
            {
                Row.StartOffset = Row.Offset;
                Row.StartOpacity = Row.Opacity;
            }
        }

        const auto Items = SNew(SVerticalBox);
        Incoming.Panel = SNew(SScrollBox)
            .Tag(TEXT("FrontRooms.Pause.SettingsScroll"))
            .Clipping(EWidgetClipping::ClipToBounds)
            .ConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible)
            .ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
            + SScrollBox::Slot()[Items];
        for (const auto& Content : Rows)
        {
            auto& Row = Incoming.Rows.AddDefaulted_GetRef();
            Row.Widget = SNew(SBox)[Content];
            Items->AddSlot().AutoHeight().Padding(0, 9)[Row.Widget.ToSharedRef()];
        }
        Layers->AddSlot()[Incoming.Panel.ToSharedRef()];

        bDesktopOpening = Opening != EOpening::Instant && !Outgoing.Panel;
        // A leading heading and its first control share a beat in the desktop list.
        HeaderBias = Opening == EOpening::DesktopWithHeader && Rows.Num() > 1 ? 1 : 0;
        SlotBias = bDesktopOpening ? HeaderBias : 0;
        Direction = !bDesktopOpening && InDirection < 0 ? -1 : 1;
        bReduced = bReduceMotion;
        Stagger = FMath::Min(.014, .06 / FMath::Max(1, Rows.Num() - 1 - SlotBias));
        const double PressFrame = bDesktopOpening && FSlateApplication::IsInitialized()
            ? FMath::Clamp(double(FSlateApplication::Get().GetDeltaTime()), 0., 1. / 60.) : 0.;
        Start = bDesktopOpening ? Now - PressFrame : Outgoing.Panel ? Now : -1.;
        Apply(Now);
        EnsureTimer();
    }

    void Close(double Now, float Delta, bool bReduceMotion)
    {
        Apply(Now);
        RemovePage(Outgoing);
        RemovePage(ClosingRows);
        ClosingRows = MoveTemp(Incoming);
        Incoming = {};
        Start = CloseStart = -1.;
        if (!ClosingRows.Panel) return;

        ClosingRows.Panel->SetVisibility(EVisibility::HitTestInvisible);
        ClosingRows.Panel->SetTag(TEXT("FrontRooms.Pause.ClosingSettingsScroll"));
        for (auto& Row : ClosingRows.Rows)
        {
            Row.StartOffset = Row.Offset;
            Row.StartOpacity = Row.Opacity;
        }
        CloseStart = Now - FMath::Clamp(double(Delta), 0., 1. / 60.);
        CloseSlotBias = HeaderBias;
        const int32 LastSlot = FMath::Max(0, ClosingRows.Rows.Num() - 1 - CloseSlotBias);
        bCloseReduced = bReduceMotion;
        CloseStep = bCloseReduced ? 0. : FMath::Min(.008, .04 / FMath::Max(1, LastSlot));
        CloseDuration = bCloseReduced ? .06 : .05 + LastSlot * CloseStep;
        ApplyClose(Now);
        EnsureTimer();
    }

private:
    struct FRow
    {
        TSharedPtr<SBox> Widget;
        float Offset = 0.f, Opacity = 1.f;
        float StartOffset = 0.f, StartOpacity = 1.f;

        void Set(float X, float Alpha)
        {
            Offset = X;
            Opacity = Alpha;
            Widget->SetRenderTransform(FSlateRenderTransform(FVector2f(X, 0.f)));
            Widget->SetRenderOpacity(Alpha);
        }
    };

    struct FPage
    {
        TSharedPtr<SScrollBox> Panel;
        TArray<FRow> Rows;
        TFunction<bool(bool)> DesktopControlBoard;
    };

    TSharedPtr<SOverlay> Layers;
    FPage Incoming, Outgoing, ClosingRows;
    double Start = -1., Stagger = .014, CloseStart = -1., CloseStep = 0., CloseDuration = 0.;
    int32 Direction = 1, HeaderBias = 0, SlotBias = 0, CloseSlotBias = 0;
    bool bReduced = false, bTimerActive = false, bDesktopOpening = false, bCloseReduced = false;

    static float Remaining(double Progress)
    {
        return static_cast<float>(1. - FMath::Clamp(Progress, 0., 1.));
    }

    void RemovePage(FPage& Page)
    {
        if (Page.Panel) Layers->RemoveSlot(Page.Panel.ToSharedRef());
        Page = {};
    }

    void EnsureTimer()
    {
        if ((Start < 0. && CloseStart < 0.) || bTimerActive) return;
        bTimerActive = true;
        RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SFrontRoomsPauseSettingsPages::Animate));
    }

    void ApplyClose(double Now)
    {
        if (!ClosingRows.Panel) return;
        const double Age = Now - CloseStart;
        if (Age >= CloseDuration)
        {
            RemovePage(ClosingRows);
            CloseStart = -1.;
            return;
        }

        const double ListWidth = ClosingRows.Panel->GetCachedGeometry().GetLocalSize().X;
        const float Travel = static_cast<float>(18. * FMath::Clamp(ListWidth, 640., 1026.) / 1026.);
        for (int32 Index = 0; Index < ClosingRows.Rows.Num(); ++Index)
        {
            auto& Row = ClosingRows.Rows[Index];
            const double Time = Age - FMath::Max(0, Index - CloseSlotBias) * CloseStep;
            const float Left = Remaining(Time / (bCloseReduced ? .06 : .05));
            Row.Set(Row.StartOffset + (bCloseReduced ? 0.f : Travel * (1.f - Left)),
                Row.StartOpacity * FMath::Pow(Left, bCloseReduced ? 6.6f : 2.5f));
        }
    }

    void Apply(double Now)
    {
        ApplyClose(Now);
        if (Start < 0.) return;
        const double Age = Now - Start;
        const double Duration = bReduced ? .12 : .04 + FMath::Max(Incoming.Rows.Num() - 1 - SlotBias, 0) * Stagger + .14;
        if (Age >= Duration)
        {
            for (auto& Row : Incoming.Rows) Row.Set(0.f, 1.f);
            if (Outgoing.Panel) Layers->RemoveSlot(Outgoing.Panel.ToSharedRef());
            Outgoing = {};
            Start = -1.;
            return;
        }

        const double ListWidth = bDesktopOpening ? Incoming.Panel->GetCachedGeometry().GetLocalSize().X : 1026.;
        const float EntryTravel = bReduced ? 0.f : static_cast<float>(24. * FMath::Clamp(ListWidth, 640., 1026.) / 1026.);
        for (int32 Index = 0; Index < Incoming.Rows.Num(); ++Index)
        {
            const int32 Slot = FMath::Max(0, Index - SlotBias);
            const double Time = Age - (bReduced ? .02 : .04 + Slot * Stagger);
            const float Position = Direction * EntryTravel * FMath::Pow(Remaining(Time / .14), 4.f);
            const float Opacity = 1.f - FMath::Pow(Remaining(Time / .10), 3.f);
            Incoming.Rows[Index].Set(Position, bReduced ? FMath::Pow(Opacity, 2.2f) : Opacity);
        }
        for (int32 Index = 0; Index < Outgoing.Rows.Num(); ++Index)
        {
            auto& Row = Outgoing.Rows[Index];
            const double Time = Age - (bReduced ? 0. : FMath::Min(Index, Incoming.Rows.Num() - 1) * Stagger);
            const float Position = Row.StartOffset - (bReduced ? 0.f : Direction * 18.f * (1.f - Remaining(Time / .05)));
            const float Opacity = Row.StartOpacity * FMath::Pow(Remaining(Time / (bReduced ? .06 : .05)), bReduced ? 6.6f : 2.5f);
            Row.Set(Position, Opacity);
        }
    }

    EActiveTimerReturnType Animate(double, float)
    {
        Apply(FPlatformTime::Seconds());
        bTimerActive = Start >= 0. || CloseStart >= 0.;
        return bTimerActive ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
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
        SLATE_EVENT(FSimpleDelegate, OnHandheldResume)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        bDesktop = Args._AnimateDesktop;
        Frost = Args._Frost;
        Header = Args._Header;
        Footer = Args._Footer;
        Body = Args._Body;
        HandheldPlayer = Args._HandheldPlayer;
        OnHandheldResume = Args._OnHandheldResume;
        const FLinearColor Ink(FColor(14, 14, 13));

        ChildSlot
        [
            SNew(SOverlay)
            + SOverlay::Slot()
            [
                SAssignNew(FrostImage, SImage)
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
            + SOverlay::Slot().Expose(BodySlot).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
            [
                Body.ToSharedRef()
            ]
        ];
    }

#if WITH_DEV_AUTOMATION_TESTS
    UObject* FrostResourceForTest() const
    {
        return FrozenBrush ? FrozenBrush->GetResourceObject() : nullptr;
    }
#endif

    void SetHandheldChildBack(TFunction<bool()> Back)
    {
        HandheldChildBack = MoveTemp(Back);
    }

    bool SupportsKeyboardFocus() const override { return OnHandheldResume.IsBound(); }

    FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
    {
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
        if (!bPadBack && !bClose) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        if (Event.IsRepeat()) return FReply::Handled();

        if (bPadBack && HandheldChildBack && HandheldChildBack())
        {
            FSlateApplication::Get().SetUserFocus(Event.GetUserIndex(), AsShared(), EFocusCause::SetDirectly);
            return FReply::Handled();
        }
        ResumeFromHandheld(bPadBack);
        return FReply::Handled();
    }

    FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return BeginShadeTap(Geometry, Event);
    }

    FReply OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return MoveShadeTap(Geometry, Event);
    }

    FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return EndShadeTap(Geometry, Event);
    }

    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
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
            // Close the interactive settings subtree immediately while its shared glass lifts.
            BodySlot->DetachWidget();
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
        const FGeometry& Sheet = Body->GetCachedGeometry();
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
        FrostImage->SetRenderOpacity(Pose.frost);
        Veil->SetRenderOpacity(Pose.veil);
        if (bDesktop)
        {
            Header->SetRenderOpacity(Pose.chrome);
            Footer->SetRenderOpacity(Pose.chrome);
        }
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
        if (Motion.IsAnimating(Now)) return EActiveTimerReturnType::Continue;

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
    SOverlay::FOverlaySlot* BodySlot = nullptr;
    TWeakObjectPtr<APlayerController> HandheldPlayer;
    TOptional<FShadePointer> ShadePointer;
    TFunction<bool()> HandheldChildBack;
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

void AFrontRoomsCampaignMode::StepSettingsTab(APlayerController& Player, int32 Direction)
{
    if (!bCampaignPaused) return;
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
            Walker->ApplyControlPreferences(ReadLookScale(), ReadBool(Controls, TEXT("InvertLook")),
                ReadBool(Comfort, TEXT("TapToBreak")));
    if (auto* Runtime = GetRuntimeWorld())
    {
        auto& Handset = *Runtime->GetPhone();
        Handset.SetHoldToRaise(ReadBool(Assist, TEXT("HoldToRaise")));
        Handset.SetScreenTone(ReadPhoneScreenTone());
        Handset.SetPhoneByTap(ReadBool(Controls, TEXT("PhoneByTap")));
        Handset.SetTextPercent(ReadPhoneTextPercent());
        Handset.SetScreenPreferences(ReadBool(Phone, TEXT("ReduceEffects")), ReadBool(Phone, TEXT("MapArrow")));
    }
    UpdateRelayReadout();
}

void AFrontRoomsCampaignMode::ToggleCampaignPause(APlayerController& Player)
{
    if (!bStarted || bCaught) return;
    if (bCampaignPaused)
    {
        if (PauseSettingsPages && PauseSettingsPages->HasDesktopControlBoard(true)) return;
        bCampaignPaused = false;
        const auto Overlay = StaticCastSharedPtr<SFrontRoomsPauseOverlay>(PauseOverlay);
        if (Overlay && PauseSettingsPages)
        {
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const double Now = FPlatformTime::Seconds();
            if (Overlay->UsesDesktopMotion())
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
    UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), true);
    Player.SetIgnoreMoveInput(true);
    Player.SetIgnoreLookInput(true);
    Player.bShowMouseCursor = true;
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    ShowPauseOverlay(Player, PauseTab);
}

void AFrontRoomsCampaignMode::RemovePauseOverlay()
{
    if (PauseOverlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(PauseOverlay.ToSharedRef());
    PauseOverlay.Reset();
    PauseSettingsPages.Reset();
}

void AFrontRoomsCampaignMode::EndCampaignFromPause(APlayerController& Player)
{
    if (!bCampaignPaused || (PauseSettingsPages && PauseSettingsPages->HasDesktopControlBoard())) return;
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
    const int32 Side = Direction != 0 ? Direction : Tab - PauseTab;
    PauseTab = Tab;
    TWeakObjectPtr<APlayerController> PausedPlayer(&Player);
    const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls();
    TFunction<bool()> HandheldChildBack;
    TFunction<bool(bool)> DesktopControls;
    TArray<TSharedRef<SWidget>> SettingsRows;
    const auto AddRow = [&SettingsRows](TSharedRef<SWidget> Widget)
    {
        SettingsRows.Add(MoveTemp(Widget));
    };
    UGameUserSettings* Quality = UGameUserSettings::GetGameUserSettings();
    if (Tab == 0 && Quality)
    {
#if PLATFORM_WINDOWS
        const auto GraphicsLabel = [](const FText& Text) { return Label(Text); };
        FrontRoomsDesktopGraphics::AppendQualityRows(*Quality, SettingsRows, GraphicsLabel);
#else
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
#endif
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
#if PLATFORM_WINDOWS
        FrontRoomsDesktopGraphics::AppendPresentationRows(*Quality, SettingsRows, GraphicsLabel);
#else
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
#endif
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
    else if (Tab == 2)
    {
        if (!bHandheld)
        {
            AddRow(Label(NSLOCTEXT("FrontRooms", "KeysHeading", "KEYS")));
            const auto* Runtime = GetRuntimeWorld();
            auto ControlBoards = FrontRoomsDesktopControlsSettings::Make(Player,
                ReadBool(Comfort, TEXT("TapToBreak")), Runtime && Runtime->bBodyDoors);
            for (auto& Row : ControlBoards.Rows) AddRow(MoveTemp(Row));
            DesktopControls = MoveTemp(ControlBoards.HasOpenBoard);
        }
        AddRow(Label(NSLOCTEXT("FrontRooms", "LookSpeed", "LOOK SPEED")));
        AddRow(SNew(SSlider).Value((ReadLookScale() - .5f) / 1.5f).StepSize(1.f / 15.f)
            .OnValueChanged_Lambda([this](float Value)
            {
                if (!GConfig) return;
                GConfig->SetFloat(Controls, TEXT("LookScale"), .5f + 1.5f * Value, GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
                LoadPlayerPreferences();
            }));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "InvertLook", "INVERT LOOK"),
            [] { return ReadBool(Controls, TEXT("InvertLook")); },
            [this](bool bOn) { SaveBool(Controls, TEXT("InvertLook"), bOn); LoadPlayerPreferences(); }));
        if (bHandheld)
        {
            if (FrontRoomsTouchDisplay::GyroLookPreference().IsSet())
            {
                AddRow(Label(NSLOCTEXT("FrontRooms", "TouchGyro", "GYRO LOOK")));
                AddRow(SNew(STextBlock).Tag(TEXT("FrontRooms.Pause.TouchGyro.Help")).AutoWrapText(true)
                    .Text_Lambda([] { return SettingsText(NSLOCTEXT("FrontRooms", "TouchGyroHelp",
                        "Turn by tilting the phone: only while a finger is on the screen, or always.")); }));
                const FTouchChoice GyroChoices[] = {
                    {static_cast<int32>(EGyroLookMode::Off), NSLOCTEXT("FrontRooms", "TouchGyroOff", "OFF"), FText::GetEmpty()},
                    {static_cast<int32>(EGyroLookMode::WhileTouching), NSLOCTEXT("FrontRooms", "TouchGyroWhileTouching", "WHILE TOUCHING"),
                        NSLOCTEXT("FrontRooms", "TouchGyroWhileTouchingNote", "FINGER DOWN")},
                    {static_cast<int32>(EGyroLookMode::Always), NSLOCTEXT("FrontRooms", "TouchGyroAlways", "ALWAYS"),
                        NSLOCTEXT("FrontRooms", "TouchGyroAlwaysNote", "ANY TIME")}
                };
                AddRow(TouchChoices(GyroChoices, TEXT("FrontRooms.Pause.TouchGyro"),
                    [] { return static_cast<int32>(FrontRoomsTouchDisplay::GyroLookPreference().Get(EGyroLookMode::Off)); },
                    [](int32 Value) { FrontRoomsTouchDisplay::SaveGyroLookPreference(static_cast<EGyroLookMode>(Value)); }));
            }
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchStick", "STICK")));
            AddRow(TouchModeChoices(EControlPreference::FloatingStick,
                NSLOCTEXT("FrontRooms", "TouchStickFloating", "FLOATING"),
                NSLOCTEXT("FrontRooms", "TouchStickFixed", "FIXED"), TEXT("FrontRooms.Pause.TouchStick")));
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchRun", "RUN")));
            AddRow(TouchModeChoices(EControlPreference::RunWithStick, NSLOCTEXT("FrontRooms", "TouchRunStick", "STICK"),
                NSLOCTEXT("FrontRooms", "TouchRunButton", "BUTTON"), TEXT("FrontRooms.Pause.TouchRun")));
        }
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "RaisePhone", "HOLD TO RAISE PHONE"),
            [] { return ReadBool(Assist, TEXT("HoldToRaise")); },
            [this](bool bOn) { SaveBool(Assist, TEXT("HoldToRaise"), bOn); LoadPlayerPreferences(); }));
        if (bHandheld)
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "PhoneByTap", "PHONE BY TAP"),
                [] { return ReadBool(Controls, TEXT("PhoneByTap")); },
                [this](bool bOn) { SaveBool(Controls, TEXT("PhoneByTap"), bOn); LoadPlayerPreferences(); }));
        const auto* Runtime = GetRuntimeWorld();
        const auto* Handset = Runtime ? Runtime->GetPhone() : nullptr;
        auto* Local = Player.GetLocalPlayer();
        if (bHandheld && Local)
        {
            const TWeakObjectPtr<UFrontRoomsPhoneHintOverlaySubsystem> Hints(
                Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>());
            if (Hints.IsValid())
            {
                auto Row = Toggle(FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("STICK HINTS"),
                    FrontRoomsPhoneText::Language())),
                    [Hints]
                    {
                        const auto* Settings = Hints.Get();
                        return Settings && Settings->StickHintsOn();
                    },
                    [Hints](bool bOn)
                    {
                        if (auto* Settings = Hints.Get()) Settings->SetStickHintsEnabled(bOn);
                    });
                Row->SetTag(FName(TEXT("FrontRooms.Pause.StickHints")));
                AddRow(Row);
            }
        }
        if (Handset && Handset->IsActive() && Local)
        {
            const TWeakObjectPtr<UFrontRoomsPhoneHintOverlaySubsystem> Hints(
                Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>());
            if (Hints.IsValid())
            {
                auto Row = Toggle(NSLOCTEXT("FrontRooms", "PhoneHints", "PHONE HINTS"),
                    [Hints]
                    {
                        const auto* Settings = Hints.Get();
                        return Settings && Settings->PhoneHintsOn();
                    },
                    [Hints](bool bOn)
                    {
                        if (auto* Settings = Hints.Get()) Settings->SetPhoneHintsEnabled(bOn);
                    });
                Row->SetTag(FName(TEXT("FrontRooms.Pause.PhoneHints")));
                AddRow(Row);
            }
        }
        if (bHandheld)
        {
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchLayout", "LAYOUT")));
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchSize", "CONTROLS SIZE")));
            AddRow(TouchPercentSlider(EControlPreference::Scale, FrontRoomsTouchDisplay::SizeStops,
                TEXT("FrontRooms.Pause.TouchSize")));
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchOpacity", "CONTROLS OPACITY")));
            AddRow(TouchPercentSlider(EControlPreference::Opacity, FrontRoomsTouchDisplay::OpacityStops,
                TEXT("FrontRooms.Pause.TouchOpacity")));
        }
        if (FrontRoomsMobileHaptics::PreferencesAvailable())
        {
            AddRow(Label(NSLOCTEXT("FrontRooms", "TouchHaptics", "HAPTICS")));
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "GameplayHaptics", "GAMEPLAY"),
                [] { return FrontRoomsMobileHaptics::IsEnabled(true); },
                [this](bool bOn)
                {
                    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                    FrontRoomsMobileHaptics::SetEnabled(true, bOn);
                }));
            AddRow(Toggle(NSLOCTEXT("FrontRooms", "ControlHaptics", "CONTROLS"),
                [] { return FrontRoomsMobileHaptics::IsEnabled(false); },
                [this](bool bOn)
                {
                    FrontRoomsMobileHaptics::SetEnabled(false, bOn);
                    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                }));
        }
        else if (bHandheld)
            AddRow(Label(NSLOCTEXT("FrontRooms", "KeyboardControls", "W A S D   MOVE     CTRL   RUN     SHIFT   SLOW     E   USE     TAB   PHONE"), 12));
    }
    else
    {

        AddRow(FrontRoomsLanguageSettings::Create([this](const FString& Code)
        {
            if (!GConfig) return;
            GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Code, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            LoadPlayerPreferences();
        }, bHandheld ? &HandheldChildBack : nullptr));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "Captions", "CAPTIONS"),
            [this] { return bSoundCaptions; },
            [this](bool bOn) { SaveBool(Assist, TEXT("Captions"), bOn); SetSoundCaptions(bOn); }));
        auto ThreatReadout = Toggle(NSLOCTEXT("FrontRooms", "ThreatReadout", "THREAT READOUT"),
            [] { return ReadBool(Assist, TEXT("RelayReadout")); },
            [this](bool bOn) { SaveBool(Assist, TEXT("RelayReadout"), bOn); UpdateRelayReadout(); });
        ThreatReadout->SetTag(FName(TEXT("FrontRooms.Pause.ThreatReadout")));
        AddRow(MoveTemp(ThreatReadout));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "PhoneMapArrow", "PHONE MAP ARROW"),
            [] { return ReadBool(Phone, TEXT("MapArrow")); },
            [this](bool bOn) { SaveBool(Phone, TEXT("MapArrow"), bOn); LoadPlayerPreferences(); }));
    }

    const bool bReduceMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
    using EOpening = SFrontRoomsPauseSettingsPages::EOpening;
    EOpening Opening = EOpening::Instant;
    if (!bHandheld)
    {
        const bool bLeadingHeader = (Tab == 0 && Quality) || Tab == 1 || Tab == 2;
        Opening = bLeadingHeader ? EOpening::DesktopWithHeader : EOpening::Desktop;
    }
    if (PauseSettingsPages)
    {
        PauseSettingsPages->Deal(SettingsRows, Side, bReduceMotion, Opening, MoveTemp(DesktopControls));
        if (bHandheld && Existing) Existing->SetHandheldChildBack(MoveTemp(HandheldChildBack));
        if (bReopening)
        {
            Existing->Open(bReduceMotion);
            if (bHandheld)
                Player.SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Existing).SetHideCursorDuringCapture(false));
        }
        return;
    }

    SAssignNew(PauseSettingsPages, SFrontRoomsPauseSettingsPages);
    PauseSettingsPages->Deal(SettingsRows, Side, Opening != EOpening::Instant && bReduceMotion, Opening, MoveTemp(DesktopControls));

    static const FText Tabs[] = {
        NSLOCTEXT("FrontRooms", "GraphicsTab", "GRAPHICS"), NSLOCTEXT("FrontRooms", "ComfortTab", "COMFORT"),
        NSLOCTEXT("FrontRooms", "ControlsTab", "CONTROLS"), NSLOCTEXT("FrontRooms", "AssistTab", "ASSIST")
    };
    TSharedRef<SHorizontalBox> TabStrip = SNew(SHorizontalBox).Tag(TEXT("FrontRooms.Pause.Frame.Tabs"));
    for (int32 Index = 0; Index < 4; ++Index)
    {
        TabStrip->AddSlot().FillWidth(1.f).Padding(0, 0, 6, 0)
        [
            SNew(SButton).Text_Lambda([Index] { return SettingsText(Tabs[Index]); })
            .IsEnabled_Lambda([this, Index] { return Index != PauseTab; })
            .OnClicked_Lambda([this, Index, PausedPlayer]
            {
                if (PausedPlayer.IsValid())
                {
                    FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                    ShowPauseOverlay(*PausedPlayer, Index);
                }
                return FReply::Handled();
            })
        ];
    }


    TSharedPtr<SHorizontalBox> Footer;
    const auto Body =
        SNew(SBox).MinDesiredHeight(290.f)
            .WidthOverride_Lambda([this, PausedPlayer, bHandheld]
            {
                const float Desired = PauseTab == 2 && !bHandheld ? 960.f : PauseTab == 3 ? 900.f : 600.f;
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
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                [
                    SAssignNew(Footer, SHorizontalBox)
                    .Tag(TEXT("FrontRooms.Pause.Frame.Footer"))
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                    [
                        SNew(SButton).Text_Lambda([] { return SettingsText(NSLOCTEXT("FrontRooms", "EndRun", "END RUN")); })
                        .OnClicked_Lambda([this, PausedPlayer]
                        {
                            if (PausedPlayer.IsValid())
                            {
                                FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                                if (PauseSettingsPages) PauseSettingsPages->HasDesktopControlBoard(true);
                                EndCampaignFromPause(*PausedPlayer);
                            }
                            return FReply::Handled();
                        })
                    ]
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        SNew(SButton).Text_Lambda([] { return SettingsText(NSLOCTEXT("FrontRooms", "Resume", "RESUME")); })
                        .OnClicked_Lambda([this, PausedPlayer]
                        {
                            if (PausedPlayer.IsValid())
                            {
                                FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
                                if (PauseSettingsPages) PauseSettingsPages->HasDesktopControlBoard(true);
                                ToggleCampaignPause(*PausedPlayer);
                            }
                            return FReply::Handled();
                        })
                    ]
                ]
            ];
    const bool bDesktop = Opening != EOpening::Instant;
    const auto Frost = (bDesktop || bHandheld) && Player.IsLocalController() && Player.GetViewTarget()
        ? FFrontRoomsCaughtFrost::Arm(*GEngine->GameViewport, *GetWorld()) : nullptr;
    FSimpleDelegate OnHandheldResume;
    if (bHandheld)
        OnHandheldResume = FSimpleDelegate::CreateWeakLambda(this, [this, PausedPlayer]
        {
            if (PausedPlayer.IsValid() && bCampaignPaused) ToggleCampaignPause(*PausedPlayer);
        });
    const auto Overlay = SNew(SFrontRoomsPauseOverlay)
        .AnimateDesktop(bDesktop)
        .Frost(Frost)
        .Header(TabStrip)
        .Footer(Footer)
        .Body(Body)
        .HandheldPlayer(bHandheld ? PausedPlayer : TWeakObjectPtr<APlayerController>())
        .OnHandheldResume(MoveTemp(OnHandheldResume));
    PauseOverlay = Overlay;
    Overlay->Open(bReduceMotion);
    GEngine->GameViewport->AddViewportWidgetContent(Overlay, 55);
    if (bHandheld)
    {
        Overlay->SetTag(TEXT("FrontRooms.Pause.HandheldSheet"));
        Overlay->SetHandheldChildBack(MoveTemp(HandheldChildBack));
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
