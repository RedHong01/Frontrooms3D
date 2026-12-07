#include "FrontRoomsLanguageSettings.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "FrontRoomsPhonePlanText.h"
#include "FrontRoomsStationPlanArt.h"
#include "FrontRoomsTouchDisplay.h"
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
        SLATE_BEGIN_ARGS(SFrontRoomsLanguageSettings) {}
            SLATE_ARGUMENT(TFunction<void(const FString&)>, OnChoose)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            OnChoose = InArgs._OnChoose;
            Key.Load(TEXT("UI/KeyHud/"), TEXT("KeyB_key_6x"));
            Key.Brush.SetUVRegion(FBox2f(FVector2f(186.f / 432.f, 6.f / 288.f), FVector2f(426.f / 432.f, 114.f / 288.f)));
            RefreshPlan(SelectedLanguage());

            SAssignNew(RailRow, SHorizontalBox);
            TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0, 4));
            for (int32 Index = 0; Index < LanguageCount; ++Index)
            {
                const FString Asset = FString(TEXT("LangCharm_")) + Languages[Index].Code;
                Charms[Index].Load(TEXT("Language/"), *Asset);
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
                return Width > 1. && Width < 640. ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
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

            ChildSlot
            [
                SAssignNew(LanguageArea, SExpandableArea).Tag(TEXT("FrontRooms.Language.Menu")).InitiallyCollapsed(true)
                .OnAreaExpansionChanged_Lambda([this](bool bOpen)
                {
                    bExpanded = bOpen;
                    ExpansionChangedAt = FPlatformTime::Seconds();
                })
                .HeaderContent()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
                    [
                        SNew(STextBlock).ColorAndOpacity(Paper).Text_Lambda([]
                        {
                            return FText::FromString(FrontRoomsPhoneText::Translate(TEXT("LANGUAGE"), FrontRoomsPhoneText::Language()));
                        })
                    ]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [
                        SNew(SBox).WidthOverride(51.f).HeightOverride(35.f)
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(3, 7, 0, 0)
                            [
                                SNew(SBox).WidthOverride(48.f).HeightOverride(21.6f)
                                [
                                    SNew(SImage).Image(&Key.Brush)
                                ]
                            ]
                            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                            [
                                SNew(SBox).WidthOverride(26.f).HeightOverride(29.25f)
                                [
                                    SNew(SImage).Image_Lambda([this] { return &Charms[SelectedLanguage()].Brush; })
                                ]
                            ]
                        ]
                    ]
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0, 0, 4, 0)
                    [
                        SNew(STextBlock).ColorAndOpacity(Paper).WrapTextAt(112.f)
                        .Font_Lambda([this] { return Font(Languages[SelectedLanguage()].NameFace, 13.f); })
                        .Text_Lambda([]
                        {
                            return FText::FromString(Languages[SelectedLanguage()].Name);
                        })
                    ]
                    + SHorizontalBox::Slot().FillWidth(2.7f)
                    [
                        RailRow.ToSharedRef()
                    ]
                ]
                .BodyContent()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(0, 7, 12, 8)[Grid]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 7, 0, 8)[Preview]
                ]
            ];
        }

        void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
        {
            SCompoundWidget::Tick(Geometry, Time, Delta);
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
            LanguageArea->SetExpanded(false);
            return true;
        }

    private:
        TSharedPtr<SExpandableArea> LanguageArea;
        FArt Key, Plan, Charms[LanguageCount];
        TSharedPtr<SImage> PlanImage;
        TSharedPtr<SButton> RailButtons[LanguageCount], GridButtons[LanguageCount];
        TSharedPtr<SHorizontalBox> RailRow;
        TSharedPtr<SBox> PreviewPages[2];
        TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        TFunction<void(const FString&)> OnChoose;
        int32 PlanLanguage = INDEX_NONE;
        int32 PreviewLanguage = INDEX_NONE, FrontPage = 0;
        float PreviewAlpha = 0.f;
        double ExpansionChangedAt = -100.;
        bool bExpanded = false;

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
                .Font(Font(Language.NameFace, bGrid ? 10.f : 8.f))
                .ColorAndOpacity(Paper).WrapTextAt(bGrid ? 71.f : 0.f);
            TSharedRef<SWidget> Art = SNew(SBox)
                .WidthOverride(bGrid ? 29.f : 21.f).HeightOverride(bGrid ? 32.625f : 23.625f)
                [
                    SNew(SImage).Image(&Charms[Index].Brush).ColorAndOpacity_Lambda([Index]
                    {
                        return FLinearColor::White.CopyWithNewOpacity(Index == SelectedLanguage() ? .16f : 1.f);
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

TSharedRef<SWidget> FrontRoomsLanguageSettings::Create(TFunction<void(const FString&)> OnChoose,
    TFunction<bool()>* CloseExpanded)
{
    TSharedRef<SFrontRoomsLanguageSettings> Settings = SNew(SFrontRoomsLanguageSettings).OnChoose(MoveTemp(OnChoose));
    if (CloseExpanded)
    {
        *CloseExpanded = [Settings = TWeakPtr<SFrontRoomsLanguageSettings>(Settings)]
        {
            const auto Widget = Settings.Pin();
            return Widget && Widget->CloseExpanded();
        };
    }
    return Settings;
}
