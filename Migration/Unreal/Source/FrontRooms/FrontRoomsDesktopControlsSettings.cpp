#include "FrontRoomsDesktopControlsSettings.h"
#include "FrontRoomsCampaign.h"
#include "HAL/PlatformApplicationMisc.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/CompositeFont.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsControlsSlate.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopKeyboardProfile.h"
#include "Framework/Application/IInputProcessor.h"
#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopUseBinding.h"
#include "FrontRoomsKeyboardMovementBinding.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsDesktopControlsSettings
{
    namespace
    {
        namespace Art = FrontRoomsControlsSlate;
        namespace Board = Art::Model;
        namespace UseBinding = FrontRoomsDesktopUseBinding;
        namespace Movement = FrontRoomsKeyboardMovementBinding;
        namespace PadBinding = FrontRoomsDesktopPadBinding;
        namespace Keyboard = FrontRoomsDesktopKeyboardProfile;
        using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;
        const FLinearColor Paper(FColor(244, 241, 232));
        const FLinearColor Accent(FColor(244, 223, 59));
        constexpr float HeaderHeight = 48.f;
        constexpr float MapPadding = 8.f;
        constexpr float MinMapScale = .6f;

        bool IsPadActive(const APlayerController* Player)
        {
            const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
            const auto* Devices = UInputDeviceSubsystem::Get();
            return Local && Devices && Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId())
                .PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
        }

        bool IsPadConnected()
        {
            const auto* Devices = UInputDeviceSubsystem::Get();
            if (!Devices) return false;
            TArray<FInputDeviceId> Connected;
            IPlatformInputDeviceMapper::Get().GetAllConnectedInputDevices(Connected);
            return Connected.ContainsByPredicate([Devices](FInputDeviceId Device)
            {
                return Devices->GetInputDeviceHardwareIdentifier(Device).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
            });
        }

        Board::Pad PadFor(const APlayerController* Player)
        {
            const auto Device = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad);
            return Device == EDevice::Nintendo ? Board::Pad::Nintendo : Device == EDevice::PlayStation ? Board::Pad::PlayStation : Board::Pad::Xbox;
        }

        FSlateFontInfo HeaderMono()
        {
            const FString Language = FrontRoomsPhoneText::Language();
            const TCHAR* Filename = TEXT("IBMPlexMono-Regular.ttf");
            if (Language == TEXT("zh-Hans")) Filename = TEXT("NotoSansSC-Regular.ttf");
            else if (Language == TEXT("zh-Hant")) Filename = TEXT("NotoSansTC-Regular.otf");
            else if (Language == TEXT("ja")) Filename = TEXT("NotoSansJP-Regular.otf");
            else if (Language == TEXT("ko")) Filename = TEXT("NotoSansKR-Regular.otf");
            static TMap<FString, TSharedPtr<const FCompositeFont>> Faces;
            auto& Face = Faces.FindOrAdd(Filename);
            if (!Face) Face = MakeShared<FCompositeFont>(NAME_None,
                FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Filename,
                EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            return FSlateFontInfo(Face, 9.75f);
        }

        const FSlateBrush* White() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }

        FString Wide(Board::Text View)
        {
            if (View.empty()) return {};
            const FUTF8ToTCHAR Convert(View.data(), int32(View.size()));
            return FString(Convert.Length(), Convert.Get());
        }

        Board::Text Path(const FKey& Key)
        {
            if (Key.IsGamepadKey())
            {
                if (Key == EKeys::Gamepad_LeftX) return "<Gamepad>/leftStick";
                if (Key == EKeys::Gamepad_RightX) return "<Gamepad>/rightStick";
                return PadBinding::SourcePath(Key);
            }
            // These are the model's physical controls, not configuration or a binding table.
            static const struct { FKey Key; Board::Text Path; } Keys[]{
                {EKeys::A, "<Keyboard>/a"}, {EKeys::B, "<Keyboard>/b"}, {EKeys::C, "<Keyboard>/c"},
                {EKeys::D, "<Keyboard>/d"}, {EKeys::E, "<Keyboard>/e"}, {EKeys::F, "<Keyboard>/f"},
                {EKeys::G, "<Keyboard>/g"}, {EKeys::H, "<Keyboard>/h"}, {EKeys::I, "<Keyboard>/i"},
                {EKeys::J, "<Keyboard>/j"}, {EKeys::K, "<Keyboard>/k"}, {EKeys::L, "<Keyboard>/l"},
                {EKeys::M, "<Keyboard>/m"}, {EKeys::N, "<Keyboard>/n"}, {EKeys::O, "<Keyboard>/o"},
                {EKeys::P, "<Keyboard>/p"}, {EKeys::Q, "<Keyboard>/q"}, {EKeys::R, "<Keyboard>/r"},
                {EKeys::S, "<Keyboard>/s"}, {EKeys::T, "<Keyboard>/t"}, {EKeys::U, "<Keyboard>/u"},
                {EKeys::V, "<Keyboard>/v"}, {EKeys::W, "<Keyboard>/w"}, {EKeys::X, "<Keyboard>/x"},
                {EKeys::Y, "<Keyboard>/y"}, {EKeys::Z, "<Keyboard>/z"},
                {EKeys::Zero, "<Keyboard>/0"}, {EKeys::One, "<Keyboard>/1"}, {EKeys::Two, "<Keyboard>/2"},
                {EKeys::Three, "<Keyboard>/3"}, {EKeys::Four, "<Keyboard>/4"}, {EKeys::Five, "<Keyboard>/5"},
                {EKeys::Six, "<Keyboard>/6"}, {EKeys::Seven, "<Keyboard>/7"}, {EKeys::Eight, "<Keyboard>/8"},
                {EKeys::Nine, "<Keyboard>/9"}, {EKeys::F1, "<Keyboard>/f1"}, {EKeys::F2, "<Keyboard>/f2"},
                {EKeys::F3, "<Keyboard>/f3"}, {EKeys::F4, "<Keyboard>/f4"}, {EKeys::F5, "<Keyboard>/f5"},
                {EKeys::F6, "<Keyboard>/f6"}, {EKeys::F7, "<Keyboard>/f7"}, {EKeys::F8, "<Keyboard>/f8"},
                {EKeys::F9, "<Keyboard>/f9"}, {EKeys::F10, "<Keyboard>/f10"}, {EKeys::F11, "<Keyboard>/f11"},
                {EKeys::F12, "<Keyboard>/f12"}, {EKeys::Enter, "<Keyboard>/enter"}, {EKeys::Tab, "<Keyboard>/tab"},
                {EKeys::SpaceBar, "<Keyboard>/space"}, {EKeys::Escape, "<Keyboard>/escape"},
                {EKeys::BackSpace, "<Keyboard>/backspace"}, {EKeys::CapsLock, "<Keyboard>/capsLock"},
                {EKeys::LeftShift, "<Keyboard>/leftShift"}, {EKeys::RightShift, "<Keyboard>/rightShift"},
                {EKeys::LeftControl, "<Keyboard>/leftCtrl"}, {EKeys::RightControl, "<Keyboard>/rightCtrl"},
                {EKeys::LeftAlt, "<Keyboard>/leftAlt"}, {EKeys::RightAlt, "<Keyboard>/rightAlt"},
                {EKeys::LeftCommand, "<Keyboard>/leftMeta"}, {EKeys::RightCommand, "<Keyboard>/rightMeta"},
                {EKeys::LeftBracket, "<Keyboard>/leftBracket"}, {EKeys::RightBracket, "<Keyboard>/rightBracket"},
                {EKeys::Backslash, "<Keyboard>/backslash"}, {EKeys::Semicolon, "<Keyboard>/semicolon"},
                {EKeys::Apostrophe, "<Keyboard>/quote"}, {EKeys::Tilde, "<Keyboard>/backquote"},
                {EKeys::Comma, "<Keyboard>/comma"}, {EKeys::Period, "<Keyboard>/period"},
                {EKeys::Slash, "<Keyboard>/slash"}, {EKeys::Hyphen, "<Keyboard>/minus"}, {EKeys::Equals, "<Keyboard>/equals"},
                {EKeys::Up, "<Keyboard>/upArrow"}, {EKeys::Down, "<Keyboard>/downArrow"},
                {EKeys::Left, "<Keyboard>/leftArrow"}, {EKeys::Right, "<Keyboard>/rightArrow"},
                {EKeys::LeftMouseButton, "<Mouse>/leftButton"}, {EKeys::RightMouseButton, "<Mouse>/rightButton"},
                {EKeys::MiddleMouseButton, "<Mouse>/middleButton"}, {EKeys::ThumbMouseButton, "<Mouse>/backButton"},
                {EKeys::ThumbMouseButton2, "<Mouse>/forwardButton"}, {EKeys::MouseX, "<Mouse>/delta"},
                {EKeys::MouseWheelAxis, "<Mouse>/scroll/y"},
            };

            for (const auto& Entry : Keys)
                if (Key == Entry.Key) return Entry.Path;
            return {};
        }

        const TCHAR* MovementActionName(Movement::EDirection Direction)
        {
            static constexpr const TCHAR* Labels[] = {
                TEXT("MOVE FORWARD"), TEXT("MOVE BACK"), TEXT("MOVE LEFT"), TEXT("MOVE RIGHT") };
            return Labels[static_cast<uint8>(Direction)];
        }

        struct FSnapshot
        {
            TArray<Board::Binding, TInlineAllocator<13>> Bindings;
            TArray<Board::Text, TInlineAllocator<16>> Fixed;

            struct FNativeCaption { std::string Control, Label; };
            TArray<TUniquePtr<FNativeCaption>, TInlineAllocator<4>> NativeCaptions;
            TArray<Board::KeyCaption, TInlineAllocator<4>> Captions;

            Board::InputView Input() const
            {
                return {{Bindings.GetData(), size_t(Bindings.Num())}, {Fixed.GetData(), size_t(Fixed.Num())},
                    {Captions.GetData(), size_t(Captions.Num())}};
            }

            void Bind(Board::Action Action, FKey Key, FKey Default = EKeys::Invalid)
            {
                const auto Control = Path(Key);
                if (!Control.empty()) Bindings.Add({Action, Control, Path(Default)});
            }

            void BindNative(Board::Action Action, FKey Key, FKey Default)
            {
                if (!Path(Key).empty()) { Bind(Action, Key, Default); return; }
                if (!Key.IsValid()) return;
                auto Caption = MakeUnique<FNativeCaption>();
                Caption->Control = std::string("<Keyboard>/") + TCHAR_TO_UTF8(*Key.GetFName().ToString());
                Caption->Label = TCHAR_TO_UTF8(*Keyboard::Label(Key));
                Bindings.Add({Action, Caption->Control, Path(Default)});
                Captions.Add({Caption->Control, Caption->Label});
                NativeCaptions.Add(MoveTemp(Caption));
            }

            void Use(FKey Key)
            {
                const auto Control = Path(Key);
                if (!Control.empty()) Fixed.AddUnique(Control);
            }
        };

        FSnapshot Read(const APlayerController& Player, Board::Deck Deck, bool bDesktopBoard = false)
        {
            FSnapshot Out;
            if (Deck == Board::Deck::Controller)
            {
                // DispatchPreviewUse / CancelReceptionWithBack / PressLandingFullView on the campaign pawn.
                Out.Bind(Board::Action::PadUse, PadBinding::Key(&Player, PadBinding::EAction::Use), PadBinding::Default(PadBinding::EAction::Use));
                Out.Bind(Board::Action::PadBack, PadBinding::Key(&Player, PadBinding::EAction::Back), PadBinding::Default(PadBinding::EAction::Back));
                Out.Bind(Board::Action::PadZoom, PadBinding::Key(&Player, PadBinding::EAction::Zoom), PadBinding::Default(PadBinding::EAction::Zoom));
                Out.Bind(Board::Action::PadSprint, PadBinding::Key(&Player, PadBinding::EAction::Sprint), PadBinding::Default(PadBinding::EAction::Sprint));
                Out.Use(EKeys::Gamepad_LeftX);
                Out.Use(EKeys::Gamepad_RightShoulder);
                Out.Use(EKeys::Gamepad_Special_Left);
                if (bDesktopBoard)
                {
                    Out.Use(EKeys::Gamepad_RightX);
                    Out.Use(EKeys::Gamepad_DPad_Up);
                    Out.Use(EKeys::Gamepad_DPad_Down);
                    Out.Use(EKeys::Gamepad_Special_Right);
                }
                return Out;
            }
            using EAction = Keyboard::EAction;
            const EAction KeyboardActions[] = {EAction::Forward, EAction::Left, EAction::Back, EAction::Right,
                EAction::Sprint, EAction::Slow, EAction::Use, EAction::Restart, EAction::Zoom};
            for (const EAction Action : KeyboardActions)
                Out.BindNative(Action, Keyboard::Key(&Player, Action), Keyboard::Default(Action));
            Out.Use(PLATFORM_MAC ? EKeys::RightAlt : EKeys::RightControl);
            Out.Use(EKeys::RightShift);
            Out.Use(EKeys::LeftMouseButton);
            Out.Use(EKeys::MouseX);
            Out.Use(EKeys::Escape);
            Out.Use(EKeys::SpaceBar);
            Out.Use(EKeys::Enter);
            Out.Use(EKeys::Tab);
            if (bDesktopBoard)
            {
                Out.Use(EKeys::Up);
                Out.Use(EKeys::Left);
                Out.Use(EKeys::Down);
                Out.Use(EKeys::Right);
                Out.Use(EKeys::MouseWheelAxis);
            }
            return Out;
        }

        class FDesktopBoardPointerCapture final : public IInputProcessor
        {
        public:
            explicit FDesktopBoardPointerCapture(TFunction<bool(const FPointerEvent&, bool)> InHandle)
                : Handle(MoveTemp(InHandle)) {}

            void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
            bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& Event) override
            {
                return Handle(Event, true);
            }
            bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent& Event) override
            {
                return Handle(Event, false);
            }

        private:
            TFunction<bool(const FPointerEvent&, bool)> Handle;
        };

        class SBoardRow final : public SCompoundWidget
        {
        public:
            SLATE_BEGIN_ARGS(SBoardRow) {}
                SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
                SLATE_ARGUMENT(Board::Deck, Deck)
                SLATE_ATTRIBUTE(bool, TapToBreak)
                SLATE_ARGUMENT(bool, BodyDoors)
                SLATE_ATTRIBUTE(float, HandheldPoints)
                SLATE_EVENT(FSimpleDelegate, BeforeOpen)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Player = Args._Player;
                Deck = Args._Deck;
                TapToBreak = Args._TapToBreak;
                SetTag(TEXT("FrontRooms.Pause.Row.Page"));
                BeforeOpen = Args._BeforeOpen;
                bBodyDoors = Args._BodyDoors;
                HandheldPoints = Args._HandheldPoints;
                const bool bPad = Deck == Board::Deck::Controller;
                ChildSlot
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HandheldPoints.IsSet() ? HAlign_Fill : HAlign_Left)
                    [
                        SNew(SBox).WidthOverride_Lambda([this]
                        {
                            return HandheldPoints.IsSet() ? FOptionalSize() :
                                FOptionalSize(FrontRoomsDesktopSettingsFrame::ListWidth(Player.Get()));
                        }).HeightOverride_Lambda([this] { return FOptionalSize(HeaderPoints()); })
                        [
                        SAssignNew(Header, SButton)
                        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder")))
                        .ContentPadding(0.f)
                        .Tag(bPad ? TEXT("FrontRooms.Pause.Controls.ControllerRow") : TEXT("FrontRooms.Pause.Controls.KeyboardRow"))
                        .OnClicked_Lambda([this]
                        {
                            if (!Fold()) Unfold();
                            return FReply::Handled();
                        })
                        [
                            MakeHeader()
                        ]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SAssignNew(Clip, SBox)
                        .Clipping(EWidgetClipping::ClipToBoundsAlways)
                        .VAlign(VAlign_Top)
                        .Visibility(EVisibility::Collapsed)
                        .HeightOverride(0.f)
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
                    [
                        SAssignNew(ChangeActions, SHorizontalBox)
                        .Visibility_Lambda([this] { return CanChangeSelection() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
                        [
                            SNew(SButton).Tag(TEXT("FrontRooms.Pause.Controls.ChangeUse"))
                            .Text_Lambda([this] { return Text(Capture == Art::ECapture::Asking ? TEXTVIEW("SWAP") : TEXTVIEW("CHANGE")); })
                            .IsEnabled_Lambda([this] { return Capture != Art::ECapture::Listening; })
                            .IsFocusable(!bPad)
                            .OnClicked_Lambda([this]
                            {
                                if (Capture == Art::ECapture::Asking) ConfirmSwap();
                                else BeginUseCapture(0, EKeys::Invalid);
                                return FReply::Handled();
                            })
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SAssignNew(ResetUse, SButton).Tag(TEXT("FrontRooms.Pause.Controls.ResetUse"))
                            .Text_Lambda([this]
                            {
                                return Text(Deck == Board::Deck::Controller && IsCapturing() ? TEXTVIEW("CANCEL") : TEXTVIEW("BACK TO DEFAULT"));
                            })
                            .IsEnabled_Lambda([this]
                            {
                                if (IsCapturing()) return Deck == Board::Deck::Controller;
                                return CanResetSelection();
                            })
                            .IsFocusable(!bPad)
                            .OnClicked_Lambda([this]
                            {
                                if (IsCapturing()) StopUseCapture();
                                else ResetSelection();
                                return FReply::Handled();
                            })
                        ]
                    ]
                ];
                RefreshKeycaps();
            }

            ~SBoardRow() override { ReleaseCapturePointer(); }

            EPrompt Prompt() const
            {
                if (!bOpen) return EPrompt::Closed;
                if (Capture == Art::ECapture::Listening) return EPrompt::Listening;
                if (Capture == Art::ECapture::Asking) return EPrompt::Swap;
                return EPrompt::Board;
            }

            bool IsControllerBoard() const { return Deck == Board::Deck::Controller; }

            FDefaultsState Defaults() const
            {
                const auto* Owner = Player.Get();
                const bool bCanReset = bOpen && Owner && (IsDesktopPadBoard() ? !PadBinding::AllDefault(*Owner)
                    : IsDesktopKeyboardBoard() && Keyboard::HasChanges(*Owner));
                return {bCanReset, bCanReset && FPlatformTime::Seconds() < DefaultsUntil};
            }

            void PressDefaults()
            {
                if (!IsCapturing()) ResetDeviceDefaults();
            }

            float TargetHeight() const
            {
                return HeaderPoints() + (bOpen ? FullHeight : 0.f) +
                    (CanChangeSelection() && ChangeActions ? float(ChangeActions->GetDesiredSize().Y) + 8.f : 0.f);
            }

            void SetDividerTick(float Tick, float CardOpacity)
            {
                const float LinearOpacity = 1.f - (1.f - .08f * CardOpacity) * (1.f - Tick);
                const float Alpha = FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(LinearOpacity);
                Divider->SetColorAndOpacity(Paper.CopyWithNewOpacity(FMath::Min(1.f, Alpha / FMath::Max(CardOpacity, .001f))));
            }

            void Other(TWeakPtr<SBoardRow> Row) { Peer = MoveTemp(Row); }
            bool IsOpen() const { return bOpen; }
            bool HasCapture() const { return IsCapturing(); }
            bool SupportsKeyboardFocus() const override { return true; }
            const FSlateBrush* GetFocusBrush() const override
            {
                return HandheldPoints.IsSet() ? SCompoundWidget::GetFocusBrush() : nullptr;
            }

            void HoldForDeparture()
            {
                StopUseCapture();
                bHeldForDeparture = true;
            }

            void OnFocusLost(const FFocusEvent& Event) override
            {
                SCompoundWidget::OnFocusLost(Event);
                StopUseCapture();
                ConsumedKeys.Reset();
            }

            FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override
            {
                const FKey Key = Event.GetKey();
                if (!ConsumedKeys.Remove(Key)) return SCompoundWidget::OnKeyUp(Geometry, Event);
                if (IsCapturing() && Key == PendingKey)
                {
                    PendingKey = EKeys::Invalid;
                    if (Capture == Art::ECapture::Asking) ConfirmSwap();
                    else ApplyUse(Key);
                }
                return FReply::Handled();
            }

            bool Fold()
            {
                if (!bOpen) return false;
                StopUseCapture();
                DefaultsUntil = 0.;
                bOpen = false;
                bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
                ChangedAt = FPlatformTime::Seconds();
                FromHeight = Height;
                Clip->SetVisibility(bReduced ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
                if (!bReduced) StartTimer();
                else Apply(ChangedAt);
                return true;
            }

            void Tick(const FGeometry& Geometry, double Now, float DeltaTime) override
            {
                SCompoundWidget::Tick(Geometry, Now, DeltaTime);
                if (bHeldForDeparture) return;
                if (Deck == Board::Deck::Controller && Device != PadFor(Player.Get()))
                {
                    RefreshKeycaps();
                    if (bOpen && Graphic) Refresh();
                }
                if (!bOpen) return;
                if (!HandheldPoints.IsSet())
                {
                    if (!DesktopMapArea.Equals(FrontRoomsDesktopSettingsFrame::ControlBoardArea(Player.Get()), .5))
                    {
                        Refresh();
                        Apply(FPlatformTime::Seconds());
                    }
                    return;
                }
                const float Width = float(Geometry.GetLocalSize().X);
                if (Width <= 1.f || FMath::IsNearlyEqual(PanelWidth, Width, 1.f)) return;
                PanelWidth = Width;
                RefreshHeight();
                Apply(FPlatformTime::Seconds());
            }

            FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
            {
                const FKey Key = Event.GetKey();
                if (ConsumedKeys.Contains(Key)) return FReply::Handled();
                const bool bPad = Deck == Board::Deck::Controller;
                const bool bKeyboardAction = SelectedKeyboardAction().IsSet();
                const bool bNintendo = FrontRoomsTitleDevice(Player.Get(), EFrontRoomsTitleInput::Gamepad) == EDevice::Nintendo;
                const FKey Confirm = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
                const FKey Cancel = bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
                if (!bOpen || !Graphic)
                {
                    const int32 User = Event.GetUserIndex();
                    const bool bFocused = HasUserFocus(User).IsSet();
                    const bool bOpenKey = Key == Confirm || Key == EKeys::Enter || Key == EKeys::SpaceBar ||
                        Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right;
                    if (!bOpenKey || (!bFocused && !Header->HasUserFocus(User).IsSet()))
                        return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
                    if (!Event.IsRepeat())
                    {
                        ConsumedKeys.Add(Key);
                        Unfold();
                        // The header button handles Accept releases itself. Focus the row that consumed the press.
                        return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::SetDirectly);
                    }
                    return FReply::Handled();
                }
                if (IsCapturing())
                {
                    const bool bReady = ConsumedKeys.IsEmpty() && !Event.IsRepeat();
                    ConsumedKeys.Add(Key);
                    const bool bCancel = Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right ||
                        (HandheldPoints.IsSet() && Key == EKeys::Android_Back) ||
                        ((Capture == Art::ECapture::Asking || bKeyboardAction) && Key == Cancel);
                    if (bCancel) StopUseCapture();
                    else if (bReady && Capture == Art::ECapture::Asking)
                    {
                        if (Key == Confirm || Key == EKeys::Enter || ((IsDesktopPadBoard() || bKeyboardAction) && Key == EKeys::SpaceBar))
                            PendingKey = Key;
                    }
                    else if (bReady && (bPad ? Key.IsGamepadKey() : bKeyboardAction ? !Key.IsGamepadKey()
                        : !Event.IsAltDown() && !Event.IsControlDown() && !Event.IsShiftDown() && !Event.IsCommandDown()))
                        PendingKey = Key;
                    else if (bReady)
                        Flash(Key);
                    return FReply::Handled();
                }
                if (Key == EKeys::Escape || Key == Cancel || Key == EKeys::Gamepad_Special_Right)
                {
                    if (!Event.IsRepeat()) Fold();
                    return FReply::Handled();
                }
                if (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::A || Key == EKeys::D ||
                    Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right)
                {
                    const int32 Direction = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left ? -1 : 1;
                    if (auto Row = Graphic->StepSelection(Direction); Row.IsSet()) Select(Row.GetValue());
                    return FReply::Handled();
                }
                if (Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::W || Key == EKeys::S ||
                    Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down)
                {
                    Fold();
                    return FReply::Unhandled();
                }
                if (IsDesktopPadBoard() || IsDesktopKeyboardBoard())
                {
                    const FKey DefaultOne = bNintendo ? EKeys::Gamepad_FaceButton_Top : EKeys::Gamepad_FaceButton_Left;
                    const FKey DefaultAll = bNintendo ? EKeys::Gamepad_FaceButton_Left : EKeys::Gamepad_FaceButton_Top;
                    if (Key == EKeys::Delete || Key == DefaultAll || Key == DefaultOne)
                    {
                        if (!Event.IsRepeat())
                        {
                            ConsumedKeys.Add(Key);
                            if (Key == DefaultOne) ResetSelection();
                            else ResetDeviceDefaults();
                        }
                        return FReply::Handled();
                    }
                }
                if (Key == EKeys::BackSpace && (bPad || bKeyboardAction) && CanChangeSelection())
                {
                    if (!Event.IsRepeat())
                    {
                        if (IsDesktopPadBoard() || bKeyboardAction) ConsumedKeys.Add(Key);
                        ResetSelection();
                    }
                    return FReply::Handled();
                }
                if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == Confirm || Key == Cancel)
                {
                    if (ResetUse && ResetUse->HasKeyboardFocus())
                        return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
                    const bool bConfirm = Key == EKeys::Enter || ((IsDesktopPadBoard() || bKeyboardAction) && Key == EKeys::SpaceBar) ||
                        ((bPad || bKeyboardAction) && Key == Confirm);
                    if (bConfirm && !Event.IsRepeat()) BeginUseCapture(Event.GetUserIndex(), Key);
                    return FReply::Handled();
                }
                return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
            }

            FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
            {
                if (IsCapturing()) return FReply::Handled();
                if (!bOpen || !Graphic || Event.GetEffectingButton() != EKeys::LeftMouseButton)
                    return SCompoundWidget::OnMouseButtonDown(Geometry, Event);
                const auto Position = Event.GetScreenSpacePosition();
                const auto& BoardGeometry = Graphic->GetCachedGeometry();
                if (!BoardGeometry.IsUnderLocation(Position)) return FReply::Unhandled();
                if (const auto Hit = Graphic->HitTestBoard(BoardGeometry.AbsoluteToLocal(Position)); Hit.IsSet())
                {
                    const bool bAlreadySelected = Graphic->GetSelectedRow() == Hit;
                    Select(Hit.GetValue());
                    if (IsDesktopKeyboardBoard() && bAlreadySelected && CanChangeSelection())
                    {
                        BeginUseCapture(Event.GetUserIndex(), EKeys::LeftMouseButton);
                        return FReply::Handled();
                    }
                    return FReply::Handled().SetUserFocus(Header.ToSharedRef(), EFocusCause::Mouse);
                }
                return FReply::Handled();
            }

        private:
            TWeakObjectPtr<APlayerController> Player;
            TWeakPtr<SBoardRow> Peer;
            TSharedPtr<SButton> Header, ResetUse;
            TSharedPtr<SBox> Clip;
            TSharedPtr<SHorizontalBox> Caps, ChangeActions;
            TSharedPtr<SImage> Divider;
            TSharedPtr<Art::SFrontRoomsControlsBoard> Graphic;
            TOptional<Board::Row> Selected;
            TSet<FKey> ConsumedKeys;
            TSharedPtr<FDesktopBoardPointerCapture> CapturePointer;
            FKey PendingKey, AskedKey;
            using EAction = Keyboard::EAction;
            static constexpr EAction MovementOrder[] = {EAction::Forward, EAction::Left, EAction::Back, EAction::Right};
            int32 MovementStep = 0;
            EAction AskedKeyboardOwner = EAction::Forward;
            FString FlashNote;
            double ListeningAt = 0., FlashUntil = 0., DefaultsUntil = 0.;
            PadBinding::EAction AskedPadOwner = PadBinding::EAction::Use;
            bool bMonitorPadConnection = false;
            Art::ECapture Capture = Art::ECapture::Idle;
            Board::Deck Deck = Board::Deck::KeyboardMouse;
            Board::Pad Device = Board::Pad::Xbox;
            TAttribute<bool> TapToBreak;
            TAttribute<float> HandheldPoints;
            FSimpleDelegate BeforeOpen;
            bool bBodyDoors = false, bOpen = false, bReduced = false, bTimerActive = false;
            bool bHeldForDeparture = false;
            double ChangedAt = 0., RevealAt = 0.;
            float Height = 0.f, FromHeight = 0.f, FullHeight = 0.f, PanelWidth = 936.f;
            FVector2D DesktopMapArea = FVector2D::ZeroVector;

            float HeaderPoints() const { return HandheldPoints.IsSet() ? 44.f * HandheldPoints.Get() : HeaderHeight; }

            static FText Text(FStringView Key)
            {
                return FText::FromString(FrontRoomsPhoneText::Translate(Key, FrontRoomsPhoneText::Language()));
            }

            FText StateText() const
            {
                const bool bPad = Deck == Board::Deck::Controller;
                const bool bActive = IsPadActive(Player.Get()) == bPad;
                if (!bPad) return bActive ? Text(TEXTVIEW("ACTIVE")) : FText::GetEmpty();
                if (!bActive && !IsPadConnected()) return Text(TEXTVIEW("CONNECT A CONTROLLER"));
                const auto Family = Device == Board::Pad::Nintendo ? TEXTVIEW("NINTENDO")
                    : Device == Board::Pad::PlayStation ? TEXTVIEW("PLAYSTATION") : TEXTVIEW("XBOX");
                return FText::FromString(Text(bActive ? TEXTVIEW("ACTIVE") : TEXTVIEW("CONNECTED")).ToString() +
                    TEXT("  \u00b7  ") + Text(Family).ToString());
            }

            TSharedRef<SWidget> MakeHeader()
            {
                const auto BoardLabel = Deck == Board::Deck::Controller ? TEXTVIEW("CONTROLLER") : TEXTVIEW("KEYBOARD & MOUSE");
                return SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SNew(SImage).Image(White()).Visibility(EVisibility::HitTestInvisible)
                            .ColorAndOpacity_Lambda([this] { return Paper.CopyWithNewOpacity(HandheldPoints.IsSet() ? .07f * FMath::Min(1.f, FoldAmount() * 1.5f) : 0.f); })
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Left)
                    [
                        SNew(SBox).WidthOverride_Lambda([this]
                        {
                            return FOptionalSize(4.f * HandheldPoints.Get(1.f));
                        }).Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Tag(TEXT("FrontRooms.Pause.Row.FocusRail")).Image(White()).ColorAndOpacity_Lambda([this]
                            {
                                const bool bFocused = HasAnyUserFocus().IsSet() || HasFocusedDescendants();
                                return Accent.CopyWithNewOpacity(bFocused ? 1.f : FMath::Min(1.f, FoldAmount() * 4.f));
                            })
                        ]
                    ]
                    + SOverlay::Slot()
                    [
                        SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            .Padding(HandheldPoints.IsSet() ? 0.f : 24.f, 0.f, 12.f, 0.f)
                        [
                            SNew(STextBlock).Text_Lambda([BoardLabel] { return Text(BoardLabel); })
                                .Font_Lambda([this]
                                {
                                    const float Size = HandheldPoints.IsSet() ? (17.f + 6.8f * FoldAmount()) * HandheldPoints.Get()
                                        : 20.f + 8.f * FoldAmount();
                                    return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), Size * .75f);
                                })
                                .ColorAndOpacity(Paper)
                        ]
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
                        [
                            SNew(STextBlock).Text_Lambda([this] { return StateText(); }).Font_Lambda(&HeaderMono)
                                .Visibility_Lambda([this]
                                {
                                    const bool bPad = Deck == Board::Deck::Controller;
                                    if (HandheldPoints.IsSet()) return EVisibility::Collapsed;
                                    const float Free = float(Header->GetCachedGeometry().GetLocalSize().X)
                                        - float(Caps->GetDesiredSize().X) - 350.f;
                                    return !bPad || Free > 0.f || FoldAmount() > .5f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
                                })
                                .ColorAndOpacity_Lambda([this]
                                {
                                    return Paper.CopyWithNewOpacity(IsPadActive(Player.Get()) == (Deck == Board::Deck::Controller) ? 1.f : .75f);
                                })
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
                        [
                            SAssignNew(Caps, SHorizontalBox)
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 2.f, 0.f)
                        [
                            SNew(SBox).WidthOverride(14.f).HAlign(HAlign_Center)
                            [
                                SNew(STextBlock).Text(FText::FromString(TEXT("\u203a"))).Font_Lambda(&HeaderMono)
                                    .ColorAndOpacity(Paper.CopyWithNewOpacity(.8f))
                                    .RenderTransformPivot(FVector2D(.5, .5))
                                    .RenderTransform_Lambda([this]
                                    {
                                        return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(UE_HALF_PI * FoldAmount())));
                                    })
                            ]
                        ]
                    ]
                    + SOverlay::Slot().VAlign(VAlign_Bottom)
                    [
                        SNew(SBox).HeightOverride(1.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SAssignNew(Divider, SImage).Tag(TEXT("FrontRooms.Pause.HandheldDivider"))
                                .Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.08f)))
                        ]
                    ];
            }

            float FoldAmount() const { return FullHeight > 0.f ? FMath::Clamp(Height / FullHeight, 0.f, 1.f) : 0.f; }

            void RefreshKeycaps()
            {
                const auto* Owner = Player.Get();
                if (!Owner) return;
                Device = PadFor(Owner);
                const auto Keys = Read(*Owner, Deck);
                const auto Input = Keys.Input();
                using EAction = Board::Action;
                static const EAction Keyboard[] = {EAction::Forward, EAction::Left, EAction::Back, EAction::Right,
                    EAction::Sprint, EAction::Slow, EAction::Use};
                static const EAction Pad[] = {EAction::PadUse, EAction::PadSprint, EAction::PadBack, EAction::PadZoom};
                const auto Order = Deck == Board::Deck::Controller ? TConstArrayView<EAction>(Pad) : TConstArrayView<EAction>(Keyboard);
                const auto BoardKeyboard = PLATFORM_MAC ? Board::Keyboard::Apple : Board::Keyboard::PC;
                static const FSlateRoundedBoxBrush Keyline(FLinearColor::Transparent, 0.f,
                    Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.5f)), 1.f);
                Caps->ClearChildren();
                bool bFirstCap = true;
                for (const auto Action : Order)
                {
                    const auto* Bound = Keys.Bindings.FindByPredicate([Action](const auto& Item) { return Item.action == Action; });
                    if (!Bound) continue;
                    for (const auto& Part : Board::Parts(Deck))
                    {
                        if (!Board::SameControl(Part.control, Bound->effective) && !Board::SameControl(Part.alternate, Bound->effective))
                            continue;
                        const FString Words = Deck == Board::Deck::Controller
                            ? PadBinding::Label(PadBinding::Key(Owner, PadBinding::EAction(int32(Action) - int32(EAction::PadUse))), PadFamily())
                            : Wide(Board::KeyLegend(Part, Device, BoardKeyboard, Input).text);
                        Caps->AddSlot().AutoWidth().Padding(bFirstCap ? 0.f : 6.f, 0.f, 0.f, 0.f)
                        [
                            SNew(SBox).HeightOverride(24.f).WidthOverride(12.f + 7.8f * Words.Len())
                            [
                                SNew(SBorder).BorderImage(&Keyline).Padding(0.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock).Text(FText::FromString(Words)).Font_Lambda(&HeaderMono)
                                        .ColorAndOpacity(Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.8f)))
                                ]
                            ]
                        ];
                        bFirstCap = false;
                        break;
                    }
                }
            }

            bool IsCapturing() const { return Capture != Art::ECapture::Idle; }

            bool IsDesktopPadBoard() const { return Deck == Board::Deck::Controller && !HandheldPoints.IsSet(); }

            PadBinding::EFamily PadFamily() const
            {
                if (Device == Board::Pad::PlayStation) return PadBinding::EFamily::PlayStation;
                return Device == Board::Pad::Nintendo ? PadBinding::EFamily::Nintendo : PadBinding::EFamily::Xbox;
            }

            static FStringView PadActionName(PadBinding::EAction Action)
            {
                switch (Action)
                {
                    case PadBinding::EAction::Sprint: return TEXTVIEW("SPRINT");
                    case PadBinding::EAction::Back: return TEXTVIEW("BACK");
                    case PadBinding::EAction::Zoom: return TEXTVIEW("ZOOM");
                    default: return TEXTVIEW("USE");
                }
            }

            PadBinding::EAction SelectedPadAction() const
            {
                const auto Row = Graphic ? Graphic->GetSelectedRow().Get(Board::Row::Use) : Board::Row::Use;
                switch (Row)
                {
                    case Board::Row::Sprint: return PadBinding::EAction::Sprint;
                    case Board::Row::Back: return PadBinding::EAction::Back;
                    case Board::Row::Zoom: return PadBinding::EAction::Zoom;
                    default: return PadBinding::EAction::Use;
                }
            }

            bool IsDesktopKeyboardBoard() const { return Deck == Board::Deck::KeyboardMouse && !HandheldPoints.IsSet(); }

            TOptional<EAction> SelectedKeyboardAction() const
            {
                if (!IsDesktopKeyboardBoard() || !Graphic) return {};
                switch (Graphic->GetSelectedRow().Get(Board::Row::Use))
                {
                    case Board::Row::Move: return MovementOrder[MovementStep];
                    case Board::Row::Use: return EAction::Use;
                    case Board::Row::Sprint: return EAction::Sprint;
                    case Board::Row::Slow: return EAction::Slow;
                    case Board::Row::EndRun: return EAction::Restart;
                    case Board::Row::Zoom: return EAction::Zoom;
                    default: return {};
                }
            }

            static FStringView KeyboardActionName(EAction Action)
            {
                switch (Action)
                {
                    case EAction::Forward: return TEXTVIEW("MOVE FORWARD");
                    case EAction::Left: return TEXTVIEW("MOVE LEFT");
                    case EAction::Back: return TEXTVIEW("MOVE BACK");
                    case EAction::Right: return TEXTVIEW("MOVE RIGHT");
                    case EAction::Sprint: return TEXTVIEW("SPRINT");
                    case EAction::Slow: return TEXTVIEW("SLOW");
                    case EAction::Restart: return TEXTVIEW("END RUN");
                    case EAction::Zoom: return TEXTVIEW("ZOOM");
                    default: return TEXTVIEW("USE");
                }
            }

            FKey CurrentKey(const APlayerController& Owner) const
            {
                if (const auto Action = SelectedKeyboardAction()) return Keyboard::Key(&Owner, *Action);
                return Deck == Board::Deck::Controller ? PadBinding::Key(&Owner, SelectedPadAction()) : UseBinding::Current(Owner);
            }

            FKey DefaultKey() const
            {
                if (const auto Action = SelectedKeyboardAction()) return Keyboard::Default(*Action);
                return Deck == Board::Deck::Controller ? PadBinding::Default(SelectedPadAction()) : UseBinding::ProjectDefault();
            }

            bool IsMovementSelected() const
            {
                return Deck == Board::Deck::KeyboardMouse && Graphic &&
                    Graphic->GetSelectedRow().Get(Board::Row::Use) == Board::Row::Move;
            }

            bool CanResetSelection() const
            {
                const auto* Owner = Player.Get();
                if (!Owner || !CanChangeSelection()) return false;
                return IsMovementSelected() ? Keyboard::HasMovementChanges(*Owner)
                    : DefaultKey().IsValid() && CurrentKey(*Owner) != DefaultKey();
            }

            void ResetSelection()
            {
                if (IsDesktopPadBoard())
                {
                    auto* Owner = Player.Get();
                    if (!Owner || !CanChangeSelection() || !CanResetSelection()) return;
                    if (PadBinding::Reset(*Owner, SelectedPadAction())) Refresh();
                    else FlashMessage(TEXTVIEW("RELEASE THE BUTTONS"));
                    return;
                }
                if (const auto Action = SelectedKeyboardAction())
                {
                    auto* Owner = Player.Get();
                    if (!Owner || !CanResetSelection()) return;
                    const auto Result = IsMovementSelected() ? Keyboard::ResetMovement(*Owner) : Keyboard::Reset(*Owner, *Action);
                    ShowKeyboardReset(Result);
                    return;
                }
                ApplyUse(DefaultKey());
            }

            bool CanChangeSelection() const
            {
                const auto* Owner = Player.Get();
                if (!bOpen || !Graphic || !Owner) return false;
                const auto Selection = Graphic->GetSelectedRow();
                if (!Selection) return false;
                const auto Row = Selection.GetValue();
                if (Deck == Board::Deck::Controller)
                    return (Row == Board::Row::Use || Row == Board::Row::Back ||
                        (IsDesktopPadBoard() && (Row == Board::Row::Sprint || Row == Board::Row::Zoom))) && PadBinding::CanSwap(*Owner);
                return SelectedKeyboardAction().IsSet() && Keyboard::CanEdit(*Owner);
            }

            void BeginUseCapture(int32 User, FKey Initiator)
            {
                if (!CanChangeSelection() || IsCapturing()) return;
                const auto* Owner = Player.Get();
                bMonitorPadConnection = IsDesktopPadBoard() && (IsPadConnected() || FSlateApplication::Get().IsGamepadAttached());
                if (IsDesktopPadBoard() && !bMonitorPadConnection && !Initiator.IsGamepadKey())
                {
                    FlashMessage(TEXTVIEW("CONNECT A CONTROLLER"));
                    return;
                }
                MovementStep = 0;
                const FKey StartKey = CurrentKey(*Owner);
                if (Owner->IsInputKeyDown(StartKey))
                {
                    Flash(StartKey);
                    return;
                }
                Capture = Art::ECapture::Listening;
                ListeningAt = FPlatformTime::Seconds();
                if (Initiator.IsValid()) ConsumedKeys.Add(Initiator);
                FlashNote.Reset();
                FSlateApplication::Get().SetUserFocus(User, SharedThis(this), EFocusCause::SetDirectly);
                if (SelectedKeyboardAction().IsSet())
                {
                    CapturePointer = MakeShared<FDesktopBoardPointerCapture>([Weak = TWeakPtr<SBoardRow>(SharedThis(this))](
                        const FPointerEvent& Event, bool bDown)
                    {
                        const auto Widget = Weak.Pin();
                        return Widget && Widget->ReadCapturePointer(Event, bDown);
                    });
                    FSlateApplication::Get().RegisterInputPreProcessor(CapturePointer);
                }
                Refresh();
                StartTimer();
            }

            bool ReadCapturePointer(const FPointerEvent& Event, bool bDown)
            {
                if (!IsCapturing()) return false;
                const FKey Key = Event.GetEffectingButton();
                if (!Key.IsMouseButton()) return false;
                if (bDown)
                {
                    const bool bReady = ConsumedKeys.IsEmpty();
                    ConsumedKeys.Add(Key);
                    if (bReady && (Capture == Art::ECapture::Listening || Key == EKeys::LeftMouseButton)) PendingKey = Key;
                }
                else if (ConsumedKeys.Remove(Key) && PendingKey == Key)
                {
                    PendingKey = EKeys::Invalid;
                    if (Capture == Art::ECapture::Asking) ConfirmSwap();
                    else ApplyUse(Key);
                }
                return true;
            }

            void ReleaseCapturePointer()
            {
                if (!CapturePointer) return;
                if (FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(CapturePointer);
                CapturePointer.Reset();
                for (const auto& Key : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::MiddleMouseButton,
                    EKeys::ThumbMouseButton, EKeys::ThumbMouseButton2}) ConsumedKeys.Remove(Key);
            }

            void StopUseCapture()
            {
                if (!IsCapturing()) return;
                Capture = Art::ECapture::Idle;
                ReleaseCapturePointer();
                PendingKey = AskedKey = EKeys::Invalid;
                MovementStep = 0;
                FlashNote.Reset();
                if (Graphic && bOpen) Refresh();
            }

            void ApplyUse(FKey Key)
            {
                auto* Owner = Player.Get();
                if (!CanChangeSelection() || !Owner) { StopUseCapture(); return; }
                if (IsDesktopPadBoard())
                {
                    ApplyPadCandidate(*Owner, Key);
                    return;
                }
                if (Deck == Board::Deck::Controller)
                {
                    if (!IsCapturing())
                    {
                        if (PadBinding::SetSwapped(*Owner, false)) Refresh();
                        else Flash(Key);
                    }
                    else if (Key == CurrentKey(*Owner)) StopUseCapture();
                    else if (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right)
                    {
                        Capture = Art::ECapture::Asking;
                        AskedKey = Key;
                        FlashNote.Reset();
                        Refresh();
                    }
                    else Flash(Key);
                    return;
                }
                if (const auto Action = SelectedKeyboardAction()) ApplyKeyboardCandidate(*Owner, *Action, Key);

            }

            void ApplyKeyboardCandidate(APlayerController& Owner, EAction Action, const FKey& Candidate, bool bSwap = false)
            {
                using EResult = Keyboard::EResult;
                const auto Check = Keyboard::Assess(Owner, Action, Candidate);
                if (Check.Result == EResult::Taken && !bSwap)
                {
                    AskedKeyboardOwner = Check.Owner;
                    Capture = Art::ECapture::Asking;
                    AskedKey = Candidate;
                    ListeningAt = FPlatformTime::Seconds();
                    FlashNote.Reset();
                    Refresh();
                    return;
                }
                if (Check.Result == EResult::Locked)
                {
                    using ELock = frontrooms::migration::controls::Lock;
                    FStringView Lock = TEXTVIEW("MOVE");
                    switch (Check.Lock)
                    {
                        case ELock::Sprint: Lock = TEXTVIEW("SPRINT"); break;
                        case ELock::Slow: Lock = TEXTVIEW("SLOW"); break;
                        case ELock::Zoom: Lock = TEXTVIEW("ZOOM"); break;
                        case ELock::Phone: Lock = TEXTVIEW("PHONE"); break;
                        default: break;
                    }
                    const FString Language = FrontRoomsPhoneText::Language();
                    FString Note = FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS {1}'S"), Keyboard::Label(Check.BlockedKey), Language);
                    Note.ReplaceInline(TEXT("{1}"), *FrontRoomsPhoneText::Translate(Lock, Language));
                    ShowFlash(MoveTemp(Note));
                    return;
                }
                if (Check.Result == EResult::Fixed)
                {
                    ShowFlash(FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS FIXED"), Keyboard::Label(Candidate), FrontRoomsPhoneText::Language()));
                    return;
                }

                const auto Result = Keyboard::Change(Owner, Action, Candidate, bSwap);
                if (Result != EResult::Applied && Result != EResult::Unchanged)
                {
                    FlashMessage(Result == EResult::Busy ? TEXTVIEW("RELEASE THE KEYS") : TEXTVIEW("THAT KEY IS FIXED"));
                    return;
                }
                if (!IsMovementSelected() || ++MovementStep == UE_ARRAY_COUNT(MovementOrder))
                {
                    StopUseCapture();
                    return;
                }
                Capture = Art::ECapture::Listening;
                AskedKey = EKeys::Invalid;
                ListeningAt = FPlatformTime::Seconds();
                FlashNote.Reset();
                Refresh();
            }

            void ConfirmSwap()
            {
                if (const auto Action = SelectedKeyboardAction())
                {
                    if (auto* Owner = Player.Get(); Owner && Capture == Art::ECapture::Asking)
                        ApplyKeyboardCandidate(*Owner, *Action, AskedKey, true);
                    return;
                }
                ApplyPadSwap();
            }

            void ShowKeyboardReset(Keyboard::EResult Result)
            {
                if (Result == Keyboard::EResult::Applied)
                {
                    FlashNote.Reset();
                    Refresh();
                }
                else if (Result != Keyboard::EResult::Unchanged)
                    FlashMessage(Result == Keyboard::EResult::Busy ? TEXTVIEW("RELEASE THE KEYS") : TEXTVIEW("THAT KEY IS FIXED"));
            }

            void ResetDeviceDefaults()
            {
                auto* Owner = Player.Get();
                if (!Owner || !Defaults().bEnabled) return;
                const double Now = FPlatformTime::Seconds();
                if (Now >= DefaultsUntil)
                {
                    DefaultsUntil = Now + 3.;
                    return;
                }
                DefaultsUntil = 0.;
                if (IsDesktopKeyboardBoard())
                {
                    ShowKeyboardReset(Keyboard::ResetAll(*Owner));
                    return;
                }
                if (PadBinding::ResetAll(*Owner))
                {
                    FlashNote.Reset();
                    Refresh();
                }
                else FlashMessage(TEXTVIEW("RELEASE THE BUTTONS"));
            }

            void ApplyPadCandidate(APlayerController& Owner, FKey Candidate)
            {
                const auto Action = SelectedPadAction();
                const auto Assessment = PadBinding::Assess(Owner, Action, Candidate);
                const FString Language = FrontRoomsPhoneText::Language();
                switch (Assessment.Decision)
                {
                    case PadBinding::EDecision::Unchanged:
                        StopUseCapture();
                        return;
                    case PadBinding::EDecision::Taken:
                        AskedPadOwner = Assessment.Owner;
                        AskedKey = Candidate;
                        Capture = Art::ECapture::Asking;
                        ListeningAt = FPlatformTime::Seconds();
                        FlashNote.Reset();
                        Refresh();
                        return;
                    case PadBinding::EDecision::Available:
                        if (PadBinding::Change(Owner, Action, Candidate)) StopUseCapture();
                        else FlashMessage(TEXTVIEW("RELEASE THE BUTTONS"));
                        return;
                    case PadBinding::EDecision::SprintLocked:
                    case PadBinding::EDecision::PhoneLocked:
                    {
                        const bool bSprint = Assessment.Decision == PadBinding::EDecision::SprintLocked;
                        const FKey LockedKey = bSprint && Assessment.Owner != Action ? CurrentKey(Owner) : Candidate;
                        FString Note = FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS {1}'S"), PadBinding::Label(LockedKey, PadFamily()), Language);
                        Note.ReplaceInline(TEXT("{1}"), *FrontRoomsPhoneText::Translate(bSprint ? TEXTVIEW("SPRINT") : TEXTVIEW("PHONE"), Language));
                        ShowFlash(MoveTemp(Note));
                        return;
                    }
                    default: Flash(Candidate); return;
                }
            }

            void ApplyPadSwap()
            {
                auto* Owner = Player.Get();
                if (Capture != Art::ECapture::Asking || !Owner) return;
                if (IsDesktopPadBoard())
                {
                    if (PadBinding::Change(*Owner, SelectedPadAction(), AskedKey, true)) StopUseCapture();
                    else FlashMessage(TEXTVIEW("RELEASE THE BUTTONS"));
                    return;
                }
                if (PadBinding::SetSwapped(*Owner, CurrentKey(*Owner) == DefaultKey()))
                    StopUseCapture();
                else
                {
                    const FKey Candidate = AskedKey;
                    StopUseCapture();
                    Flash(Candidate);
                }
            }

            void Flash(FKey Key)
            {
                ShowFlash(FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS FIXED"),
                    Key.IsGamepadKey() ? PadBinding::Label(Key, PadFamily()) : Key.GetDisplayName().ToString().ToUpper(),
                    FrontRoomsPhoneText::Language()));
            }

            void FlashMessage(FStringView Key)
            {
                ShowFlash(FrontRoomsPhoneText::Translate(Key, FrontRoomsPhoneText::Language()));
            }

            void ShowFlash(FString Message)
            {
                FlashNote = MoveTemp(Message);
                FlashUntil = FPlatformTime::Seconds() + 1.4;
                Refresh();
                StartTimer();
            }

            void Unfold()
            {
                if (!Player.IsValid()) return;
                if (auto Row = Peer.Pin()) Row->Fold();
                BeforeOpen.ExecuteIfBound();
                if (!Graphic)
                {
                    const bool bPad = Deck == Board::Deck::Controller;
                    Graphic = SNew(Art::SFrontRoomsControlsBoard)
                        .Tag(bPad ? TEXT("FrontRooms.Pause.Controls.ControllerBoard") : TEXT("FrontRooms.Pause.Controls.KeyboardBoard"));
                    const TSharedRef<SWidget> Map = HandheldPoints.IsSet()
                        ? StaticCastSharedRef<SWidget>(SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                            .StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center).VAlign(VAlign_Top)
                            [Graphic.ToSharedRef()])
                        : StaticCastSharedRef<SWidget>(SNew(SBox)
                            .WidthOverride_Lambda([this] { return FOptionalSize(DesktopMapArea.X); })
                            .HAlign(HAlign_Center).VAlign(VAlign_Top)[Graphic.ToSharedRef()]);
                    Clip->SetContent(SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(FullHeight); })
                        .HAlign(HandheldPoints.IsSet() ? HAlign_Fill : HAlign_Left).Padding(FMargin(0.f, MapPadding))[Map]);
                }

                bOpen = true;
                bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
                FromHeight = Height;
                ChangedAt = RevealAt = FPlatformTime::Seconds();
                Clip->SetVisibility(EVisibility::SelfHitTestInvisible);
                Refresh();
                Apply(ChangedAt);
                StartTimer();
            }

            void Select(Board::Row Row)
            {
                if (Selected && Selected.GetValue() == Row) return;
                Selected = Row;
                Refresh();
            }

            void Refresh()
            {
                const auto* Owner = Player.Get();
                if (!Owner) return;
                auto View = Art::FView{};
                View.Deck = Deck;
                RefreshKeycaps();
                View.Pad = Device;
                // The board describes the current campaign bindings; macOS only changes the printed keycaps.
                View.Keyboard = PLATFORM_MAC ? Board::Keyboard::Apple : Board::Keyboard::PC;
                View.Language = FrontRoomsPhoneText::Language();
                View.bOnlyBoundCallouts = true;
                View.bShowNotes = true;
                View.bTapToBreak = TapToBreak.Get();
                View.bBodyDoors = bBodyDoors;
                View.Selected = Selected;
                View.Capture = Capture;
                View.CaptureStep = MovementStep;
                if (Capture == Art::ECapture::Asking)
                {
                    View.AskedControl = Wide(Path(AskedKey));
                    const auto OwnerName = IsDesktopKeyboardBoard() ? KeyboardActionName(AskedKeyboardOwner)
                        : IsDesktopPadBoard() ? PadActionName(AskedPadOwner)
                        : SelectedPadAction() == PadBinding::EAction::Use ? TEXTVIEW("BACK") : TEXTVIEW("USE");
                    View.AskedAction = FrontRoomsPhoneText::Translate(OwnerName, View.Language);
                }
                View.FlashNote = FlashNote;
                const bool bDesktop = !HandheldPoints.IsSet();
                View.MapScale = Board::DesktopScale;
                if (bDesktop)
                {
                    DesktopMapArea = FrontRoomsDesktopSettingsFrame::ControlBoardArea(Owner);
                    const float UnitsTall = Deck == Board::Deck::Controller ? 510.f : 460.f;
                    const float Available = float(DesktopMapArea.Y) - HeaderHeight - 2.f * MapPadding;
                    View.MapScale = FMath::Clamp(Available / UnitsTall, MinMapScale, Board::DesktopScale);
                }

                const auto Data = Read(*Owner, Deck, bDesktop);
                Graphic->SetBoard(View, Data.Input());
                const double MapWidth = Graphic->ComputeDesiredSize(1.f).X;
                if (bDesktop && MapWidth > DesktopMapArea.X && View.MapScale > MinMapScale)
                {
                    View.MapScale = FMath::Max(MinMapScale, View.MapScale * float(DesktopMapArea.X / MapWidth));
                    Graphic->SetBoard(View, Data.Input());
                }
                RefreshHeight();
            }

            void RefreshHeight()
            {
                const FVector2D Desired = Graphic->ComputeDesiredSize(1.f);
                const float Fit = HandheldPoints.IsSet()
                    ? FMath::Min(1.f, PanelWidth / FMath::Max(1.f, float(Desired.X))) : 1.f;
                FullHeight = FMath::CeilToFloat(float(Desired.Y) * Fit + 2.f * MapPadding);
            }

            void StartTimer()
            {
                if (bTimerActive) return;
                bTimerActive = true;
                RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SBoardRow::TickFold));
            }

            EActiveTimerReturnType TickFold(double, float)
            {
                if (!bHeldForDeparture && Apply(FPlatformTime::Seconds())) return EActiveTimerReturnType::Continue;
                bTimerActive = false;
                return EActiveTimerReturnType::Stop;
            }

            bool Apply(double Now)
            {
                const float Age = float(Now - ChangedAt);
                if (bOpen)
                {
                    if (IsCapturing() && bMonitorPadConnection && !IsPadConnected() && !FSlateApplication::Get().IsGamepadAttached())
                    {
                        StopUseCapture();
                        FlashMessage(TEXTVIEW("CONNECT A CONTROLLER"));
                    }
                    const float Duration = FMath::Min(.52f, .26f + FullHeight / 1500.f);
                    const float Left = bReduced ? 0.f : 1.f - FMath::Clamp(Age / Duration, 0.f, 1.f);
                    const float Square = Left * Left;
                    Height = FMath::Lerp(FromHeight, FullHeight, 1.f - Square * Square);
                    if (!FlashNote.IsEmpty() && Now >= FlashUntil)
                    {
                        FlashNote.Reset();
                        Refresh();
                    }
                    Graphic->SetMotion({Age, float(Now - ListeningAt), 1.f, bReduced});
                }
                else
                {
                    const float T = FMath::Clamp((Age - .12f) / .22f, 0.f, 1.f);
                    const float Half = T < .5f ? T : 1.f - T;
                    const float Ease = 4.f * Half * Half * Half;
                    Height = bReduced ? 0.f : FromHeight * (T < .5f ? 1.f - Ease : Ease);
                    const float Left = 1.f - FMath::Clamp(Age / .12f, 0.f, 1.f);
                    Graphic->SetMotion({float(Now - RevealAt), 0.f, bReduced ? 0.f : Left * Left * Left, bReduced});
                    if (Height <= 0.f) Clip->SetVisibility(EVisibility::Collapsed);
                }
                const float CapsOpacity = 1.f - FMath::Clamp(2.5f * FoldAmount(), 0.f, 1.f);
                Caps->SetRenderOpacity(CapsOpacity);
                if (!HandheldPoints.IsSet())
                {
                    Caps->SetVisibility(CapsOpacity <= 0.f ? EVisibility::Hidden : EVisibility::HitTestInvisible);
                    Divider->SetRenderTransform(FSlateRenderTransform(FVector2f(0.f, Height)));
                }
                Clip->SetHeightOverride(Height);
                return bOpen ? Age < (bReduced ? .12f : .62f) || IsCapturing() || !FlashNote.IsEmpty() : Height > 0.f;
            }
        };
        class SHandheldKeyboardCapture final : public SCompoundWidget
        {
        public:
            SLATE_BEGIN_ARGS(SHandheldKeyboardCapture) {}
                SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
                SLATE_ATTRIBUTE(float, PointScale)
                SLATE_ARGUMENT(FName, BindTag)
                SLATE_ARGUMENT(TOptional<Movement::EDirection>, Direction)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Player = Args._Player;
                PointScale = Args._PointScale;
                Direction = Args._Direction;
                const FName ValueTag(*(Args._BindTag.ToString() + TEXT(".Value")));
                static const FSlateRoundedBoxBrush Line(FLinearColor::Transparent, 0.f, Paper.CopyWithNewOpacity(.5f), 1.f);
                ChildSlot
                [
                    SNew(SButton).Tag(Args._BindTag)
                        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder")))
                        .ContentPadding(0.f).TouchMethod(EButtonTouchMethod::PreciseTap)
                        .OnClicked_Lambda([this]
                        {
                            const auto* Owner = Player.Get();
                            if (!Owner || !Current(*Owner).IsValid()) return FReply::Handled();
                            bListening = true;
                            Feedback = FString();
                            Candidate = EKeys::Invalid;
                            return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::SetDirectly);
                        })
                        [
                            SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(30.f * PointScale.Get(1.f)); })
                            [
                                SNew(SBorder).BorderImage(&Line)
                                    .Padding_Lambda([this] { return FMargin(12.f * PointScale.Get(1.f), 0.f); })
                                    .VAlign(VAlign_Center).HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock).Tag(ValueTag)
                                        .Text_Lambda([this] { return Label(); })
                                        .Font_Lambda([this]
                                        {
                                            auto Font = HeaderMono();
                                            Font.Size = 12.75f * PointScale.Get(1.f);
                                            return Font;
                                        })
                                        .ColorAndOpacity_Lambda([this]
                                        {
                                            return bListening ? Accent : Paper;
                                        })
                                ]
                            ]
                        ]
                ];
            }

            bool HasCapture() const { return bListening && Player.IsValid(); }
            bool SupportsKeyboardFocus() const override { return true; }

            FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
            {
                if (!HasCapture()) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
                const FKey Key = Event.GetKey();
                const auto Family = FrontRoomsTitleDevice(Player.Get(), EFrontRoomsTitleInput::Gamepad);
                const FKey MenuBack = Family == EDevice::Nintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
                if (Key == EKeys::Escape || Key == EKeys::Android_Back || Key == MenuBack)
                {
                    if (!Event.IsRepeat())
                    {
                        CanceledKey = Key;
                        Stop();
                    }
                }
                else if (bSwap)
                {
                    const FKey Confirm = Family == EDevice::Nintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
                    if (!Event.IsRepeat() && (Key == EKeys::Enter || Key == Confirm)) ConfirmKey = Key;
                }
                else if (!Event.IsRepeat() && !Candidate.IsValid() && !Key.IsGamepadKey() &&
                    !Event.IsAltDown() && !Event.IsControlDown() && !Event.IsShiftDown() && !Event.IsCommandDown())
                {
                    Candidate = Key;
                }
                return FReply::Handled();
            }

            FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override
            {
                const FKey Key = Event.GetKey();
                if (CanceledKey == Key)
                {
                    CanceledKey = EKeys::Invalid;
                    return FReply::Handled();
                }
                if (!HasCapture()) return SCompoundWidget::OnKeyUp(Geometry, Event);
                if (Direction)
                {
                    if ((bSwap && ConfirmKey == Key) || (!bSwap && Key == Candidate)) CommitMovement();
                    return FReply::Handled();
                }
                if (Key == Candidate)
                {
                    auto* Owner = Player.Get();
                    const auto Result = Owner ? UseBinding::Change(*Owner, Key) : UseBinding::EResult::Unavailable;
                    if (Result == UseBinding::EResult::Applied || Result == UseBinding::EResult::Unchanged)
                    {
                        Stop();
                    }
                    else
                    {
                        Candidate = EKeys::Invalid;
                        Feedback = Result == UseBinding::EResult::Taken ? TEXT("THAT KEY IS TAKEN")
                            : Result == UseBinding::EResult::Busy ? TEXT("RELEASE THE KEYS") : TEXT("THAT KEY IS FIXED");
                    }
                }
                return FReply::Handled();
            }

            void OnFocusLost(const FFocusEvent& Event) override
            {
                SCompoundWidget::OnFocusLost(Event);
                Stop();
                CanceledKey = EKeys::Invalid;
            }

        private:
            FKey Current(const APlayerController& Owner) const
            {
                return Direction ? Movement::Current(Owner, Direction.GetValue()) : UseBinding::Current(Owner);
            }

            void CommitMovement()
            {
                auto* Owner = Player.Get();
                if (!Owner || !Direction) { Stop(); return; }
                const auto Result = Movement::Change(*Owner, Direction.GetValue(), Candidate, bSwap);
                if (Result == Movement::EResult::Applied || Result == Movement::EResult::Unchanged)
                {
                    Stop();
                    return;
                }
                if (Result == Movement::EResult::Taken)
                {
                    const auto Taken = Movement::Assess(*Owner, Direction.GetValue(), Candidate).Owner;
                    const auto Language = FrontRoomsPhoneText::Language();
                    const auto Action = FrontRoomsPhoneText::Translate(MovementActionName(Taken), Language);
                    Feedback = FrontRoomsPhoneText::Format(TEXTVIEW("SWAP WITH {0}?"), Action, Language);
                    bSwap = true;
                    ConfirmKey = EKeys::Invalid;
                    return;
                }
                Candidate = ConfirmKey = EKeys::Invalid;
                bSwap = false;
                Feedback = Result == Movement::EResult::Busy ? TEXT("RELEASE THE KEYS") : TEXT("THAT KEY IS FIXED");
            }

            FText Label() const
            {
                if (bSwap) return FText::FromString(Feedback);
                if (bListening)
                    return FText::FromString(FrontRoomsPhoneText::Translate(
                        Feedback.IsEmpty() ? TEXT("PRESS A KEY") : *Feedback, FrontRoomsPhoneText::Language()));
                if (const auto* Owner = Player.Get()) return Current(*Owner).GetDisplayName(false);
                return FText::GetEmpty();
            }

            void Stop()
            {
                bListening = bSwap = false;
                Candidate = ConfirmKey = EKeys::Invalid;
                Feedback.Reset();
            }

            TWeakObjectPtr<APlayerController> Player;
            TAttribute<float> PointScale;
            TOptional<Movement::EDirection> Direction;
            FKey Candidate, ConfirmKey, CanceledKey;
            FString Feedback;
            bool bListening = false, bSwap = false;
        };
    }

    EPrompt Prompt(const SWidget& Row)
    {
        return Row.GetTag() == TEXT("FrontRooms.Pause.Row.Page") ? static_cast<const SBoardRow&>(Row).Prompt() : EPrompt::Closed;
    }

    bool IsControllerBoard(const SWidget& Row)
    {
        return Row.GetTag() == TEXT("FrontRooms.Pause.Row.Page") && static_cast<const SBoardRow&>(Row).IsControllerBoard();
    }

    FDefaultsState Defaults(const SWidget& Row)
    {
        return Row.GetTag() == TEXT("FrontRooms.Pause.Row.Page") ? static_cast<const SBoardRow&>(Row).Defaults() : FDefaultsState{};
    }

    void PressDefaults(SWidget& Row)
    {
        if (Row.GetTag() == TEXT("FrontRooms.Pause.Row.Page")) static_cast<SBoardRow&>(Row).PressDefaults();
    }

    FString UseLabel(const APlayerController* Player)
    {
        const auto Device = IsPadActive(Player) ? FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad) : EDevice::KeyboardMouse;
        return FrontRoomsTitleControlsLegend::GetUseKey(Device, Player);
    }

    FString PhoneLabel(const APlayerController* Player)
    {
        return IsPadActive(Player) ? Wide(Board::PadName(PadFor(Player), Board::PadFace::RightShoulder)) : FString(TEXT("TAB"));
    }

    float TargetHeight(const SWidget& Row)
    {
        return static_cast<const SBoardRow&>(Row).TargetHeight();
    }

    void HoldForDeparture(SWidget& Row)
    {
        static_cast<SBoardRow&>(Row).HoldForDeparture();
    }

    void SetDividerTick(SWidget& Row, float Tick, float CardOpacity)
    {
        static_cast<SBoardRow&>(Row).SetDividerTick(Tick, CardOpacity);
    }

    FHandheldExternal MakeHandheld(APlayerController& Player, TAttribute<float> PointScale,
        TAttribute<bool> TapToBreak, bool bBodyDoors, FSimpleDelegate BeforeOpen)
    {
        const auto* Campaign = Cast<AFrontRoomsCampaignController>(&Player);
        const bool bExternal = Campaign && !Campaign->UsesHandsetTouchLayout();
        const auto* Local = Player.GetLocalPlayer();
        const auto* Devices = UInputDeviceSubsystem::Get();
        const auto MostRecent = Local && Devices ? Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType
            : EHardwareDevicePrimaryType::Unspecified;
        const bool bPadActive = bExternal && MostRecent == EHardwareDevicePrimaryType::Gamepad;
        const bool bKeyboardActive = bExternal && MostRecent == EHardwareDevicePrimaryType::KeyboardAndMouse;
#if PLATFORM_IOS
        const bool bKeyboardAttached = !FPlatformApplicationMisc::RequiresVirtualKeyboard();
#else
        bool bKeyboardAttached = PLATFORM_DESKTOP || bKeyboardActive;
        if (Devices && !bKeyboardAttached)
        {
            TArray<FInputDeviceId> Connected;
            IPlatformInputDeviceMapper::Get().GetAllConnectedInputDevices(Connected);
            bKeyboardAttached = Connected.ContainsByPredicate([Devices](FInputDeviceId Device)
            {
                return Devices->GetInputDeviceHardwareIdentifier(Device).PrimaryDeviceType == EHardwareDevicePrimaryType::KeyboardAndMouse;
            });
        }
#endif

        FHandheldExternal Out;
        TArray<TWeakPtr<SHandheldKeyboardCapture>, TInlineAllocator<5>> KeyboardCaptures;
        TSharedPtr<SBoardRow> PadRow;
        Out.First = bPadActive ? EExternalDevice::Controller : bKeyboardActive ? EExternalDevice::Keyboard : EExternalDevice::None;
        const auto Label = [](FStringView In) { return FrontRoomsPhoneText::Translate(In, FrontRoomsPhoneText::Language()); };
        if (bKeyboardAttached)
        {
            Out.KeyboardHeading = FText::FromString(Label(TEXTVIEW("KEYBOARD")) + TEXT(" · ")
                + Label(bKeyboardActive ? TEXTVIEW("ACTIVE") : TEXTVIEW("CONNECTED")));
            const auto Snapshot = Read(Player, Board::Deck::KeyboardMouse);
            const auto Input = Snapshot.Input();
            const auto Keys = PLATFORM_MAC ? Board::Keyboard::Apple : Board::Keyboard::PC;
            struct FKeyboardRow
            {
                Board::Action Action;
                const TCHAR* Label;
                TOptional<Movement::EDirection> Direction;
                FName Tag;
            };
            using EDirection = Movement::EDirection;
            const FKeyboardRow Order[] = {
                {Board::Action::Forward, TEXT("MOVE FORWARD"), EDirection::Forward, TEXT("FrontRooms.Pause.Handheld.Bind.Forward")},
                {Board::Action::Back, TEXT("MOVE BACK"), EDirection::Back, TEXT("FrontRooms.Pause.Handheld.Bind.Back")},
                {Board::Action::Left, TEXT("MOVE LEFT"), EDirection::Left, TEXT("FrontRooms.Pause.Handheld.Bind.Left")},
                {Board::Action::Right, TEXT("MOVE RIGHT"), EDirection::Right, TEXT("FrontRooms.Pause.Handheld.Bind.Right")},
                {Board::Action::Sprint, TEXT("SPRINT"), {}, NAME_None},
                {Board::Action::Slow, TEXT("SLOW"), {}, NAME_None},
                {Board::Action::Use, TEXT("USE"), {}, TEXT("FrontRooms.Pause.Handheld.Bind.Use")},
                {Board::Action::Restart, TEXT("END RUN"), {}, NAME_None},
                {Board::Action::Zoom, TEXT("ZOOM"), {}, NAME_None}
            };
            const bool bMovementEditable = Movement::CanEdit(Player);
            const bool bUseEditable = UseBinding::Current(Player).IsValid();
            for (const auto& Step : Order)
            {
                if (!Step.Tag.IsNone() && (Step.Direction ? bMovementEditable : bUseEditable))
                {
                    const auto Capture = SNew(SHandheldKeyboardCapture).Player(&Player).PointScale(PointScale)
                        .Direction(Step.Direction).BindTag(Step.Tag);
                    KeyboardCaptures.Add(Capture);
                    Out.Keys.Add({FText::FromString(Label(Step.Label)), FText(), Capture});
                    continue;
                }
                const auto* Bound = Snapshot.Bindings.FindByPredicate([Action = Step.Action](const auto& Binding)
                {
                    return Binding.action == Action;
                });
                if (!Bound) continue;
                for (const auto& Keycap : Board::Parts(Board::Deck::KeyboardMouse))
                {
                    if (!Board::SameControl(Keycap.control, Bound->effective) &&
                        !Board::SameControl(Keycap.alternate, Bound->effective)) continue;
                    const auto Key = Board::KeyLegend(Keycap, Board::Pad::Xbox, Keys, Input);
                    if (!Key.text.empty())
                        Out.Keys.Add({FText::FromString(Label(Step.Label)), FText::FromString(Wide(Key.text)), nullptr});
                    break;
                }
            }
        }

        const auto Platform = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetPlatformApplication() : nullptr;
        if (bPadActive || IsPadConnected() || (Platform && Platform->IsGamepadAttached()))
        {
            const auto Family = PadFor(&Player);
            const auto FamilyName = Family == Board::Pad::Nintendo ? TEXTVIEW("NINTENDO")
                : Family == Board::Pad::PlayStation ? TEXTVIEW("PLAYSTATION") : TEXTVIEW("XBOX");
            Out.ControllerHeading = FText::FromString(Label(FamilyName) + TEXT(" · ")
                + Label(bPadActive ? TEXTVIEW("ACTIVE") : TEXTVIEW("CONNECTED")));
            PadRow = SNew(SBoardRow).Player(&Player).Deck(Board::Deck::Controller)
                .TapToBreak(TapToBreak).BodyDoors(bBodyDoors).HandheldPoints(PointScale).BeforeOpen(BeforeOpen);
            Out.Controller = SNew(SBox).Tag(TEXT("FrontRooms.Pause.HandheldMeasuredRow"))[PadRow.ToSharedRef()];
            Out.CloseController = [Weak = TWeakPtr<SBoardRow>(PadRow)]
            {
                const auto Row = Weak.Pin();
                return Row && Row->Fold();
            };
        }
        Out.Capturing = [Keys = MoveTemp(KeyboardCaptures), WeakPad = TWeakPtr<SBoardRow>(PadRow)]
        {
            const auto Controller = WeakPad.Pin();
            if (Controller && Controller->HasCapture()) return true;
            return Keys.ContainsByPredicate([](const TWeakPtr<SHandheldKeyboardCapture>& Key)
            {
                const auto Row = Key.Pin();
                return Row && Row->HasCapture();
            });
        };
        return Out;
    }

    FPages Make(APlayerController& Player, TAttribute<bool> TapToBreak, bool bBodyDoors, FSimpleDelegate BeforeOpen)
    {
        auto Keyboard = SNew(SBoardRow).Player(&Player).Deck(Board::Deck::KeyboardMouse).TapToBreak(TapToBreak).BodyDoors(bBodyDoors).BeforeOpen(BeforeOpen);
        auto Controller = SNew(SBoardRow).Player(&Player).Deck(Board::Deck::Controller).TapToBreak(TapToBreak).BodyDoors(bBodyDoors).BeforeOpen(BeforeOpen);
        Keyboard->Other(Controller);
        Controller->Other(Keyboard);
        const bool bPadFirst = IsPadActive(&Player);

        FPages Out;
        Out.Rows.Add(bPadFirst ? Controller : Keyboard);
        Out.Rows.Add(bPadFirst ? Keyboard : Controller);
        Out.HasOpenBoard = [Keys = TWeakPtr<SBoardRow>(Keyboard), Pad = TWeakPtr<SBoardRow>(Controller)](bool bFold)
        {
            for (const auto& Weak : {Keys, Pad})
                if (auto Row = Weak.Pin(); Row && Row->IsOpen())
                    return !bFold || Row->Fold();
            return false;
        };
        return Out;
    }
}
