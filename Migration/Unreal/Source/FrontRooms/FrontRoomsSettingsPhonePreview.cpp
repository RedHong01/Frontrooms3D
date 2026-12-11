#include "FrontRoomsSettingsPhonePreview.h"

#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneHeldLcd.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsTouchDisplay.h"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "Rendering/DrawElements.h"
#include "SlateMaterialBrush.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"

namespace
{
    using namespace FrontRoomsSettingsPhonePreview;
    using FGlass = frontrooms::migration::phoneMotion::GlassMetrics;
    using EEdge = EFrontRoomsPhoneMapEdge;

    bool IsCjk(FStringView Language)
    {
        return Language == TEXTVIEW("ja") || Language == TEXTVIEW("ko") ||
            Language == TEXTVIEW("zh-Hans") || Language == TEXTVIEW("zh-Hant");
    }

    FFrontRoomsPhoneRecords SampleRecords(FStringView Language)
    {
        FFrontRoomsPhoneMapPlan Plan;
        const auto AddRoom = [&Plan](FIntPoint Origin, FIntPoint Size, int32 Number)
        {
            for (int32 Y = 0; Y < Size.Y; ++Y)
                for (int32 X = 0; X < Size.X; ++X)
                    Plan.Cells.Add({Origin + FIntPoint(X, Y), FIntPoint(Number, 0),
                        X == Size.X - 1 ? EEdge::Wall : EEdge::Open,
                        Y == Size.Y - 1 ? EEdge::Wall : EEdge::Open,
                        X == 0 ? EEdge::Wall : EEdge::Open, Y == 0 ? EEdge::Wall : EEdge::Open});
        };
        AddRoom({0, 0}, {4, 3}, 0);
        AddRoom({4, 1}, {5, 1}, 1);
        AddRoom({9, 0}, {3, 4}, 2);
        AddRoom({0, 3}, {4, 3}, 3);
        const auto FindCell = [&Plan](FIntPoint Cell) -> FFrontRoomsPhoneMapCell&
        {
            return *Plan.Cells.FindByPredicate([Cell](const FFrontRoomsPhoneMapCell& Entry) { return Entry.Cell == Cell; });
        };
        FindCell({3, 1}).East = EEdge::Door;
        FindCell({8, 1}).East = EEdge::Door;
        FindCell({1, 2}).North = EEdge::Door;
        FindCell({10, 3}).North = EEdge::Window;
        Plan.Route = {{1, 4}, {1, 3}, {1, 2}, {2, 1}, {3, 1}, {4, 1}, {6, 1}, {8, 1}, {9, 1}, {10, 2}};
        Plan.Exits = {{11, 3}};
        Plan.YouAreHere = FIntPoint(1, 4);

        const auto CellsInRoom = [&Plan](int32 Number)
        {
            return Plan.Cells.FilterByPredicate([Number](const FFrontRoomsPhoneMapCell& Cell)
                { return Cell.Room == FIntPoint(Number, 0); });
        };
        const auto Room = CellsInRoom(3);
        const auto Office = CellsInRoom(0);
        FFrontRoomsPhoneRecords Records;
        Records.StoreMapPlan(MoveTemp(Plan));
        Records.EnterMapRoom(1, {3, 0}, {1, 4}, Room, TEXT("ROOM"));
        Records.EnterMapRoom(1, {0, 0}, {1, 1}, Office, TEXT("OFFICE"));
        Records.ToggleMapStamp(1, {2, 0}, EFrontRoomsPhoneMapStamp::Key);

        const auto FileSample = [&](int32 Floor, const TCHAR* Id, const TCHAR* Title, const TCHAR* RoomName, const TCHAR* ItemRow)
        {
            FFrontRoomsPhoneDocument Paper;
            Paper.Id = Id;
            Paper.Floor = Floor;
            Paper.bPlan = true;
            Paper.RoomName = RoomName;
            Paper.Title = FrontRoomsPhoneText::Translate(Title, Language);
            auto Item = FrontRoomsPhoneText::Translate(ItemRow, Language);
            Item.RemoveFromStart(TEXT("4 "), ESearchCase::CaseSensitive);
            Paper.Note = FrontRoomsPhoneText::FloorLabel(Floor, Language) + TEXT(" · ") + Item;
            Records.File(MoveTemp(Paper));
        };
        FileSample(1, TEXT("preview:plan0"), TEXT("EVACUATION PLAN · LEVEL 0"), TEXT("STAIR A"),
            TEXT("4 EXIT BY STAIR, ONE FLOOR DOWN."));
        FileSample(2, TEXT("preview:plan1"), TEXT("EVACUATION PLAN · LEVEL B1"), TEXT("LANDING"),
            TEXT("4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK."));
        return Records;
    }

