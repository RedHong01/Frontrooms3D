#include "FrontRoomsLanguageSettings.h"

#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopSettingsPadInput.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Fonts/CompositeFont.h"
#include "FrontRoomsPhonePlanText.h"
#include "FrontRoomsStationPlanArt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    struct FLanguage
    {
        const TCHAR* Code;
        const TCHAR* Name;
        const TCHAR* Token;
        const TCHAR* Serif = TEXT("SourceSerif4-Variable.ttf");
        const TCHAR* Mono = TEXT("IBMPlexMono-Regular.ttf");
        const TCHAR* NameFace = TEXT("SourceSerif4-Variable.ttf");
    };

    constexpr FLanguage Languages[] = {
        {TEXT("en"), TEXT("English"), TEXT("EN")},
        {TEXT("zh-Hans"), TEXT("简体中文"), TEXT("简"), TEXT("NotoSerifSC-Regular.ttf"), TEXT("NotoSansSC-Regular.ttf"), TEXT("LanguageName-zh-Hans.ttf")},
        {TEXT("ru"), TEXT("Русский"), TEXT("РУ")},
        {TEXT("es"), TEXT("Español"), TEXT("ES")},
        {TEXT("pt-BR"), TEXT("Português (Brasil)"), TEXT("PT")},
        {TEXT("de"), TEXT("Deutsch"), TEXT("DE")},
        {TEXT("fr"), TEXT("Français"), TEXT("FR")},
        {TEXT("ja"), TEXT("日本語"), TEXT("日"), TEXT("NotoSerifJP-Regular.otf"), TEXT("NotoSansJP-Regular.otf"), TEXT("LanguageName-ja.otf")},
        {TEXT("ko"), TEXT("한국어"), TEXT("한"), TEXT("NotoSerifKR-Regular.otf"), TEXT("NotoSansKR-Regular.otf"), TEXT("LanguageName-ko.otf")},
        {TEXT("zh-Hant"), TEXT("繁體中文"), TEXT("繁"), TEXT("NotoSerifTC-Regular.otf"), TEXT("NotoSansTC-Regular.otf"), TEXT("LanguageName-zh-Hant.otf")}
    };

    constexpr int32 LanguageCount = UE_ARRAY_COUNT(Languages);
    constexpr float PreviewSeconds = .18f;
    const FLinearColor Paper(FColor(244, 241, 232));
    const FLinearColor Accent(FColor(244, 223, 59));
    constexpr float DesktopHeader = 80.f, DesktopGrid = 134.f;

    FVector3f CharmSilhouette(int32 Index)
    {
        // Tight alpha bounds of the authored 64 × 72 charm canvases. Keep the rail gaps between
        // die-cut edges, especially the two tall charms, while the grid keeps the full canvas.
        const FStringView Code(Languages[Index].Code);
        if (Code == TEXT("zh-Hans")) return {2.25f, 61.75f, 70.75f};
        if (Code == TEXT("zh-Hant")) return {13.25f, 50.75f, 70.f};
        return {1.f, 63.25f, 42.75f};
    }
    const FLinearColor Surface(FColor(14, 14, 13, 247));

    int32 SelectedLanguage()
    {
        const FString Code = FrontRoomsPhoneText::Language();
        for (int32 Index = 0; Index < LanguageCount; ++Index)
            if (Code == Languages[Index].Code) return Index;
        return 0;
    }

    struct FArt
    {
        TStrongObjectPtr<UTexture2D> Texture;
        FSlateBrush Brush;

        void Load(const TCHAR* Folder, const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%s%s.%s"), Folder, Name, Name);
            SetTexture(LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn));
        }

        void SetTexture(UTexture2D* InTexture)
        {
            Texture.Reset(InTexture);
            Brush.SetResourceObject(Texture.Get());
            Brush.DrawAs = Texture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
        }
    };

    class SFrontRoomsLanguageSettings final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsLanguageSettings) : _Desktop(false) {}
            SLATE_ARGUMENT(bool, Desktop)
            SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
            SLATE_EVENT(FSimpleDelegate, BeforeOpen)
            SLATE_ARGUMENT(TFunction<void(const FString&)>, OnChoose)
            SLATE_ARGUMENT(TFunction<float()>, HandheldScale)
            SLATE_EVENT(FSimpleDelegate, OnOpen)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            OnChoose = InArgs._OnChoose;
            Scale = InArgs._HandheldScale;
            bDesktop = InArgs._Desktop;
            DesktopPlayer = InArgs._Player;
            BeforeOpen = InArgs._BeforeOpen;
            const bool bHandheld = bool(Scale);
            if (bHandheld) SetTag(TEXT("FrontRooms.Pause.HandheldMeasuredRow"));
            Key.Load(TEXT("UI/KeyHud/"), TEXT("KeyB_key_6x"));
            Key.Brush.SetUVRegion(FBox2f(FVector2f(186.f / 432.f, 6.f / 288.f), FVector2f(426.f / 432.f, 114.f / 288.f)));
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                const FString Asset = FString(TEXT("LangCharm_")) + Languages[Index].Code;
                Charms[Index].Load(TEXT("Language/"), *Asset);
                if (bDesktop)
                {
                    const auto Bounds = CharmSilhouette(Index);
                    RailBrushes[Index] = Charms[Index].Brush;
                    RailBrushes[Index].SetUVRegion(FBox2f(FVector2f(Bounds.X / 64.f, 0.f), FVector2f(Bounds.Y / 64.f, 1.f)));
                }
            }
            if (bDesktop)
            {
                SetTag(TEXT("FrontRooms.Pause.Row.Language"));
                DesktopHighlight = SelectedLanguage();
                ChildSlot[MakeDesktop()];
                // Observe releases while this card is out of focus so a held direction cannot re-enter it.
                DesktopPad = MakeShared<FFrontRoomsDesktopSettingsPadInput>();
                auto& Slate = FSlateApplication::Get();
                Slate.RegisterInputPreProcessor(DesktopPad);
                Slate.OnApplicationActivationStateChanged().AddSP(DesktopPad.ToSharedRef(), &FFrontRoomsDesktopSettingsPadInput::OnActivationChanged);
                return;
            }
            RefreshPlan(SelectedLanguage());

            SAssignNew(RailRow, SHorizontalBox);
            TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0, 4));
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                RailRow->AddSlot().FillWidth(1.f)[Choice(Index, false)];
                Grid->AddSlot(Index % 5, Index / 5)[Choice(Index, true)];
            }

            TSharedRef<SOverlay> Pages = SNew(SOverlay);
            for (TSharedPtr<SBox>& Page : PreviewPages)
                Pages->AddSlot()[SAssignNew(Page, SBox)];
            const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            const TSharedRef<SWidget> Preview = SNew(SVerticalBox).Visibility_Lambda([this]
            {
                const double Width = GetCachedGeometry().GetLocalSize().X;

                return Scale || (Width > 1. && Width < 640.) ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
            })
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
                [
                    SNew(SBox).WidthOverride(252.f).HeightOverride(126.f)
                    [
                        SAssignNew(PlanImage, SImage).Image(&Plan.Brush)
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SBox).HeightOverride(170.f).Clipping(EWidgetClipping::ClipToBounds)
                    [
                        SNew(SBorder).BorderImage(White).BorderBackgroundColor(Surface).Padding(8.f)
                        [
                            Pages
                        ]
                    ]
                ];

            static const FSlateBrush NoArt = []
            {
                FSlateBrush Brush;
                Brush.ImageSize = FVector2f::ZeroVector;
                Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
                return Brush;
            }();
            static const FExpandableAreaStyle HandheldArea = FExpandableAreaStyle()
                .SetCollapsedImage(NoArt).SetExpandedImage(NoArt).SetRolloutAnimationSeconds(.24f);
            const auto MainRow = SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, bHandheld ? 12.f : 6.f, 0)
                [
                    SNew(STextBlock).ColorAndOpacity(Paper).Text_Lambda([]
                    {
                        return FText::FromString(FrontRoomsPhoneText::Translate(TEXT("LANGUAGE"), FrontRoomsPhoneText::Language()));
                    })
                    .Font_Lambda([this]
                    {
                        return Scale ? FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), 17.f * .75f * Scale())
                            : FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("NormalText")).Font;
                    })
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride_Lambda([this] { return FOptionalSize(Scale ? 65.f * Scale() : 51.f); })
                    .HeightOverride_Lambda([this] { return FOptionalSize(Scale ? 42.f * Scale() : 35.f); })
                    [
                        SNew(SOverlay)
                        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(3, bHandheld ? 0.f : 7.f, 0, 0)
                        [
                            SNew(SBox)
                                .WidthOverride_Lambda([this] { return FOptionalSize(Scale ? 51.8f * Scale() : 48.f); })
                                .HeightOverride_Lambda([this] { return FOptionalSize(Scale ? 23.3f * Scale() : 21.6f); })
                            [
                                SNew(SImage).Image(&Key.Brush)
                            ]
                        ]
                        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(0, bHandheld ? 10.f : 0.f, 0, 0)
                        [
                            SNew(SBox)
                            .WidthOverride_Lambda([this] { return FOptionalSize(Scale ? 32.f * Scale() : 26.f); })
                            .HeightOverride_Lambda([this] { return FOptionalSize(Scale ? 36.f * Scale() : 29.25f); })
                            [
                                SNew(SImage).Image_Lambda([this] { return &Charms[SelectedLanguage()].Brush; })
                            ]
                        ]
                    ]
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0, 0, 4, 0)
                [
                    SNew(STextBlock).ColorAndOpacity(Paper).WrapTextAt(bHandheld ? 0.f : 112.f)
                    .Font_Lambda([this]
                    {
                        return Font(Languages[SelectedLanguage()].NameFace, Scale ? 17.f * .75f * Scale() : 13.f);
                    })
                    .Text_Lambda([]
                    {
                        return FText::FromString(Languages[SelectedLanguage()].Name);
                    })
                ]
                + SHorizontalBox::Slot().FillWidth(bHandheld ? 2.4f : 2.7f)
                [
                    RailRow.ToSharedRef()
                ];
            const auto Header = SNew(SBox).HeightOverride_Lambda([this]
            {
                return Scale ? FOptionalSize(64.f * Scale()) : FOptionalSize();
            })[MainRow];
            const auto Area = SAssignNew(LanguageArea, SExpandableArea)
                .Tag(TEXT("FrontRooms.Language.Menu")).InitiallyCollapsed(true)
                .Style(bHandheld ? &HandheldArea : &FCoreStyle::Get().GetWidgetStyle<FExpandableAreaStyle>(TEXT("ExpandableArea")))
                .BorderImage(bHandheld ? &NoArt : FCoreStyle::Get().GetBrush(TEXT("ExpandableArea.Border")))
                .BodyBorderImage(bHandheld ? &NoArt : nullptr)
                .HeaderPadding(bHandheld ? FMargin(0.f) : FMargin(4.f, 2.f))
                .AreaTitlePadding(bHandheld ? FMargin(0.f) : FMargin(0.f, 0.f, 3.f, 0.f))
                .AllowAnimatedTransition(!bHandheld || !FrontRoomsTouchDisplay::PrefersReducedMotion())
                .OnAreaExpansionChanged_Lambda([this](bool bOpen)
                {
                    bExpanded = bOpen;
                    ExpansionChangedAt = FPlatformTime::Seconds();
                    if (bOpen) OnOpen.ExecuteIfBound();
                })
                .HeaderContent()
                [
                    Header
                ]
                .BodyContent()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(0, bHandheld ? 0.f : 7.f, bHandheld ? 0.f : 12.f, bHandheld ? 12.f : 8.f)[Grid]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 7, 0, 8)[Preview]
                ];
            ChildSlot
            [
                SNew(SOverlay)
                + SOverlay::Slot()[Area]
                + SOverlay::Slot().VAlign(VAlign_Bottom)
                [
                    SNew(SBox).Visibility(bHandheld ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
                        .HeightOverride_Lambda([this] { return FOptionalSize(Scale ? Scale() : 1.f); })
                    [
                        SNew(SImage).Image(White).ColorAndOpacity(Paper.CopyWithNewOpacity(.25f))
                    ]
                ]
            ];
        }

        ~SFrontRoomsLanguageSettings() override
        {
            if (!DesktopPad || !FSlateApplication::IsInitialized()) return;
            auto& Slate = FSlateApplication::Get();
            Slate.UnregisterInputPreProcessor(DesktopPad);
            Slate.OnApplicationActivationStateChanged().RemoveAll(DesktopPad.Get());
        }

        void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
        {
            SCompoundWidget::Tick(Geometry, Time, Delta);
            if (bDesktop)
            {
                if (DesktopFocusUser.IsSet() && HasUserFocus(DesktopFocusUser.GetValue()).IsSet())
                {
                    auto& Slate = FSlateApplication::Get();
                    const uint32 User = DesktopFocusUser.GetValue();
                    const auto Move = DesktopPad->Read(User, FPlatformTime::Seconds(), Slate.IsActive());
                    if (Move != FIntPoint::ZeroValue && !MoveDesktop(Move))
                        NavigateDesktop(User, Move.Y);
                }
                ApplyDesktopMotion();
                return;
            }
            const bool bReducedMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const float Age = float(FPlatformTime::Seconds() - ExpansionChangedAt);
            const auto EaseOut = [](float Progress)
            {
                const float Left = 1.f - FMath::Clamp(Progress, 0.f, 1.f);
                return 1.f - Left * Left * Left * Left;
            };
            // In the original the rail folds away, then the grid's cells arrive in order.
            const float Rail = bExpanded
                ? (bReducedMotion ? 0.f : 1.f - FMath::Clamp(Age / .08f, 0.f, 1.f))
                : (bReducedMotion ? 1.f : EaseOut((Age - .20f) / .12f));
            RailRow->SetRenderOpacity(Rail);
            RailRow->SetVisibility(Rail <= 0.f ? EVisibility::Hidden :
                Rail < .99f ? EVisibility::HitTestInvisible : EVisibility::Visible);
            if (!bExpanded) return;
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                const float Cell = bReducedMotion ? 1.f : EaseOut((Age - .08f - .035f * Index) / .18f);
                GridButtons[Index]->SetRenderOpacity(Cell);
                GridButtons[Index]->SetVisibility(Cell < .99f ? EVisibility::HitTestInvisible : EVisibility::Visible);
            }

            const int32 Applied = SelectedLanguage();
            RefreshPlan(Applied);
            int32 Shown = Applied;
            // Pointer hover takes priority over the last keyboard focus.
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                if (GridButtons[Index]->HasKeyboardFocus()) Shown = Index;
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                if (GridButtons[Index]->IsHovered() || RailButtons[Index]->IsHovered()) Shown = Index;

            if (Shown != PreviewLanguage)
            {
                PreviewLanguage = Shown;
                FrontPage = 1 - FrontPage;
                PreviewPages[FrontPage]->SetContent(Transcript(Shown));
                PreviewAlpha = 0.f;
            }
            PreviewAlpha = bReducedMotion
                ? 1.f : FMath::Min(1.f, PreviewAlpha + Delta / PreviewSeconds);
            const float Previous = 1.f - PreviewAlpha;
            PreviewPages[FrontPage]->SetRenderOpacity(1.f - Previous * Previous);
            PreviewPages[1 - FrontPage]->SetRenderOpacity(Previous);
        }

        bool CloseExpanded()
        {
            if (!bExpanded) return false;
            if (bDesktop) SetDesktopOpen(false);
            else LanguageArea->SetExpanded(false);
            return true;
        }

        bool SupportsKeyboardFocus() const override { return bDesktop; }
        const FSlateBrush* GetFocusBrush() const override { return nullptr; }
        bool DesktopExpanded() const { return bDesktop && bExpanded; }
        bool DesktopHighlightsOtherLanguage() const { return DesktopHighlight != SelectedLanguage(); }
        float TargetHeight() const { return DesktopHeader + (bExpanded ? DesktopGrid : 0.f); }

        FString PreviewCode() const
        {
            if (!bExpanded) return {};
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                if (GridButtons[Index]->IsHovered()) return Languages[Index].Code;
            if (bDesktop) return Languages[DesktopHighlight].Code;
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                if (GridButtons[Index]->HasKeyboardFocus()) return Languages[Index].Code;
            return Languages[SelectedLanguage()].Code;
        }

        void SetDividerTick(float Tick, float CardOpacity)
        {
            const float LinearOpacity = 1.f - (1.f - .08f * CardOpacity) * (1.f - Tick);
            const float Alpha = FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(LinearOpacity);
            Divider->SetColorAndOpacity(Paper.CopyWithNewOpacity(FMath::Min(1.f, Alpha / FMath::Max(CardOpacity, .001f))));
        }

        FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
        {
            if (!bDesktop) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
            const auto Pressed = Event.GetKey();
            if (FFrontRoomsDesktopSettingsPadInput::DPadIndex(Pressed) != INDEX_NONE ||
                Pressed == EKeys::Gamepad_LeftStick_Up || Pressed == EKeys::Gamepad_LeftStick_Down ||
                Pressed == EKeys::Gamepad_LeftStick_Left || Pressed == EKeys::Gamepad_LeftStick_Right)
                return FReply::Handled();
            FIntPoint Move = FIntPoint::ZeroValue;
            if (Pressed == EKeys::Left || Pressed == EKeys::A) Move.X = -1;
            if (Pressed == EKeys::Right || Pressed == EKeys::D) Move.X = 1;
            if (Pressed == EKeys::Up || Pressed == EKeys::W) Move.Y = -1;
            if (Pressed == EKeys::Down || Pressed == EKeys::S) Move.Y = 1;
            if (Move != FIntPoint::ZeroValue)
            {
                if (!Event.IsRepeat() && !MoveDesktop(Move)) NavigateDesktop(Event.GetUserIndex(), Move.Y);
                return FReply::Handled();
            }
            if (Event.IsRepeat()) return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
            const auto Device = FrontRoomsTitleDevice(DesktopPlayer.Get(), EFrontRoomsTitleInput::Gamepad);
            const bool bNintendo = Device == FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
            const auto Confirm = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
            if (Pressed == EKeys::Enter || Pressed == EKeys::SpaceBar || Pressed == Confirm)
            {
                ChooseDesktop(DesktopHighlight);
                return FReply::Handled();
            }
            if (bExpanded && (Pressed == EKeys::Escape ||
                Pressed == (bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right)))
            {
                SetDesktopOpen(false);
                return FReply::Handled();
            }
            return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
        }

        FReply OnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event) override
        {
            return bDesktop && FFrontRoomsDesktopSettingsPadInput::IsStickAxis(Event.GetKey())
                ? FReply::Handled() : SCompoundWidget::OnAnalogValueChanged(Geometry, Event);
        }

        FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override
        {
            if (DesktopPad)
            {
                DesktopFocusUser = Event.GetUser();
                DesktopPad->Synchronize(Event.GetUser());
            }
            return SCompoundWidget::OnFocusReceived(Geometry, Event);
        }

        void OnFocusLost(const FFocusEvent& Event) override
        {
            SCompoundWidget::OnFocusLost(Event);
            if (bDesktop)
            {
                DesktopFocusUser.Reset();
                if (bExpanded) SetDesktopOpen(false);
                else Highlight(SelectedLanguage());
            }
        }

    private:
        TSharedPtr<SExpandableArea> LanguageArea;
        FArt Key, Plan, Charms[LanguageCount];
        FSlateBrush RailBrushes[LanguageCount];
        TSharedPtr<SImage> PlanImage;
        TSharedPtr<SButton> RailButtons[LanguageCount], GridButtons[LanguageCount];
        TSharedPtr<SHorizontalBox> RailRow;
        TSharedPtr<SBox> PreviewPages[2];
        TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        TFunction<void(const FString&)> OnChoose;
        TFunction<float()> Scale;
        FSimpleDelegate OnOpen;
        int32 PlanLanguage = INDEX_NONE;
        int32 PreviewLanguage = INDEX_NONE, FrontPage = 0;
        float PreviewAlpha = 0.f;
        double ExpansionChangedAt = -100.;
        bool bExpanded = false, bDesktop = false;
        int32 DesktopHighlight = 0;
        TSharedPtr<FFrontRoomsDesktopSettingsPadInput> DesktopPad;
        TOptional<uint32> DesktopFocusUser;
        float Height = 0.f, FromHeight = 0.f, WidestName = 0.f;
        FSimpleDelegate BeforeOpen;
        TWeakObjectPtr<APlayerController> DesktopPlayer;
        TSharedPtr<SBox> DesktopClip;
        TSharedPtr<SImage> Divider;
        double SwingAt[LanguageCount] = {};
        float SwingDegrees[LanguageCount] = {};
        double KeySwingAt = -10.;
        struct FFlight
        {
            FVector2D From, To;
            double Started = -10.;
            bool bToKey = false;

            float Age() const { return float(FPlatformTime::Seconds() - Started); }
            bool InAir() const { return Age() < (bToKey ? .42f : .36f); }

            float Travel() const
            {
                return FMath::Clamp((Age() - (bToKey ? .06f : 0.f)) / .36f, 0.f, 1.f);
            }

            float Tilt() const
            {
                return (To.X < From.X ? -12.f : 12.f) * FMath::Sin(UE_PI * Travel());
            }

            FVector2D Point() const
            {
                const float At = Age();
                if (bToKey && At < .06f) return From - FVector2D(0., 4. * FMath::Clamp(At / .06f, 0.f, 1.f));
                const float T = Travel();
                const float Eased = T < .5f ? 4.f * T * T * T : 1.f - FMath::Pow(-2.f * T + 2.f, 3.f) / 2.f;
                const FVector2D A = bToKey ? From - FVector2D(0., 4.) : From;
                return FMath::Lerp(A, To, Eased) - FVector2D(0., (bToKey ? 28. : 18.) * FMath::Sin(UE_DOUBLE_PI * Eased));
            }
        };
        FFlight Flights[LanguageCount];
        static const FSlateBrush* White() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }

        float StripLeft()
        {
            const auto Service = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const FText Word = FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("LANGUAGE"), FrontRoomsPhoneText::Language()));
            const auto Face = FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), 15.f);
            return 42.6f + FMath::Max(69.9f, float(Service->Measure(Word, Face).X));
        }

        bool MoveDesktop(FIntPoint Direction)
        {
            if (Direction.Y == 0)
            {
                Highlight(FMath::Clamp(DesktopHighlight + Direction.X, 0, LanguageCount - 1));
                return true;
            }
            if (!bExpanded) return false;
            const int32 Next = DesktopHighlight + 5 * Direction.Y;
            if (Next >= 0 && Next < LanguageCount)
            {
                Highlight(Next);
                return true;
            }
            SetDesktopOpen(false);
            return false;
        }

        void NavigateDesktop(uint32 User, int32 Y)
        {
            FSlateApplication::Get().NavigateFromWidget(User, SharedThis(this), {Y < 0 ? EUINavigation::Up : EUINavigation::Down});
        }

        static TOptional<FSlateRenderTransform> RotateDesktop(float Degrees)
        {
            if (FMath::IsNearlyZero(Degrees)) return {};
            return FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Degrees)));
        }

        static TOptional<FSlateRenderTransform> SwingDesktop(double Started, float Degrees)
        {
            const float Age = float(FPlatformTime::Seconds() - Started);
            if (FrontRoomsTouchDisplay::PrefersReducedMotion() || Age <= 0.f || Age > 1.5f) return {};
            return RotateDesktop(Degrees * FMath::Exp(-4.f * Age) * FMath::Sin(2.f * UE_TWO_PI * Age));
        }

        void KickDesktop(int32 Index, float Degrees, double At = FPlatformTime::Seconds())
        {
            SwingAt[Index] = At;
            SwingDegrees[Index] = Degrees;
        }

        void Highlight(int32 Index)
        {
            if (DesktopHighlight != Index && !Flights[Index].InAir()) KickDesktop(Index, 4.f);
            DesktopHighlight = Index;
        }

        FVector2D KeyCharm() { return FVector2D(StripLeft() - 5.2f, 18.28f); }

        FVector2D CharmHome(int32 Index)
        {
            const auto& Button = bExpanded ? GridButtons[Index] : RailButtons[Index];
            const FVector2D Local = GetCachedGeometry().AbsoluteToLocal(Button->GetCachedGeometry().GetAbsolutePosition());
            return bExpanded ? Local + FVector2D(8., 6.) : Local - FVector2D(CharmSilhouette(Index).X * .6f, 0.);
        }

        void ChooseDesktop(int32 Index)
        {
            const int32 Current = SelectedLanguage();
            if (Index == Current)
            {
                if (!bExpanded) SetDesktopOpen(true);
                else if (!Flights[Index].InAir()) KickDesktop(Index, 9.f);
                return;
            }
            if (!OnChoose) return;
            if (!FrontRoomsTouchDisplay::PrefersReducedMotion())
            {
                const double Now = FPlatformTime::Seconds();
                const FVector2D From = Flights[Index].InAir() ? Flights[Index].Point() : CharmHome(Index);
                const FVector2D HomeFrom = Flights[Current].InAir() ? Flights[Current].Point() : KeyCharm();
                Flights[Index] = {From, KeyCharm(), Now, true};
                Flights[Current] = {HomeFrom, CharmHome(Current), Now, false};
                KeySwingAt = Now + .42;
                KickDesktop(Index, 9.f, KeySwingAt);
                KickDesktop(Current, 4.f, Now + .36);
            }
            OnChoose(Languages[Index].Code);
            Highlight(Index);
        }

        int32 HoverLanguage() const
        {
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                if (RailButtons[Index]->IsHovered()) return Index;
            return DesktopHighlight;
        }

        float NameWidth(int32 Index)
        {
            const auto Service = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            return float(Service->Measure(Languages[Index].Name, Font(Languages[Index].NameFace, 15.f)).X);
        }

        float HoverNameRight() const
        {
            return float(GetCachedGeometry().GetLocalSize().X) - float(RailRow->GetDesiredSize().X) - 16.f;
        }

        bool HoverNameFits(int32 Index)
        {
            return HoverNameRight() - NameWidth(Index) >= StripLeft() + 89.2f + NameWidth(SelectedLanguage());
        }

        int32 KeyNameLanguage()
        {
            const int32 Hovered = HoverLanguage();
            return !bExpanded && !HoverNameFits(Hovered) ? Hovered : SelectedLanguage();
        }

        void SetDesktopOpen(bool bOpen)
        {
            if (bOpen == bExpanded) return;
            if (bOpen) BeforeOpen.ExecuteIfBound();
            FromHeight = Height;
            bExpanded = bOpen;
            if (DesktopFocusUser.IsSet()) DesktopPad->Synchronize(DesktopFocusUser.GetValue());
            ExpansionChangedAt = FPlatformTime::Seconds();
            if (bOpen) DesktopClip->SetVisibility(EVisibility::SelfHitTestInvisible);
            else Highlight(SelectedLanguage());
            ApplyDesktopMotion();
        }

        void ApplyDesktopMotion()
        {
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const float Age = float(FPlatformTime::Seconds() - ExpansionChangedAt);
            const auto Ease = [](float Progress)
            {
                const float Left = 1.f - FMath::Clamp(Progress, 0.f, 1.f);
                const float Square = Left * Left;
                return 1.f - Square * Square;
            };
            const float T = FMath::Clamp((Age - .12f) / .22f, 0.f, 1.f);
            const float InOut = T < .5f ? 4.f * T * T * T : 1.f - FMath::Pow(-2.f * T + 2.f, 3.f) / 2.f;
            Height = bReduced ? (bExpanded ? DesktopGrid : 0.f)
                : bExpanded ? FMath::Lerp(FromHeight, DesktopGrid, Ease(Age / (.26f + DesktopGrid / 1500.f)))
                : FromHeight * (1.f - InOut);
            DesktopClip->SetHeightOverride(Height);
            if (!bExpanded && Height <= 0.f) DesktopClip->SetVisibility(EVisibility::Collapsed);

            const float Rail = bExpanded ? (bReduced ? 0.f : 1.f - FMath::Clamp(Age / .08f, 0.f, 1.f))
                : (bReduced ? 1.f : Ease((Age - .20f) / .12f));
            RailRow->SetRenderOpacity(Rail);
            RailRow->SetVisibility(Rail <= 0.f ? EVisibility::Hidden : Rail < .99f ? EVisibility::HitTestInvisible : EVisibility::SelfHitTestInvisible);
            if (!bExpanded && Height <= 0.f) return;
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                const float Cell = bExpanded
                    ? (bReduced ? 1.f : Ease((Age - .08f - .035f * Index) / .18f))
                    : (bReduced ? 0.f : 1.f - FMath::Clamp((Age - .006f * (LanguageCount - 1 - Index)) / .06f, 0.f, 1.f));
                GridButtons[Index]->SetRenderOpacity(Cell);
                GridButtons[Index]->SetVisibility(Cell < .99f ? EVisibility::HitTestInvisible : EVisibility::Visible);
            }
        }

        float GridNamePoints() const
        {
            const float Width = float(GetCachedGeometry().GetLocalSize().X);
            const float CellWidth = ((Width > 0.f ? Width : 1026.f) - 24.f) / 5.f;
            const float NameRoom = CellWidth + 8.f - (8.f + 38.4f + 6.f) - 6.f;
            const float Pixels = WidestName > 0.f ? FMath::Clamp(FMath::FloorToFloat(20.f * NameRoom / WidestName), 10.f, 19.f) : 19.f;
            return Pixels * .75f;
        }

        TSharedRef<SWidget> DesktopCharm(int32 Index, bool bGrid)
        {
            const FText Words = FText::FromString(bGrid ? Languages[Index].Name : Languages[Index].Token);
            const auto Bounds = CharmSilhouette(Index);
            const float Width = Bounds.Y - Bounds.X;
            const float LabelCentre = (Bounds.Z < 44.f ? 26.9f : (6.2f + Bounds.Z) * .5f) * .6f;
            const auto Glyph = SNew(SBox).WidthOverride(bGrid ? 38.4f : Width * .6f).HeightOverride(43.2f)
            [
                SNew(SImage).Image(bGrid ? &Charms[Index].Brush : &RailBrushes[Index])
                    .ColorAndOpacity_Lambda([this, Index]
                    {
                        if (Flights[Index].InAir()) return FLinearColor::White.CopyWithNewOpacity(.16f);
                        return FLinearColor::White.CopyWithNewOpacity(Index == SelectedLanguage() ? .16f : 1.f);
                    })
                    .RenderTransformPivot(FVector2D(bGrid ? .5 : (32.f - Bounds.X) / Width, 6.2 / 72.))
                    .RenderTransform_Lambda([this, Index]
                    {
                        if (Index == SelectedLanguage() || Flights[Index].InAir()) return TOptional<FSlateRenderTransform>();
                        return SwingDesktop(SwingAt[Index], SwingDegrees[Index]);
                    })
            ];
            TSharedPtr<SButton>& Button = bGrid ? GridButtons[Index] : RailButtons[Index];
            return SAssignNew(Button, SButton)
                .Tag(bGrid ? FName(*FString::Printf(TEXT("FrontRooms.Language.Grid.%s"), Languages[Index].Code)) :
                    FName(*FString::Printf(TEXT("FrontRooms.Language.Rail.%s"), Languages[Index].Code)))
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder")))
                .ContentPadding(0.f).IsFocusable(false)
                .OnHovered_Lambda([this, Index]
                {
                    if (!Flights[Index].InAir()) KickDesktop(Index, 4.f);
                })
                .OnClicked_Lambda([this, Index]
                {
                    ChooseDesktop(Index);
                    return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
                })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(bGrid ? 8.f : 0.f, bGrid ? 6.f : 0.f, 6.f, 0.f)[Glyph]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, bGrid ? 14.f : LabelCentre - 10.4f, 0.f, 0.f)
                [
                    SNew(SBox).VAlign(VAlign_Center).HeightOverride(bGrid ? 26.f : 20.8f)
                    [
                        SNew(STextBlock).Text(Words)
                            .Font_Lambda([this, Index, bGrid] { return Font(Languages[Index].NameFace, bGrid ? GridNamePoints() : 9.75f); })
                            .ColorAndOpacity_Lambda([this, Index, bGrid]
                            {
                                if (Index == SelectedLanguage()) return Paper.CopyWithNewOpacity(bGrid ? .55f : .16f);
                                return Paper.CopyWithNewOpacity(Index == DesktopHighlight ? 1.f : bGrid ? .75f : .8f);
                            })
                    ]
                ]
            ];
        }

        TSharedRef<SWidget> MakeDesktop()
        {
            const auto Grid = SNew(SUniformGridPanel);
            for (int32 Index = 0; Index < LanguageCount; ++Index)
                WidestName = FMath::Max(WidestName, FMath::CeilToFloat(NameWidth(Index)));
            SAssignNew(RailRow, SHorizontalBox);
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                RailRow->AddSlot().AutoWidth().Padding(0.f, 0.f, Index == LanguageCount - 1 ? 0.f : 10.f, 0.f)
                    [DesktopCharm(Index, false)];
                Grid->AddSlot(Index % 5, Index / 5)[SNew(SBox).HeightOverride(60.f)[DesktopCharm(Index, true)]];
            }

            const auto FlyingCharms = SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible);
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                FlyingCharms->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([this, Index]
                {
                    const FVector2D At = Flights[Index].Point();
                    return FMargin(float(At.X), float(At.Y), 38.4f, 43.2f);
                })
                [
                    SNew(SImage).Image(&Charms[Index].Brush)
                        .Tag(*FString::Printf(TEXT("FrontRooms.Language.CharmFlight.%s"), Languages[Index].Code))
                        .RenderTransformPivot(FVector2D(.5, 6.2 / 72.))
                        .RenderTransform_Lambda([this, Index]
                        {
                            return FrontRoomsTouchDisplay::PrefersReducedMotion()
                                ? TOptional<FSlateRenderTransform>() : RotateDesktop(Flights[Index].Tilt());
                        })
                        .Visibility_Lambda([this, Index]
                        {
                            return Flights[Index].InAir() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                        })
                ];
            }
            return SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SBox).HeightOverride(DesktopHeader)
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot()
                            [
                                SNew(SButton).Tag(TEXT("FrontRooms.Language.Menu")).IsFocusable(false)
                                    .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder")))
                                    .ContentPadding(0.f).OnClicked_Lambda([this]
                                    {
                                        SetDesktopOpen(!bExpanded);
                                        return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
                                    })
                            ]
                            + SOverlay::Slot()
                            [
                                SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible)
                                + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(24.f, 0.f, 104.f, DesktopHeader))
                                [
                                    SNew(SBox).VAlign(VAlign_Center)
                                    [
                                        SNew(STextBlock).Text_Lambda([]
                                        {
                                            return FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("LANGUAGE"), FrontRoomsPhoneText::Language()));
                                        })
                                        .Font_Lambda([] { return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), 15.f); })
                                        .ColorAndOpacity(Paper)
                                    ]
                                ]
                                + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset_Lambda([this]
                                {
                                    return FMargin(StripLeft() + 9.2f, 11.2f, 48.f, 21.6f);
                                })
                                [
                                    SNew(SImage).Tag(TEXT("FrontRooms.Language.Key")).Image(&Key.Brush)
                                        .RenderTransformPivot(FVector2D(.1, .5))
                                        .RenderTransform_Lambda([this] { return SwingDesktop(KeySwingAt, 3.f); })
                                ]
                                + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset_Lambda([this]
                                {
                                    return FMargin(StripLeft() - 5.2f, 18.28f, 38.4f, 43.2f);
                                })
                                [
                                    SNew(SImage).Tag(TEXT("FrontRooms.Language.KeyCharm"))
                                        .Image_Lambda([this] { return &Charms[SelectedLanguage()].Brush; })
                                        .RenderTransformPivot(FVector2D(.5, 6.2 / 72.))
                                        .RenderTransform_Lambda([this]
                                        {
                                            const int32 Index = SelectedLanguage();
                                            return SwingDesktop(SwingAt[Index], SwingDegrees[Index]);
                                        })
                                        .ColorAndOpacity_Lambda([this]
                                        {
                                            return FLinearColor::White.CopyWithNewOpacity(Flights[SelectedLanguage()].InAir() ? 0.f : 1.f);
                                        })
                                ]
                                + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset_Lambda([this]
                                {
                                    return FMargin(StripLeft() + 73.2f, 0.f, 185.f, DesktopHeader);
                                })
                                [
                                    SNew(SBox).VAlign(VAlign_Center)
                                    [
                                        SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Languages[KeyNameLanguage()].Name); })
                                            .Font_Lambda([this] { return Font(Languages[KeyNameLanguage()].NameFace, 15.f); })
                                            .ColorAndOpacity_Lambda([this]
                                            {
                                                const float Since = Flights[SelectedLanguage()].Age();
                                                return Paper.CopyWithNewOpacity(FMath::Clamp((Since - .42f) / .12f, 0.f, 1.f));
                                            })
                                    ]
                                ]
                                + SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset_Lambda([this]
                                {
                                    const float Width = NameWidth(HoverLanguage()) + 4.f;
                                    return FMargin(HoverNameRight() - Width, 0.f, Width, DesktopHeader);
                                })
                                [
                                    SNew(SBox).VAlign(VAlign_Center)
                                    [
                                        SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Languages[HoverLanguage()].Name); })
                                            .Font_Lambda([this] { return Font(Languages[HoverLanguage()].NameFace, 15.f); })
                                            .ColorAndOpacity(Paper.CopyWithNewOpacity(.8f))
                                            .Visibility_Lambda([this]
                                            {
                                                const int32 Hovered = HoverLanguage();
                                                return !bExpanded && Hovered != SelectedLanguage() && HoverNameFits(Hovered)
                                                    ? EVisibility::HitTestInvisible : EVisibility::Hidden;
                                            })
                                    ]
                                ]
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 18.28f, 0.f, 0.f)
                            [RailRow.ToSharedRef()]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SAssignNew(DesktopClip, SBox).Clipping(EWidgetClipping::ClipToBoundsAlways)
                            .HeightOverride(0.f).Visibility(EVisibility::Collapsed).VAlign(VAlign_Top)
                        [SNew(SBox).HeightOverride(DesktopGrid).Padding(16.f, 0.f, 8.f, 14.f)[Grid]]
                    ]
                ]
                + SOverlay::Slot()
                [
                    // The flight paints over both layouts and never determines the row height.
                    SNew(SBox).WidthOverride(0.f).HeightOverride(0.f)[FlyingCharms]
                ]
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                [
                    SNew(SBox).WidthOverride(4.f).HeightOverride(DesktopHeader).Visibility(EVisibility::HitTestInvisible)
                    [
                        SNew(SImage).Tag(TEXT("FrontRooms.Pause.Row.FocusRail")).Image(White()).ColorAndOpacity_Lambda([this]
                        {
                            return Accent.CopyWithNewOpacity(HasAnyUserFocus().IsSet() || HasFocusedDescendants() ? 1.f : FMath::Min(1.f, 4.f * Height / DesktopGrid));
                        })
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

        void RefreshPlan(int32 Applied)
        {
            if (Applied == PlanLanguage) return;
            Plan.SetTexture(FrontRoomsStationPlanArt::Load(Languages[Applied].Code, true,
                FrontRoomsStationPlanArt::ELayer::Albedo));
            PlanLanguage = Applied;
            if (PlanImage) PlanImage->Invalidate(EInvalidateWidgetReason::Paint);
        }

        FSlateFontInfo Font(const TCHAR* Name, float Size)
        {
            const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Name);
            if (!Fonts.Contains(Path))
            {
                auto& Face = Fonts.Add(Path);
                if (FPaths::FileExists(Path))
                    Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            }
            const auto& Face = Fonts.FindChecked(Path);
            return Face ? FSlateFontInfo(Face, Size) : FCoreStyle::GetDefaultFontStyle(TEXT("Normal"), Size);
        }

        TSharedRef<SWidget> Choice(int32 Index, bool bGrid)
        {
            const FLanguage& Language = Languages[Index];
            TSharedRef<STextBlock> Name = SNew(STextBlock)
                .Text(FText::FromString(bGrid ? Language.Name : Language.Token))
                .Font_Lambda([this, Face = Language.NameFace, bGrid]
                {
                    return Font(Face, Scale ? (bGrid ? 11.5f : 11.f) * .75f * Scale() : bGrid ? 10.f : 8.f);
                })
                .ColorAndOpacity_Lambda([this, Index]
                {
                    return Paper.CopyWithNewOpacity(Scale && Index == SelectedLanguage() ? .42f : 1.f);
                })
                .WrapTextAt(Scale ? 0.f : bGrid ? 71.f : 0.f);
            TSharedRef<SWidget> Art = SNew(SBox)
                .WidthOverride_Lambda([this, bGrid] { return FOptionalSize(Scale ? 32.f * Scale() : bGrid ? 29.f : 21.f); })
                .HeightOverride_Lambda([this, bGrid] { return FOptionalSize(Scale ? 36.f * Scale() : bGrid ? 32.625f : 23.625f); })
                [
                    SNew(SImage).Image(&Charms[Index].Brush).ColorAndOpacity_Lambda([this, Index]
                    {
                        return FLinearColor::White.CopyWithNewOpacity(Index == SelectedLanguage() ? (Scale ? .42f : .16f) : 1.f);
                    })
                ];

            TSharedRef<SWidget> Content = bGrid
                ? StaticCastSharedRef<SWidget>(SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 2, 0)[Art]
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Name])
                : StaticCastSharedRef<SWidget>(SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Art]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Name]);

            TSharedPtr<SButton>& Button = bGrid ? GridButtons[Index] : RailButtons[Index];
            return SAssignNew(Button, SButton)
                .ButtonStyle(Scale ? &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder"))
                    : &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("Button")))
                .Tag(bGrid ? FName(*FString::Printf(TEXT("FrontRooms.Language.Grid.%s"), Language.Code)) : NAME_None)
                .ContentPadding(FMargin(0)).ToolTipText(FText::FromString(Language.Name))
                .OnClicked_Lambda([this, Index]
                {
                    if (OnChoose && Index != SelectedLanguage()) OnChoose(Languages[Index].Code);
                    return FReply::Handled();
                })[Content];
        }

        TSharedRef<SWidget> Transcript(int32 Index)
        {
            const FLanguage& Language = Languages[Index];
            TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
            bool bFirst = true;
            for (const auto& Line : FrontRoomsPhonePlanText::StationPrint(true))
            {
                if (Line.bGlow || Line.bRepeatsHeading) continue;
                FString Text = FrontRoomsPhoneText::Translate(Line.English, Language.Code);
                if (Line.bHeading) Text = Text.ToUpper();
                Lines->AddSlot().AutoHeight().Padding(0, Line.bHeading && !bFirst ? 4.f : 0.f, 0, 2.f)
                [
                    SNew(STextBlock)
                    .Tag(bFirst ? FName(*FString::Printf(TEXT("FrontRooms.Language.Preview.%s"), Language.Code)) : NAME_None)
                    .Text(FText::FromString(MoveTemp(Text))).ColorAndOpacity(Paper)
                    .Font(Font(Line.bHeading ? Language.Mono : Language.Serif, Line.bHeading ? 7.f : 10.f))
                    .AutoWrapText(true)
                ];
                bFirst = false;
            }
            return Lines;
        }
    };
}

