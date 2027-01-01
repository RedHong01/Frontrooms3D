#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopKeyboardActionBinding.h"

#include "../../../UnrealCore/FrontRoomsCaughtCardMotion.hpp"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsCaughtHandheldWidget.h"
#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsCaughtTv.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "UObject/StrongObjectPtr.h"
#include "HAL/IConsoleManager.h"
#include "Layout/Children.h"
#include "Widgets/SCompoundWidget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsRoomAssets.h"
#include "FrontRoomsRunRecords.h"
#include "Misc/Paths.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
namespace
{
    const FLinearColor CaughtPaper = FLinearColor(FColor(237, 235, 224)).CopyWithNewOpacity(.98f);
    const FLinearColor CaughtInk(FColor(10, 10, 10));
    const FLinearColor CaughtAccent(FColor(244, 223, 59));

    struct FCaughtType
    {
        const TCHAR* Locale;
        const TCHAR* Display;
        const TCHAR* Detail;
        float DisplayScale;
    };

    const FCaughtType& CaughtType(FStringView Language)
    {
        static constexpr FCaughtType Faces[] = {
            {TEXT("en"), TEXT("Bayon-Regular.ttf"), TEXT("IBMPlexMono-Regular.ttf"), 1.f},
            {TEXT("zh-Hans"), TEXT("NotoSansSC-Bold.ttf"), TEXT("NotoSansSC-Regular.ttf"), .9f},
            {TEXT("zh-Hant"), TEXT("NotoSansTC-Bold.otf"), TEXT("NotoSansTC-Regular.otf"), .9f},
            {TEXT("ja"), TEXT("NotoSansJP-Bold.otf"), TEXT("NotoSansJP-Regular.otf"), .9f},
            {TEXT("ko"), TEXT("NotoSansKR-Bold.otf"), TEXT("NotoSansKR-Regular.otf"), .9f}
        };
        for (const auto& Face : Faces)
            if (Language.Equals(Face.Locale, ESearchCase::CaseSensitive)) return Face;
        static constexpr FCaughtType Localized = {
            TEXT(""), TEXT("Oswald-Bold.ttf"), TEXT("IBMPlexMono-Regular.ttf"), .85f};
        return Localized;
    }