    struct FPlate
    {
        double Left, Bottom, Width, Height;
    };

    struct FHandset
    {
        enum : uint8 { Shadow, AntennaRim, Antenna, Rim, Body, Earpiece, Well, Plates };
        FPlate Fit[Plates]{};
        double Radius[Plates]{};
        FPlate Glass{};
        double Scale = 0.;
        FVector2D Origin;

        FSlateRect Rect(const FPlate& Plate) const
        {
            const double Left = Origin.X + Plate.Left * Scale;
            const double Top = Origin.Y - (Plate.Bottom + Plate.Height) * Scale;
            return FSlateRect(float(Left), float(Top), float(Left + Plate.Width * Scale), float(Top + Plate.Height * Scale));
        }
    };

    FHandset PlaceHandset(const FGlass& Metrics, FIntPoint Viewport, FVector2D Aperture, double SafeTop)
    {
        FHandset Result;
        Result.Scale = FMath::Min(Aperture.X / Viewport.X, Aperture.Y / Viewport.Y);
        Result.Origin = {(Aperture.X - Viewport.X * Result.Scale) * .5, Aperture.Y};
        const auto& Glass = Metrics.glass;
        Result.Glass = {Glass.left, Glass.bottom, Glass.width, Glass.height};
        const double Right = Glass.left + Glass.width;
        const double GlassTop = Glass.bottom + Glass.height;
        const double Side = FMath::Clamp(FMath::RoundHalfToEven(Glass.width * .05), 4., 48.);
        const double Top = FMath::RoundHalfToEven(Side * 1.9);
        const double Edge = FMath::Max(1., FMath::RoundHalfToEven(Side * .12));
        const double BodyTop = GlassTop + Top;
        const double BodyWidth = Glass.width + 2. * Side;
        const double BodyHeight = BodyTop + Side * 4.;
        const double AntennaWidth = FMath::Max(4., FMath::RoundHalfToEven(Glass.width * .075));
        const double AntennaHeight = FMath::Min(FMath::RoundHalfToEven(Glass.height * .13),
            FMath::Max(0., FMath::RoundHalfToEven(SafeTop - BodyTop - 2.))) + Side;
        const double AntennaLeft = Right - FMath::RoundHalfToEven(Glass.width * .12) - AntennaWidth;
        const double ShadowGrow = FMath::RoundHalfToEven(Side * .7);
        const double Radius = Side * 1.35;
        const double SlotWidth = FMath::RoundHalfToEven(Glass.width * .22);
        const double SlotHeight = FMath::Max(2., FMath::RoundHalfToEven(Side * .32));
        const double WellGrow = FMath::Max(2., FMath::RoundHalfToEven(Side * .28));
        const double Left = Glass.left - Side;
        const double Bottom = -Side * 4.;

        Result.Fit[FHandset::Shadow] = {Left - ShadowGrow + Side * .25, Bottom - ShadowGrow - Side * .35,
            BodyWidth + 2. * ShadowGrow, BodyHeight + 2. * ShadowGrow};
        Result.Fit[FHandset::AntennaRim] = {AntennaLeft, BodyTop - Side, AntennaWidth, AntennaHeight};
        Result.Fit[FHandset::Antenna] = {AntennaLeft + Edge, BodyTop - Side, AntennaWidth - 2. * Edge, AntennaHeight - Edge};
        Result.Fit[FHandset::Rim] = {Left, Bottom, BodyWidth, BodyHeight};
        Result.Fit[FHandset::Body] = {Left + Edge, Bottom, BodyWidth - 2. * Edge, BodyHeight - Edge};
        Result.Fit[FHandset::Earpiece] = {Glass.left + (Glass.width - SlotWidth) * .5, GlassTop + (Top - SlotHeight) * .5,
            SlotWidth, SlotHeight};
        Result.Fit[FHandset::Well] = {Glass.left - WellGrow, Glass.bottom - WellGrow,
            Glass.width + 2. * WellGrow, Glass.height + 2. * WellGrow};
        Result.Radius[FHandset::Shadow] = Radius + ShadowGrow;
        Result.Radius[FHandset::AntennaRim] = AntennaWidth * .5;
        Result.Radius[FHandset::Antenna] = FMath::Max(1., AntennaWidth * .5 - Edge);
        Result.Radius[FHandset::Rim] = Radius;
        Result.Radius[FHandset::Body] = FMath::Max(1., Radius - Edge);
        Result.Radius[FHandset::Earpiece] = SlotHeight * .5;
        Result.Radius[FHandset::Well] = FMath::Max(2., Side * .45);
        return Result;
    }

