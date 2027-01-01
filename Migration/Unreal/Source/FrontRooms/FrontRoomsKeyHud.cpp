#include "FrontRoomsReception.h"

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "FrontRoomsKeyHud"

namespace
{
    constexpr float DoorFadeSeconds = .15f;
    // Taking the stair key trips the silent alarm: its panel says so first, then what the key opens.
    constexpr float AlarmSeconds = 4.f;
    const FLinearColor Paper(FColor(244, 241, 232));
    const FLinearColor Yellow(FColor(244, 223, 59));
    const FLinearColor Keyline(FColor(30, 29, 26));

    TSharedPtr<const FCompositeFont> LoadFont(const TCHAR* Name)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Name);
        if (!FPaths::FileExists(Path)) return nullptr;
        return MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    }

    TSharedPtr<const FCompositeFont> StairKeyCjkDetailFace(FStringView Language)
    {
        static const struct
        {
            FStringView Language;
            TSharedPtr<const FCompositeFont> Face;
        } Faces[] = {
            {TEXTVIEW("zh-Hans"), LoadFont(TEXT("NotoSansSC-Regular.ttf"))},
            {TEXTVIEW("zh-Hant"), LoadFont(TEXT("NotoSansTC-Regular.otf"))},
            {TEXTVIEW("ja"), LoadFont(TEXT("NotoSansJP-Regular.otf"))},
            {TEXTVIEW("ko"), LoadFont(TEXT("NotoSansKR-Regular.otf"))}
        };
        for (const auto& Entry : Faces)
            if (Language == Entry.Language) return Entry.Face;
        return nullptr;
    }

    constexpr float Points = .75f; // Slate takes points; the original's sizes are pixels

    FSlateFontInfo KeyFont(const TSharedPtr<const FCompositeFont>& Face, float Size, const TCHAR* Fallback)
    {
        Size *= Points;
        auto Font = Face ? FSlateFontInfo(Face, Size) : FCoreStyle::GetDefaultFontStyle(Fallback, Size);
        Font.OutlineSettings.OutlineSize = 1;
        Font.OutlineSettings.OutlineColor = Keyline;
        return Font;
    }
}

void UFrontRoomsReceptionComponent::UpdateKeyHud(bool bHasStairKey, int32 CurrentFloor, float RealDelta)
{
    bShowStairKey = bHasStairKey;
    // The first line has its seconds in full view: a raised phone or a terminal that is read uses none of them up.
    if (!bHasStairKey) StairKeySeconds = 0.f;
    else if (IsOverlayVisible() && !bCloseUpOpen) StairKeySeconds += FMath::Max(0.f, RealDelta);
    KeyHudFloor = FMath::Clamp(CurrentFloor, 1, 100);
    const float TargetOpacity = HasKey() && !KeyPickup.Clock.ShowsMesh() ? 1.f : 0.f;
    DoorKeyOpacity = FMath::FInterpConstantTo(DoorKeyOpacity, TargetOpacity, FMath::Max(0.f, RealDelta), 1.f / DoorFadeSeconds);
}

FText UFrontRoomsReceptionComponent::GetReceptionLockHint() const
{
    if (!bAimingLockedReception) return {};
    const FStringView Words = bFloorCheck ? TEXTVIEW("FLOOR CHECK IN PROGRESS") : bByTerminal ? TEXTVIEW("UNLOCK AT TERMINAL") :
        HasKey() ? TEXTVIEW("DOOR KEY") : TEXTVIEW("KEY AT SECURITY DESK");
    return FText::FromString(FrontRoomsPhoneText::Translate(Words, FrontRoomsPhoneText::Language()));
}

void UFrontRoomsReceptionWidget::LoadKeyHudArt()
{
    static const TCHAR* Names[] = {
        TEXT("KeyB_key_2x"), TEXT("KeyBKL_key_2x"),
        TEXT("KeyB_long_white_2x"), TEXT("KeyBKL_long_2x"), TEXT("KeyNumTag_long_regular_2x"),
        TEXT("KeyB_round_white_2x"), TEXT("KeyBKL_round_2x"), TEXT("KeyNumTag_round_regular_2x")
    };
    KeyHudArt.Reset(UE_ARRAY_COUNT(Names));
    for (const TCHAR* Name : Names)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/UI/KeyHud/%s.%s"), Name, Name);
        KeyHudArt.Add(LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }
}