    FSlateFontInfo CaughtFont(const TCHAR* Name, float Size, const TCHAR* Fallback)
    {
        static TMap<FString, TSharedPtr<const FCompositeFont>> Faces;
        auto* Face = Faces.Find(Name);
        if (!Face)
        {
            const FString Path = FPaths::ConvertRelativePathToFull(
                FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Name);
            if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(Fallback, Size);
            Face = &Faces.Add(Name,
                MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
        }
        return FSlateFontInfo(*Face, Size);
    }

    // Slate rasterizes point sizes. Unity's desktop canvas specifies pixels at 1920x1080.
    constexpr float PointsPerPixel = .75f;
    constexpr float SubtitleInkGap = 20.f;

    FVector2D CaughtInkBand(const FText& Text, const FSlateFontInfo& Font)
    {
        auto& Glyphs = FSlateApplication::Get().GetRenderer()->GetFontCache()->GetCharacterList(Font, 1.f);
        FVector2D Band(TNumericLimits<double>::Max(), -TNumericLimits<double>::Max());
        for (const TCHAR Character : Text.ToString())
        {
            if (FChar::IsWhitespace(Character)) continue;
            const FCharacterEntry& Glyph = Glyphs.GetCharacter(Character, Font.FontFallback);
            if (!Glyph.Valid || Glyph.VSize == 0 || Glyph.BitmapRenderScale <= 0.f) continue;
            const double Top = (Glyphs.GetMaxHeight() + Glyph.GlobalDescender) / Glyph.BitmapRenderScale - Glyph.VerticalOffset;
            Band.X = FMath::Min(Band.X, Top);
            Band.Y = FMath::Max(Band.Y, Top + Glyph.VSize * Glyph.BitmapRenderScale);
        }
        return Band.X <= Band.Y ? Band : FVector2D(0., Glyphs.GetMaxHeight());
    }

    using FCaughtSummary = frontrooms::migration::campaign_stats::Summary;

    FText CaughtStatsLine(const FCaughtSummary& Stats, FStringView Language)
    {
        const auto Count = [Language](int32 Value, FStringView Single, FStringView Plural)
        {
            return FrontRoomsPhoneText::Format(Value == 1 ? Single : Plural, LexToString(Value), Language);
        };
        const FString Parts[] = {
            FrontRoomsPhoneText::FloorLabel(Stats.Floor, Language),
            FrontRoomsPhoneText::Format(TEXTVIEW("{0} S"), LexToString(Stats.Seconds), Language),
            Count(Stats.ZonesVisited, TEXTVIEW("{0} ZONE"), TEXTVIEW("{0} ZONES")),
            Count(Stats.KeysTaken, TEXTVIEW("{0} KEY"), TEXTVIEW("{0} KEYS")),
            Count(Stats.DoorsBroken, TEXTVIEW("{0} DOOR BROKEN"), TEXTVIEW("{0} DOORS BROKEN"))
        };
        return FText::FromString(FString::Join(Parts, TEXT("  /  ")));
    }

    FString CaughtLocation(EFrontRoomsCaughtVenue Venue, int32 Floor, FStringView Language)
    {
        using namespace FrontRoomsPhoneText;
        const bool bEnglish = Language.Equals(TEXTVIEW("en"), ESearchCase::CaseSensitive);
        if (Venue == EFrontRoomsCaughtVenue::Office)
            return bEnglish ? FString(TEXT("Level 4 / Office")) : Translate(TEXTVIEW("LEVEL 4 / OFFICE"), Language);

        const bool bFrontRooms = Venue == EFrontRoomsCaughtVenue::FrontRooms;
        FString Level = FloorLabel(bFrontRooms ? 1 : Floor, Language);
        if (bEnglish) Level.ReplaceInline(TEXT("LEVEL "), TEXT("Level "), ESearchCase::CaseSensitive);
        if (bFrontRooms)
            return Level + TEXT(" / ") + (bEnglish ? FString(TEXT("Front Rooms")) : Translate(TEXTVIEW("FRONT ROOMS"), Language));
        if (Venue == EFrontRoomsCaughtVenue::LowRooms)
            return Format(bEnglish ? TEXTVIEW("{0} / Low rooms") : TEXTVIEW("{0} / LOW ROOMS"), Level, Language);
        if (Venue == EFrontRoomsCaughtVenue::TallHalls)
            return Format(bEnglish ? TEXTVIEW("{0} / Tall halls") : TEXTVIEW("{0} / TALL HALLS"), Level, Language);
        return Format(bEnglish ? TEXTVIEW("{0} / The maze") : TEXTVIEW("{0} / THE MAZE"), Level, Language);
    }

    TSharedRef<SWidget> CaughtCard(const FCaughtSummary& Summary, FOnClicked Retry, const APlayerController* Player = nullptr,
        const FString& Rule = {})
    {
        const FString Language = FrontRoomsPhoneText::Language();
        const auto& Type = CaughtType(Language);
        const auto Text = [&Language](FStringView Label)
        {
            return FText::FromString(FrontRoomsPhoneText::Translate(Label, Language));
        };
        const FText RunStats = CaughtStatsLine(Summary, Language);
        const auto DisplayFont = [&Type](float Pixels)
        {
            return CaughtFont(Type.Display, Pixels * PointsPerPixel * Type.DisplayScale, TEXT("Bold"));
        };
        const FText Title = Text(TEXTVIEW("CAUGHT"));
        const FText Subtitle = Text(TEXTVIEW("OCCUPANT ACCOUNTED FOR"));
        const FSlateFontInfo TitleFont = DisplayFont(88.f);
        const FSlateFontInfo SubtitleFont = DisplayFont(28.f);
        const auto FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const float TitleHeight = FontMeasure->GetMaxCharacterHeight(TitleFont);
        using namespace FrontRoomsDesktopKeyboardActionBinding;
        const FText RetryKeyLabel = FText::FromString(Label(Key(Player, EAction::EndRun)));
        const auto RetryFont = CaughtFont(TEXT("IBMPlexMono-Regular.ttf"), 13.f * PointsPerPixel, TEXT("Normal"));
        const float RetryKeyWidth = FMath::Max(22.f, FMath::CeilToFloat(FontMeasure->Measure(RetryKeyLabel, RetryFont).X) + 12.f);
        // The 1080p Latin and Chinese readbacks put the opaque ink 3–5 px inside the raster metrics.
        constexpr float GlyphRasterInset = 4.f;
        const double AfterTitle = SubtitleInkGap - GlyphRasterInset - TitleHeight +
            CaughtInkBand(Title, TitleFont).Y - CaughtInkBand(Subtitle, SubtitleFont).X;
        const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        const auto& ActionStyle = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder"));

        return SNew(SOverlay)
            .Tag(TEXT("FrontRooms.Caught"))
            + SOverlay::Slot()
            [
                SNew(SBorder)
                .Tag(TEXT("FrontRooms.Caught.Paper"))
                .BorderImage(White)
                .BorderBackgroundColor(CaughtPaper)
            ]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(24.f, 16.f))
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, static_cast<float>(AfterTitle))
                    [
                        SNew(STextBlock)
                        .Tag(TEXT("FrontRooms.Caught.Title"))
                        .Text(Title).SimpleTextMode(true)
                        .Font(TitleFont).ColorAndOpacity(CaughtInk)
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 32.f)
                    [
                        SNew(STextBlock)
                        .Tag(TEXT("FrontRooms.Caught.Subtitle"))
                        .Text(Subtitle).SimpleTextMode(true)
                        .Font(SubtitleFont).ColorAndOpacity(CaughtInk)
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 28.f)
                    [
                        SNew(STextBlock)
                        .Tag(TEXT("FrontRooms.Caught.Stats"))
                        .Text(RunStats)
                        .Font(CaughtFont(Type.Detail, 20.f * PointsPerPixel, TEXT("Normal"))).ColorAndOpacity(CaughtInk)
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, Rule.IsEmpty() ? 0.f : 28.f)
                    [
                        SNew(STextBlock)
                        .Tag(TEXT("FrontRooms.Caught.Rule"))
                        .Visibility(Rule.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
                        .Text(FText::FromString(Rule))
                        .Font(CaughtFont(Type.Detail, 20.f * PointsPerPixel, TEXT("Normal"))).ColorAndOpacity(CaughtInk)
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        SNew(SButton)
                        .Tag(TEXT("FrontRooms.Caught.Retry"))
                        .ButtonStyle(&ActionStyle)
                        .ContentPadding(FMargin(8.f, 4.f))
                        .OnClicked(MoveTemp(Retry))
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
                            [
                                SNew(SBox).Tag(TEXT("FrontRooms.Caught.Marker")).WidthOverride(4.f).HeightOverride(14.f)
                                [
                                    SNew(SBorder).BorderImage(White).BorderBackgroundColor(CaughtAccent)
                                ]
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
                            [
                                SNew(SBorder).Tag(TEXT("FrontRooms.Caught.RetryKey"))
                                .BorderImage(White).BorderBackgroundColor(CaughtInk).Padding(1.f)
                                [
                                    SNew(SBox).WidthOverride(RetryKeyWidth).HeightOverride(17.f)
                                    [
                                        SNew(SBorder).BorderImage(White).BorderBackgroundColor(CaughtPaper).Padding(0.f)
                                        .HAlign(HAlign_Center).VAlign(VAlign_Center)
                                        [
                                            SNew(STextBlock)
                                            .Text(RetryKeyLabel).Font(RetryFont)
                                            .ColorAndOpacity(CaughtInk)
                                        ]
                                    ]
                                ]
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                SNew(STextBlock).Tag(TEXT("FrontRooms.Caught.RetryLabel")).Text(Text(TEXTVIEW("TRY AGAIN")))
                                .Font(DisplayFont(20.f)).ColorAndOpacity(CaughtInk)
                            ]
                            + SHorizontalBox::Slot().AutoWidth()
                            [
                                SNew(SSpacer).Size(FVector2D(48.f, 0.f))
                            ]
                        ]
                    ]
                ]
            ];
    }

    TSharedPtr<SWidget> FindCaughtElement(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 Index = 0; Index < Children->Num(); ++Index)
                if (auto Child = FindCaughtElement(Children->GetChildAt(Index), Tag)) return Child;
        return nullptr;
    }

    const FSoftObjectPath& CaughtRetryMap()
    {
        static const FSoftObjectPath Map(TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview.Level0_CampaignPreview"));
        return Map;
    }

    void OpenRetryLevel(APlayerController& Player, bool bHasFixedSeed, int32 PreviewSeed)
    {
        const FString Options = bHasFixedSeed ? FString::Printf(TEXT("Retry=1?Seed=%d"), PreviewSeed) : TEXT("Retry=1");
        if (GEngine && GEngine->GameViewport && GEngine->GameViewport->GetWorld() == Player.GetWorld() &&
            GEngine->GameViewport->IgnoreInput())
            Player.SetInputMode(FInputModeGameOnly());
        Player.SetPause(false);
        FrontRoomsRoomAssets::KeepForRetry();
        UGameplayStatics::OpenLevelBySoftObjectPtr(&Player,
            TSoftObjectPtr<UWorld>(CaughtRetryMap()),
            true, Options);
    }

    using EHandheldDevice = frontrooms::migration::caughtHandheld::Device;

    EHandheldDevice HandheldGamepad(const APlayerController* Player)
    {
        using ETitleDevice = FrontRoomsTitleControlsLegend::EInputDevice;
        switch (FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad))
        {
            case ETitleDevice::Nintendo: return EHandheldDevice::Nintendo;
            case ETitleDevice::PlayStation: return EHandheldDevice::PlayStation;
            default: return EHandheldDevice::Xbox;
        }
    }

    EHandheldDevice HandheldInput(const APlayerController* Player)
    {
        const auto* Controller = Cast<AFrontRoomsCampaignController>(Player);
        if (!Controller || Controller->UsesHandsetTouchLayout()) return EHandheldDevice::Touch;
        const auto* Local = Controller->GetLocalPlayer();
        const auto* Devices = UInputDeviceSubsystem::Get();
        if (Local && Devices &&
            Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType ==
                EHardwareDevicePrimaryType::Gamepad)
            return HandheldGamepad(Player);
        return EHandheldDevice::Keyboard;
    }

    class SFrontRoomsCaughtOverlay final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsCaughtOverlay) : _CapturedAt(0.), _Handheld(false), _OpaqueWarmPass(false) {}
            SLATE_ARGUMENT(FCaughtSummary, Summary)
            SLATE_ARGUMENT(FString, Rule)
            SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
            SLATE_ARGUMENT(double, CapturedAt)
            SLATE_ARGUMENT(bool, Handheld)
            SLATE_ARGUMENT(bool, OpaqueWarmPass)
            SLATE_ARGUMENT(TSharedPtr<FFrontRoomsCaughtFrost>, CameraFrost)
            SLATE_EVENT(FSimpleDelegate, OnTryAgain)
        SLATE_END_ARGS()

        void Construct(const FArguments& Arguments)
        {
            Retry = Arguments._OnTryAgain;
            if (Arguments._Handheld)
            {
                BuildHandheld(Arguments);
                return;
            }
            const auto Card = CaughtCard(Arguments._Summary,
                FOnClicked::CreateSP(this, &SFrontRoomsCaughtOverlay::OnClicked), Arguments._Player.Get(), Arguments._Rule);
            ChildSlot[Card];

            Paper = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Paper"));
            Title = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Title"));
            Subtitle = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Subtitle"));
            Stats = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Stats"));
            Rule = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Rule"));
            RetryAction = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Retry"));
            RetryKey = FindCaughtElement(Card, TEXT("FrontRooms.Caught.RetryKey"));
            RetryLabel = FindCaughtElement(Card, TEXT("FrontRooms.Caught.RetryLabel"));
            Marker = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Marker"));
            Motion.Deal(FPlatformTime::Seconds(), SlateDelta(), ReducedMotion(), RetryAction->IsHovered(), Widths());
            Apply(Motion.Read());
            EnsureTimer();
        }

        const TSharedPtr<SFrontRoomsCaughtHandheld>& GetHandheld() const { return Handheld; }

        void BeginRetry()
        {
            if (Handheld || bRetryRequested) return;
            bRetryRequested = true;
            Motion.LiftForRetry(FPlatformTime::Seconds(), SlateDelta(), ReducedMotion(), Widths());
            Apply(Motion.Read());
            EnsureTimer();
        }

    private:
        using FCardMotion = frontrooms::migration::caught_card::Motion;
        using FCardPose = frontrooms::migration::caught_card::Pose;
        using FRowPose = frontrooms::migration::caught_card::Row;

        void BuildHandheld(const FArguments& Arguments)
        {
            PaperTexture.Reset(LoadObject<UTexture2D>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Textures/UI/Touch/TouchFrostPaper.TouchFrostPaper")));
            TSharedPtr<FSlateBrush> FrostPaper;
            if (PaperTexture)
            {
                FrostPaper = MakeShared<FSlateBrush>();
                FrostPaper->DrawAs = ESlateBrushDrawType::Image;
                FrostPaper->SetResourceObject(PaperTexture.Get());
                FrostPaper->SetImageSize(FVector2D(PaperTexture->GetSizeX(), PaperTexture->GetSizeY()));
            }
            const auto& RunStats = Arguments._Summary;
            const auto Player = Arguments._Player;
            const auto* LocalController = Player.Get();
            const auto* World = LocalController ? LocalController->GetWorld() : nullptr;
            const APawn* Pawn = LocalController ? LocalController->GetPawn().Get() : nullptr;
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            const EFrontRoomsCaughtVenue Venue = Runtime && Pawn
                ? Runtime->GetCaughtVenue(Pawn->GetActorLocation()) : EFrontRoomsCaughtVenue::FrontRooms;
            const FString Language = FrontRoomsPhoneText::Language();
            const auto Gamepad = TAttribute<EHandheldDevice>::CreateLambda(
                [Player] { return HandheldGamepad(Player.Get()); });
            Handheld = SNew(SFrontRoomsCaughtHandheld)
                .Tag(TEXT("FrontRooms.Caught.Handheld"))
                .Stats(RunStats)
                .Language(Language)
                .Location(CaughtLocation(Venue, RunStats.Floor, Language))
                .Display(TAttribute<FrontRoomsTouchDisplay::FViewport>::CreateLambda([Player]
                {
                    const auto* Controller = Player.Get();
                    if (!Controller) return FrontRoomsTouchDisplay::FViewport{};
                    int32 Width = 0, Height = 0;
                    Controller->GetViewportSize(Width, Height);
                    return FrontRoomsTouchDisplay::Query(FVector2D(Width, Height));
                }))
                .StartedAt(Arguments._CapturedAt)
                .Device(HandheldInput(Player.Get()))
                .GamepadDevice(Gamepad)
                .PaperBrush(FrostPaper)
                .OpaqueWarmPass(Arguments._OpaqueWarmPass)
                .FrozenSceneBrush(TAttribute<TSharedPtr<const FSlateBrush>>::CreateLambda([Frost = Arguments._CameraFrost]
                {
                    return Frost ? Frost->BrushIfReady() : nullptr;
                }))
                .OnRetry(FFrontRoomsCaughtRetry::CreateSP(this, &SFrontRoomsCaughtOverlay::RetryHandheld, Player));
            ChildSlot[Handheld.ToSharedRef()];
        }

        bool RetryHandheld(TWeakObjectPtr<APlayerController> Player)
        {
            if (!Retry.IsBound()) return false;
            const auto* Controller = Player.Get();
            const auto* World = Controller ? Controller->GetWorld() : nullptr;
            if (auto* Client = World ? World->GetGameViewport() : nullptr)
                Handheld->LiftCurtain(*Client, CaughtRetryMap());
            Retry.Execute();
            return true;
        }

        static bool ReducedMotion()
        {
            return FrontRoomsTouchDisplay::PrefersReducedMotion();
        }

        static float SlateDelta()
        {
            return FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetDeltaTime() : 0.f;
        }

        FCardMotion::Widths Widths() const
        {
            return {float(Stats->GetDesiredSize().X), float(RetryLabel->GetDesiredSize().X + RetryKey->GetDesiredSize().X + 10.)};
        }

        FReply OnClicked()
        {
            BeginRetry();
            return FReply::Handled();
        }

        static void DrawRow(SWidget& Widget, const FRowPose& Row)
        {
            Widget.SetRenderTransform(FSlateRenderTransform(FVector2f(Row.offset, 0.f)));
            Widget.SetRenderOpacity(Row.alpha);
        }

        void Apply(const FCardPose& Pose)
        {
            Paper->SetRenderOpacity(Pose.paperAlpha / CaughtPaper.A);
            Title->SetRenderOpacity(Pose.titleAlpha);
            Subtitle->SetRenderOpacity(Pose.titleAlpha);
            DrawRow(*Stats, Pose.stats);
            DrawRow(*Rule, Pose.stats);
            DrawRow(*RetryAction, Pose.retry);
            // The marker rides on the retry action, which already provides its alpha and offset.
            Marker->SetRenderOpacity(Pose.markerEnabled ? 1.f : 0.f);
        }

        void EnsureTimer()
        {
            if (bTimerActive) return;
            bTimerActive = true;
            RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SFrontRoomsCaughtOverlay::TickMotion));
        }

        EActiveTimerReturnType TickMotion(double, float DeltaSeconds)
        {
            const auto& Pose = Motion.Advance(FPlatformTime::Seconds(), DeltaSeconds, RetryAction->IsHovered(), Widths());
            Apply(Pose);
            if (Motion.IsAnimating()) return EActiveTimerReturnType::Continue;

            bTimerActive = false;
            if (Pose.retryReady) Retry.ExecuteIfBound();
            return EActiveTimerReturnType::Stop;
        }

        TStrongObjectPtr<UTexture2D> PaperTexture;
        TSharedPtr<SFrontRoomsCaughtHandheld> Handheld;
        TSharedPtr<SWidget> Paper, Title, Subtitle, Stats, Rule, RetryAction, RetryKey, RetryLabel, Marker;
        FSimpleDelegate Retry;
        FCardMotion Motion;
        bool bTimerActive = false;
        bool bRetryRequested = false;
    };
}