    const FLinearColor PlateColors[FHandset::Plates] = {
        FLinearColor(0.f, 0.f, 0.f, .42f),
        FLinearColor::FromSRGBColor(FColor(66, 68, 65)),
        FLinearColor::FromSRGBColor(FColor(27, 28, 27)),
        FLinearColor::FromSRGBColor(FColor(66, 68, 65)),
        FLinearColor::FromSRGBColor(FColor(27, 28, 27)),
        FLinearColor::FromSRGBColor(FColor(11, 12, 11)),
        FLinearColor::FromSRGBColor(FColor(7, 8, 8))
    };

    class SSettingsPhone final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSettingsPhone) {}
            SLATE_ATTRIBUTE(TOptional<FState>, State)
            SLATE_ATTRIBUTE(FVector2D, Aperture)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args, APlayerController& InPlayer)
        {
            Player = &InPlayer;
            State = Args._State;
            Aperture = Args._Aperture;
            SetCanTick(true);
            SetVisibility(EVisibility::HitTestInvisible);
            SetTag(TEXT("FrontRooms.Pause.Settings.PhonePreview"));
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        void Tick(const FGeometry&, double, float) override
        {
            const auto* PC = Player.Get();
            const auto Now = State.Get(TOptional<FState>{});
            if (!PC || !Now.IsSet()) return;
            PC->GetViewportSize(Viewport.X, Viewport.Y);
            if (Viewport.GetMin() <= 0) return;
            const auto Display = FrontRoomsTouchDisplay::PhoneViewport(FVector2D(Viewport.X, Viewport.Y));
            SafeTop = Display.height - Display.safeTop;
            bUseRaisedBody = Now->bUseRaisedBody;
            const auto Language = FrontRoomsPhoneText::Language();
            const bool bCjk = IsCjk(Language);
            Glass = frontrooms::migration::phoneMotion::MeasureGlass(Display, Now->TextPercent, bCjk);
            if (!LastLanguage.IsSet() || LastLanguage.GetValue() != Language)
            {
                Records = SampleRecords(Language);
                LastLanguage = Language;
            }
            const FDateTime Today = FDateTime::Now();
            FFrontRoomsPhoneLcdFrame Frame;
            Frame.Page = Now->Subject == ESubject::TextSize ? EFrontRoomsPhonePage::Notes : EFrontRoomsPhonePage::Map;
            Frame.Segments = 6;
            Frame.SolidBars = 6;
            Frame.Date = Today.GetMonth() * 100 + Today.GetDay();
            Frame.RecordRevision = Records.GetRevision();
            Frame.TypeScale = Glass.typeScale;
            Frame.DotDensity = bCjk ? 2 : 1;
            Frame.Language = Language;
            Frame.bTouchPalette = Display.handheld;
            Frame.MapBearing = Now->bMapArrow ? 1 : INDEX_NONE;
            Frame.DarkMix = Now->bDark ? 255 : 0;
            if (PresentOptics(Frame)) return;

            if (!Lcd.IsValid())
            {
                Lcd.Reset(NewObject<UFrontRoomsPhoneLcdWidget>(GetTransientPackage()));
                Lcd->SetVisibility(ESlateVisibility::Visible);
            }
            Frame.bPreviewVignette = true;
            Lcd->Present(Frame, &Records);
        }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            if (!State.Get(TOptional<FState>{}).IsSet() || Viewport.GetMin() <= 0) return Layer;
            const auto* Screen = bOpticsPresented ? &OpticsBrush : Lcd.IsValid() ? Lcd->PresentedBrush() : nullptr;
            if (!Screen) return Layer;
            const auto Requested = Aperture.Get(FVector2D::ZeroVector);
            const auto Size = Requested.GetMin() > 0. ? Requested : Geometry.GetLocalSize();
            if (Size.GetMin() <= 0.) return Layer;
            const auto Handset = PlaceHandset(Glass, Viewport, Size, SafeTop);
            const auto Area = Geometry.MakeChild(Size, FSlateLayoutTransform());
            Out.PushClip(FSlateClippingZone(Area));
            const FLinearColor Tint = Style.GetColorAndOpacityTint();
            const auto Draw = [&](int32 Offset, const FSlateRect& Rect, const FSlateBrush& Brush, FLinearColor Color)
            {
                FSlateDrawElement::MakeBox(Out, Layer + Offset,
                    Geometry.ToPaintGeometry(Rect.GetSize(), FSlateLayoutTransform(Rect.GetTopLeft())),
                    &Brush, ESlateDrawEffect::None, Tint * Color);
            };
            if (!bUseRaisedBody)
            {
                for (uint8 Index = 0; Index < FHandset::Plates; ++Index)
                {
                    const float Radius = float(Handset.Radius[Index] * Handset.Scale);
                    const FSlateRoundedBoxBrush Plate(FLinearColor::White, Radius);
                    Draw(Index, Handset.Rect(Handset.Fit[Index]), Plate, PlateColors[Index]);
                }
            }
            Draw(FHandset::Plates, Handset.Rect(Handset.Glass), *Screen, FLinearColor::White);
            Out.PopClip();
            return Layer + FHandset::Plates;
        }

    private:
        bool PresentOptics(const FFrontRoomsPhoneLcdFrame& Frame)
        {
            using namespace FrontRoomsPhoneLcdOptics;
            bOpticsPresented = false;
            if (!Optics.IsValid() && !bTriedOptics)
            {
                bTriedOptics = true;
                if (auto* Material = FrontRoomsPhoneDockedPanel::LoadSettingsPreview())
                    Optics.Reset(UMaterialInstanceDynamic::Create(Material, GetTransientPackage()));
                if (Optics.IsValid()) OpticsBrush.SetMaterial(Optics.Get());
            }
            if (!Optics.IsValid()) return false;

            FFrontRoomsPhoneLcdFrame Matrix = Frame;
            Matrix.Date = 0;
            Matrix.DarkMix = 0;
            if (!LastMatrix || *LastMatrix != Matrix)
            {
                auto Mask = FrontRoomsPhoneHeldLcd::DrawMask(Matrix, &Records);
                // The original glass drives both the regular and walked-room mask values fully on.
                for (uint8& Dot : Mask) Dot = Dot ? 255 : 0;
                auto* Texture = MakeMaskTexture(MaskMips({Width * Matrix.DotDensity, Height * Matrix.DotDensity},
                    1, MoveTemp(Mask)), 1);
                if (!Texture) return false;
                Optics->SetTextureParameterValue(TEXT("PhoneDots"), Texture);
                LastMatrix = MoveTemp(Matrix);
            }

            const auto StripKey = TPair<int32, uint8>(Frame.Date, FrontRoomsPhoneDockedPanel::StripMarket(Frame.Language));
            if (!LastStrip || *LastStrip != StripKey)
            {
                auto Coverage = FrontRoomsPhoneDockedPanel::DockedStrip(Frame);
                auto* Texture = MakeMaskTexture(MaskMips({Width * StripScale, StripRows * StripScale},
                    2, MoveTemp(Coverage)), 2);
                if (!Texture) return false;
                Optics->SetTextureParameterValue(TEXT("PhoneStrip"), Texture);
                LastStrip = StripKey;
            }
            if (LastDarkMix != Frame.DarkMix)
            {
                Optics->SetScalarParameterValue(TEXT("PhoneLook"), Frame.DarkMix / 255.f);
                LastDarkMix = Frame.DarkMix;
            }
            bOpticsPresented = true;
            return true;
        }

        TWeakObjectPtr<APlayerController> Player;
        TAttribute<TOptional<FState>> State;
        TAttribute<FVector2D> Aperture;
        TStrongObjectPtr<UFrontRoomsPhoneLcdWidget> Lcd;
        TStrongObjectPtr<UMaterialInstanceDynamic> Optics;
        FSlateMaterialBrush OpticsBrush{FVector2D(144., 192.)};
        TOptional<FFrontRoomsPhoneLcdFrame> LastMatrix;
        TOptional<TPair<int32, uint8>> LastStrip;
        int32 LastDarkMix = INDEX_NONE;
        bool bTriedOptics = false;
        bool bOpticsPresented = false;
        FFrontRoomsPhoneRecords Records;
        TOptional<FString> LastLanguage;
        FGlass Glass;
        FIntPoint Viewport = FIntPoint::ZeroValue;
        double SafeTop = 0.;
        bool bUseRaisedBody = false;
    };
}

