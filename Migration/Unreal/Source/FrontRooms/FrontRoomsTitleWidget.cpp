#include "FrontRoomsCampaign.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Texture2D.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsRunRecords.h"
#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsTouchDisplay.h"
#include "Layout/Geometry.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"

float AFrontRoomsTitleCamera::GetFirstDoorOpening() const
{
    for (const auto& Room : Stream.Rooms())
        if (Room.sequence == 0) return Room.doorProgress;
    return 1.f;
}

void AFrontRoomsTitleCamera::NotifyTitleControlPressed()
{
    if (Overlay && ShouldShowStartPrompt()) Overlay->DismissDesktopLegend();
}

namespace
{
    FrontRoomsTouchDisplay::FViewport HandheldView(const APlayerController* Player)
    {
        int32 Width = 0, Height = 0;
        if (Player) Player->GetViewportSize(Width, Height);
        return FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
    }

    bool ShowsBodyDoorLesson(const APlayerController* Player)
    {
        const auto* World = Player ? Player->GetWorld() : nullptr;
        const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        return (Runtime ? Runtime : GetDefault<AFrontRoomsProceduralWorld>())->bBodyDoors;
    }

    bool KeepsRecords(const APlayerController* Player)
    {
        const auto* World = Player ? Player->GetWorld() : nullptr;
        const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        return Runtime ? Runtime->Rules.bKeepRecords : FFrontRoomsGameRules::Current().bKeepRecords;
    }
}

void UFrontRoomsTitleWidget::Bind(AFrontRoomsTitleCamera& Stream)
{
    Title = &Stream;
    Logo = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Textures/FrontRoomsLogo.FrontRoomsLogo"));
    if (auto* Ink = LoadObject<UMaterialInterface>(nullptr, FrontRoomsTitleWordmark::Path, nullptr, LOAD_NoWarn))
        LogoInk = UMaterialInstanceDynamic::Create(Ink, this);
    Wordmark.Load();
    bDesktopLegendDismissed = false;
    DesktopLegendMotion = {};
    DesktopLegend = {};
    HandheldPrompt = {};
    ForceVolatile(true);
}

void UFrontRoomsTitleWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (const auto* Stream = Title.Get())
    {
        Wordmark.Advance(DeltaSeconds, Stream->GetFirstDoorOpening(), Stream->GetLogoOpacity());
        const bool bReady = Stream->ShouldShowStartPrompt();
        if (FrontRoomsTouchDisplay::WantsTouchControls())
        {
            const auto Display = HandheldView(GetOwningPlayer());
            HandheldPrompt.Update(FPlatformTime::Seconds(), bReady, Display);
            if (Display.Points.GetMin() > 0.) HandheldPrompt.PrepareGlyphs(Display.PixelsPerPoint);
        }
        else
        {
            const auto* Player = GetOwningPlayer();
            const auto* Controller = Cast<AFrontRoomsCampaignController>(Player);
            const auto Input = Controller ? Controller->GetTitleInput() : EFrontRoomsTitleInput::KeyboardMouse;
            const bool bBodyDoors = ShowsBodyDoorLesson(Player);
            const auto Device = FrontRoomsTitleDevice(Player, Input);
            DesktopLegend = FrontRoomsTitleControlsLegend::Compose(FrontRoomsPhoneText::Language(), bBodyDoors, Device, Player);
            const auto* World = GetWorld();
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            const bool bAllowDraw = !Mode || (!Mode->IsCampaignPaused() && (!Runtime || !Runtime->IsRelayCaught()));
            DesktopLegendMotion.Advance(FPlatformTime::Seconds(), DeltaSeconds, bReady && !bDesktopLegendDismissed,
                bAllowDraw, FrontRoomsTouchDisplay::PrefersReducedMotion(), bBodyDoors, DesktopLegend.Widths);
        }
    }
}

int32 UFrontRoomsTitleWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    const AFrontRoomsTitleCamera* Stream = Title.Get();
    if (!Stream) return Layer;
    const FVector2D View = Geometry.GetLocalSize();
    const float CurtainAlpha = Stream->GetCurtainOpacity();
    if (const float Alpha = CurtainAlpha; Alpha > 0.f)
    {
        FSlateColorBrush Curtain(FLinearColor::White);
        FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(), &Curtain,
            ESlateDrawEffect::None, FLinearColor::Black.CopyWithNewOpacity(Alpha));
    }
    const auto* Player = GetOwningPlayer();
    const auto* Controller = Cast<AFrontRoomsCampaignController>(Player);
    const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls();
    const auto Input = Controller ? Controller->GetTitleInput() :
        bHandheld ? EFrontRoomsTitleInput::Touch : EFrontRoomsTitleInput::KeyboardMouse;
    const FString Language = FrontRoomsPhoneText::Language();
    double SlatePerHandheldPoint = 0.;
    if (bHandheld)
    {
        const auto Display = HandheldView(Player);
        if (Display.Points.Y > 0.) SlatePerHandheldPoint = View.Y / Display.Points.Y;
        Layer = HandheldPrompt.Paint(Geometry, Out, Layer, Display, Player, Language, Input, ShowsBodyDoorLesson(Player));
    }
    else
    {
        const auto& Pose = DesktopLegendMotion.Read();
        const bool bDoorLesson = !DesktopLegend.Words[1].IsEmpty();
        // The deepest floor of any run rides under the last line shown.
        const int32 Record = FrontRoomsTitleControlsLegend::PaintRow(Geometry, Out, Layer,
            KeepsRecords(Player) ? FrontRoomsRunRecords::DeepestLine(Language) : FString(), DesktopLegend.Font,
            Pose[bDoorLesson ? 1 : 0], bDoorLesson ? 2 : 1);
        Layer = FMath::Max(Record, FrontRoomsTitleControlsLegend::Paint(Geometry, Out, Layer, DesktopLegend, Pose));
    }
    if (Wordmark.IsReady())
        return Wordmark.Paint(Geometry, Out, Layer, Stream->GetLogoOpacity(), CurtainAlpha, SlatePerHandheldPoint);
    if (!Logo || Stream->GetLogoOpacity() <= 0.0f) return Layer;
    const FVector2D Pixels(Logo->GetSizeX(), Logo->GetSizeY());
    const double Scale = FMath::Min(View.X * 0.68 / Pixels.X, View.Y * 0.28 / Pixels.Y);
    const FVector2D Size = Pixels * Scale;
    const FVector2D Pos = (View - Size) * 0.5;
    FSlateBrush Brush;
    if (LogoInk)
    {
        const FLinearColor Yellow = FLinearColor::FromSRGBColor(FColor(244, 223, 59));
        LogoInk->SetVectorParameterValue(FrontRoomsTitleWordmark::Ink, FMath::Lerp(FLinearColor::White, Yellow, CurtainAlpha));
        Brush.SetResourceObject(LogoInk);
    }
    else Brush.SetResourceObject(Logo);
    Brush.DrawAs = ESlateBrushDrawType::Image;
    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
        &Brush, ESlateDrawEffect::None, FLinearColor::White.CopyWithNewOpacity(Stream->GetLogoOpacity()));
    return Layer + 1;
}