// The old television says what the card in the hand says, in the same faces.
FFrontRoomsCaughtTvFacts FrontRoomsCaughtTvFactsOf(const FCaughtSummary& Stats, EFrontRoomsCaughtVenue Venue, const FString& Asked)
{
    namespace Model = frontrooms::migration::caughtHandheld;
    using namespace FrontRoomsPhoneText;
    const FString Locale = Asked.IsEmpty() ? Language() : Asked;
    const auto Key = [](std::string_view Value) { return FString(int32(Value.size()), ANSI_TO_TCHAR(Value.data())); };
    const auto Say = [&](std::string_view Value) { return Translate(Key(Value), Locale); };

    FFrontRoomsCaughtTvFacts Facts;
    Facts.Title = Say(Model::Title);
    Facts.Subtitle = Say(Model::Subtitle);
    Facts.Where = Format(Key(Model::LocationFormat), CaughtLocation(Venue, Stats.Floor, Locale), Locale);
    Facts.Retry = Say(Model::Retry);
    Facts.Numbers = {Format(Key(Model::SecondsFormat), LexToString(Stats.Seconds), Locale), LexToString(Stats.ZonesVisited),
        LexToString(Stats.KeysTaken), LexToString(Stats.DoorsBroken)};
    for (const std::string_view Label : Model::StatLabels) Facts.Labels.Add(Say(Label));

    const FCaughtType& Type = CaughtType(Locale);
    const TCHAR* Serif = Locale == TEXT("zh-Hans") ? TEXT("NotoSerifSC-Regular.ttf") : Locale == TEXT("zh-Hant") ? TEXT("NotoSerifTC-Regular.otf") :
        Locale == TEXT("ja") ? TEXT("NotoSerifJP-Regular.otf") : Locale == TEXT("ko") ? TEXT("NotoSerifKR-Regular.otf") : TEXT("SourceSerif4-Variable.ttf");
    Facts.Display = [&Type](float Pixels) { return CaughtFont(Type.Display, Pixels * PointsPerPixel * Type.DisplayScale, TEXT("Bold")); };
    Facts.Serif = [Serif](float Pixels) { return CaughtFont(Serif, Pixels * PointsPerPixel, TEXT("Regular")); };
    Facts.Detail = [&Type](float Pixels) { return CaughtFont(Type.Detail, Pixels * PointsPerPixel, TEXT("Normal")); };
    Facts.Mono = [](float Pixels) { return CaughtFont(TEXT("IBMPlexMono-Regular.ttf"), Pixels * PointsPerPixel, TEXT("Normal")); };
    return Facts;
}