TSharedRef<SWidget> FrontRoomsLanguageSettings::CreateDesktop(APlayerController& Player,
    TFunction<void(const FString&)> OnChoose, FSimpleDelegate BeforeOpen)
{
    return SNew(SFrontRoomsLanguageSettings).Desktop(true).Player(&Player)
        .OnChoose(MoveTemp(OnChoose)).BeforeOpen(MoveTemp(BeforeOpen));
}

bool FrontRoomsLanguageSettings::DesktopExpanded(const SWidget& Widget)
{
    return Widget.GetTag() == TEXT("FrontRooms.Pause.Row.Language") &&
        static_cast<const SFrontRoomsLanguageSettings&>(Widget).DesktopExpanded();
}

bool FrontRoomsLanguageSettings::DesktopHighlightsOtherLanguage(const SWidget& Widget)
{
    return Widget.GetTag() == TEXT("FrontRooms.Pause.Row.Language") &&
        static_cast<const SFrontRoomsLanguageSettings&>(Widget).DesktopHighlightsOtherLanguage();
}

bool FrontRoomsLanguageSettings::CloseDesktop(SWidget& Widget)
{
    return DesktopExpanded(Widget) && static_cast<SFrontRoomsLanguageSettings&>(Widget).CloseExpanded();
}

FString FrontRoomsLanguageSettings::PreviewLanguage(const SWidget& Widget)
{
    return DesktopExpanded(Widget) ? static_cast<const SFrontRoomsLanguageSettings&>(Widget).PreviewCode() : FString();
}

