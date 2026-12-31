#include "FrontRoomsCaptions.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Text/PlainTextLayoutMarshaller.h"
#include "Framework/Text/SlateTextLayout.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsTouchDisplay.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace FrontRoomsCaptions
{
    void FQueue::Post(const TCHAR* Text, TOptional<FVector> Source, float Seconds)
    {
        if (!Text || !*Text || !FMath::IsFinite(Seconds)) return;
        const int32 Existing = Lines.IndexOfByPredicate([Text](const FLine& Line) { return Line.Text == Text; });
        if (Existing != INDEX_NONE)
        {
            Seconds = FMath::Max(Lines[Existing].Remaining, Seconds);
            Lines.RemoveAt(Existing);
        }
        if (Lines.Num() == 3) Lines.RemoveAt(0);
        Lines.Add({Text, Source, FMath::Max(.01f, Seconds)});
    }

    void FQueue::Advance(float Seconds)
    {
        for (int32 I = Lines.Num() - 1; I >= 0; --I)
        {
            Lines[I].Remaining -= Seconds;
            if (Lines[I].Remaining <= 0.f) Lines.RemoveAt(I);
        }
    }

    const TCHAR* FQueue::Direction(FVector Eye, FVector Forward, FVector Source)
    {
        const FVector2D To(Source.X - Eye.X, Source.Y - Eye.Y);
        const FVector2D Facing(Forward.X, Forward.Y);
        if (To.SizeSquared() < 150. * 150. || Facing.SizeSquared() < .000001) return nullptr;
        const double Degrees = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Facing, To),
            FVector2D::DotProduct(Facing, To)));
        if (FMath::Abs(Degrees) <= 45.) return TEXT("AHEAD");
        if (FMath::Abs(Degrees) >= 135.) return TEXT("BEHIND");
        return Degrees > 0. ? TEXT("RIGHT") : TEXT("LEFT");
    }

    FString FQueue::Format(const FLine& Line, FVector Eye, FVector Forward, TFunctionRef<FString(const FString&)> Translate)
    {
        FString Result = Translate(Line.Text);
        const TCHAR* Where = Line.Source ? Direction(Eye, Forward, Line.Source.GetValue()) : nullptr;
        if (!Where) return Result;
        const bool bBracket = Result.RemoveFromEnd(TEXT("]"));
        Result += TEXT("  ·  ") + Translate(Where);
        if (bBracket) Result += TEXT("]");
        return Result;
    }

    bool PhoneOverlapsCaption(FVector2D PhoneBounds, double PhoneViewportWidth, double ViewportWidth,
        double CaptionWidth)
    {
        if (PhoneViewportWidth <= 0. || ViewportWidth <= 0. || CaptionWidth <= 0. || PhoneBounds.X >= PhoneBounds.Y)
            return false;

        // The phone bounds are in pixels. The caption panel is centered in Slate units.
        const double Centre = PhoneViewportWidth * .5;
        const double HalfWidth = Centre * CaptionWidth / ViewportWidth;
        return PhoneBounds.X < Centre + HalfWidth && PhoneBounds.Y > Centre - HalfWidth;
    }

    namespace
    {
        constexpr double HandheldPanelWidth = 234.;
        constexpr double HandheldLinePitch = 20.;
        constexpr double HandheldVerticalPadding = 5.;
    }

    FHandheldLayout LayoutHandheld(FVector2D Frame, const FMargin& BleedInsets, int32 RowCount)
    {
        FVector2D Centre = Frame * .5;
        const FVector2D SafeMin(BleedInsets.Left, BleedInsets.Top);
        const FVector2D SafeMax(Frame.X - BleedInsets.Right, Frame.Y - BleedInsets.Bottom);
        if (SafeMin.X < SafeMax.X && SafeMin.Y < SafeMax.Y)
        {
            Centre.X = FMath::Clamp(Centre.X, SafeMin.X, SafeMax.X);
            Centre.Y = FMath::Clamp(Centre.Y, SafeMin.Y, SafeMax.Y);
        }
        Centre.Y += 66.;
        return {Centre, 2. * HandheldVerticalPadding + HandheldLinePitch * FMath::Max(1, RowCount)};
    }

    double FHandheldLayout::RowCentreY(int32 Row) const
    {
        return TopCentre.Y + HandheldVerticalPadding + (Row + .5) * HandheldLinePitch;
    }

    double FHandheldLayout::ClearPhone(FVector2D Frame, const FBox2D& BodyPixels, FVector2D ViewportPixels,
        double Lift) const
    {
        if (ViewportPixels.GetMin() <= 0. || !BodyPixels.bIsValid ||
            BodyPixels.Min.X >= BodyPixels.Max.X || BodyPixels.Min.Y >= BodyPixels.Max.Y)
            return 0.;

        const FVector2D ToPoints = Frame / ViewportPixels;
        const double HalfWidth = HandheldPanelWidth * .5;
        if (BodyPixels.Min.X * ToPoints.X >= TopCentre.X + HalfWidth ||
            BodyPixels.Max.X * ToPoints.X <= TopCentre.X - HalfWidth)
            return 0.;

        // The handset body uses bottom-left screen pixels. The caption panel hangs down from its top edge.
        const double PhoneTop = Frame.Y - BodyPixels.Max.Y * ToPoints.Y;
        const double Need = TopCentre.Y + PanelHeight + 12. - PhoneTop;
        const double Room = TopCentre.Y - 24.;
        return FMath::RoundHalfToEven(FMath::Max(0., FMath::Min(Need, Room)) * Lift);
    }

    const TCHAR* HandheldFace(FStringView Language)
    {
        if (Language == TEXT("zh-Hans")) return TEXT("NotoSerifSC-Regular.ttf");
        if (Language == TEXT("zh-Hant")) return TEXT("NotoSerifTC-Regular.otf");
        if (Language == TEXT("ja")) return TEXT("NotoSerifJP-Regular.otf");
        if (Language == TEXT("ko")) return TEXT("NotoSerifKR-Regular.otf");
        return TEXT("SourceSerif4-Variable.ttf");
    }

    void Post(UWorld* World, const TCHAR* Text, TOptional<FVector> Source, float Seconds, float RangeCm)
    {
        if (auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr)
            Mode->PostSoundCaption(Text, Source, Seconds, RangeCm);
    }
}

