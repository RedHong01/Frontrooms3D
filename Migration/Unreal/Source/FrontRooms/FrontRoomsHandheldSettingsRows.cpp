#include "FrontRoomsHandheldSettingsRows.h"

#include "Brushes/SlateNoResource.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsHandheldSettingsFrame.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Types/ISlateMetaData.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsLayout.hpp"

namespace FrontRoomsHandheldSettingsRows
{
    namespace
    {
        namespace Model = frontrooms::migration::handheld_settings;
        constexpr float GrowSeconds = .24f, CloseFadeSeconds = .09f, FoldSeconds = .18f;
        constexpr float RevealAt = .09f, RevealSeconds = .18f, ReducedSeconds = .12f;
        const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
        const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(244, 223, 59));

        struct FOptionNote
        {
            FText Text;
            int32 Value;
            TWeakPtr<SWidget> Anchor;
            double Proportion;
        };

        class FSettingDetails final : public ISlateMetaData
        {
        public:
            SLATE_METADATA_TYPE(FSettingDetails, ISlateMetaData);

            TArray<FOptionNote> Notes;
            TSharedPtr<SWidget> FrameTrace;
            FText DefaultName;
            TFunction<int32()> Read;
            int32 Default = INDEX_NONE;
            bool bSwitch = false;
        };

        FText Local(const FText& Text)
        {
            return FText::FromString(FrontRoomsPhoneText::Translate(Text.ToString(), FrontRoomsPhoneText::Language()));
        }

        const FButtonStyle& LabelButton()
        {
            static const FButtonStyle Style = []()
            {
                FSlateBrush Blank;
                Blank.DrawAs = ESlateBrushDrawType::NoDrawType;
                return FButtonStyle().SetNormal(Blank).SetHovered(Blank).SetPressed(Blank).SetDisabled(Blank)
                    .SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
            }();
            return Style;
        }