void AFrontRoomsCampaignController::RetryCampaign()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>())
        if (!Mode->TryAgain(*this, false)) Mode->EndCampaignFromPause(*this);
}

void AFrontRoomsCampaignMode::ShowCaught(APlayerController& Player, int32 Floor, int32)
{
    if (bCaught) return;
    bCaught = true;
    CaughtAt = FPlatformTime::Seconds();
    FrontRoomsRoomAssets::ReadTitleAhead();
    Player.SetIgnoreMoveInput(true);
    Player.SetIgnoreLookInput(true);
    if (auto* Audio = GetWorld()->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>()) Audio->SetSuppressed(true);
    Player.bShowMouseCursor = true;
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));

    TWeakObjectPtr<APlayerController> RetryPlayer(&Player);
    const auto* WorldRuntime = GetRuntimeWorld();
    const auto Summary = WorldRuntime ? WorldRuntime->GetCaughtRunStats() : FCaughtSummary{Floor};
    const auto Learned = WorldRuntime ? WorldRuntime->GetCaughtRule() : NullOpt;
    const FString Rule = Learned ? FrontRoomsRunRecords::CaughtLine(*Learned, FrontRoomsPhoneText::Language()) : FString();
    const auto Restart = FSimpleDelegate::CreateLambda([RetryPlayer, bFixedSeed = bHasFixedSeed, Seed = PreviewSeed]
    {
        if (auto* Controller = RetryPlayer.Get()) OpenRetryLevel(*Controller, bFixedSeed, Seed);
    });
    const auto ShowCard = FSimpleDelegate::CreateWeakLambda(this, [this, RetryPlayer, Summary, Rule, Restart]
    {
        if (!RetryPlayer.IsValid() || !GEngine || !GEngine->GameViewport || GEngine->GameViewport->GetWorld() != GetWorld()) return;
        APlayerController& Player = *RetryPlayer;
        const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls();
        const bool bWarmCamera = IsAtTitle();
        const auto Frost = bHandheld && !bWarmCamera && Player.IsLocalController() && Player.GetViewTarget()
            ? FFrontRoomsCaughtFrost::Arm(*GEngine->GameViewport, *GetWorld()) : nullptr;
        const auto Overlay = SNew(SFrontRoomsCaughtOverlay)
            .Summary(Summary)
            .Rule(Rule)
            .Player(RetryPlayer)
            .CapturedAt(CaughtAt)
            .Handheld(bHandheld)
            .OpaqueWarmPass(bWarmCamera)
            .CameraFrost(Frost)
            .OnTryAgain(Restart);
        CaughtOverlay = Overlay;
        GEngine->GameViewport->AddViewportWidgetContent(Overlay, 60);
        if (const auto& Handheld = Overlay->GetHandheld())
        {
            Player.bShowMouseCursor = HandheldInput(&Player) == EHandheldDevice::Keyboard;
            Player.SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Handheld).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
            if (!Handheld->HasAnyUserFocus().IsSet())
                FSlateApplication::Get().SetKeyboardFocus(Handheld, EFocusCause::SetDirectly);
        }
    });

    // The old television takes the picture over from the game's own; it stops the world itself, once a raised phone has sunk.
    if (auto* Television = UFrontRoomsCaughtTv::Get(GetWorld()); Television && !IsAtTitle())
    {
        UFrontRoomsCaughtTv::FCatch Catch;
        const APawn* Pawn = Player.GetPawn();
        const auto Venue = WorldRuntime && Pawn ? WorldRuntime->GetCaughtVenue(Pawn->GetActorLocation()) : EFrontRoomsCaughtVenue::FrontRooms;
        Catch.Facts = FrontRoomsCaughtTvFactsOf(Summary, Venue);
        Catch.Facts.Tell(Rule);
        Catch.Key = [RetryPlayer]
        {
            using namespace FrontRoomsDesktopKeyboardActionBinding;
            switch (HandheldInput(RetryPlayer.Get()))
            {
                case EHandheldDevice::PlayStation: return FString(TEXT("\u00D7"));
                case EHandheldDevice::Nintendo: return FString(TEXT("B"));
                case EHandheldDevice::Xbox: return FString(TEXT("A"));
                default: return FString(Label(Key(RetryPlayer.Get(), EAction::EndRun)));
            }
        };
        Catch.Restart = Restart;
        Catch.Card = ShowCard;
        if (Television->Take(Player, MoveTemp(Catch))) return;
    }
    Player.SetPause(true);
    ShowCard.ExecuteIfBound();
}

