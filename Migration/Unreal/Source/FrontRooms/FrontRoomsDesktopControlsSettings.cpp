#include "FrontRoomsDesktopControlsSettings.h"

#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsControlsSlate.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopUseBinding.h"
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
        namespace PadBinding = FrontRoomsDesktopPadBinding;
        using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;

        Board::Text Path(const FKey& Key)
        {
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
                {EKeys::MouseX, "<Mouse>/delta"},
                {EKeys::Gamepad_FaceButton_Bottom, "<Gamepad>/buttonSouth"},
                {EKeys::Gamepad_FaceButton_Right, "<Gamepad>/buttonEast"},
                {EKeys::Gamepad_LeftShoulder, "<Gamepad>/leftShoulder"},
                {EKeys::Gamepad_RightShoulder, "<Gamepad>/rightShoulder"},
                {EKeys::Gamepad_RightTrigger, "<Gamepad>/rightTrigger"},
                {EKeys::Gamepad_Special_Left, "<Gamepad>/select"}, {EKeys::Gamepad_LeftX, "<Gamepad>/leftStick"},
            };

            for (const auto& Entry : Keys)
                if (Key == Entry.Key) return Entry.Path;
            return {};
        }

        struct FSnapshot
        {
            TArray<Board::Binding, TInlineAllocator<13>> Bindings;
            TArray<Board::Text, TInlineAllocator<12>> Fixed;

            Board::InputView Input() const
            {
                return {{Bindings.GetData(), size_t(Bindings.Num())}, {Fixed.GetData(), size_t(Fixed.Num())}, {}};
            }

            void Bind(Board::Action Action, FKey Key, FKey Default = EKeys::Invalid)
            {
                const auto Control = Path(Key);
                if (!Control.empty()) Bindings.Add({Action, Control, Path(Default)});
            }

            void Use(FKey Key)
            {
                const auto Control = Path(Key);
                if (!Control.empty()) Fixed.AddUnique(Control);
            }
        };

        FKey Axis(const UPlayerInput* Input, FName Name, bool bPositive)
        {
            if (!Input) return {};
            for (const auto& Axis : Input->GetKeysForAxis(Name))
                if (Axis.Scale != 0.f && (Axis.Scale > 0.f) == bPositive && Path(Axis.Key).starts_with("<Keyboard>/"))
                    return Axis.Key;
            return {};
        }

        FKey Action(const UPlayerInput* Input, FName Name)
        {
            if (!Input) return {};
            for (const auto& Mapped : Input->GetKeysForAction(Name))
                if (!Mapped.bShift && !Mapped.bCtrl && !Mapped.bAlt && !Mapped.bCmd && !Mapped.Key.IsGamepadKey() && !Path(Mapped.Key).empty())
                    return Mapped.Key;
            return {};
        }

        FSnapshot Read(const APlayerController& Player, Board::Deck Deck)
        {
            FSnapshot Out;
            if (Deck == Board::Deck::Controller)
            {
                // DispatchPreviewUse / CancelReceptionWithBack / PressLandingFullView on the campaign pawn.
                Out.Bind(Board::Action::PadUse, PadBinding::Key(&Player, PadBinding::EAction::Use), PadBinding::Default(PadBinding::EAction::Use));
                Out.Bind(Board::Action::PadBack, PadBinding::Key(&Player, PadBinding::EAction::Back), PadBinding::Default(PadBinding::EAction::Back));
                Out.Bind(Board::Action::PadZoom, EKeys::Gamepad_RightTrigger);
                // AFrontRoomsSliceCharacter authored movement and sprint, plus the procedural phone.
                Out.Bind(Board::Action::PadSprint, EKeys::Gamepad_LeftShoulder);
                Out.Use(EKeys::Gamepad_LeftX);
                Out.Use(EKeys::Gamepad_RightShoulder);
                Out.Use(EKeys::Gamepad_Special_Left);
                return Out;
            }
            const UPlayerInput* Input = Player.PlayerInput;
            Out.Bind(Board::Action::Forward, Axis(Input, TEXT("MoveForward"), true));
            Out.Bind(Board::Action::Back, Axis(Input, TEXT("MoveForward"), false));
            Out.Bind(Board::Action::Left, Axis(Input, TEXT("MoveRight"), false));
            Out.Bind(Board::Action::Right, Axis(Input, TEXT("MoveRight"), true));
            Out.Bind(Board::Action::Use, Action(Input, TEXT("Interact")), UseBinding::ProjectDefault());
            // Authored movement reads modifiers directly, independent of the generic legacy Sprint action.
            Out.Bind(Board::Action::Sprint, EKeys::LeftControl);
            Out.Use(EKeys::RightControl);
            Out.Bind(Board::Action::Slow, EKeys::LeftShift);
            Out.Use(EKeys::RightShift);
            Out.Bind(Board::Action::Restart, EKeys::R);
            // The procedural pawn toggles the landing full view on either mouse button.
            Out.Bind(Board::Action::Zoom, EKeys::RightMouseButton);
            Out.Use(EKeys::LeftMouseButton);
            Out.Use(EKeys::MouseX);
            Out.Use(EKeys::Escape);
            Out.Use(EKeys::SpaceBar);
            Out.Use(EKeys::Enter);
            Out.Use(EKeys::Tab);
            return Out;
        }

        class SBoardRow final : public SCompoundWidget
        {
        public:
            SLATE_BEGIN_ARGS(SBoardRow) {}
                SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
                SLATE_ARGUMENT(Board::Deck, Deck)
                SLATE_ARGUMENT(bool, TapToBreak)
                SLATE_ARGUMENT(bool, BodyDoors)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Player = Args._Player;
                Deck = Args._Deck;
                bTapToBreak = Args._TapToBreak;
                bBodyDoors = Args._BodyDoors;
                const bool bPad = Deck == Board::Deck::Controller;
                ChildSlot
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SAssignNew(Header, SButton)
                        .Tag(bPad ? TEXT("FrontRooms.Pause.Controls.ControllerRow") : TEXT("FrontRooms.Pause.Controls.KeyboardRow"))
                        .OnClicked_Lambda([this]
                        {
                            if (!Fold()) Unfold();
                            return FReply::Handled();
                        })
                        [
                            SNew(STextBlock)
                            .Text_Lambda([bPad]
                            {
                                return FText::FromString(FrontRoomsPhoneText::Translate(bPad ? TEXTVIEW("CONTROLLER") :
                                    TEXTVIEW("KEYBOARD & MOUSE"), FrontRoomsPhoneText::Language()));
                            })
                            .Font_Lambda([]
                            {
                                auto Font = FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), 22.f);
                                Font.Size *= .75f;
                                return Font;
                            })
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
                        SNew(SHorizontalBox)
                        .Visibility_Lambda([this] { return CanChangeUse() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
                        [
                            SNew(SButton).Tag(TEXT("FrontRooms.Pause.Controls.ChangeUse"))
                            .Text_Lambda([this] { return Text(Capture == Art::ECapture::Asking ? TEXTVIEW("SWAP") : TEXTVIEW("CHANGE")); })
                            .IsEnabled_Lambda([this] { return Capture != Art::ECapture::Listening; })
                            .IsFocusable(!bPad)
                            .OnClicked_Lambda([this]
                            {
                                if (Capture == Art::ECapture::Asking) ApplyPadSwap();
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
                                const auto* Owner = Player.Get();
                                if (IsCapturing()) return Deck == Board::Deck::Controller;
                                return Owner && DefaultKey().IsValid() && CurrentKey(*Owner) != DefaultKey();
                            })
                            .IsFocusable(!bPad)
                            .OnClicked_Lambda([this]
                            {
                                if (IsCapturing()) StopUseCapture();
                                else ApplyUse(DefaultKey());
                                return FReply::Handled();
                            })
                        ]
                    ]
                ];
            }

            void Other(TWeakPtr<SBoardRow> Row) { Peer = MoveTemp(Row); }
            bool IsOpen() const { return bOpen; }
            bool SupportsKeyboardFocus() const override { return true; }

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
                    if (Capture == Art::ECapture::Asking) ApplyPadSwap();
                    else ApplyUse(Key);
                }
                return FReply::Handled();
            }

            bool Fold()
            {
                if (!bOpen) return false;
                StopUseCapture();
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
                const float Width = float(Geometry.GetLocalSize().X);
                if (!bOpen || Width <= 1.f || FMath::IsNearlyEqual(PanelWidth, Width, 1.f)) return;
                PanelWidth = Width;
                RefreshHeight();
                Apply(FPlatformTime::Seconds());
            }

            FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
            {
                const FKey Key = Event.GetKey();
                if (ConsumedKeys.Contains(Key)) return FReply::Handled();
                const bool bPad = Deck == Board::Deck::Controller;
                const bool bNintendo = FrontRoomsTitleDevice(Player.Get(), EFrontRoomsTitleInput::Gamepad) == EDevice::Nintendo;
                const FKey Confirm = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
                const FKey Cancel = bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
                if (!bOpen || !Graphic)
                {
                    if (!bPad || Key != Confirm || !Header->HasUserFocus(Event.GetUserIndex()))
                        return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
                    if (!Event.IsRepeat())
                    {
                        ConsumedKeys.Add(Key);
                        Unfold();
                    }
                    return FReply::Handled();
                }
                if (IsCapturing())
                {
                    const bool bReady = ConsumedKeys.IsEmpty() && !Event.IsRepeat();
                    ConsumedKeys.Add(Key);
                    const bool bCancel = Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right ||
                        (Capture == Art::ECapture::Asking && Key == Cancel);
                    if (bCancel) StopUseCapture();
                    else if (bReady && Capture == Art::ECapture::Asking)
                    {
                        if (Key == Confirm || Key == EKeys::Enter) PendingKey = Key;
                    }
                    else if (bReady && (bPad ? Key.IsGamepadKey() : !Event.IsAltDown() && !Event.IsControlDown() &&
                        !Event.IsShiftDown() && !Event.IsCommandDown()))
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
                if (Key == EKeys::BackSpace && bPad && CanChangeUse())
                {
                    if (!Event.IsRepeat()) ApplyUse(DefaultKey());
                    return FReply::Handled();
                }
                if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == Confirm || Key == Cancel)
                {
                    if (ResetUse && ResetUse->HasKeyboardFocus())
                        return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
                    const bool bConfirm = Key == EKeys::Enter || (bPad && Key == Confirm);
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
                    Select(Hit.GetValue());
                    return FReply::Handled().SetUserFocus(Header.ToSharedRef(), EFocusCause::Mouse);
                }
                return FReply::Handled();
            }

        private:
            TWeakObjectPtr<APlayerController> Player;
            TWeakPtr<SBoardRow> Peer;
            TSharedPtr<SButton> Header, ResetUse;
            TSharedPtr<SBox> Clip;
            TSharedPtr<Art::SFrontRoomsControlsBoard> Graphic;
            TOptional<Board::Row> Selected;
            TSet<FKey> ConsumedKeys;
            FKey PendingKey, AskedKey;
            FString FlashNote;
            double ListeningAt = 0., FlashUntil = 0.;
            Art::ECapture Capture = Art::ECapture::Idle;
            Board::Deck Deck = Board::Deck::KeyboardMouse;
            Board::Pad Device = Board::Pad::Xbox;
            bool bTapToBreak = false, bBodyDoors = false, bOpen = false, bReduced = false, bTimerActive = false;
            double ChangedAt = 0., RevealAt = 0.;
            float Height = 0.f, FromHeight = 0.f, FullHeight = 0.f, PanelWidth = 936.f;

            static FText Text(FStringView Key)
            {
                return FText::FromString(FrontRoomsPhoneText::Translate(Key, FrontRoomsPhoneText::Language()));
            }

            bool IsCapturing() const { return Capture != Art::ECapture::Idle; }

            PadBinding::EAction SelectedPadAction() const
            {
                const bool bBack = Graphic && Graphic->GetSelectedRow().Get(Board::Row::Use) == Board::Row::Back;
                return bBack ? PadBinding::EAction::Back : PadBinding::EAction::Use;
            }

            FKey CurrentKey(const APlayerController& Owner) const
            {
                return Deck == Board::Deck::Controller ? PadBinding::Key(&Owner, SelectedPadAction()) : UseBinding::Current(Owner);
            }

            FKey DefaultKey() const
            {
                return Deck == Board::Deck::Controller ? PadBinding::Default(SelectedPadAction()) : UseBinding::ProjectDefault();
            }

            bool CanChangeUse() const
            {
                const auto* Owner = Player.Get();
                if (!bOpen || !Graphic || !Owner) return false;
                const auto Selection = Graphic->GetSelectedRow();
                if (!Selection) return false;
                const auto Row = Selection.GetValue();
                if (Deck == Board::Deck::Controller)
                    return (Row == Board::Row::Use || Row == Board::Row::Back) && PadBinding::CanSwap(*Owner);
                return Row == Board::Row::Use && UseBinding::Current(*Owner).IsValid();
            }

            void BeginUseCapture(int32 User, FKey Initiator)
            {
                if (!CanChangeUse() || IsCapturing()) return;
                const auto* Owner = Player.Get();
                if (Owner->IsInputKeyDown(CurrentKey(*Owner)))
                {
                    Flash(CurrentKey(*Owner));
                    return;
                }
                Capture = Art::ECapture::Listening;
                ListeningAt = FPlatformTime::Seconds();
                if (Initiator.IsValid()) ConsumedKeys.Add(Initiator);
                FlashNote.Reset();
                FSlateApplication::Get().SetUserFocus(User, SharedThis(this), EFocusCause::SetDirectly);
                Refresh();
                StartTimer();
            }

            void StopUseCapture()
            {
                if (!IsCapturing()) return;
                Capture = Art::ECapture::Idle;
                PendingKey = AskedKey = EKeys::Invalid;
                FlashNote.Reset();
                if (Graphic && bOpen) Refresh();
            }

            void ApplyUse(FKey Key)
            {
                auto* Owner = Player.Get();
                if (!CanChangeUse() || !Owner) { StopUseCapture(); return; }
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
                const auto Result = UseBinding::Change(*Owner, Key);
                if (Result == UseBinding::EResult::Applied || Result == UseBinding::EResult::Unchanged)
                {
                    FlashNote.Reset();
                    if (IsCapturing()) StopUseCapture();
                    else Refresh();
                }
                else Flash(Key);
            }

            void ApplyPadSwap()
            {
                auto* Owner = Player.Get();
                if (Capture != Art::ECapture::Asking || !Owner) return;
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
                FlashNote = FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS FIXED"), Key.GetDisplayName().ToString().ToUpper(),
                    FrontRoomsPhoneText::Language());
                FlashUntil = FPlatformTime::Seconds() + 1.4;
                Refresh();
                StartTimer();
            }

            void Unfold()
            {
                if (!Player.IsValid()) return;
                if (auto Row = Peer.Pin()) Row->Fold();
                if (!Graphic)
                {
                    const bool bPad = Deck == Board::Deck::Controller;
                    Graphic = SNew(Art::SFrontRoomsControlsBoard)
                        .Tag(bPad ? TEXT("FrontRooms.Pause.Controls.ControllerBoard") : TEXT("FrontRooms.Pause.Controls.KeyboardBoard"));
                    Clip->SetContent(
                        SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(FullHeight); }).Padding(FMargin(0.f, 8.f))
                        [
                            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                            .HAlign(HAlign_Center).VAlign(VAlign_Top)
                            [Graphic.ToSharedRef()]
                        ]);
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
                const auto Pad = FrontRoomsTitleDevice(Owner, EFrontRoomsTitleInput::Gamepad);
                Device = Pad == EDevice::Nintendo ? Board::Pad::Nintendo : Pad == EDevice::PlayStation ? Board::Pad::PlayStation : Board::Pad::Xbox;
                View.Pad = Device;
                // The board describes the current campaign bindings; macOS only changes the printed keycaps.
                View.Keyboard = PLATFORM_MAC ? Board::Keyboard::Apple : Board::Keyboard::PC;
                View.Language = FrontRoomsPhoneText::Language();
                View.bOnlyBoundCallouts = true;
                View.bShowNotes = true;
                View.bTapToBreak = bTapToBreak;
                View.bBodyDoors = bBodyDoors;
                View.Selected = Selected;
                View.Capture = Capture;
                if (Capture == Art::ECapture::Asking)
                {
                    View.AskedControl = UTF8_TO_TCHAR(Path(AskedKey).data());
                    View.AskedAction = FrontRoomsPhoneText::Translate(SelectedPadAction() == PadBinding::EAction::Use
                        ? TEXTVIEW("BACK") : TEXTVIEW("USE"), View.Language);
                }
                View.FlashNote = FlashNote;
                View.MapScale = 1.f;
                const auto Data = Read(*Owner, Deck);
                Graphic->SetBoard(View, Data.Input());
                RefreshHeight();
            }

            void RefreshHeight()
            {
                const FVector2D Desired = Graphic->ComputeDesiredSize(1.f);
                const float Fit = FMath::Min(1.f, PanelWidth / FMath::Max(1.f, float(Desired.X)));
                FullHeight = FMath::CeilToFloat(float(Desired.Y) * Fit + 16.f);
            }

            void StartTimer()
            {
                if (bTimerActive) return;
                bTimerActive = true;
                RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SBoardRow::TickFold));
            }

            EActiveTimerReturnType TickFold(double, float)
            {
                if (Apply(FPlatformTime::Seconds())) return EActiveTimerReturnType::Continue;
                bTimerActive = false;
                return EActiveTimerReturnType::Stop;
            }

            bool Apply(double Now)
            {
                const float Age = float(Now - ChangedAt);
                if (bOpen)
                {
                    const float Duration = FMath::Min(.52f, .26f + FullHeight / 1500.f);
                    const float Left = bReduced ? 0.f : 1.f - FMath::Clamp(Age / Duration, 0.f, 1.f);
                    Height = FMath::Lerp(FromHeight, FullHeight, 1.f - Left * Left * Left * Left);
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
                Clip->SetHeightOverride(Height);
                return bOpen ? Age < (bReduced ? .12f : .62f) || IsCapturing() || !FlashNote.IsEmpty() : Height > 0.f;
            }
        };
    }

    FPages Make(APlayerController& Player, bool bTapToBreak, bool bBodyDoors)
    {
        auto Keyboard = SNew(SBoardRow).Player(&Player).Deck(Board::Deck::KeyboardMouse).TapToBreak(bTapToBreak).BodyDoors(bBodyDoors);
        auto Controller = SNew(SBoardRow).Player(&Player).Deck(Board::Deck::Controller).TapToBreak(bTapToBreak).BodyDoors(bBodyDoors);
        Keyboard->Other(Controller);
        Controller->Other(Keyboard);
        const auto* Local = Player.GetLocalPlayer();
        const auto* Devices = UInputDeviceSubsystem::Get();
        const bool bPadFirst = Local && Devices &&
            Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;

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
