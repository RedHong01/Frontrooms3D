#include "FrontRoomsDesktopSettingsRows.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopSettingsPrompt.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "Layout/WidgetPath.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsDesktopSettingsRows
{
    namespace
    {
        const FLinearColor Paper(FColor(244, 241, 232));
        const FLinearColor Ink(FColor(14, 14, 13));
        const FLinearColor Accent(FColor(244, 223, 59));
        const FSlateRoundedBoxBrush Keyline(FLinearColor::Transparent, 0.f, Paper.CopyWithNewOpacity(.50f), 1.f);
        constexpr float RowHeight = 48.f;
        constexpr float SegmentHeight = 32.f;
        constexpr float SliderTrackWidth = 240.f;
        constexpr float SliderThumbWidth = 6.f;
        constexpr float SliderThumbHeight = 24.f;
        constexpr float SliderTrackGap = 16.f;
        constexpr float SliderValueWidth = 72.f;
        constexpr float SliderPointerSlop = 12.f;

        float SliderStopX(float Position)
        {
            return FMath::RoundHalfToEven(SliderTrackWidth * Position);
        }

        FText Local(FText Text)
        {
            return FText::FromString(FrontRoomsPhoneText::Translate(Text.ToString(), FrontRoomsPhoneText::Language()));
        }

        FSlateFontInfo Font(float Pixels, bool bMono, bool bSerif = false)
        {
            const FString Language = FrontRoomsPhoneText::Language();
            if (!bMono && !bSerif) return FrontRoomsLocalizedControlFont(Language, .75f * Pixels);
            const TCHAR* File = bSerif ? TEXT("SourceSerif4-Variable.ttf") : TEXT("IBMPlexMono-Regular.ttf");
            if (Language == TEXT("zh-Hans")) File = bSerif ? TEXT("NotoSerifSC-Regular.ttf") : TEXT("NotoSansSC-Regular.ttf");
            else if (Language == TEXT("zh-Hant")) File = bSerif ? TEXT("NotoSerifTC-Regular.otf") : TEXT("NotoSansTC-Regular.otf");
            else if (Language == TEXT("ja")) File = bSerif ? TEXT("NotoSerifJP-Regular.otf") : TEXT("NotoSansJP-Regular.otf");
            else if (Language == TEXT("ko")) File = bSerif ? TEXT("NotoSerifKR-Regular.otf") : TEXT("NotoSansKR-Regular.otf");
            static TMap<FString, TSharedPtr<const FCompositeFont>> Cache;
            auto& Face = Cache.FindOrAdd(File);
            if (!Face)
                Face = MakeShared<FCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File,
                    EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            return FSlateFontInfo(Face, Pixels * .75f);
        }

        const FSlateBrush* White() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }

        float TextWidth(const FText& Text, float Pixels, bool bMono)
        {
            const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            return float(Measure->Measure(Text, Font(Pixels, bMono)).X);
        }

        FOptionalSize CellWidth(FText Word, bool bMono)
        {
            return FOptionalSize(FMath::Max(48.f, FMath::CeilToFloat(TextWidth(Local(Word), 20.f, bMono)) + 32.f));
        }

        float Saturate(double Number) { return float(FMath::Clamp(Number, 0., 1.)); }
        float Ease(double Number, int32 Power) { return 1.f - FMath::Pow(1.f - Saturate(Number), Power); }
    }

    class SSettingRow final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSettingRow) : _Default(INDEX_NONE), _Cost(0), _Mono(false) {}
            SLATE_ARGUMENT(TSharedPtr<FFocus>, Focus)
            SLATE_ARGUMENT(FText, Word)
            SLATE_ATTRIBUTE(FText, Sentence)
            SLATE_ARGUMENT(TArray<FChoice>, Choices)
            SLATE_ARGUMENT(TSharedPtr<SWidget>, Control)
            SLATE_ARGUMENT(TArray<float>, StopPositions)
            SLATE_ARGUMENT(int32, Default)
            SLATE_ARGUMENT(int32, Cost)
            SLATE_ARGUMENT(bool, Mono)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            SetTag(TEXT("FrontRooms.Pause.Row.Setting"));
            Focus = Args._Focus;
            Options = Args._Choices;
            StopPositions = Args._StopPositions;
            OtherControl = Args._Control;
            bCustom = OtherControl != SNullWidget::NullWidget;
            Word = Args._Word;
            Cost = Args._Cost;
            bMonoChoices = Args._Mono;
            DefaultIndex = Args._Default;
            if (Focus)
            {
                Focus->Order.Add(SharedThis(this));
                if (!Focus->Highlighted.IsValid()) Focus->Highlighted = SharedThis(this);
            }
            const auto Notes = SNew(SHorizontalBox);
            const auto Choices = SNew(SHorizontalBox);
            for (int32 Index = 0; !bCustom && Index < Options.Num(); ++Index)
            {
                const auto Choice = Args._Choices[Index];
                const auto Width = TAttribute<FOptionalSize>::CreateLambda([Choice, bMono = Args._Mono]
                    { return CellWidth(Choice.Label(), bMono); });
                auto Cell = SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SNew(SImage).Image(White()).Visibility(EVisibility::HitTestInvisible)
                            .ColorAndOpacity_Lambda([Choice, bAction = Args._Default == INDEX_NONE]
                            {
                                const auto Color = bAction ? Accent : Paper;
                                return Color.CopyWithNewOpacity(Choice.Selected.Get(false) ? 1.f : 0.f);
                            })
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [
                        SNew(STextBlock).Text_Lambda([Choice] { return Local(Choice.Label()); })
                            .Font_Lambda([bMono = Args._Mono] { return Font(20.f, bMono); })
                            .ColorAndOpacity_Lambda([Choice]
                            {
                                return Choice.Selected.Get(false) ? Ink : Paper.CopyWithNewOpacity(.75f);
                            })
                    ];
                if (Index)
                {
                    Cell->AddSlot().HAlign(HAlign_Left)
                    [
                        SNew(SBox).WidthOverride(1.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(.50f))
                        ]
                    ];
                }
                TSharedRef<SWidget> Button = Cell;
                if (Choice.Click.IsBound())
                {
                    Button = SNew(SButton).Tag(Choice.Tag)
                        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder")))
                        .ContentPadding(0.f).OnClicked(Choice.Click)[Cell];
                }
                else Cell->SetTag(Choice.Tag);
                Choices->AddSlot().AutoWidth()
                [
                    SNew(SBox).WidthOverride(Width).HeightOverride(SegmentHeight)[Button]
                ];

                auto NoteText = SNew(STextBlock).Text_Lambda([Choice] { return Local(Choice.Note); })
                    .Font_Lambda([] { return Font(12.f, true); })
                    .ColorAndOpacity_Lambda([Choice] { return Paper.CopyWithNewOpacity(Choice.Selected.Get(false) ? .95f : .50f); });
                auto Note = SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[NoteText];
                if (Args._Default == Index)
                {
                    Note->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
                    [
                        SNew(SBox).HeightOverride(1.f).WidthOverride_Lambda([NoteText] { return FOptionalSize(NoteText->GetDesiredSize().X); })
                        [
                            SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(.60f))
                        ]
                    ];
                }
                NoteCards.Add(Note);
                Notes->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(Width)[Note]];
            }

            const auto ValueNotes = bCustom && !Options.IsEmpty() ? MakeValueNotes() : TSharedRef<SWidget>(Notes);
            TSharedRef<SWidget> Control = Args._Control.ToSharedRef();
            if (!bCustom && !Options.IsEmpty())
            {
                const auto Default = Args._Choices.IsValidIndex(Args._Default) ? Args._Choices[Args._Default].Selected : TAttribute<bool>();
                Control = SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
                    [
                        SNew(SBox).WidthOverride(6.f).HeightOverride(6.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Image(White()).ColorAndOpacity_Lambda([Default]
                            {
                                return Paper.CopyWithNewOpacity(!Default.IsSet() || Default.Get() ? 0.f : .8f);
                            })
                        ]
                    ]
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        SNew(SBorder).Padding(0.f).BorderImage(&Keyline)[Choices]
                    ];
            }

            ChildSlot
            [
                SAssignNew(Height, SBox).HeightOverride(RowHeight).Clipping(EWidgetClipping::ClipToBounds)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SAssignNew(Underlay, SImage).Image(White()).ColorAndOpacity(Paper)
                            .Visibility(EVisibility::HitTestInvisible)
                    ]
                    + SOverlay::Slot().HAlign(HAlign_Left)
                    [
                        SNew(SBox).WidthOverride(4.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Tag(TEXT("FrontRooms.Pause.Row.FocusRail")).Image(White()).ColorAndOpacity_Lambda([this]
                            {
                                return Accent.CopyWithNewOpacity(HasRowFocus() ? 1.f : FMath::Min(1.f, 4.f * OpenFraction));
                            })
                        ]
                    ]
                    + SOverlay::Slot()
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(SBox).HeightOverride(RowHeight)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(24.f, 0.f, 12.f, 0.f)
                                [
                                    SNew(STextBlock).Text_Lambda([Word = Args._Word] { return Local(Word); })
                                        .Font_Lambda([this] { return Font(20.f + 8.f * Ease(OpenFraction, 4), false); })
                                        .ColorAndOpacity_Lambda([this] { return Paper.CopyWithNewOpacity(HasRowFocus() || IsHovered() ? 1.f : .9f); })
                                ]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Control]
                            ]
                        ]
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(ExpandedHeight() - RowHeight); })
                                .Visibility(EVisibility::HitTestInvisible)
                            [
                                SNew(SOverlay)
                                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f, 4.f, 0.f, 0.f)
                                [
                                    SAssignNew(Sentence, STextBlock).Text_Lambda([Text = Args._Sentence] { return Local(Text.Get()); })
                                        .Font_Lambda([] { return Font(18.f, false, true); }).ColorAndOpacity(Paper.CopyWithNewOpacity(.88f))
                                        .WrapTextAt_Lambda([this] { return SentenceWidth(); }).LineHeightPercentage(.905f)
                                ]
                                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 7.f, 0.f, 0.f)
                                [
                                    ValueNotes
                                ]
                                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 3.f)
                                [
                                    SAssignNew(DefaultLine, STextBlock).Text_Lambda([this] { return FText::FromString(DefaultText()); })
                                        .Font_Lambda([] { return Font(12.f, true); }).ColorAndOpacity(Paper.CopyWithNewOpacity(.45f))
                                ]
                            ]
                        ]
                    ]
                    + SOverlay::Slot()
                    [
                        MakeCostMarks()
                    ]
                    + SOverlay::Slot().VAlign(VAlign_Bottom)
                    [
                        SNew(SBox).HeightOverride(1.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SAssignNew(Divider, SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.08f)))
                        ]
                    ]
                ]
            ];
            Apply(FPlatformTime::Seconds());
        }

        FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
            {
                const bool bLabel = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X < Geometry.GetLocalSize().X * .5;
                Highlight();
                if (Focus) Focus->bArmed = false;
                SetOpen(!bOpen || !bLabel);
                if (!StopPositions.IsEmpty())
                    FSlateApplication::Get().SetUserFocus(Event.GetUserIndex(), SharedThis(this), EFocusCause::Mouse);
            }
            return FReply::Unhandled();
        }

        FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
        {
            return Event.GetEffectingButton() == EKeys::LeftMouseButton ?
                FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse) : FReply::Unhandled();
        }

        bool SupportsKeyboardFocus() const override { return true; }
        const FSlateBrush* GetFocusBrush() const override { return nullptr; }

        void OnFocusChanging(const FWeakWidgetPath& Before, const FWidgetPath& After, const FFocusEvent& Event) override
        {
            SCompoundWidget::OnFocusChanging(Before, After, Event);
            if (After.ContainsWidget(this)) Highlight();
        }

        FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
        {
            const FKey Key = Event.GetKey();
            bool bPadAccept = false, bPadBack = false;
            if (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right)
            {
                const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
                const auto* Game = Viewport ? Viewport->GetGameInstance() : nullptr;
                const auto* Local = Game ? Game->GetLocalPlayerByIndex(Event.GetUserIndex()) : nullptr;
                const auto* Player = Local ? Local->GetPlayerController(Game->GetWorld()) : nullptr;
                const auto Device = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad);
                bPadAccept = Key == (Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo
                    ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom);
                bPadBack = !bPadAccept;
            }
            const bool bBack = Key == EKeys::Escape || bPadBack;
            if (bBack && (bOpen || Event.IsRepeat()))
            {
                if (!Event.IsRepeat()) SetOpen(false);
                return FReply::Handled();
            }
            if (!Event.IsRepeat())
            {
                const int32 Move = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up ? -1 :
                    Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down ? 1 : 0;
                if (Move && Focus)
                {
                    if (Focus->bArmed)
                    {
                        Focus->bArmed = false;
                        SetOpen(true);
                        return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Navigation);
                    }
                    const int32 At = Focus->Order.IndexOfByPredicate([this](const auto& Row) { return Row.Pin().Get() == this; });
                    for (int32 I = At + Move; Focus->Order.IsValidIndex(I); I += Move)
                    {
                        if (const auto Next = Focus->Order[I].Pin(); Next && Next->GetVisibility().IsVisible())
                        {
                            Next->SetOpen(true);
                            return FReply::Handled().SetUserFocus(Next.ToSharedRef(), EFocusCause::Navigation);
                        }
                    }
                }
                if ((Key == EKeys::BackSpace || Key == EKeys::Delete || Key == EKeys::Gamepad_FaceButton_Left) &&
                    Options.IsValidIndex(DefaultIndex) && Options[DefaultIndex].Click.IsBound())
                {
                    const auto& Default = Options[DefaultIndex];
                    if (!Default.Selected.Get(false)) Default.Click.Execute();
                    return FReply::Handled();
                }
                const bool bAccept = Key == EKeys::Enter || Key == EKeys::SpaceBar || bPadAccept;
                if (bAccept && HasUserFocus(Event.GetUserIndex()).IsSet())
                {
                    if (Focus) Focus->bArmed = false;
                    if (!bOpen) SetOpen(true);
                    else if (Options.Num() == 1 && Options[0].Click.IsBound()) Options[0].Click.Execute();
                    else if (bCustom && StopPositions.IsEmpty() && Options.Num() == 2)
                        Options[Options[0].Selected.Get(false) ? 1 : 0].Click.Execute();
                    return FReply::Handled();
                }

                const int32 Step = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left ? -1 :
                    Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right ? 1 : 0;
                if (Step && StepChoice(Step)) return FReply::Handled();
            }
            return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        }

        static float CostPosition(const TSharedPtr<FFocus>& Focus)
        {
            if (!Focus) return -1.f;
            float Width = 1026.f;
            for (const auto& Weak : Focus->Order)
            {
                if (const auto Row = Weak.Pin(); Row && Row->GetCachedGeometry().GetLocalSize().X > 0.)
                {
                    Width = float(Row->GetCachedGeometry().GetLocalSize().X);
                    break;
                }
            }
            float LabelEnd = 0.f, ControlLeft = Width;
            bool bAny = false;
            for (const auto& Weak : Focus->Order)
            {
                const auto Row = Weak.Pin();
                if (!Row || Row->Cost <= 0 || !Row->GetVisibility().IsVisible()) continue;
                bAny = true;
                LabelEnd = FMath::Max(LabelEnd, 24.f + 1.4f * TextWidth(Local(Row->Word), 20.f, false));
                ControlLeft = FMath::Min(ControlLeft, Width - Row->ControlWidth());
            }
            const float X = FMath::RoundToFloat(FMath::Max(Width - 462.f, LabelEnd + 24.f));
            return bAny && X + 25.f <= ControlLeft - 18.f ? X : -1.f;
        }

        FName FocusedPhoneRow() const
        {
            return IsHighlighted() && (HasAnyUserFocus().IsSet() || HasFocusedDescendants()) ? PhoneRow() : NAME_None;
        }

        bool FocusedPadPreview() const
        {
            if (!HasAnyUserFocus().IsSet() && !HasFocusedDescendants()) return false;

            // Unity gives its picture to Accept on visual segments and sliders. Switches,
            // frame pacing and actions keep their own behavior even on the Graphics page.
            static constexpr FStringView VisualRows[] = {
                TEXTVIEW("QUALITY"), TEXTVIEW("RESOLUTION"), TEXTVIEW("RENDER SCALE"),
                TEXTVIEW("UPSCALING"), TEXTVIEW("ANTI-ALIASING"), TEXTVIEW("AMBIENT OCCLUSION"),
                TEXTVIEW("SHADOWS"), TEXTVIEW("VOLUMETRIC LIGHT"), TEXTVIEW("BLOOM"),
                TEXTVIEW("PHONE TEXT SIZE"), TEXTVIEW("PHONE SCREEN")
            };
            const FString Name = Word.ToString();
            for (FStringView Visual : VisualRows)
                if (Visual == Name) return true;
            return false;
        }

        FName PhoneRow() const
        {
            const auto Text = Word.ToString();
            if (Text == TEXT("PHONE TEXT SIZE")) return TEXT("FrontRooms.Pause.PhoneTextSize");
            if (Text == TEXT("PHONE SCREEN")) return TEXT("FrontRooms.Pause.PhoneScreen");
            if (Text == TEXT("PHONE MAP ARROW")) return TEXT("FrontRooms.Pause.PhoneMapArrow");
            return NAME_None;
        }

        bool StepChoice(int32 Direction) const
        {
            if (Options.Num() < 2) return false;
            const int32 Current = Options.IndexOfByPredicate([](const auto& Choice) { return Choice.Selected.Get(false); });
            const int32 Last = Options.FindLastByPredicate([](const auto& Choice) { return Choice.Click.IsBound(); });
            if (Last == INDEX_NONE) return false;
            const int32 Next = FMath::Clamp(Current + Direction, 0, Last);
            if (Next != Current && Options[Next].Click.IsBound()) Options[Next].Click.Execute();
            return true;
        }

        bool ReadPrompt(FrontRoomsDesktopSettingsPrompt::FState& State) const
        {
            if (!HasRowFocus()) return false;
            const bool bAction = DefaultIndex == INDEX_NONE;
            const bool bSwitch = bCustom && StopPositions.IsEmpty() && Options.Num() == 2;
            State.bBack = bOpen;
            State.bCanStep = !bAction;
            State.bCanReset = Options.IsValidIndex(DefaultIndex);
            State.bConfirmEnabled = !bOpen || bAction || bSwitch;
            State.bConfirmPreviews = FocusedPadPreview();
            State.Confirm = !bOpen ? TEXT("OPEN") : bAction ? TEXT("ALL DEFAULTS") : TEXT("CHANGE");
            return true;
        }

        bool SetExpandedAtCorner(bool bReturnToRow)
        {
            const bool bReopenArmed = !bReturnToRow && Focus && Focus->bArmed;
            if (Focus) Focus->bArmed = false;
            SetOpen(bReturnToRow || bReopenArmed);
            return !bReopenArmed;
        }

        bool IsExpanded() const { return bOpen; }
        float TargetHeight() const { return bOpen ? ExpandedHeight() : RowHeight; }

        bool CloseExpanded()
        {
            if (!bOpen) return false;
            SetOpen(false);
            return true;
        }

        void TickDivider(float Tick, float CardOpacity)
        {
            const float LinearOpacity = 1.f - (1.f - .08f * CardOpacity) * (1.f - Tick);
            const float Alpha = FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(LinearOpacity);
            Divider->SetColorAndOpacity(Paper.CopyWithNewOpacity(FMath::Min(1.f, Alpha / FMath::Max(CardOpacity, .001f))));
        }

    private:
        TSharedPtr<FFocus> Focus;
        TSharedPtr<SBox> Height;
        TSharedPtr<SImage> Underlay, Divider;
        TSharedPtr<STextBlock> Sentence, DefaultLine;
        TSharedPtr<SWidget> OtherControl;
        TArray<TSharedPtr<SWidget>, TInlineAllocator<5>> NoteCards;
        TArray<FChoice> Options;
        TArray<float> StopPositions;
        bool bCustom = false;
        FText Word;
        int32 Cost = 0, DefaultIndex = INDEX_NONE;
        bool bMonoChoices = false;
        double ChangedAt = -1., OpenedAt = -1.;
        float OpenFraction = 0.f, StartOpen = 0.f;
        bool bOpen = false, bAnimating = false;

        float ControlWidth() const
        {
            if (bCustom || Options.IsEmpty()) return OtherControl ? float(OtherControl->GetDesiredSize().X) : 0.f;
            float Width = 0.f;
            for (const auto& Option : Options) Width += CellWidth(Option.Label(), bMonoChoices).Get();
            return Width;
        }

        FString DefaultText() const
        {
            if (!Options.IsValidIndex(DefaultIndex)) return {};
            const FString Language = FrontRoomsPhoneText::Language();
            auto Value = Local(Options[DefaultIndex].Label()).ToString();
            if (Word.ToString() == TEXT("QUALITY"))
                Value = FrontRoomsPhoneText::Format(TEXTVIEW("{0} ON THIS COMPUTER"), Value, Language);
            return FrontRoomsPhoneText::Format(TEXTVIEW("DEFAULT  {0}"), Value, Language);
        }

        float SentenceWidth() const
        {
            const float Width = GetCachedGeometry().GetLocalSize().X > 0. ? float(GetCachedGeometry().GetLocalSize().X) : 1026.f;
            float Center = Width - ControlWidth();
            float Left = Center;
            for (int32 Index = 0; Index < Options.Num(); ++Index)
            {
                const auto& Option = Options[Index];
                const float NoteWidth = TextWidth(Local(Option.Note), 12.f, true);
                if (StopPositions.IsValidIndex(Index))
                    Left = FMath::Min(Left, Width + StopCenter(Index) - NoteWidth * .5f);
                else if (bCustom) Left = FMath::Min(Left, Width - NoteWidth);
                else
                {
                    const float Cell = CellWidth(Option.Label(), bMonoChoices).Get();
                    Left = FMath::Min(Left, Center + (Cell - NoteWidth) * .5f);
                    Center += Cell;
                }
            }
            Left = FMath::Min(Left, Width - TextWidth(FText::FromString(DefaultText()), 12.f, true));
            return FMath::Max(180.f, Left - 52.f);
        }

        float ExpandedHeight() const
        {
            const float Block = Sentence ? float(Sentence->GetDesiredSize().Y) : 0.f;
            return Block <= RowHeight + .5f ? 2.f * RowHeight : RowHeight + FMath::CeilToFloat(Block) + 14.f;
        }

        float StopCenter(int32 Index) const
        {
            return -(SliderTrackWidth + SliderTrackGap + SliderValueWidth) + SliderStopX(StopPositions[Index]);
        }

        TSharedRef<SWidget> MakeValueNotes()
        {
            if (StopPositions.IsEmpty())
            {
                auto Note = SNew(STextBlock).Text_Lambda([this]
                {
                    const auto* Selected = Options.FindByPredicate([](const auto& Choice) { return Choice.Selected.Get(false); });
                    return Selected ? Local(Selected->Note) : FText::GetEmpty();
                }).Font_Lambda([] { return Font(12.f, true); }).ColorAndOpacity(Paper.CopyWithNewOpacity(.8f));
                NoteCards.Add(Note);
                return Note;
            }

            auto Notes = SNew(SConstraintCanvas);
            for (int32 Index = 0; Index < Options.Num(); ++Index)
            {
                const auto Choice = Options[Index];
                if (Choice.Note.IsEmpty()) continue;
                auto Text = SNew(STextBlock).Text_Lambda([Choice] { return Local(Choice.Note); })
                    .Font_Lambda([] { return Font(12.f, true); })
                    .ColorAndOpacity_Lambda([Choice] { return Paper.CopyWithNewOpacity(Choice.Selected.Get(false) ? .95f : .50f); });
                auto Note = SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text];
                if (Index == DefaultIndex)
                    Note->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
                    [
                        SNew(SBox).HeightOverride(1.f).WidthOverride_Lambda([Text] { return FOptionalSize(Text->GetDesiredSize().X); })
                        [SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(.60f))]
                    ];
                Notes->AddSlot().Anchors(FAnchors(1.f, 0.f)).Alignment(FVector2D(.5, 0.))
                    .Offset(FMargin(StopCenter(Index), 0.f, 240.f, 20.f))[Note];
                NoteCards.Add(Note);
            }
            return SNew(SBox).WidthOverride(448.f).HeightOverride(20.f)[Notes];
        }

        TSharedRef<SWidget> MakeCostMarks() const
        {
            if (Cost <= 0) return SNullWidget::NullWidget;
            auto Marks = SNew(SConstraintCanvas).Visibility_Lambda([Focus = Focus]
            {
                return CostPosition(Focus) >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
            });
            for (int32 I = 0; I < 3; ++I)
            {
                const float Tall = 3.f + 2.f * I;
                Marks->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([Focus = Focus, I, Tall]
                {
                    return FMargin(CostPosition(Focus) + 5.f * I, 28.f - Tall, 3.f, Tall);
                })
                [
                    SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(I < Cost ? 1.f : .3f))
                ];
            }
            return Marks;
        }

        bool HasRowFocus() const
        {
            return HasAnyUserFocus().IsSet() || HasFocusedDescendants();
        }

        bool IsHighlighted() const
        {
            return Focus && Focus->Highlighted.Pin().Get() == this;
        }

        void Highlight()
        {
            if (!Focus || IsHighlighted()) return;
            const auto Old = Focus->Highlighted.Pin();
            Focus->Highlighted = SharedThis(this);
            const double Now = FPlatformTime::Seconds();
            if (Old) Old->Apply(Now);
            Apply(Now);
        }

        void SetOpen(bool bValue)
        {
            if (bOpen == bValue || !Focus) return;
            const double Now = FPlatformTime::Seconds();
            Apply(Now);
            if (bValue)
            {
                Focus->BeforeOpen.ExecuteIfBound();
                CloseCurrent(*Focus);
                Focus->Row = SharedThis(this);
            }
            else if (Focus->Row.Pin().Get() == this) Focus->Row.Reset();
            bOpen = bValue;
            ChangedAt = Now;
            StartOpen = OpenFraction;
            if (bOpen) OpenedAt = Now;
            if (!bAnimating)
            {
                bAnimating = true;
                RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SSettingRow::Animate));
            }
            Apply(Now);
        }

        bool Apply(double Now)
        {
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const double Age = ChangedAt < 0. ? 10. : Now - ChangedAt;
            float t = Saturate((Age - .09) / .18);
            const float Fold = t < .5f ? 4.f * t * t * t : 1.f - FMath::Pow(-2.f * t + 2.f, 3.f) / 2.f;
            OpenFraction = bReduced ? float(bOpen) : bOpen ? FMath::Lerp(StartOpen, 1.f, Ease(Age / .24, 4)) : StartOpen * (1.f - Fold);
            const auto Opacity = [this, Age, bReduced](int32 Index)
            {
                if (bReduced) return bOpen ? Saturate(Age / .12) : 0.f;
                const double ShownAt = bOpen ? Age : ChangedAt - OpenedAt;
                const float Reveal = Ease((ShownAt - .09 - Index * .035) / .18, 4);
                return bOpen ? Reveal : Reveal * (1.f - Saturate(Age / .09));
            };
            Height->SetHeightOverride(FMath::Lerp(RowHeight, ExpandedHeight(), OpenFraction));
            Underlay->SetRenderOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.07f * FMath::Min(1.f, OpenFraction * 1.5f)));
            Sentence->SetRenderOpacity(Opacity(0));
            DefaultLine->SetRenderOpacity(Opacity(NoteCards.Num() + 1));
            for (int32 I = 0; I < NoteCards.Num(); ++I) NoteCards[I]->SetRenderOpacity(Opacity(I + 1));
            return Age < (bReduced ? .12 : bOpen ? FMath::Max(.24, .27 + (NoteCards.Num() + 1) * .035) : .27);
        }

        EActiveTimerReturnType Animate(double, float)
        {
            bAnimating = Apply(FPlatformTime::Seconds());
            return bAnimating ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
        }
    };

    TSharedRef<SWidget> Section(FText Word, TSharedPtr<FFocus> CostColumn)
    {
        auto Words = SNew(SConstraintCanvas)
            + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(24.f, 8.f, 400.f, 20.f))
            [
                SNew(STextBlock).Text_Lambda([Word] { return Local(Word); })
                    .Font_Lambda([] { return Font(13.f, true); }).ColorAndOpacity(Paper.CopyWithNewOpacity(.75f))
            ];
        if (CostColumn)
        {
            Words->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([CostColumn]
                { return FMargin(SSettingRow::CostPosition(CostColumn) - 4.f, 8.f, 240.f, 20.f); })
            [
                SNew(STextBlock).Tag(TEXT("FrontRooms.Pause.Row.FrameCost"))
                    .Text_Lambda([] { return Local(FText::FromString(TEXT("FRAME COST"))); })
                    .Font_Lambda([] { return Font(13.f, true); }).ColorAndOpacity(Paper.CopyWithNewOpacity(.75f))
                    .Visibility_Lambda([CostColumn]
                    {
                        return SSettingRow::CostPosition(CostColumn) >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
                    })
            ];
        }
        return SNew(SBox).Tag(TEXT("FrontRooms.Pause.Row.Section")).HeightOverride(32.f)[Words];
    }

    TSharedRef<SWidget> Segments(TSharedRef<FFocus> Focus, FText Word, TAttribute<FText> Sentence, TArray<FChoice> Choices,
        int32 Default, bool bMono, TAttribute<EVisibility> Visibility, int32 Cost)
    {
        return SNew(SSettingRow).Focus(Focus).Word(Word).Sentence(Sentence).Choices(MoveTemp(Choices)).Default(Default)
            .Mono(bMono).Cost(Cost).Control(SNullWidget::NullWidget).Visibility(Visibility);
    }

    TSharedRef<SWidget> Control(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        TSharedRef<SWidget> Body, TAttribute<EVisibility> Visibility, int32 Cost)
    {
        return SNew(SSettingRow).Focus(Focus).Word(Word).Sentence(Sentence).Control(Body).Visibility(Visibility).Cost(Cost);
    }

    static TSharedRef<SWidget> MakeSlider(FName Tag, TConstArrayView<float> Stops, int32 Default, TAttribute<float> Value,
        TAttribute<FText> Text, FOnFloatValueChanged Changed)
    {
        static const FSliderStyle Invisible = []
        {
            FSlateColorBrush Brush(FLinearColor::Transparent);
            // Match Slate's half-thumb hit offset to the extension on both sides of the track.
            Brush.ImageSize = FVector2D(SliderPointerSlop * 2.f, SliderThumbHeight);
            return FSliderStyle().SetNormalBarImage(Brush).SetHoveredBarImage(Brush).SetDisabledBarImage(Brush)
                .SetNormalThumbImage(Brush).SetHoveredThumbImage(Brush).SetDisabledThumbImage(Brush).SetBarThickness(0.f);
        }();
        const auto PartTag = [Tag](const TCHAR* Part) { return FName(*(Tag.ToString() + Part)); };
        const auto Marks = SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible)
            + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector)
                .Offset(FMargin(0.f, RowHeight * .5f, SliderTrackWidth, 1.f))
            [
                SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(.35f))
            ];
        for (int32 Index = 0; Index < Stops.Num(); ++Index)
        {
            const float Height = Index == Default ? 12.f : 6.f;
            Marks->AddSlot().Alignment(FVector2D::ZeroVector)
                .Offset(FMargin(SliderStopX(Stops[Index]), (RowHeight - Height) * .5f, 1.f, Height))
            [
                SNew(SImage).Image(White()).ColorAndOpacity(Paper.CopyWithNewOpacity(.35f))
            ];
        }
        Marks->AddSlot().Alignment(FVector2D::ZeroVector).ZOrder(1).Offset_Lambda([Value]
        {
            return FMargin(0.f, RowHeight * .5f - 1.f, SliderStopX(Value.Get()), 3.f);
        })
        [
            SNew(SImage).Tag(PartTag(TEXT(".Fill"))).Image(White()).ColorAndOpacity(Paper)
        ];
        Marks->AddSlot().Alignment(FVector2D::ZeroVector).ZOrder(2).Offset_Lambda([Value]
        {
            const float X = FMath::Clamp(SliderStopX(Value.Get()) - SliderThumbWidth * .5f, 0.f, SliderTrackWidth - SliderThumbWidth);
            return FMargin(X, (RowHeight - SliderThumbHeight) * .5f, SliderThumbWidth, SliderThumbHeight);
        })
        [
            SNew(SImage).Tag(PartTag(TEXT(".Thumb"))).Image(White()).ColorAndOpacity(Paper)
        ];
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(SliderTrackWidth).HeightOverride(RowHeight)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()[Marks]
                    + SOverlay::Slot().Padding(-SliderPointerSlop, 0.f)
                    [
                        SNew(SSlider).Tag(Tag).Style(&Invisible).IndentHandle(false).IsFocusable(false)
                            .MouseUsesStep(false).RequiresControllerLock(false).Value(Value).OnValueChanged(Changed)
                    ]
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(SliderTrackGap, 0.f, 0.f, 0.f)
            [
                SNew(SBox).WidthOverride(SliderValueWidth).HAlign(HAlign_Right)
                [
                    SNew(STextBlock).Text(Text).Font_Lambda([] { return Font(20.f, true); }).ColorAndOpacity(Paper)
                ]
            ];
    }

    static TSharedRef<SWidget> MakeSwitch(FName Tag, TAttribute<bool> Value, FOnCheckStateChanged Changed)
    {
        static const auto Style = []
        {
            const FSlateNoResource Blank;
            return FCheckBoxStyle().SetUncheckedImage(Blank).SetUncheckedHoveredImage(Blank).SetUncheckedPressedImage(Blank)
                .SetCheckedImage(Blank).SetCheckedHoveredImage(Blank).SetCheckedPressedImage(Blank);
        }();
        static const FSlateRoundedBoxBrush SwitchKeyline(FLinearColor::Transparent, 0.f,
            Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.5f)), 1.f);
        return SNew(SCheckBox).Tag(Tag).Style(&Style).Padding(0.f).HAlign(HAlign_Fill)
            .IsChecked_Lambda([Value] { return Value.Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged(Changed)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
            [
                SNew(STextBlock).Text_Lambda([Value] { return Local(FText::FromString(Value.Get() ? TEXT("ON") : TEXT("OFF"))); })
                    .Font_Lambda([] { return Font(20.f, false); })
                    .ColorAndOpacity_Lambda([Value]
                    {
                        return Paper.CopyWithNewOpacity(Value.Get() ? 1.f : FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.7f));
                    })
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(48.f).HeightOverride(24.f)
                [
                    SNew(SBorder).Padding(0.f).BorderImage(&SwitchKeyline)
                    [
                        SNew(SConstraintCanvas)
                        + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset_Lambda([Value]
                        {
                            return FMargin(Value.Get() ? 28.f : 4.f, 4.f, 16.f, 16.f);
                        })
                        [
                            SNew(SImage).Image(White())
                                .ColorAndOpacity_Lambda([Value]
                                {
                                    return Paper.CopyWithNewOpacity(Value.Get() ? 1.f : FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.3f));
                                })
                        ]
                    ]
                ]
            ]
        ];
    }

    TSharedRef<SWidget> Switch(FName Tag, TAttribute<bool> Value, FOnClicked Click)
    {
        return MakeSwitch(Tag, Value, FOnCheckStateChanged::CreateLambda([Click](ECheckBoxState)
        {
            if (Click.IsBound()) Click.Execute();
        }));
    }

    TSharedRef<SWidget> SwitchRow(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        FName ButtonTag, TAttribute<bool> Value, TFunction<void(bool)> Set, bool bDefault, FText OffNote, FText OnNote, int32 Cost)
    {
        const auto Body = MakeSwitch(ButtonTag, Value, FOnCheckStateChanged::CreateLambda([Set](ECheckBoxState State)
        {
            Set(State == ECheckBoxState::Checked);
        }));
        TArray<FChoice> Choices;
        for (const bool bOn : {false, true})
            Choices.Add({FText::FromString(bOn ? TEXT("ON") : TEXT("OFF")), bOn ? OnNote : OffNote, NAME_None,
                TAttribute<bool>::CreateLambda([Value, bOn] { return Value.Get() == bOn; }),
                FOnClicked::CreateLambda([Set, bOn] { Set(bOn); return FReply::Handled(); })});
        return SNew(SSettingRow).Focus(Focus).Word(Word).Sentence(Sentence).Choices(MoveTemp(Choices))
            .Default(bDefault ? 1 : 0).Control(Body).Cost(Cost);
    }

    TSharedRef<SWidget> SliderRow(TSharedRef<FFocus> Focus, FText Word, FText Sentence,
        FName SliderTag, TArray<FChoice> Stops, TArray<float> Positions, int32 Default, TAttribute<EVisibility> Visibility, int32 Cost)
    {
        check(Stops.Num() > 1 && Stops.Num() == Positions.Num());
        auto Selected = [Stops]
        {
            const int32 Index = Stops.IndexOfByPredicate([](const auto& Stop) { return Stop.Selected.Get(false); });
            return FMath::Max(0, Index);
        };
        const auto Body = MakeSlider(SliderTag, Positions, Default,
            TAttribute<float>::CreateLambda([Positions, Selected] { return Positions[Selected()]; }),
            TAttribute<FText>::CreateLambda([Stops, Selected] { return Local(Stops[Selected()].Label()); }),
            FOnFloatValueChanged::CreateLambda([Stops, Positions, Selected](float At)
            {
                int32 Closest = 0;
                for (int32 Index = 1; Index < Positions.Num(); ++Index)
                    if (FMath::Abs(At - Positions[Index]) < FMath::Abs(At - Positions[Closest])) Closest = Index;
                if (Closest != Selected() && Stops[Closest].Click.IsBound()) Stops[Closest].Click.Execute();
            }));
        return SNew(SSettingRow).Focus(Focus).Word(Word).Sentence(Sentence).Choices(MoveTemp(Stops))
            .Default(Default).StopPositions(MoveTemp(Positions)).Control(Body).Visibility(Visibility).Cost(Cost);
    }

    bool SetExpandedAtCorner(SWidget& Widget, bool bReturnToRow)
    {
        return Widget.GetTag() == TEXT("FrontRooms.Pause.Row.Setting") &&
            static_cast<SSettingRow&>(Widget).SetExpandedAtCorner(bReturnToRow);
    }

    void CloseCurrent(FFocus& Focus)
    {
        if (const auto Open = Focus.Row.Pin()) Open->CloseExpanded();
    }

    float TargetHeight(const SWidget& Widget)
    {
        if (Widget.GetVisibility() == EVisibility::Collapsed) return 0.f;
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting"))
            ? static_cast<const SSettingRow&>(Widget).TargetHeight() : float(Widget.GetDesiredSize().Y);
    }

    bool FocusedPadPreview(const SWidget& Widget)
    {
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting"))
            && static_cast<const SSettingRow&>(Widget).FocusedPadPreview();
    }

    FName FocusedPhoneRow(const SWidget& Widget)
    {
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) ?
            static_cast<const SSettingRow&>(Widget).FocusedPhoneRow() : NAME_None;
    }

    bool StepPhoneRow(SWidget& Widget, FName Phone, int32 Direction)
    {
        if (Widget.GetTag() != FName(TEXT("FrontRooms.Pause.Row.Setting"))) return false;
        const auto& Row = static_cast<SSettingRow&>(Widget);
        return Row.PhoneRow() == Phone && Row.StepChoice(Direction);
    }

    bool ReadPrompt(const SWidget& Widget, FrontRoomsDesktopSettingsPrompt::FState& State)
    {
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) &&
            static_cast<const SSettingRow&>(Widget).ReadPrompt(State);
    }

    bool IsExpanded(const SWidget& Widget)
    {
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) && static_cast<const SSettingRow&>(Widget).IsExpanded();
    }

    bool CloseExpanded(SWidget& Widget)
    {
        return Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) && static_cast<SSettingRow&>(Widget).CloseExpanded();
    }

    void SetDividerTick(SWidget& Widget, float Tick, float CardOpacity)
    {
        if (Widget.GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")))
            static_cast<SSettingRow&>(Widget).TickDivider(Tick, CardOpacity);
    }
}