        FSlateFontInfo ReadingFont(float Size, bool bMono = false)
        {
            const FString Language = FrontRoomsPhoneText::Language();
            const TCHAR* File = bMono ? TEXT("IBMPlexMono-Regular.ttf") : TEXT("SourceSerif4-Variable.ttf");
            if (Language == TEXT("zh-Hans")) File = bMono ? TEXT("NotoSansSC-Regular.ttf") : TEXT("NotoSerifSC-Regular.ttf");
            else if (Language == TEXT("zh-Hant")) File = bMono ? TEXT("NotoSansTC-Regular.otf") : TEXT("NotoSerifTC-Regular.otf");
            else if (Language == TEXT("ja")) File = bMono ? TEXT("NotoSansJP-Regular.otf") : TEXT("NotoSerifJP-Regular.otf");
            else if (Language == TEXT("ko")) File = bMono ? TEXT("NotoSansKR-Regular.otf") : TEXT("NotoSerifKR-Regular.otf");

            static TMap<FString, TSharedPtr<const FCompositeFont>> Faces;
            auto* Font = Faces.Find(File);
            if (!Font)
            {
                const FString Path = FPaths::ConvertRelativePathToFull(
                    FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
                if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
                Font = &Faces.Add(File,
                    MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
            }
            return FSlateFontInfo(*Font, Size);
        }
    }

    class SSettingRow;

    class FGroup
    {
    public:
        explicit FGroup(APlayerController& InPlayer) : Player(&InPlayer) {}

        float Scale() const
        {
            if (Frame == GFrameCounter) return SlatePerPoint;
            Frame = GFrameCounter;
            const auto* PC = Player.Get();
            int32 W = 0, H = 0;
            if (PC) PC->GetViewportSize(W, H);
            const auto* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
            const auto* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
            const auto Widget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
            if (H > 0 && Widget)
            {
                const auto Shape = FrontRoomsTouchDisplay::Query({double(W), double(H)});
                const auto Row = LayoutAnchor.Pin();
                if (Row && Row->GetCachedGeometry().GetLocalSize().GetMin() > 0.)
                {
                    const float ViewportScale = Row->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
                    if (ViewportScale > 0.f) SlatePerPoint = Shape.PixelsPerPoint / ViewportScale;
                }
                else
                {
                    const auto Geometry = Widget->GetCachedGeometry().GetLocalSize();
                    if (Geometry.Y > 0. && Shape.Points.Y > 0.) SlatePerPoint = float(Geometry.Y / Shape.Points.Y);
                }
            }
            return SlatePerPoint;
        }

        bool CanOpenCompactPhonePreview() const
        {
            const auto* Owner = Player.Get();
            return OpenPhonePreview && Owner && !FrontRoomsHandheldSettingsFrame::WantsHandheldPreview(*Owner);
        }

        void PreviewPhone(FName Tag) const
        {
            if (!CanOpenCompactPhonePreview()) return;
            if (const auto* Owner = Player.Get())
                FrontRoomsMobileHaptics::Play(Owner->GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
            OpenPhonePreview(Tag);
        }

        TWeakPtr<SSettingRow> Expanded;
        TWeakPtr<SWidget> LayoutAnchor;
        TFunction<bool()> CloseSibling;
        TFunction<void(FName)> OpenPhonePreview;

    private:
        TWeakObjectPtr<APlayerController> Player;
        mutable uint64 Frame = MAX_uint64;
        mutable float SlatePerPoint = 1.f;
    };

    class SSettingRow final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSettingRow) : _FixedValueWidth(0.f) {}
            SLATE_ARGUMENT(TSharedPtr<FGroup>, Group)
            SLATE_ARGUMENT(FText, Name)
            SLATE_ARGUMENT(FText, Description)
            SLATE_ARGUMENT(float, FixedValueWidth)
            SLATE_ARGUMENT(FName, ActiveTag)
            SLATE_DEFAULT_SLOT(FArguments, Value)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Group = Args._Group;
            Name = Args._Name;
            Description = Args._Description;
            ActiveTag = Args._ActiveTag;
            const auto PartTag = [this](const TCHAR* Part)
            {
                return ActiveTag.IsNone() ? NAME_None : FName(*(ActiveTag.ToString() + Part));
            };
            const auto Value = Args._Value.Widget;
            Details = Value->GetMetaData<FSettingDetails>();
            const auto ValueBox = SNew(SBox)
                .WidthOverride_Lambda([Group = Group, Width = Args._FixedValueWidth]
                {
                    return Width > 0.f ? FOptionalSize(Width * Group->Scale()) : FOptionalSize();
                })
                .HAlign(HAlign_Right).VAlign(VAlign_Center)[Value];
            const auto Caption = SNew(STextBlock).Text_Lambda([this] { return Local(Name); })
                .Font_Lambda([this]
                {
                    return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(),
                        (17.f + 6.8f * HeightFraction) * .75f * Group->Scale());
                })
                .ColorAndOpacity(Paper).Clipping(EWidgetClipping::ClipToBounds);
            const auto Head = SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, 9.f, 0.f)
                [
                    SNew(SButton).Tag(PartTag(TEXT(".Caption"))).ButtonStyle(&LabelButton()).OnClicked(this, &SSettingRow::Toggle)
                        .ContentPadding(0.f).VAlign(VAlign_Center).HAlign(HAlign_Left)
                        .Visibility(Description.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Visible)
                        [Caption]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ValueBox];
            const auto SecondLine = SNew(SOverlay)
                + SOverlay::Slot().VAlign(VAlign_Top).Padding(0.f, 4.f, 0.f, 0.f)
                [
                    SAssignNew(Detail, STextBlock).Tag(PartTag(TEXT(".Detail"))).Text_Lambda([this] { return Local(Description); })
                        .Font_Lambda([this] { return ReadingFont(14.f * .75f * Group->Scale()); })
                        .WrapTextAt_Lambda([this, ValueBox]
                        {
                            const float Width = float(GetCachedGeometry().GetLocalSize().X);
                            if (Width < 1.f) return 0.f;
                            const float Scale = Group->Scale();
                            if (FrameTrace) return FMath::Max(160.f * Scale, .48f * Width);
                            const float Values = Details ? float(ValueBox->GetDesiredSize().X) : 0.f;
                            return FMath::Max(160.f * Scale, Width - Values - 28.f * Scale);
                        })
                        .ColorAndOpacity(Paper.CopyWithNewOpacity(.88f))
                        .Visibility(EVisibility::HitTestInvisible).RenderOpacity(0.f)
                ];
            if (Details)
            {
                const auto Notes = SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible);
                SecondLine->AddSlot()[Notes];
                AddNotes(*Notes);
                FrameTrace = Details->FrameTrace;
                if (FrameTrace)
                {
                    FrameTrace->SetRenderOpacity(0.f);
                    SecondLine->AddSlot()[FrameTrace.ToSharedRef()];
                }
            }
            if (ActiveTag == TEXT("FrontRooms.Pause.PhoneTextSize") || ActiveTag == TEXT("FrontRooms.Pause.PhoneScreen") ||
                ActiveTag == TEXT("FrontRooms.Pause.PhoneMapArrow"))
            {
                SecondLine->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
                [
                    SNew(SBox).Padding_Lambda([this]
                    {
                        return FMargin(0.f, 0.f, 0.f, (StacksPreviewLabel() ? 24.5f : 2.5f) * Group->Scale());
                    })
                    [
                        SAssignNew(Preview, SButton).Tag(PartTag(TEXT(".Preview")))
                            .ButtonStyle(&LabelButton()).ContentPadding(0.f)
                            .TouchMethod(EButtonTouchMethod::PreciseTap).ClickMethod(EButtonClickMethod::PreciseClick)
                            .Visibility_Lambda([this]
                            {
                                if (!Group->CanOpenCompactPhonePreview()) return EVisibility::Collapsed;
                                return bOpen && PreviewOpacity > .01f ? EVisibility::Visible : EVisibility::HitTestInvisible;
                            })
                            .OnClicked_Lambda([this]
                            {
                                if (bOpen && PreviewOpacity > .01f) Group->PreviewPhone(ActiveTag);
                                return FReply::Handled();
                            })
                            [
                                SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(18.f * Group->Scale()); })
                                    .VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                        .Text_Lambda([] { return Local(FText::FromString(TEXT("TAP HERE TO SEE IT FULL SCREEN"))); })
                                        .Font_Lambda([this] { return ReadingFont(11.f * .75f * Group->Scale(), true); })
                                        .ColorAndOpacity_Lambda([this]
                                        {
                                            return Paper.CopyWithNewOpacity(Preview && Preview->IsPressed() ? 1.f : .75f);
                                        })
                                ]
                            ]
                    ]
                ];
                Preview->SetRenderOpacity(0.f);
            }
            ChildSlot
            [
                SNew(SBox).Clipping(EWidgetClipping::ClipToBounds)
                    .HeightOverride_Lambda([this]
                    {
                        const float Rest = Model::RowHeight * Group->Scale();
                        return FOptionalSize(Rest + HeightFraction * SecondLineHeight());
                    })
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(Model::RowHeight * Group->Scale()); })
                            [Head]
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
                        [
                            SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(SecondLineHeight()); })
                                [SecondLine]
                        ]
                    ]
                    + SOverlay::Slot().VAlign(VAlign_Bottom)
                    [
                        SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(Group->Scale()); })
                            .Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Tag(TEXT("FrontRooms.Pause.HandheldDivider"))
                                .Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                                .ColorAndOpacity(Paper.CopyWithNewOpacity(FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.08f)))
                        ]
                    ]
                ]
            ];
        }

        int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
        {
            if (HeightFraction <= 0.f)
                return SCompoundWidget::OnPaint(Args, Geometry, Cull, Elements, Layer, Style, bParentEnabled);

            const float Scale = Group->Scale();
            const float Gutter = Model::ListClipGutter * Scale;
            const auto Size = Geometry.GetLocalSize();
            const float Opacity = Style.GetColorAndOpacityTint().A;
            const auto* Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            const auto Paint = [&](float Width, const FLinearColor& Color)
            {
                const auto Rect = Geometry.ToPaintGeometry(FVector2D(Width, Size.Y),
                    FSlateLayoutTransform(FVector2D(-Gutter, 0.f)));
                FSlateDrawElement::MakeBox(Elements, Layer, Rect, Brush, ESlateDrawEffect::None, Color);
            };
            Paint(float(Size.X) + Gutter, Paper.CopyWithNewOpacity(.07f * FMath::Min(1.f, HeightFraction * 1.5f) * Opacity));
            Paint(4.f * Scale, Accent.CopyWithNewOpacity(FMath::Min(1.f, HeightFraction * 4.f) * Opacity));
            return SCompoundWidget::OnPaint(Args, Geometry, Cull, Elements, Layer + 1, Style, bParentEnabled);
        }

        FName GetActiveTag() const { return ActiveTag; }

        bool Collapse()
        {
            if (!bOpen) return false;
            Group->Expanded.Reset();
            SetOpen(false);
            return true;
        }

    private:
        bool StacksPreviewLabel() const
        {
            if (!Preview || !DefaultText || !Group->CanOpenCompactPhonePreview()) return false;
            const float Width = float(GetCachedGeometry().GetLocalSize().X);
            return Width > 0.f && Preview->GetDesiredSize().X + DefaultText->GetDesiredSize().X
                + 24.f * Group->Scale() > Width;
        }

        float SecondLineHeight() const
        {
            const float Scale = Group->Scale();
            constexpr float Rest = Model::RowHeight;
            constexpr float SentencePitch = .905f, TapHeight = 18.f, DefaultY = 32.5f;
            float SentenceBlock = 0.f, SentenceBottom = 0.f;
            if (!Description.IsEmpty())
            {
                const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
                const float LayoutScale = GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
                const float OneLine = Measure->GetMaxCharacterHeight(Detail->GetFont(), LayoutScale) / (LayoutScale * Scale);
                const float Wrapped = float(Detail->GetDesiredSize().Y) / Scale;
                // Measure the block at the authored line pitch while keeping the existing Slate glyph placement.
                SentenceBlock = FMath::CeilToFloat(OneLine + FMath::Max(0.f, Wrapped - OneLine) * SentencePitch);
                SentenceBottom = Wrapped + 4.f / Scale;
            }
            if (!Preview || !Group->CanOpenCompactPhonePreview())
            {
                const float Target = SentenceBlock <= Rest + .5f ? Rest : SentenceBlock + 13.f;
                return Scale * FMath::Max(Target, SentenceBottom);
            }

            const float ExtraTapLine = StacksPreviewLabel() ? TapHeight + 4.f : 0.f;
            const float CompactHeight = 4.f + SentenceBlock + 4.f + ExtraTapLine + 7.f + (Rest - DefaultY);
            const float ContentHeight = SentenceBottom + ExtraTapLine + TapHeight + 2.5f;
            return Scale * FMath::Max3(Rest, FMath::CeilToFloat(CompactHeight), ContentHeight);
        }

        void AddNotes(SConstraintCanvas& Canvas)
        {
            for (const auto& Note : Details->Notes)
            {
                if (Note.Text.IsEmpty()) continue;
                const auto Widget = SNew(STextBlock)
                    .Text_Lambda([Text = Note.Text] { return Local(Text); })
                    .Font_Lambda([this] { return ReadingFont(11.f * .75f * Group->Scale(), true); })
                    .ColorAndOpacity_Lambda([this, Number = Note.Value]
                    {
                        const bool bSelected = Details->Read() == Number;
                        return Paper.CopyWithNewOpacity(Details->bSwitch ? (bSelected ? .8f : 0.f)
                            : bSelected ? .95f : .5f);
                    })
                    .Visibility(EVisibility::HitTestInvisible).RenderOpacity(0.f);
                NotesWidgets.Add(Widget);
                const bool bRight = Details->bSwitch;
                const auto Text = SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Widget]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f, 0.f, 0.f)
                    [
                        SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(Group->Scale()); })
                            .Visibility(!bRight && Note.Value == Details->Default
                                ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
                        [
                            SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                                .ColorAndOpacity_Lambda([Widget]
                                {
                                    return Paper.CopyWithNewOpacity(.6f * Widget->GetRenderOpacity());
                                })
                        ]
                    ];
                Canvas.AddSlot().AutoSize(true).Anchors(FAnchors(bRight ? 1.f : 0.f, 0.f))
                    .Alignment(FVector2D(bRight ? 1. : .5, .5))
                    .Offset_Lambda([this, bRight, Note]
                    {
                        const auto Anchor = Note.Anchor.Pin();
                        float X = 0.f;
                        if (!bRight && Anchor)
                        {
                            const auto& G = Anchor->GetCachedGeometry();
                            const auto At = G.LocalToAbsolute(FVector2D(Note.Proportion * G.GetLocalSize().X, 0.));
                            X = float(GetCachedGeometry().AbsoluteToLocal(At).X);
                        }
                        return FMargin(X, 14.f * Group->Scale(), 0.f, 0.f);
                    })[Text];
            }
            if (Details->DefaultName.IsEmpty()) return;
            SAssignNew(DefaultText, STextBlock)
                .Text_Lambda([this]
                {
                    return FText::Format(Local(FText::FromString(TEXT("DEFAULT  {0}"))), Local(Details->DefaultName));
                })
                .Font_Lambda([this] { return ReadingFont(11.f * .75f * Group->Scale(), true); })
                .ColorAndOpacity(Paper.CopyWithNewOpacity(.45f)).RenderOpacity(0.f);
            NotesWidgets.Add(DefaultText);
            Canvas.AddSlot().AutoSize(true).Anchors(FAnchors(1.f, 1.f)).Alignment(FVector2D(1., .5))
                .Offset_Lambda([this] { return FMargin(0.f, -11.5f * Group->Scale(), 0.f, 0.f); })[DefaultText.ToSharedRef()];
        }

        FReply Toggle()
        {
            if (!Collapse())
            {
                if (Group->CloseSibling) Group->CloseSibling();
                if (const auto Previous = Group->Expanded.Pin()) Previous->Collapse();
                Group->Expanded = SharedThis(this);
                SetOpen(true);
            }
            return FReply::Handled();
        }

        void SetOpen(bool bNext)
        {
            const double Now = FPlatformTime::Seconds();
            Update(Now);
            bOpen = bNext;
            bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            Started = Now;
            FromHeight = HeightFraction;
            FromDetail = Detail->GetRenderOpacity();
            FromPreview = PreviewOpacity;
            FromTrace = FrameTrace ? FrameTrace->GetRenderOpacity() : 0.f;
            NotesBegin.Reset(NotesWidgets.Num());
            for (const auto& Note : NotesWidgets) NotesBegin.Add(Note->GetRenderOpacity());
            if (!bTimerActive)
            {
                bTimerActive = true;
                RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SSettingRow::Animate));
            }
            Update(Now);
        }

        bool Update(double Now)
        {
            if (Started < 0.) return false;
            const float Age = float(Now - Started);
            const float OpenTime = FMath::Clamp(Age / GrowSeconds, 0.f, 1.f);
            const float Fold = FMath::Clamp((Age - CloseFadeSeconds) / FoldSeconds, 0.f, 1.f);
            if (bReduced) HeightFraction = bOpen ? 1.f : 0.f;
            else if (bOpen) HeightFraction = FMath::Lerp(FromHeight, 1.f, 1.f - FMath::Pow(1.f - OpenTime, 4.f));
            else
            {
                const float Curve = Fold < .5f ? 4.f * Fold * Fold * Fold : 1.f - FMath::Pow(-2.f * Fold + 2.f, 3.f) * .5f;
                HeightFraction = FromHeight * (1.f - Curve);
            }
            const auto DetailOpacity = [this, Age](int32 Index, float Initial)
            {
                if (bReduced)
                    return bOpen ? FMath::Lerp(Initial, 1.f, FMath::Clamp(Age / ReducedSeconds, 0.f, 1.f)) : 0.f;
                if (!bOpen)
                    return Initial * (1.f - FMath::Clamp(Age / CloseFadeSeconds, 0.f, 1.f));
                const float Step = 1.f - FMath::Clamp((Age - RevealAt - .035f * Index) / RevealSeconds, 0.f, 1.f);
                return FMath::Lerp(Initial, 1.f, 1.f - Step * Step * Step * Step);
            };
            Detail->SetRenderOpacity(DetailOpacity(0, FromDetail));
            for (int32 Index = 0; Index < NotesWidgets.Num(); ++Index)
                NotesWidgets[Index]->SetRenderOpacity(DetailOpacity(Index + 1, NotesBegin[Index]));
            const int32 Last = Preview || FrameTrace ? FMath::Max(1, NotesWidgets.Num()) : NotesWidgets.Num();
            if (FrameTrace) FrameTrace->SetRenderOpacity(DetailOpacity(1, FromTrace));
            if (Preview)
            {
                PreviewOpacity = DetailOpacity(Last, FromPreview);
                Preview->SetRenderOpacity(PreviewOpacity);
            }
            Invalidate(EInvalidateWidgetReason::Layout);
            return Age < (bReduced ? ReducedSeconds
                : bOpen ? RevealAt + RevealSeconds + .035f * Last : CloseFadeSeconds + FoldSeconds);
        }

        EActiveTimerReturnType Animate(double, float)
        {
            bTimerActive = Update(FPlatformTime::Seconds());
            return bTimerActive ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
        }

        TSharedPtr<FGroup> Group;
        TSharedPtr<STextBlock> Detail, DefaultText;
        TSharedPtr<SButton> Preview;
        TSharedPtr<SWidget> FrameTrace;
        TSharedPtr<FSettingDetails> Details;
        TArray<TSharedPtr<STextBlock>> NotesWidgets;
        TArray<float> NotesBegin;
        FText Name, Description;
        FName ActiveTag;
        double Started = -1.;
        float HeightFraction = 0.f, FromHeight = 0.f, FromDetail = 0.f;
        float PreviewOpacity = 0.f, FromPreview = 0.f, FromTrace = 0.f;
        bool bOpen = false, bReduced = false, bTimerActive = false;
    };

    TSharedRef<FGroup> Make(APlayerController& Player) { return MakeShared<FGroup>(Player); }

    float PointScale(const TSharedRef<FGroup>& Group) { return Group->Scale(); }

    TFunction<FName()> QueryActiveRow(const TSharedRef<FGroup>& Group)
    {
        return [Weak = TWeakPtr<FGroup>(Group)]
        {
            const auto Page = Weak.Pin();
            const auto Current = Page ? Page->Expanded.Pin() : nullptr;
            return Current ? Current->GetActiveTag() : NAME_None;
        };
    }

    TFunction<bool()> BindBack(const TSharedRef<FGroup>& Group)
    {
        return [Weak = TWeakPtr<FGroup>(Group)]
        {
            const auto Page = Weak.Pin();
            const auto Current = Page ? Page->Expanded.Pin() : nullptr;
            return Current && Current->Collapse();
        };
    }

    void OnRowOpening(const TSharedRef<FGroup>& Group, TFunction<bool()> CloseSibling)
    {
        Group->CloseSibling = MoveTemp(CloseSibling);
    }

    void OnPhonePreview(const TSharedRef<FGroup>& Group, TFunction<void(FName)> Open)
    {
        Group->OpenPhonePreview = MoveTemp(Open);
    }

    namespace
    {
        const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(14, 14, 13));
        const FSlateBrush* FillBrush() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }

        TSharedRef<SWidget> Keyline(const TSharedRef<FGroup>& Group, TAttribute<FSlateColor> Color)
        {
            const auto Frame = SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible);
            Frame->AddSlot().Anchors(FAnchors(0.f, 0.f, 1.f, 0.f))
                .Offset_Lambda([Group] { return FMargin(0.f, 0.f, 0.f, Group->Scale()); })
            [
                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Color)
            ];
            Frame->AddSlot().Anchors(FAnchors(0.f, 1.f, 1.f, 1.f))
                .Offset_Lambda([Group]
                {
                    const float Line = Group->Scale();
                    return FMargin(0.f, -Line, 0.f, Line);
                })
            [
                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Color)
            ];
            Frame->AddSlot().Anchors(FAnchors(0.f, 0.f, 0.f, 1.f))
                .Offset_Lambda([Group] { return FMargin(0.f, 0.f, Group->Scale(), 0.f); })
            [
                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Color)
            ];
            Frame->AddSlot().Anchors(FAnchors(1.f, 0.f, 1.f, 1.f))
                .Offset_Lambda([Group]
                {
                    const float Line = Group->Scale();
                    return FMargin(-Line, 0.f, Line, 0.f);
                })
            [
                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Color)
            ];
            return Frame;
        }

        FName OptionTag(FName Group, int32 Value)
        {
            return Group.IsNone() ? NAME_None : FName(*FString::Printf(TEXT("%s.%d"), *Group.ToString(), Value));
        }

        float CaptionSize(const TSharedRef<FGroup>& Group)
        {
            return 17.f * .75f * Group->Scale();
        }

        FSlateFontInfo ControlFont(const TSharedRef<FGroup>& Group)
        {
            return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), CaptionSize(Group));
        }

        class SHandheldSlider final : public SSlider
        {
        public:
            SLATE_BEGIN_ARGS(SHandheldSlider) {}
                SLATE_ARGUMENT(TArray<float>, Positions)
                SLATE_ARGUMENT(SSlider::FArguments, Slider)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Positions = Args._Positions;
                SSlider::Construct(Args._Slider);
            }

            FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
            {
                return SSlider::OnMouseButtonDown(G, Remap(G, E));
            }

            FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
            {
                return SSlider::OnMouseMove(G, Remap(G, E));
            }

            FReply OnTouchStarted(const FGeometry& G, const FPointerEvent& E) override
            {
                const auto Reply = SSlider::OnTouchStarted(G, Remap(G, E));
                if (Reply.IsEventHandled()) TouchStarts.Add(TouchKey(E), E.GetScreenSpacePosition());
                return Reply;
            }

            FReply OnTouchMoved(const FGeometry& G, const FPointerEvent& E) override
            {
                if (const auto* Start = TouchStarts.Find(TouchKey(E));
                    Start && FSlateApplication::Get().HasTraveledFarEnoughToTriggerDrag(E, *Start))
                    TouchStarts.Remove(TouchKey(E));
                return SSlider::OnTouchMoved(G, Remap(G, E));
            }

            FReply OnTouchEnded(const FGeometry& G, const FPointerEvent& E) override
            {
                FVector2D Start;
                const bool bBeganHere = TouchStarts.RemoveAndCopyValue(TouchKey(E), Start);
                const auto Event = Remap(G, E);
                const auto Reply = SSlider::OnTouchEnded(G, Event);
                if (Reply.IsEventHandled() || !bBeganHere || IsLocked()
                    || !G.IsUnderLocation(E.GetScreenSpacePosition())
                    || FSlateApplication::Get().HasTraveledFarEnoughToTriggerDrag(E, Start))
                    return Reply;
                // Sliders use a drag for capture. A clean touch tap also chooses the nearest authored mark.
                CommitValue(PositionToValue(G, Event.GetScreenSpacePosition()));
                return FReply::Handled();
            }

        private:
            static uint64 TouchKey(const FPointerEvent& E)
            {
                return (uint64(E.GetUserIndex()) << 32) | uint64(E.GetPointerIndex());
            }

            FPointerEvent Remap(const FGeometry& G, const FPointerEvent& E) const
            {
                const double Width = G.GetLocalSize().X;
                if (Width <= 0. || Positions.Num() < 2) return E;
                const auto Transform = [this, &G, Width](FVector2D Screen)
                {
                    FVector2D Local = G.AbsoluteToLocal(Screen);
                    const float Position = FMath::Clamp(float(Local.X / Width), 0.f, 1.f);
                    int32 Next = 1;
                    while (Next < Positions.Num() - 1 && Position > Positions[Next]) ++Next;
                    const float Alpha = FMath::GetRangePct(Positions[Next - 1], Positions[Next], Position);
                    Local.X = (Next - 1.f + Alpha) * Width / float(Positions.Num() - 1);
                    return G.LocalToAbsolute(Local);
                };
                return FPointerEvent::MakeTranslatedEvent(E,
                    FVirtualPointerPosition(Transform(E.GetScreenSpacePosition()), Transform(E.GetLastScreenSpacePosition())));
            }

            TArray<float> Positions;
            TMap<uint64, FVector2D> TouchStarts;
        };
    }

    TSharedRef<SWidget> ValueLabel(const TSharedRef<FGroup>& Group, FText Name, bool bMono)
    {
        return SNew(STextBlock)
            .Text_Lambda([Name] { return Local(Name); })
            .Font_Lambda([Group, bMono] { return bMono ? ReadingFont(CaptionSize(Group), true) : ControlFont(Group); })
            .ColorAndOpacity(Paper);
    }

    TSharedRef<SWidget> Switch(const TSharedRef<FGroup>& Group, TFunction<bool()> Read,
        TFunction<void(bool)> Save, FName Tag, TOptional<bool> Default, FText OffNote, FText OnNote)
    {
        const auto Picture = SNew(SConstraintCanvas);
        Picture->AddSlot().Anchors(FAnchors(0.f, 0.f, 1.f, 1.f)).Offset(FMargin(0.f))
        [
            Keyline(Group, TAttribute<FSlateColor>::CreateLambda([Read]
            {
                return Paper.CopyWithNewOpacity(Read() ? 1.f : .5f);
            }))
        ];
        Picture->AddSlot()
            .Anchors_Lambda([Read] { return FAnchors(Read() ? 1.f : 0.f, .5f); })
            .Alignment_Lambda([Read] { return FVector2D(Read() ? 1. : 0., .5); })
            .Offset_Lambda([Group, Read]
            {
                const float Scale = Group->Scale();
                return FMargin((Read() ? -4.f : 4.f) * Scale, 0.f, 14.f * Scale, 14.f * Scale);
            })
        [
            SNew(SImage).Image(FillBrush()).ColorAndOpacity_Lambda([Read]
            {
                return Paper.CopyWithNewOpacity(Read() ? 1.f : .3f);
            })
        ];
        static const FCheckBoxStyle Style = []
        {
            FSlateBrush Blank;
            Blank.ImageSize = FVector2f::ZeroVector;
            Blank.DrawAs = ESlateBrushDrawType::NoDrawType;
            return FCheckBoxStyle().SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
                .SetUncheckedImage(Blank).SetUncheckedHoveredImage(Blank).SetUncheckedPressedImage(Blank)
                .SetCheckedImage(Blank).SetCheckedHoveredImage(Blank).SetCheckedPressedImage(Blank)
                .SetUndeterminedImage(Blank).SetUndeterminedHoveredImage(Blank).SetUndeterminedPressedImage(Blank)
                .SetPadding(FMargin(0.f));
        }();
        const auto Control = SNew(SCheckBox).Tag(Tag).Style(&Style).Padding(0.f)
            .IsChecked_Lambda([Read] { return Read() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged_Lambda([Save](ECheckBoxState Next)
            {
                Save(Next == ECheckBoxState::Checked);
            })
            .Content()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SBox).HAlign(HAlign_Right)
                    .Padding_Lambda([Group] { return FMargin(0.f, 0.f, 10.f * Group->Scale(), 0.f); })
                    [
                        SNew(STextBlock).Text_Lambda([Read]
                        {
                            return Local(FText::FromString(Read() ? TEXT("ON") : TEXT("OFF")));
                        }).Font_Lambda([Group] { return ControlFont(Group); })
                        .ColorAndOpacity_Lambda([Read] { return Paper.CopyWithNewOpacity(Read() ? 1.f : .7f); })
                    ]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SBox)
                        .WidthOverride_Lambda([Group] { return FOptionalSize(40.f * Group->Scale()); })
                        .HeightOverride_Lambda([Group] { return FOptionalSize(22.f * Group->Scale()); })
                        [Picture]
                ]
            ];
        if (Default.IsSet())
        {
            auto Details = MakeShared<FSettingDetails>();
            Details->bSwitch = true;
            Details->DefaultName = FText::FromString(Default.GetValue() ? TEXT("ON") : TEXT("OFF"));
            Details->Read = [Read] { return int32(Read()); };
            Details->Notes.Add({MoveTemp(OffNote), 0, Control, 1.});
            Details->Notes.Add({MoveTemp(OnNote), 1, Control, 1.});
            Control->AddMetadata(Details);
        }
        return Control;
    }

    TSharedRef<SWidget> Segments(const TSharedRef<FGroup>& Group, TConstArrayView<FOption> Options,
        TFunction<int32()> Read, TFunction<void(int32)> Save, FName Tag, bool bMono, int32 Default)
    {
        auto Details = MakeShared<FSettingDetails>();
        Details->Default = Default;
        Details->Read = Read;
        const auto Strip = SNew(SHorizontalBox).Tag(Tag);
        bool bFirst = true;
        for (const auto& Option : Options)
        {
            const auto Value = Option.Value;
            const auto Cell = SNew(SButton).Tag(OptionTag(Tag, Value)).ButtonStyle(&LabelButton()).ContentPadding(0.f)
                    .OnClicked_Lambda([Read, Save, Value]
                    {
                        if (Read() != Value) Save(Value);
                        return FReply::Handled();
                    })
                [
                    SNew(SBox).MinDesiredWidth_Lambda([Group] { return FOptionalSize(44.f * Group->Scale()); })
                        .HeightOverride_Lambda([Group] { return FOptionalSize(30.f * Group->Scale()); })
                    [
                        SNew(SOverlay)
                        + SOverlay::Slot()
                        [
                            SNew(SImage).Image(FillBrush()).ColorAndOpacity_Lambda([Read, Value]
                            {
                                return Paper.CopyWithNewOpacity(Read() == Value ? 1.f : 0.f);
                            }).Visibility(EVisibility::HitTestInvisible)
                        ]
                        + SOverlay::Slot().HAlign(HAlign_Left)
                        [
                            SNew(SBox).WidthOverride_Lambda([Group] { return FOptionalSize(Group->Scale()); })
                                .Visibility(bFirst ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
                            [
                                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Paper.CopyWithNewOpacity(.5f))
                            ]
                        ]
                        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                        [
                            SNew(SBox).Padding_Lambda([Group] { return FMargin(12.f * Group->Scale(), 0.f); })
                            [
                                SNew(STextBlock).Text_Lambda([Name = Option.Name] { return Local(Name); })
                                    .Font_Lambda([Group, bMono] { return bMono ? ReadingFont(CaptionSize(Group), true) : ControlFont(Group); })
                                    .ColorAndOpacity_Lambda([Read, Value] { return Read() == Value ? Ink : Paper.CopyWithNewOpacity(.75f); })
                            ]
                        ]
                    ]
                ];
            Strip->AddSlot().AutoWidth()[Cell];
            if (Value == Default) Details->DefaultName = Option.Name;
            if (!Option.Note.IsEmpty()) Details->Notes.Add({Option.Note, Value, Cell, .5});
            bFirst = false;
        }
        const auto Control = SNew(SOverlay)
            + SOverlay::Slot()[Strip]
            + SOverlay::Slot()[Keyline(Group, FSlateColor(Paper.CopyWithNewOpacity(.5f)))];
        if (!Details->DefaultName.IsEmpty() || !Details->Notes.IsEmpty()) Control->AddMetadata(Details);
        return Control;
    }

    TSharedRef<SWidget> Slider(const TSharedRef<FGroup>& Group, TConstArrayView<FOption> Options,
        int32 Default, TFunction<int32()> Read, TFunction<void(int32)> Save, FName Tag)
    {
        check(Options.Num() > 1);
        TArray<FOption> Steps;
        Steps.Append(Options.GetData(), Options.Num());
        const int32 Last = Steps.Num() - 1;
        const auto Index = [Steps, Read]
        {
            int32 Best = 0;
            const int32 Value = Read();
            for (int32 I = 1; I < Steps.Num(); ++I)
                if (FMath::Abs(Steps[I].Value - Value) < FMath::Abs(Steps[Best].Value - Value)) Best = I;
            return Best;
        };
        const auto Fraction = [Index, Last] { return float(Index()) / float(Last); };
        const int32 FirstValue = Steps[0].Value, LastValue = Steps.Last().Value;
        TArray<float> Positions;
        Positions.Reserve(Steps.Num());
        for (const auto& Option : Steps)
            Positions.Add(float(Option.Value - FirstValue) / float(LastValue - FirstValue));
        constexpr float TrackWidth = 170.f;
        constexpr float ThumbWidth = 6.f;
        const auto DrawnStop = [](float Position)
        {
            return FMath::RoundHalfToEven(Position * TrackWidth) / TrackWidth;
        };
        const auto DrawnFraction = [Index, Positions, DrawnStop] { return DrawnStop(Positions[Index()]); };
        const auto PartTag = [Tag](const TCHAR* Part)
        {
            return FName(*(Tag.ToString() + Part));
        };
        const auto Picture = SNew(SConstraintCanvas).Visibility(EVisibility::HitTestInvisible);
        Picture->AddSlot().Anchors(FAnchors(0.f, .5f, 1.f, .5f)).Alignment(FVector2D(0., .5))
            .Offset_Lambda([Group] { return FMargin(0.f, 0.f, 0.f, Group->Scale()); })
        [
            SNew(SImage).Image(FillBrush()).ColorAndOpacity(Paper.CopyWithNewOpacity(.35f))
        ];
        Picture->AddSlot().Anchors_Lambda([DrawnFraction] { return FAnchors(0.f, .5f, DrawnFraction(), .5f); })
            .Alignment(FVector2D(0., .5))
            .Offset_Lambda([Group] { return FMargin(0.f, 0.f, 0.f, 3.f * Group->Scale()); })
        [
            SNew(SImage).Tag(PartTag(TEXT(".Fill"))).Image(FillBrush()).ColorAndOpacity(Paper)
        ];
        for (int32 I = 0; I <= Last; ++I)
        {
            const bool bDefault = Steps[I].Value == Default;
            Picture->AddSlot().Anchors(FAnchors(DrawnStop(Positions[I]), .5f)).Alignment(FVector2D(.5, .5))
                .Offset_Lambda([Group, bDefault]
                {
                    return FMargin(0.f, 0.f, Group->Scale(), (bDefault ? 12.f : 6.f) * Group->Scale());
                })
            [
                SNew(SImage).Image(FillBrush()).ColorAndOpacity(Paper.CopyWithNewOpacity(.35f))
            ];
        }
        Picture->AddSlot().Anchors_Lambda([DrawnFraction]
            {
                constexpr float HalfThumb = ThumbWidth / (TrackWidth * 2.f);
                return FAnchors(FMath::Clamp(DrawnFraction(), HalfThumb, 1.f - HalfThumb), .5f);
            })
            .Alignment(FVector2D(.5, .5))
            .Offset_Lambda([Group] { return FMargin(0.f, 0.f, ThumbWidth * Group->Scale(), 22.f * Group->Scale()); })
        [
            SNew(SImage).Tag(PartTag(TEXT(".Thumb"))).Image(FillBrush()).ColorAndOpacity(Paper)
        ];
        static const FSliderStyle Invisible = []
        {
            const FSlateNoResource Blank;
            return FSliderStyle().SetNormalBarImage(Blank).SetHoveredBarImage(Blank).SetDisabledBarImage(Blank)
                .SetNormalThumbImage(Blank).SetHoveredThumbImage(Blank).SetDisabledThumbImage(Blank).SetBarThickness(0.f);
        }();
        TSharedPtr<SBox> Track;
        const auto Control = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SAssignNew(Track, SBox).WidthOverride_Lambda([Group] { return FOptionalSize(TrackWidth * Group->Scale()); })
                    .HeightOverride_Lambda([Group] { return FOptionalSize(22.f * Group->Scale()); })
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()[Picture]
                    + SOverlay::Slot()
                    [
                        SNew(SHandheldSlider).Tag(Tag).Positions(MoveTemp(Positions))
                            .Slider(SSlider::FArguments().Style(&Invisible).IndentHandle(false).MouseUsesStep(true)
                                .StepSize(1.f / float(Last)).Value_Lambda(Fraction)
                                .OnValueChanged_Lambda([Steps, Last, Read, Save](float Position)
                                {
                                    const int32 Value = Steps[FMath::Clamp(FMath::RoundToInt(Position * Last), 0, Last)].Value;
                                    if (Value != Read()) Save(Value);
                                }))
                    ]
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride_Lambda([Group] { return FOptionalSize(70.f * Group->Scale()); })
                    .HAlign(HAlign_Right)
                [
                    SNew(STextBlock).Text_Lambda([Steps, Index] { return Local(Steps[Index()].Name); })
                    .Font_Lambda([Group]
                    {
                        return ReadingFont(CaptionSize(Group), true);
                    }).ColorAndOpacity(Paper)
                ]
            ];
        auto Details = MakeShared<FSettingDetails>();
        Details->Default = Default;
        Details->Read = Read;
        for (const auto& Option : Steps)
        {
            if (Option.Value == Default) Details->DefaultName = Option.Name;
            if (!Option.Note.IsEmpty())
                Details->Notes.Add({Option.Note, Option.Value, Track,
                    double(Option.Value - FirstValue) / double(LastValue - FirstValue)});
        }
        Control->AddMetadata(Details);
        return Control;
    }

    TSharedRef<SWidget> Action(const TSharedRef<FGroup>& Group, FText Label, FText ArmedLabel,
        TFunction<bool()> IsArmed, TFunction<void()> Click, FName Tag)
    {
        const FLinearColor ArmedInk = FLinearColor::FromSRGBColor(FColor(10, 10, 10));
        return SNew(SButton).Tag(Tag).ButtonStyle(&LabelButton()).ContentPadding(0.f)
            .OnClicked_Lambda([Click = MoveTemp(Click)]
            {
                Click();
                return FReply::Handled();
            })
        [
            SNew(SBox).HeightOverride_Lambda([Group] { return FOptionalSize(30.f * Group->Scale()); })
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SNew(SImage).Image(FillBrush()).Visibility(EVisibility::HitTestInvisible)
                        .ColorAndOpacity_Lambda([IsArmed] { return Accent.CopyWithNewOpacity(IsArmed() ? 1.f : 0.f); })
                ]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBox).Padding_Lambda([Group] { return FMargin(12.f * Group->Scale(), 0.f); })
                    [
                        SNew(STextBlock).Tag(FName(*(Tag.ToString() + TEXT(".Label"))))
                            .Text_Lambda([IsArmed, Label = MoveTemp(Label), ArmedLabel = MoveTemp(ArmedLabel)]
                            {
                                return Local(IsArmed() ? ArmedLabel : Label);
                            })
                            .Font_Lambda([Group] { return ControlFont(Group); })
                            .ColorAndOpacity_Lambda([IsArmed, ArmedInk] { return IsArmed() ? ArmedInk : Paper; })
                    ]
                ]
                + SOverlay::Slot()[Keyline(Group, FSlateColor(Paper.CopyWithNewOpacity(.5f)))]
            ]
        ];
    }

    void SetFrameTrace(const TSharedRef<SWidget>& Meter, const TSharedRef<SWidget>& Trace)
    {
        auto Details = Meter->GetMetaData<FSettingDetails>();
        if (!Details)
        {
            Details = MakeShared<FSettingDetails>();
            Meter->AddMetadata(Details.ToSharedRef());
        }
        Details->FrameTrace = Trace;
    }

    TSharedRef<SWidget> Header(const TSharedRef<FGroup>& Group, FText Name)
    {
        return SNew(SBox).VAlign(VAlign_Bottom).Tag(TEXT("FrontRooms.Pause.HandheldSection"))
            .HeightOverride_Lambda([Group] { return FOptionalSize(Model::SectionHeight * Group->Scale()); })
            [
                SNew(STextBlock).Text_Lambda([Name] { return Local(Name); })
                    .Font_Lambda([Group] { return ReadingFont(11.f * .75f * Group->Scale(), true); })
                    .ColorAndOpacity(Paper.CopyWithNewOpacity(.7f))
            ];
    }

    TSharedRef<SWidget> Row(const TSharedRef<FGroup>& Group, FText Name, FText Description,
        const TSharedRef<SWidget>& Value, float FixedValueWidth, FName ActiveTag)
    {
        const auto Setting = SNew(SSettingRow).Group(Group).Name(MoveTemp(Name)).Description(MoveTemp(Description)).ActiveTag(ActiveTag)
            .Tag(TEXT("FrontRooms.Pause.HandheldMeasuredRow")).FixedValueWidth(FixedValueWidth)[Value];
        if (!Group->LayoutAnchor.IsValid()) Group->LayoutAnchor = Setting;
        return Setting;
    }
}