bool AFrontRoomsCampaignMode::TryAgain(APlayerController& Player, bool bDelayedInput)
{
    if (!bCaught || (bDelayedInput && FPlatformTime::Seconds() - CaughtAt < .6)) return false;
    if (auto* Television = UFrontRoomsCaughtTv::Get(GetWorld()); Television && Television->IsOn()) Television->TryAgain();
    else if (CaughtOverlay) StaticCastSharedPtr<SFrontRoomsCaughtOverlay>(CaughtOverlay)->BeginRetry();
    else OpenRetryLevel(Player, bHasFixedSeed, PreviewSeed);
    return true;
}

void AFrontRoomsCampaignMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (CaughtOverlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(CaughtOverlay.ToSharedRef());
    CaughtOverlay.Reset();
    SetSoundCaptions(false);
    RemovePauseOverlay();
    if (RelayReadout && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(RelayReadout.ToSharedRef());
    RelayReadout.Reset();
    Super::EndPlay(Reason);
}


#if WITH_DEV_AUTOMATION_TESTS
#include "CanvasTypes.h"
#include "Misc/Crc.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FrontRoomsViewportAudit.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Widgets/SWindow.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"



IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaughtCardTest, "FrontRooms.UI.Caught.Card",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCaughtCardTest::RunTest(const FString&)
{
    const FString Language = FrontRoomsPhoneText::Language();
    const FCaughtSummary Summary{2, 86, 37, 1, 2};
    const auto Card = CaughtCard(Summary, FOnClicked::CreateLambda([] { return FReply::Handled(); }));
    const auto Stats = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Stats"));
    if (!TestTrue(TEXT("The Caught screen has a visible run statistics row"), Stats && Stats->GetType() == TEXT("STextBlock")))
        return false;
    const FString Shown = StaticCastSharedPtr<STextBlock>(Stats)->GetText().ToString();
    if (Language == TEXTVIEW("en"))
        TestEqual(TEXT("The authored original summary includes distinct zones, keys, elapsed seconds and broken doors"),
            Shown, FString(TEXT("LEVEL B1  /  86 S  /  37 ZONES  /  1 KEY  /  2 DOORS BROKEN")));
    if (Language == TEXTVIEW("zh-Hans"))
        TestEqual(TEXT("The selected language translates every part of the same stats row"),
            Shown, FString(TEXT("第 B1 层  /  86 秒  /  37 个区域  /  1 把钥匙  /  破门 2 扇")));
    const FString Singular = CaughtStatsLine({1, 0, 1, 0, 1}, TEXTVIEW("en")).ToString();
    TestEqual(TEXT("Each value uses its own singular or plural wording"), Singular,
        FString(TEXT("LEVEL 0  /  0 S  /  1 ZONE  /  0 KEYS  /  1 DOOR BROKEN")));
    using EVenue = EFrontRoomsCaughtVenue;
    TestEqual(TEXT("The English caught location keeps the basement token"), CaughtLocation(EVenue::Maze, 2, TEXTVIEW("en")),
        FString(TEXT("Level B1 / The maze")));
    TestEqual(TEXT("The English caught location keeps the Front Rooms name"), CaughtLocation(EVenue::FrontRooms, 2, TEXTVIEW("en")),
        FString(TEXT("Level 0 / Front Rooms")));
    TestEqual(TEXT("The Office always keeps its own level"), CaughtLocation(EVenue::Office, 4, TEXTVIEW("en")),
        FString(TEXT("Level 4 / Office")));
    TestEqual(TEXT("Low rooms use the active floor"), CaughtLocation(EVenue::LowRooms, 3, TEXTVIEW("en")),
        FString(TEXT("Level B2 / Low rooms")));
    TestEqual(TEXT("Tall halls use the active floor"), CaughtLocation(EVenue::TallHalls, 1, TEXTVIEW("en")),
        FString(TEXT("Level 0 / Tall halls")));
    const FString Chinese = CaughtLocation(EVenue::TallHalls, 2, TEXTVIEW("zh-Hans"));
    TestEqual(TEXT("The translated caught sentence retains the translated venue and floor"),
        FrontRoomsPhoneText::Format(TEXTVIEW("Caught in {0}."), Chinese, TEXTVIEW("zh-Hans")),
        FString(TEXT("被抓住的地点：第 B1 层 / 高大厅堂。")));

    const auto Title = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Title"));
    const auto Subtitle = FindCaughtElement(Card, TEXT("FrontRooms.Caught.Subtitle"));
    if (!TestTrue(TEXT("The title and subtitle are independent text blocks"),
        Title && Subtitle && Title->GetType() == TEXT("STextBlock") && Subtitle->GetType() == TEXT("STextBlock")))
        return false;
    TestEqual(TEXT("The title uses the original locale"),
        StaticCastSharedPtr<STextBlock>(Title)->GetText().ToString(), FrontRoomsPhoneText::Translate(TEXTVIEW("CAUGHT"), Language));
    TestEqual(TEXT("The approved subtitle uses the original locale"),
        StaticCastSharedPtr<STextBlock>(Subtitle)->GetText().ToString(),
        FrontRoomsPhoneText::Translate(TEXTVIEW("OCCUPANT ACCOUNTED FOR"), Language));
    TestTrue(TEXT("There is one clickable retry action"), FindCaughtElement(Card, TEXT("FrontRooms.Caught.Retry")).IsValid());

    constexpr int32 Width = 1920;
    constexpr int32 Height = 1080;
    auto* Renderer = new FWidgetRenderer(true);
    auto* Target = Renderer->DrawWidget(Card, FVector2D(Width, Height));
    TArray<FColor> Pixels;
    if (Target)
    {
        FlushRenderingCommands();
        FReadSurfaceDataFlags Readback;
        Readback.SetLinearToGamma(false);
        Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Readback);
    }
    BeginCleanup(Renderer);
    if (!TestEqual(TEXT("The real Slate card renders the full 1080p output"), Pixels.Num(), Width * Height))
        return false;

    const FColor Paper = Pixels[8 * Width + 8];
    TestTrue(TEXT("The fullscreen card uses the original light paper tone"),
        Paper.R > 195 && Paper.G > 195 && Paper.B > 185 && Paper.R >= Paper.B);
    int32 Ink = 0;
    int32 Accent = 0;
    TArray<FIntPoint> Bands;
    for (int32 Y = 250; Y < 830; ++Y)
    {
        int32 RowInk = 0;
        for (int32 X = 500; X < 1420; ++X)
        {
            const FColor Sample = Pixels[Y * Width + X];
            RowInk += Sample.R < 70 && Sample.G < 70 && Sample.B < 70;
            Accent += Sample.R > 200 && Sample.G > 170 &&
                int32(Sample.R) - Sample.B > 72 && int32(Sample.G) - Sample.B > 55;
        }
        Ink += RowInk;
        if (RowInk > 6)
        {
            if (Bands.IsEmpty() || Bands.Last().Y < Y - 2) Bands.Emplace(Y, Y);
            else Bands.Last().Y = Y;
        }
    }
    TestTrue(TEXT("The dark typography and single yellow action marker both paint"), Ink > 500 && Accent >= 12);
    if (TestTrue(TEXT("The title and subtitle have separate visible ink bands"), Bands.Num() >= 2))
    {
        const int32 Gap = Bands[1].X - Bands[0].Y - 1;
        TestTrue(FString::Printf(TEXT("The authored title-to-subtitle cap gap is 20 pixels, measured %d"), Gap),
            FMath::Abs(Gap - 20) <= 3);
    }

    FString Directory;
    if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), Directory))
    {
        TArray64<uint8> Encoded;
        FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Encoded);
        const FString File = Directory / FString::Printf(TEXT("caught-%s.png"), *Language);
        TestTrue(TEXT("The UI evidence PNG was saved"), FFileHelper::SaveArrayToFile(Encoded, *File));
    }
    return true;
}
namespace
{
    class FCaughtViewportRun final : public IAutomationLatentCommand
    {
    public:
        FCaughtViewportRun(FAutomationTestBase& InTest, IConsoleVariable& InMotion, bool bInHandheld = false)
            : Test(InTest), CameraMotion(InMotion), bHandheld(bInHandheld),
              bCameraMotionReduced(FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestCaughtReducedMotion"))),
              bReduced(bCameraMotionReduced || FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPreviewOSReduceMotion"))),
              bRequireFrost(bHandheld && FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestCaughtRequireFrost")))
        {
            // On desktop the old television comes first; this is the paper card behind it.
            if (Television) Television->SetWithCurrentPriority(0);
        }

        ~FCaughtViewportRun() override
        {
            RemoveFrostWitnesses();
            if (Television) Television->SetWithCurrentPriority(PreviousTelevision);
            if (bSetMotion) CameraMotion.SetWithCurrentPriority(PreviousMotion);
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= Deadline)
            {
                Test.AddError(TEXT("Timed out waiting for the real captured-card animation and campaign retry."));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const auto Window = Viewport->GetWindow();
            if (!Window) return false;

            if (RetryAt >= 0.)
            {
                if (World != CapturedWorld.Get())
                {
                    if (RetryReachedAt < 0.)
                    {
                        RetryReachedAt = Now;
                        Test.TestTrue(TEXT("Retry traveled to the actual campaign, preserving seed and retry options"),
                            World->URL.Map == TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview") &&
                            World->URL.HasOption(TEXT("Retry")) &&
                            FString(World->URL.GetOption(TEXT("Seed="), TEXT(""))) == SeedOption);
                        Test.TestFalse(TEXT("The previous caught overlay is gone after retry"),
                            FindCaughtElement(Window->GetContent(), bHandheld ? TEXT("FrontRooms.Caught.Handheld") :
                                TEXT("FrontRooms.Caught")).IsValid());
                        Test.TestFalse(TEXT("The fresh campaign viewport accepts gameplay input"), Viewport->IgnoreInput());
                    }
                    if (!bHandheld)
                    {
                        Test.TestTrue(TEXT("The caught title fades before real level travel"), bTitleLifted);
                        return true;
                    }

                    const auto Curtain = FindCaughtElement(Window->GetContent(), TEXT("FrontRooms.Caught.RetryCurtain"));
                    if (!bPaintedRetryCurtain)
                    {
                        if (!Test.TestTrue(TEXT("The frozen curtain is present on the actual retry map"), Curtain.IsValid()))
                            return true;
                        const auto Proof = SFrontRoomsCaughtHandheld::RetryCurtainForTest(*Curtain);
                        if (!Proof.AlphaOnRetryMap.IsSet()) return false;
                        Test.TestTrue(TEXT("The curtain paints visibly after travel"),
                            Proof.AlphaOnRetryMap.GetValue() > 0.f);
                        if (bRequireFrost)
                            Test.TestTrue(TEXT("The retry-map draw keeps the original frozen camera texture"),
                                Proof.FrozenResource && Proof.FrozenResource == HandheldLeaf->FrozenResourceForTest());
                        bPaintedRetryCurtain = true;
                    }
                    if (Curtain && Now - RetryReachedAt < 2.) return false;
                    Test.TestFalse(TEXT("The outgoing curtain removes itself from the retry viewport"), Curtain.IsValid());
                    return true;
                }
                if (!bHandheld) bTitleLifted |= Title->GetRenderOpacity() < .99f;
                return false;
            }

            if (CaughtAt < 0.)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart() && Now >= NextSpace)
                    {
                        Tap(*Player, *Viewport, EKeys::SpaceBar);
                        NextSpace = Now + .75;
                    }
                    return false;
                }
                const APawn* Pawn = Player->GetPawn();
                if (!Pawn || Player->GetViewTarget() != Pawn || !Mode->GetRuntimeWorld()) return false;
                if (bRequireFrost)
                {
                    if (!WitnessViewport.IsValid())
                    {
                        InstallFrostWitnesses(*Viewport);
                        return false;
                    }
                    if (!Audit.Ready(Test, *Viewport, TEXT("handheld-frost-witnesses"), 0, 2)) return false;
                    Test.AddInfo(FString::Printf(TEXT("Caught frost viewport transfer %d, rendered size %dx%d"),
                        int32(Viewport->Viewport->GetDisplayOutputFormat()),
                        Viewport->Viewport->GetSizeXY().X, Viewport->Viewport->GetSizeXY().Y));
                }
                PreviousMotion = CameraMotion.GetFloat();
                CameraMotion.SetWithCurrentPriority(bCameraMotionReduced ? 0.f : 1.f);
                Test.TestEqual(TEXT("The OS preview leaves the in-game motion setting at its chosen level"),
                    CameraMotion.GetFloat(), bCameraMotionReduced ? 0.f : 1.f);
                bSetMotion = true;
                CapturedWorld = World;
                SeedOption = World->URL.GetOption(TEXT("Seed="), TEXT(""));
                if (!Test.TestTrue(TEXT("The audit campaign has a fixed seed"), !SeedOption.IsEmpty())) return true;
                CaughtAt = Now;
                Mode->ShowCaught(*Player, 1, 0);
                if (bHandheld)
                {
                    const auto Leaf = FindCaughtElement(Window->GetContent(), TEXT("FrontRooms.Caught.Handheld"));
                    if (!Test.TestTrue(TEXT("Capture attaches the handheld card to the live viewport"), Leaf.IsValid())) return true;
                    HandheldLeaf = StaticCastSharedPtr<SFrontRoomsCaughtHandheld>(Leaf);
                    Test.TestTrue(TEXT("Capture pauses the campaign before handheld interaction"), Player->IsPaused());
                    Test.TestFalse(TEXT("The handheld card displays the localized location sentence"), HandheldLeaf->LocationForTest().IsEmpty());
                    return false;
                }
                const auto Root = FindCaughtElement(Window->GetContent(), TEXT("FrontRooms.Caught"));
                if (!Test.TestTrue(TEXT("Capture attaches the actual card to the live viewport"), Root.IsValid())) return true;
                const auto Find = [&Root](const TCHAR* Tag) { return FindCaughtElement(Root.ToSharedRef(), Tag); };
                Paper = Find(TEXT("FrontRooms.Caught.Paper"));
                Title = Find(TEXT("FrontRooms.Caught.Title"));
                Stats = Find(TEXT("FrontRooms.Caught.Stats"));
                Action = Find(TEXT("FrontRooms.Caught.Retry"));
                Marker = Find(TEXT("FrontRooms.Caught.Marker"));
                if (!Test.TestTrue(TEXT("All five separately animated widgets are attached"), Paper && Title && Stats && Action && Marker))
                    return true;
                Test.TestTrue(TEXT("Capture freezes the game while the viewport animation starts"),
                    Player->IsPaused() && Paper->GetRenderOpacity() < .2f && Title->GetRenderOpacity() < .1f &&
                    Stats->GetRenderOpacity() < .1f && Action->GetRenderOpacity() < .1f);
                Test.TestFalse(TEXT("Immediate gamepad confirm remains gated"), Mode->TryAgain(*Player, true));
                return false;
            }

            if (bHandheld)
            {
                if (!bCheckedEarlyInput && Now - CaughtAt >= .04 && Now - CaughtAt < .5 && HandheldLeaf->RetryPositionForTest())
                {
                    bCheckedEarlyInput = true;
                    Test.TestTrue(TEXT("The handheld modal receives Slate user focus"), HandheldLeaf->HasAnyUserFocus().IsSet());
                    const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
                    FSlateApplication::Get().ProcessKeyDownEvent(Enter);
                }
                if (bRequireFrost && Now - CaughtAt >= .65 && FirstFrostSample < 0.)
                {
                    if (!ReadFrost(FrostChecksum)) return true;
                    FirstFrostSample = Now;
                }
                if (Now - CaughtAt < 1. || (bRequireFrost && Now - FirstFrostSample < .25)) return false;
                if (bRequireFrost)
                {
                    uint32 Later = 0;
                    if (!ReadFrost(Later) || !Test.TestEqual(TEXT("The camera texture is frozen through the settlement animation"), Later, FrostChecksum))
                        return true;
                }
                if (!Test.TestTrue(TEXT("An early confirm was sent to the arranged handheld modal"), bCheckedEarlyInput)) return true;
                if (!Test.TestTrue(TEXT("The early handheld confirm did not retry"), Player->IsPaused())) return true;
                if (!Audit.Ready(Test, *Viewport, TEXT("handheld-caught-settled"), FCString::Atoi(*SeedOption), 0)) return false;
                const auto Position = HandheldLeaf->RetryPositionForTest();
                if (!Test.TestTrue(TEXT("The arranged handheld retry chip has an actual touch point"), Position.IsSet())) return true;
                const auto User = FPlatformUserId::CreateFromInternalId(0);
                const auto Device = FInputDeviceId::CreateFromInternalId(0);
                auto& Slate = FSlateApplication::Get();
                RemoveFrostWitnesses();
                RetryAt = Now;
                Slate.OnTouchStarted(Window->GetNativeWindow(), *Position, 1.f, 0, User, Device);
                Test.TestTrue(TEXT("Touch down leaves retry armed and the old world paused"), Player->IsPaused());
                Slate.OnTouchEnded(*Position, 0, User, Device);
                Test.TestTrue(TEXT("Touch release installs the frozen curtain in the current viewport before travel"),
                    FindCaughtElement(Window->GetContent(), TEXT("FrontRooms.Caught.RetryCurtain")).IsValid());
                return false;
            }

            const float Alpha = Stats->GetRenderOpacity();
            const auto& Transform = Stats->GetRenderTransform();
            const double X = Transform.IsSet() ? Transform.GetValue().GetTranslation().X : 0.;
            bShifted |= FMath::Abs(X) > .001;
            bFadeSample |= Alpha > .001f && Alpha < .999f;
            bStaggered |= Alpha > Action->GetRenderOpacity() + .001f;
            if (Now - CaughtAt < .36) return false;
            if (!Audit.Ready(Test, *Viewport, TEXT("desktop-caught-settled"), FCString::Atoi(*SeedOption), 0)) return false;
            Test.TestTrue(TEXT("The material, title, stats, action and marker all settle at full opacity"),
                Paper->GetRenderOpacity() > .999f && Title->GetRenderOpacity() > .999f && Alpha > .999f &&
                Action->GetRenderOpacity() > .999f && Marker->GetRenderOpacity() > .999f && FMath::Abs(X) <= .001);
            Test.TestTrue(TEXT("A live partial statistics fade was sampled"), bFadeSample);
            Test.TestEqual(TEXT("Only normal motion gives the stats a lateral offset"), bShifted, !bReduced);
            Test.TestEqual(TEXT("Only normal motion staggers the two action rows"), bStaggered, !bReduced);
            Test.AddInfo(FString::Printf(TEXT("Caught %s motion, partial=%d shifted=%d staggered=%d"),
                bReduced ? TEXT("reduced") : TEXT("normal"), bFadeSample, bShifted, bStaggered));
            RetryAt = Now;
            Tap(*Player, *Viewport, EKeys::R);
            return false;
        }