int32 UFrontRoomsReceptionWidget::PaintKeyPanels(const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId) const
{
    const auto* Gate = Reception.Get();
    if (!Gate || KeyHudArt.Num() != 8 || (!Gate->IsStairKeyShown() && Gate->GetDoorKeyOpacity() <= 0.f)) return LayerId;
    const FVector2D View = Geometry.GetLocalSize();
    if (View.X < 1. || View.Y < 1.) return LayerId;
    const double Scale = FMath::Sqrt(View.X / 1920. * View.Y / 1080.);
    const FVector2D Home(72. * Scale, View.Y - 166. * Scale);
    static const auto LabelFace = LoadFont(TEXT("Bayon-Regular.ttf"));
    static const auto DetailFace = LoadFont(TEXT("IBMPlexMono-Regular.ttf"));
    const auto LabelFont = KeyFont(LabelFace, 20.f * Scale, TEXT("Bold"));
    const auto DetailFont = KeyFont(DetailFace, 13.f * Scale, TEXT("Normal"));
    const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const auto PaintPanel = [&](bool bReception, const FVector2D& Origin, float Opacity)
    {
        const auto Offset = [&](FVector2D Position) { return Origin + Position * Scale; };
        const auto Box = [&](FVector2D Position, FVector2D Size)
        {
            return Geometry.ToPaintGeometry(Size * Scale, FSlateLayoutTransform(Offset(Position)));
        };
        const auto Glyph = [&](int32 Index, FLinearColor Tint, int32 Layer, FVector2D Position, FVector2D Size, TOptional<FBox2f> UV = {})
        {
            UTexture2D* Texture = KeyHudArt[Index].Get();
            if (!Texture) return;
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.DrawAs = ESlateBrushDrawType::Image;
            if (UV) Brush.SetUVRegion(UV.GetValue());
            FSlateDrawElement::MakeBox(OutElements, LayerId + Layer, Box(Position, Size), &Brush,
                ESlateDrawEffect::None, Tint.CopyWithNewOpacity(Opacity));
        };

        FSlateDrawElement::MakeBox(OutElements, LayerId + 1, Box(FVector2D::ZeroVector, {4., 48.}), White,
            ESlateDrawEffect::None, Yellow.CopyWithNewOpacity(Opacity));
        const int32 Shape = bReception ? 5 : 2;
        Glyph(1, Keyline, 1, {18., 0.}, {72., 48.});
        Glyph(Shape + 1, Keyline, 1, {18., 0.}, {72., 48.});
        Glyph(Shape, FLinearColor::White, 2, {18., 0.}, {72., 48.});
        Glyph(0, FLinearColor::White, 3, {18., 0.}, {72., 48.});

        // RG7 shares the same pre-rendered Courier Prime token atlas as the source HUD.
        const int32 Token = bReception ? 0 : Gate->GetKeyHudFloor() - 1;
        const FVector2f UvMin((Token % 10) / 10.f, (Token / 10) / 10.f);
        const FBox2f UV(UvMin, UvMin + FVector2f(.1f));
        const FVector2D UpperLeft(bReception ? 35.0 : 34.0, bReception ? 29.0 : 23.5);
        Glyph(Shape + 2, FLinearColor::White, 4, UpperLeft, {bReception ? 20.5 : 22.5, 10.5}, UV);

        FText Title = LOCTEXT("DoorKey", "DOOR KEY");
        FText Detail = LOCTEXT("OpensLobby", "OPENS THE LOBBY DOORS");
        FSlateFontInfo PanelLabelFont = LabelFont;
        FSlateFontInfo PanelDetailFont = DetailFont;
        float DetailOpacity = Opacity;
        if (!bReception)
        {
            const FString Language = FrontRoomsPhoneText::Language();
            Title = FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("STAIR KEY"), Language));
            const float Turn = (Gate->GetStairKeySeconds() - AlarmSeconds) / DoorFadeSeconds;
            Detail = FText::FromString(FrontRoomsPhoneText::Translate(
                Turn < 1.f ? TEXTVIEW("SILENT ALARM TRIPPED") : TEXTVIEW("OPENS EXIT \u00b7 STAIR A"), Language));
            DetailOpacity *= FMath::Clamp(FMath::Abs(1.f - Turn), 0.f, 1.f);

            int32 Width = 0, Height = 0;
            if (const auto* Player = GetOwningPlayer()) Player->GetViewportSize(Width, Height);
            const auto Display = FrontRoomsTouchDisplay::Query(FVector2D(Width, Height));
            const bool bHandheld = Display.bHandheld || FrontRoomsTouchDisplay::WantsTouchControls();
            PanelLabelFont = FrontRoomsLocalizedControlFont(Language, bHandheld ? 17.f : 20.f);
            PanelLabelFont.Size *= Scale * Points;
            PanelLabelFont.OutlineSettings = LabelFont.OutlineSettings;

            const auto CjkFace = StairKeyCjkDetailFace(Language);
            const float DetailPoints = CjkFace ? (bHandheld ? (Display.IsLarge() ? 13.f : 12.f) : 16.f)
                : (bHandheld ? 11.f : 13.f);
            PanelDetailFont = KeyFont(CjkFace ? CjkFace : DetailFace, DetailPoints * Scale, TEXT("Normal"));
        }

        // The original sets both lines by their baselines, from the top of the bar.
        const auto Line = [&](const FText& Words, const FSlateFontInfo& Font, double Baseline, float LineOpacity)
        {
            const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const double Top = Measure->GetMaxCharacterHeight(Font) + Measure->GetBaseline(Font);
            FSlateDrawElement::MakeText(OutElements, LayerId + 4, Geometry.ToOffsetPaintGeometry(Offset({104., Baseline}) - FVector2D(0., Top)),
                Words, Font, ESlateDrawEffect::None, Paper.CopyWithNewOpacity(LineOpacity));
        };
        Line(Title, PanelLabelFont, 22., Opacity);
        Line(Detail, PanelDetailFont, 41., DetailOpacity);
    };

    if (Gate->IsStairKeyShown()) PaintPanel(false, Home, 1.f);
    if (Gate->GetDoorKeyOpacity() > 0.f)
        PaintPanel(true, Home - FVector2D(0., Gate->IsStairKeyShown() ? 64. * Scale : 0.), Gate->GetDoorKeyOpacity());
    return LayerId + 4;
}

#undef LOCTEXT_NAMESPACE
