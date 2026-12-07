#include "FrontRoomsLanguagePreview.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Text/PlainTextLayoutMarshaller.h"
#include "Framework/Text/SlateTextLayout.h"
#include "FrontRoomsPhonePlanText.h"
#include "FrontRoomsStationPlanArt.h"
#include "FrontRoomsTouchDisplay.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float PlanPaperScale = 1920.f * .36f;
    constexpr float PlanAspect = .5f;
    constexpr float PlanGap = 12.f;
    constexpr float FadeSeconds = .18f;
    const FLinearColor Paper(FColor(244, 241, 232));
    const FLinearColor Surface(FColor(14, 14, 13, 247));

    FSlateFontInfo PrintFace(FStringView Locale, bool bHeading, int32 Pixels)
    {
        const TCHAR* File = bHeading ? TEXT("IBMPlexMono-Regular.ttf") : TEXT("SourceSerif4-Variable.ttf");
        if (Locale == TEXT("zh-Hans")) File = bHeading ? TEXT("NotoSansSC-Regular.ttf") : TEXT("NotoSerifSC-Regular.ttf");
        else if (Locale == TEXT("zh-Hant")) File = bHeading ? TEXT("NotoSansTC-Regular.otf") : TEXT("NotoSerifTC-Regular.otf");
        else if (Locale == TEXT("ja")) File = bHeading ? TEXT("NotoSansJP-Regular.otf") : TEXT("NotoSerifJP-Regular.otf");
        else if (Locale == TEXT("ko")) File = bHeading ? TEXT("NotoSansKR-Regular.otf") : TEXT("NotoSerifKR-Regular.otf");

        static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        auto& Face = Fonts.FindOrAdd(File);
        if (!Face)
        {
            const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File;
            if (FPaths::FileExists(Path))
                Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        }
        const float Points = Pixels * .75f;
        return Face ? FSlateFontInfo(Face, Points) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Points);
    }

    class SFrontRoomsLanguagePreview final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsLanguagePreview) {}
            SLATE_ATTRIBUTE(FString, Language)
            SLATE_ATTRIBUTE(float, Width)
            SLATE_ATTRIBUTE(float, MaximumHeight)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            SetTag(TEXT("FrontRooms.Language.Preview"));
            Language = Args._Language;
            Width = Args._Width;
            MaximumHeight = Args._MaximumHeight;
            WrapLayout = FSlateTextLayout::Create(this, FTextBlockStyle());
            WrapMarshaller = FPlainTextLayoutMarshaller::Create();
            // The source preview pins the printed English plan while its transcript changes languages.
            Plan.Reset(FrontRoomsStationPlanArt::Load(TEXT("en"), true, FrontRoomsStationPlanArt::ELayer::Albedo));
            if (Plan)
            {
                // The shared world texture also appears at UI size here. Slate does not
                // register mesh-based texture streaming demand for this image.
                Plan->SetForceMipLevelsToBeResident(2.f);
                PlanBrush.SetResourceObject(Plan.Get());
                PlanBrush.DrawAs = ESlateBrushDrawType::Image;
            }
            else PlanBrush.DrawAs = ESlateBrushDrawType::NoDrawType;

            SAssignNew(Pages, SOverlay);
            for (auto& Page : TextPages) SAssignNew(Page.Widget, SBox);
            ArrangePages();
            ChildSlot
            [
                SNew(SBox).WidthOverride_Lambda([this] { return FOptionalSize(FMath::Max(0.f, Width.Get())); })
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(FMath::Max(0.f, Width.Get()) * PlanAspect); })
                        [
                            SNew(SImage).Tag(TEXT("FrontRooms.Language.Preview.Plan")).Image(&PlanBrush)
                                .Visibility(EVisibility::HitTestInvisible)
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, PlanGap, 0.f, 0.f)
                    [
                        SNew(SBox).HeightOverride_Lambda([this] { return FOptionalSize(PanelHeight()); })
                            .Clipping(EWidgetClipping::ClipToBoundsAlways)
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot()
                            [
                                SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                                    .ColorAndOpacity(Surface)
                            ]
                            + SOverlay::Slot()[Pages.ToSharedRef()]
                        ]
                    ]
                ]
            ];
        }

        void Tick(const FGeometry& Geometry, double Now, float Delta) override
        {
            SCompoundWidget::Tick(Geometry, Now, Delta);
            const FString Code = Language.Get();
            if (Code.IsEmpty())
            {
                ResetPages();
                return;
            }

            if (Plan && Now >= RenewPlanMipsAt)
            {
                Plan->SetForceMipLevelsToBeResident(2.f);
                RenewPlanMipsAt = Now + 1.;
            }
            const float ColumnWidth = FMath::Max(0.f, Width.Get());
            const float Panel = PanelHeight();
            const bool bNewSize = !FMath::IsNearlyEqual(ColumnWidth, PreviousWidth) || !FMath::IsNearlyEqual(Panel, PreviousHeight);
            if (bNewSize)
            {
                PreviousWidth = ColumnWidth;
                PreviousHeight = Panel;
                for (auto& Page : TextPages)
                    if (!Page.Code.IsEmpty()) Build(Page, ColumnWidth, Panel);
            }
            if (Code != TextPages[Front].Code)
            {
                Front = 1 - Front;
                TextPages[Front].Code = Code;
                Build(TextPages[Front], ColumnWidth, Panel);
                ArrangePages();
            }

            const float Step = FrontRoomsTouchDisplay::PrefersReducedMotion() ? 1.f : Delta / FadeSeconds;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(TextPages); ++Index)
            {
                auto& Page = TextPages[Index];
                const bool bCurrent = Index == Front;
                Page.Alpha = bCurrent ? FMath::Min(1.f, Page.Alpha + Step) : FMath::Max(0.f, Page.Alpha - Step);
                const float Left = 1.f - Page.Alpha;
                Page.Widget->SetRenderOpacity(bCurrent ? 1.f - Left * Left : Page.Alpha);
            }
        }

    private:
        struct FPage
        {
            FString Code;
            TSharedPtr<SBox> Widget;
            float Alpha = 0.f;
        };

        TAttribute<FString> Language;
        TAttribute<float> Width, MaximumHeight;
        TStrongObjectPtr<UTexture2D> Plan;
        FSlateBrush PlanBrush;
        TSharedPtr<SOverlay> Pages;
        TSharedPtr<FSlateTextLayout> WrapLayout;
        TSharedPtr<FPlainTextLayoutMarshaller> WrapMarshaller;
        FPage TextPages[2];
        int32 Front = 0;
        double RenewPlanMipsAt = 0.;
        float PreviousWidth = -1.f, PreviousHeight = -1.f;

        float PanelHeight() const { return FMath::Max(0.f, MaximumHeight.Get() - Width.Get() * PlanAspect - PlanGap); }

        void ArrangePages()
        {
            Pages->ClearChildren();
            Pages->AddSlot()[TextPages[1 - Front].Widget.ToSharedRef()];
            Pages->AddSlot()[TextPages[Front].Widget.ToSharedRef()];
        }

        void ResetPages()
        {
            for (auto& Page : TextPages)
            {
                Page.Code.Reset();
                Page.Alpha = 0.f;
                Page.Widget->SetRenderOpacity(0.f);
            }
        }

        void Build(FPage& Page, float ColumnWidth, float Panel)
        {
            const auto Transcript = SNew(SConstraintCanvas);
            Page.Widget->SetContent(Transcript);
            if (ColumnWidth <= 0.f || Panel <= 0.f) return;

            const float Scale = ColumnWidth / PlanPaperScale;
            const float Pad = 16.f * Scale;
            const float Inner = ColumnWidth - 2.f * Pad;
            WrapLayout->SetWrappingWidth(Inner);
            float Y = Pad;
            bool bFirst = true;
            for (const auto& Line : FrontRoomsPhonePlanText::StationPrint(true))
            {
                if (Line.bGlow || Line.bRepeatsHeading || !Line.English || !*Line.English) continue;
                if (Line.bHeading && !bFirst) Y += 8.f * Scale;
                const float Pitch = (Line.bHeading ? 16.f : 23.f) * Scale;
                const int32 Room = FMath::FloorToInt((Panel - Pad - Y) / Pitch);
                if (Room < 1) break;

                const int32 Pixels = FMath::Max(1, FMath::RoundToInt((Line.bHeading ? 13.f : 20.f) * Scale));
                const auto Face = PrintFace(Page.Code, Line.bHeading, Pixels);
                FString Words = FrontRoomsPhoneText::Translate(Line.English, Page.Code);
                if (Line.bHeading) Words = Words.ToUpper();
                WrapLayout->SetDefaultTextStyle(FTextBlockStyle().SetFont(Face));
                WrapLayout->ClearLines();
                WrapMarshaller->SetText(Words, *WrapLayout);
                WrapLayout->UpdateIfNeeded();
                const auto& Views = WrapLayout->GetLineViews();
                const auto& Models = WrapLayout->GetLineModels();
                const int32 Visible = FMath::Min(Room, Views.Num());
                for (int32 Index = 0; Index < Visible; ++Index)
                {
                    const auto& View = Views[Index];
                    const auto& Model = Models[View.ModelIndex];
                    const FString Segment = Model.Text->Mid(View.Range.BeginIndex, View.Range.Len()).TrimEnd();
                    const FName TranscriptTag = bFirst ? FName(*FString::Printf(TEXT("FrontRooms.Language.Preview.%s"), *Page.Code)) : NAME_None;
                    Transcript->AddSlot().Alignment(FVector2D::ZeroVector).Offset(FMargin(Pad, Y, Inner, Pitch))
                    [
                        SNew(SBox).VAlign(VAlign_Center)
                        [SNew(STextBlock).Tag(TranscriptTag).Text(FText::FromString(Segment)).Font(Face).ColorAndOpacity(Paper)]
                    ];
                    bFirst = false;
                    Y += Pitch;
                }
                if (Visible < Views.Num()) break;
                Y += 4.f * Scale;
            }
        }
    };
}

TSharedRef<SWidget> FrontRoomsLanguagePreview::Create(TAttribute<FString> Language, TAttribute<float> Width,
    TAttribute<float> MaximumHeight)
{
    return SNew(SFrontRoomsLanguagePreview).Language(Language).Width(Width).MaximumHeight(MaximumHeight)
        .Visibility_Lambda([Language] { return Language.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; });
}
