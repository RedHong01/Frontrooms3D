#include "FrontRoomsCaptions.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStationEnvironment.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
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

    void Post(UWorld* World, const TCHAR* Text, TOptional<FVector> Source, float Seconds, float RangeCm)
    {
        if (auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr)
            Mode->PostSoundCaption(Text, Source, Seconds, RangeCm);
    }
}

namespace
{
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
            // Unity defaults to finished languages (currently English). Its explicit preview option also accepts drafts.
            FString Language;
            if (GConfig) GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), Language, GGameUserSettingsIni);
            FParse::Value(FCommandLine::Get(), TEXT("frLanguage="), Language);
            const TCHAR* Arg = FCommandLine::Get();
            FString Token;
            while (FParse::Token(Arg, Token, false))
                if (Token == TEXT("-frLanguage")) { FParse::Token(Arg, Language, false); break; }
            const TCHAR* Known[] = {TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("ru"), TEXT("es"), TEXT("pt-BR"),
                TEXT("de"), TEXT("fr"), TEXT("ja"), TEXT("ko")};
            for (const TCHAR* Code : Known)
            {
                if (!Language.Equals(Code, ESearchCase::IgnoreCase)) continue;
                TArray<FString> Rows;
                const FString Table = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Language") / (FString(Code) + TEXT(".txt"));
                if (!FFileHelper::LoadFileToStringArray(Rows, *Table)) break;
                for (const auto& Row : Rows)
                {
                    FString English, Rest, Value, Note;
                    if (Row.StartsWith(TEXT("#")) || !Row.Split(TEXT("\t"), &English, &Rest)) continue;
                    if (!Rest.Split(TEXT("\t"), &Value, &Note)) Value = Rest;
                    Translations.Add(English, Value);
                }
                break;
            }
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
            const auto* Player = Mode->GetWorld()->GetFirstPlayerController();
            if (!Player) return Layer;
            FVector Eye;
            FRotator Rotation;
            Player->GetPlayerViewPoint(Eye, Rotation);

            const FVector2D View = Geometry.GetLocalSize();
            if (View.X < 1. || View.Y < 1.) return Layer;
            const double Scale = FMath::Sqrt(View.X / 1920. * View.Y / 1080.);
            const double PanelHeight = (20. + 28. * Lines.Num()) * Scale;
            double CentreY = 208. * Scale;
            if (Phone && Phone->GetLift() > 0.f)
            {
                const double PixelScale = FMath::Max(.01f, Geometry.GetAccumulatedLayoutTransform().GetScale());
                const double Dot = FMath::Max(1., FMath::Min3(View.Y * PixelScale / 540.,
                    View.Y * PixelScale * .85 / 192., View.X * PixelScale * .92 / 144.));
                const double Glass = FMath::RoundHalfToEven(192. * Dot) / PixelScale;
                const double Panel = FMath::Clamp(Glass, .05 * View.Y, 1.6 * View.Y);
                const double BodyTop = FMath::CeilToDouble(FMath::RoundHalfToEven(.026 * View.Y * PixelScale)
                    + (Glass * .5 + Panel * .93036) * PixelScale) / PixelScale;
                const double Lift = FMath::Min(BodyTop + 12. * Scale - CentreY + PanelHeight * .5,
                    View.Y - 24. * Scale - CentreY - PanelHeight * .5);
                CentreY += FMath::Max(0., Lift) * Phone->GetLift();
            }
            FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FMath::Max(1, FMath::RoundToInt(20. * Scale)));
            Font.OutlineSettings.OutlineSize = FMath::Max(1, FMath::RoundToInt(Scale));
            Font.OutlineSettings.OutlineColor = FLinearColor::Black;
            const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const auto Translate = [this](const FString& Key) { const FString* Value = Translations.Find(Key); return Value ? *Value : Key; };
            for (int32 I = 0; I < Lines.Num(); ++I)
            {
                const FString Text = FrontRoomsCaptions::FQueue::Format(Lines[I], Eye, Rotation.Vector(), Translate);
                const FVector2D Size = Measure->Measure(Text, Font);
                const FVector2D Pos((View.X - Size.X) * .5, View.Y - CentreY + (I - (Lines.Num() - 1) * .5) * 28. * Scale - Size.Y * .5);
                FLinearColor Color(FColor(244, 241, 232));
                Color.A = FMath::Clamp(Lines[I].Remaining / .3f, 0.f, 1.f);
                FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos))),
                    Text, Font, ESlateDrawEffect::None, Color);
            }
            return Layer;
        }

    private:
        TWeakObjectPtr<AFrontRoomsCampaignMode> Campaign;
        TMap<FString, FString> Translations;
    };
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
    Super::Tick(DeltaSeconds);
    if (SoundCaptions.Lines.IsEmpty() || bCaught || bCampaignPaused || !bStarted) return;
    const auto* Runtime = GetRuntimeWorld();
    if (Runtime && !Runtime->GetPhone()->IsReaderOpen() && !Runtime->GetReception()->IsCloseUpOpen())
        SoundCaptions.Advance(DeltaSeconds);
}