TSharedRef<SWidget> FrontRoomsSettingsPhonePreview::Create(APlayerController& Player,
    TAttribute<TOptional<FState>> State, TAttribute<FVector2D> Aperture)
{
    return SNew(SSettingsPhone, Player).State(MoveTemp(State)).Aperture(MoveTemp(Aperture));
}

FSlateRect FrontRoomsSettingsPhonePreview::SolidBounds(FIntPoint Viewport, const FState& State, FVector2D Aperture)
{
    if (Viewport.GetMin() <= 0 || Aperture.GetMin() <= 0.) return FSlateRect(0.f, 0.f, 0.f, 0.f);
    const auto Display = FrontRoomsTouchDisplay::PhoneViewport(FVector2D(Viewport.X, Viewport.Y));
    const auto Metrics = frontrooms::migration::phoneMotion::MeasureGlass(Display, State.TextPercent,
        IsCjk(FrontRoomsPhoneText::Language()));
    const auto Handset = PlaceHandset(Metrics, Viewport, Aperture, Display.height - Display.safeTop);
    FSlateRect Bounds = Handset.Rect(Handset.Glass);
    if (!State.bUseRaisedBody)
    {
        Bounds = Bounds.Expand(Handset.Rect(Handset.Fit[FHandset::Rim]));
        Bounds = Bounds.Expand(Handset.Rect(Handset.Fit[FHandset::AntennaRim]));
    }
    Bounds.Bottom = FMath::Min(Bounds.Bottom, float(Aperture.Y));
    return Bounds;
}