namespace
{
    FSlateFontInfo CaptionFont(FStringView Language, double CanvasPixels)
    {
        static TMap<FName, TSharedPtr<const FCompositeFont>> LoadedFaces;
        const auto FindFace = [](const TCHAR* File) -> TSharedPtr<const FCompositeFont>
        {
            auto& Face = LoadedFaces.FindOrAdd(FName(File));
            if (!Face)
            {
                const FString Path = FPaths::ConvertRelativePathToFull(
                    FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
                if (FPaths::FileExists(Path))
                    Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            }
            return Face;
        };
        auto Face = FindFace(FrontRoomsCaptions::HandheldFace(Language));
        if (!Face) Face = FindFace(FrontRoomsCaptions::HandheldFace(TEXT("en")));
        const float Size = static_cast<float>(CanvasPixels * (72. / 96.));
        return Face ? FSlateFontInfo(Face, Size) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
    }

    void PaintCaptionRow(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FString& Text, const FSlateFontInfo& Font, FVector2D Centre, FVector2D PixelScale, float Remaining)
    {
        const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const FVector2D Size = Measure->Measure(Text, Font);
        const FVector2D TopLeft = Centre - Size * .5;
        const float Alpha = FMath::RoundHalfToEven(FMath::Clamp(Remaining / .3f, 0.f, 1.f) * 255.f) / 255.f;
        const auto Draw = [&](int32 DrawLayer, FVector2D At, FLinearColor Color)
        {
            FSlateDrawElement::MakeText(Elements, DrawLayer,
                Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(At))),
                Text, Font, ESlateDrawEffect::None, Color);
        };
        // The original uGUI keyline uses four diagonal one-unit copies of the same glyphs.
        const auto Ink = FLinearColor(FColor(20, 20, 20)).CopyWithNewOpacity(.7763932f * Alpha);
        for (const double X : {-PixelScale.X, PixelScale.X})
            for (const double Y : {-PixelScale.Y, PixelScale.Y})
                Draw(Layer, TopLeft + FVector2D(X, Y), Ink);
        Draw(Layer + 1, TopLeft, FLinearColor(FColor(244, 241, 232)).CopyWithNewOpacity(Alpha));
    }

    class SLandingLine final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SLandingLine) {}
            SLATE_ARGUMENT(TFunction<FString()>, Text)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Text = Args._Text;
            SetVisibility(EVisibility::HitTestInvisible);
            ForceVolatile(true);
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
            int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FString Line = Text();
            const FVector2D View = Geometry.GetLocalSize();
            if (Line.IsEmpty() || View.X < 1. || View.Y < 1.) return Layer;
            const double Scale = FMath::Sqrt(View.X / 1920. * View.Y / 1080.);
            const FVector2D Centre(View.X * .5 + 10. * Scale, View.Y - 132. * Scale);
            PaintCaptionRow(Geometry, Elements, Layer, Line, CaptionFont(FrontRoomsPhoneText::Language(), 24. * Scale),
                Centre, FVector2D(Scale), 1.f);
            return Layer + 1;
        }

    private:
        TFunction<FString()> Text;
    };

    class SSoundCaptions final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSoundCaptions) {}
            SLATE_ARGUMENT(AFrontRoomsCampaignMode*, Campaign)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Campaign = Args._Campaign;
            SetVisibility(EVisibility::HitTestInvisible);
            WrapLayout = FSlateTextLayout::Create(this, FTextBlockStyle());
            WrapLayout->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
            WrapMarshaller = FPlainTextLayoutMarshaller::Create();
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
            int32 Layer, const FWidgetStyle&, bool) const override
        {
            const auto* Mode = Campaign.Get();
            if (!Mode || !Mode->GetRuntimeWorld() || Mode->GetWorld()->IsPaused()) return Layer;
            const auto& Lines = Mode->GetSoundCaptions().Lines;
            if (Lines.IsEmpty()) return Layer;
            const auto* Runtime = Mode->GetRuntimeWorld();
            const auto* Phone = Runtime->GetPhone();
            const auto* Station = Runtime->GetOpeningStation();
            const auto* Tv = Station ? Station->Television.Get() : nullptr;
            if ((Phone && Phone->IsReaderOpen()) || (Tv && Tv->IsWatching()) || Runtime->GetReception()->IsCloseUpOpen()) return Layer;
            auto* Player = Mode->GetWorld()->GetFirstPlayerController();
            if (!Player) return Layer;
            FVector Eye;
            FRotator Rotation;
            Player->GetPlayerViewPoint(Eye, Rotation);

            const FVector2D View = Geometry.GetLocalSize();
            if (View.X < 1. || View.Y < 1.) return Layer;
            const float PhoneLift = Phone ? Phone->GetLift() : 0.f;
            TOptional<FFrontRoomsPhoneTouchGeometry> Placement;
            if (PhoneLift > 0.f)
            {
                const APawn* Pawn = Player->GetPawn();
                const auto* Handset = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;
                if (Handset) Placement = Handset->QueryPhoneTouchGeometry(*Player);
            }
            const FString Language = FrontRoomsPhoneText::Language();
            const auto Translate = [&Language](const FString& Key) { return FrontRoomsPhoneText::Translate(Key, Language); };

            int32 ViewportWidth = 0, ViewportHeight = 0;
            Player->GetViewportSize(ViewportWidth, ViewportHeight);
            const auto Display = FrontRoomsTouchDisplay::Query({double(ViewportWidth), double(ViewportHeight)});
            if (Display.bHandheld && Display.Points.GetMin() > 0.)
            {
                using namespace FrontRoomsCaptions;
                const FVector2D SlateScale = View / Display.Points;
                const auto Font = CaptionFont(Language, FHandheldLayout::FontPoints * SlateScale.Y);
                const int32 RowCount = WrapHandheldCaptions(Lines, Eye, Rotation.Vector(), Translate, Font,
                    static_cast<float>(FHandheldLayout::WrapPoints * SlateScale.X));
                const auto Mobile = LayoutHandheld(Display.Points, Display.BleedInsets, RowCount);
                double Lift = 0.;
                if (Placement)
                {
                    const FBox2D Body(FVector2D(Placement->Body.left, Placement->Body.bottom),
                        FVector2D(Placement->Body.right, Placement->Body.top));
                    Lift = Mobile.ClearPhone(Display.Points, Body, {Placement->Frame.x, Placement->Frame.y}, PhoneLift);
                }
                PaintHandheldCaptions(Geometry, Elements, Layer, Lines, Mobile, SlateScale, Font, Lift);
                return Layer + 1;
            }

            const double Scale = FMath::Sqrt(View.X / 1920. * View.Y / 1080.);
            const double PanelHeight = (20. + 28. * Lines.Num()) * Scale;
            double CentreY = 208. * Scale;
            constexpr double CaptionPanelWidth = 920.;
            if (Placement && Placement->Frame.y > 0.f &&
                FrontRoomsCaptions::PhoneOverlapsCaption({Placement->Body.left, Placement->Body.right},
                    Placement->Frame.x, View.X, CaptionPanelWidth * Scale))
            {
                const double BodyTop = Placement->Body.top * View.Y / Placement->Frame.y;
                const double Lift = FMath::Min(BodyTop + 12. * Scale - CentreY + PanelHeight * .5,
                    View.Y - 24. * Scale - CentreY - PanelHeight * .5);
                CentreY += FMath::RoundHalfToEven(FMath::Max(0., Lift) * PhoneLift / Scale) * Scale;
            }
            const auto Font = CaptionFont(Language, 20. * Scale);
            for (int32 I = 0; I < Lines.Num(); ++I)
            {
                const FString Text = FrontRoomsCaptions::FQueue::Format(Lines[I], Eye, Rotation.Vector(), Translate);
                const FVector2D Centre(View.X * .5, View.Y - CentreY + (I - (Lines.Num() - 1) * .5) * 28. * Scale);
                PaintCaptionRow(Geometry, Elements, Layer, Text, Font, Centre, FVector2D(Scale), Lines[I].Remaining);
            }
            return Layer + 1;
        }

    private:
        int32 WrapHandheldCaptions(TConstArrayView<FrontRoomsCaptions::FLine> Lines, FVector Eye, FVector Facing,
            TFunctionRef<FString(const FString&)> Translate, const FSlateFontInfo& Font, float Width) const
        {
            const bool bNewMetrics = CachedFont != Font || CachedWidth != Width;
            if (bNewMetrics)
            {
                CachedFont = Font;
                CachedWidth = Width;
                WrapLayout->SetDefaultTextStyle(FTextBlockStyle().SetFont(Font));
                WrapLayout->SetWrappingWidth(Width);
            }

            Wrapped.SetNum(Lines.Num());
            int32 Rows = 0;
            for (int32 Index = 0; Index < Lines.Num(); ++Index)
            {
                auto& Caption = Wrapped[Index];
                FString Text = FrontRoomsCaptions::FQueue::Format(Lines[Index], Eye, Facing, Translate);
                if (bNewMetrics || Text != Caption.Text)
                {
                    Caption.Text = MoveTemp(Text);
                    Caption.Rows.Reset();
                    WrapLayout->ClearLines();
                    WrapMarshaller->SetText(Caption.Text, *WrapLayout);
                    WrapLayout->UpdateIfNeeded();
                    const auto& Models = WrapLayout->GetLineModels();
                    for (const auto& Row : WrapLayout->GetLineViews())
                        Caption.Rows.Add(Models[Row.ModelIndex].Text->Mid(Row.Range.BeginIndex, Row.Range.Len()));
                }
                Rows += Caption.Rows.Num();
            }
            return Rows;
        }

        void PaintHandheldCaptions(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
            TConstArrayView<FrontRoomsCaptions::FLine> Lines, const FrontRoomsCaptions::FHandheldLayout& Layout,
            FVector2D SlateScale, const FSlateFontInfo& Font, double Lift) const
        {
            int32 RowIndex = 0;
            for (int32 Index = 0; Index < Lines.Num(); ++Index)
            {
                for (const FString& Text : Wrapped[Index].Rows)
                {
                    const FVector2D Centre(Layout.TopCentre.X * SlateScale.X, (Layout.RowCentreY(RowIndex++) - Lift) * SlateScale.Y);
                    PaintCaptionRow(Geometry, Elements, Layer, Text, Font, Centre, SlateScale, Lines[Index].Remaining);
                }
            }
        }

        struct FWrappedCaption
        {
            FString Text;
            TArray<FString, TInlineAllocator<2>> Rows;
        };

        TWeakObjectPtr<AFrontRoomsCampaignMode> Campaign;
        TSharedPtr<FSlateTextLayout> WrapLayout;
        TSharedPtr<FPlainTextLayoutMarshaller> WrapMarshaller;
        mutable TArray<FWrappedCaption, TInlineAllocator<3>> Wrapped;
        mutable FSlateFontInfo CachedFont;
        mutable float CachedWidth = 0.f;
    };
}