    private:
        void InstallFrostWitnesses(UGameViewportClient& Client)
        {
            WitnessViewport = &Client;
            CanvasWitness = Client.OnDrawn().AddLambda([WeakClient = WitnessViewport]
            {
                auto* Active = WeakClient.Get();
                auto* World = Active ? Active->GetWorld() : nullptr;
                if (!World || !Active->Viewport) return;
                FCanvas Canvas(Active->Viewport, nullptr, World, World->GetFeatureLevel());
                Canvas.DrawTile(64., 64., 128., 128., 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 0.f, 1.f));
                Canvas.Flush_GameThread(true);
            });
            SlateWitness = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 64.f, 64.f, 0.f)
                [
                    SNew(SBox).WidthOverride(128.f).HeightOverride(128.f)
                    [SNew(SColorBlock).Color(FLinearColor(0.f, 1.f, 1.f))]
                ];
            Client.AddViewportWidgetContent(SlateWitness.ToSharedRef(), 59);
        }

        void RemoveFrostWitnesses()
        {
            if (auto* Client = WitnessViewport.Get())
            {
                Client->OnDrawn().Remove(CanvasWitness);
                if (SlateWitness) Client->RemoveViewportWidgetContent(SlateWitness.ToSharedRef());
            }
            SlateWitness.Reset();
            WitnessViewport.Reset();
        }

        bool ReadFrost(uint32& Checksum)
        {
            auto* Target = Cast<UTextureRenderTarget2D>(HandheldLeaf->FrozenResourceForTest());
            if (!Test.TestNotNull(TEXT("The real DX12 handset uses a frozen camera texture"), Target)) return false;
            if (!Test.TestTrue(TEXT("The frozen camera texture has the authored 480x268 sRGB BGRA8 output"),
                Target->SizeX == 480 && Target->SizeY == 268 && Target->GetFormat() == PF_B8G8R8A8 && Target->SRGB))
                return false;
            auto* RenderTarget = Target->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("The camera texture has an initialized render resource"), RenderTarget)) return false;
            TArray<FColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_UNorm);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("The frozen texture yields an initialized GPU image"),
                RenderTarget->ReadPixels(Pixels, Flags) && Pixels.Num() == Target->SizeX * Target->SizeY))
                return false;
            int32 Darkest = 255, Lightest = 0, UiWitnessPixels = 0;
            for (const FColor& Pixel : Pixels)
            {
                const int32 Luma = (Pixel.R * 54 + Pixel.G * 183 + Pixel.B * 19) >> 8;
                Darkest = FMath::Min(Darkest, Luma);
                Lightest = FMath::Max(Lightest, Luma);
                UiWitnessPixels += Pixel.B > 215 && ((Pixel.R > 215 && Pixel.G < 35) ||
                    (Pixel.R < 35 && Pixel.G > 215));
            }
            Checksum = FCrc::MemCrc32(Pixels.GetData(), Pixels.Num() * sizeof(FColor));
            Test.AddInfo(FString::Printf(TEXT("Caught frost GPU samples range %d..%d, UI sentinel pixels %d, CRC %08x"),
                Darkest, Lightest, UiWitnessPixels, Checksum));
            return Test.TestTrue(TEXT("The frozen frame contains the live scene without either UI sentinel"),
                Lightest - Darkest >= 15 && UiWitnessPixels == 0);
        }

        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, const FKey& Key)
        {
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            for (const EInputEvent Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        IConsoleVariable& CameraMotion;
        IConsoleVariable* const Television = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Caught.Tv"));
        const int32 PreviousTelevision = Television ? Television->GetInt() : 1;
        const bool bHandheld;
        const bool bCameraMotionReduced;
        const bool bReduced;
        const bool bRequireFrost;
        TWeakObjectPtr<UGameViewportClient> WitnessViewport;
        TSharedPtr<SWidget> SlateWitness;
        FDelegateHandle CanvasWitness;
        double FirstFrostSample = -1.;
        uint32 FrostChecksum = 0;
        const double Deadline = FPlatformTime::Seconds() + 105.;
        FrontRoomsViewportAudit::FFrame Audit;
        TWeakObjectPtr<UWorld> CapturedWorld;
        TSharedPtr<SFrontRoomsCaughtHandheld> HandheldLeaf;
        TSharedPtr<SWidget> Paper, Title, Stats, Action, Marker;
        FString SeedOption;
        double NextSpace = 0., CaughtAt = -1., RetryAt = -1., RetryReachedAt = -1.;
        float PreviousMotion = 0.f;
        bool bSetMotion = false, bShifted = false, bFadeSample = false, bStaggered = false, bTitleLifted = false;
        bool bCheckedEarlyInput = false, bPaintedRetryCurtain = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaughtDesktopViewportTest, "FrontRooms.Visual.Play.CaughtDesktop",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsCaughtDesktopViewportTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("This capture uses desktop presentation"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("Camera Motion preference"), Motion)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCaughtViewportRun>(*this, *Motion));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaughtHandheldViewportTest, "FrontRooms.Visual.Play.CaughtHandheld",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsCaughtHandheldViewportTest::RunTest(const FString&)
{
    if (!TestTrue(TEXT("This capture uses handheld presentation"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("Camera Motion preference"), Motion)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCaughtViewportRun>(*this, *Motion, true));
    return true;
}

#endif