float FrontRoomsLanguageSettings::TargetHeight(const SWidget& Widget)
{
    return static_cast<const SFrontRoomsLanguageSettings&>(Widget).TargetHeight();
}

void FrontRoomsLanguageSettings::SetDividerTick(SWidget& Widget, float Tick, float CardOpacity)
{
    static_cast<SFrontRoomsLanguageSettings&>(Widget).SetDividerTick(Tick, CardOpacity);
}

TSharedRef<SWidget> FrontRoomsLanguageSettings::Create(TFunction<void(const FString&)> OnChoose,
    TFunction<bool()>* CloseExpanded, TFunction<float()> HandheldScale, FSimpleDelegate OnOpen,
    TFunction<FString()>* ReadPreview)
{
    TSharedRef<SFrontRoomsLanguageSettings> Settings = SNew(SFrontRoomsLanguageSettings)
        .OnChoose(MoveTemp(OnChoose)).HandheldScale(MoveTemp(HandheldScale)).OnOpen(MoveTemp(OnOpen));
    if (CloseExpanded)
    {
        *CloseExpanded = [Settings = TWeakPtr<SFrontRoomsLanguageSettings>(Settings)]
        {
            const auto Widget = Settings.Pin();
            return Widget && Widget->CloseExpanded();
        };
    }
    if (ReadPreview)
    {
        *ReadPreview = [Settings = TWeakPtr<SFrontRoomsLanguageSettings>(Settings)]
        {
            const auto Widget = Settings.Pin();
            return Widget ? Widget->PreviewCode() : FString();
        };
    }
    return Settings;
}