TSharedRef<SWidget> FrontRoomsCaptions::MakeLandingLine(TFunction<FString()> Text)
{
    return SNew(SLandingLine).Text(MoveTemp(Text));
}

void AFrontRoomsCampaignMode::SetSoundCaptions(bool bEnabled)
{
    bSoundCaptions = bEnabled;
    auto* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!bEnabled)
    {
        SoundCaptions.Lines.Reset();
        if (Viewport && CaptionOverlay) Viewport->RemoveViewportWidgetContent(CaptionOverlay.ToSharedRef());
        CaptionOverlay.Reset();
    }
    else if (bStarted && Viewport && !CaptionOverlay)
    {
        CaptionOverlay = SNew(SSoundCaptions).Campaign(this);
        Viewport->AddViewportWidgetContent(CaptionOverlay.ToSharedRef(), 20);
    }
}

void AFrontRoomsCampaignMode::PostSoundCaption(const TCHAR* Text, TOptional<FVector> Source, float Seconds, float RangeCm)
{
    if (!bSoundCaptions || !bStarted || bCaught) return;
    if (RangeCm > 0.f && Source)
    {
        const auto* Player = GetWorld()->GetFirstPlayerController();
        if (!Player) return;
        FVector Eye;
        FRotator Rotation;
        Player->GetPlayerViewPoint(Eye, Rotation);
        if (FVector::DistSquared(Eye, Source.GetValue()) > FMath::Square(RangeCm)) return;
    }
    SoundCaptions.Post(Text, Source, Seconds);
}

void AFrontRoomsCampaignMode::Tick(float DeltaSeconds)
{
    FollowWindow();
    if (GetWorld()->IsPaused()) return;
    Super::Tick(DeltaSeconds);
    if (SoundCaptions.Lines.IsEmpty() || bCaught || bCampaignPaused || !bStarted) return;
    const auto* Runtime = GetRuntimeWorld();
    if (Runtime && !Runtime->GetPhone()->IsReaderOpen() && !Runtime->GetReception()->IsCloseUpOpen())
        SoundCaptions.Advance(DeltaSeconds);
}
