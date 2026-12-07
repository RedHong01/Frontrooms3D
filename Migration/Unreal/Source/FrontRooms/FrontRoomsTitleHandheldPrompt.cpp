#include "FrontRoomsTitleHandheldPrompt.h"

#include "Engine/Texture2D.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsTouchHud.h"
#include "HAL/IConsoleManager.h"
#include "Layout/Geometry.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
    namespace Menu = frontrooms::migration::titlePrompt;
    namespace Art = frontrooms::migration::touchLegend;
    using Art::Glyph;
    using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;

    Menu::View PointView(const FrontRoomsTouchDisplay::FViewport& Display)
    {
        return {float(Display.Points.X), float(Display.Points.Y), Display.Insets.Left, Display.Insets.Top,
            Display.Insets.Right, Display.Insets.Bottom, Display.IsLarge()};
    }

    FSlateFontInfo HandheldFont(FStringView Language, bool bPrompt, float Points, float SlatePerPoint, bool bTablet)
    {
        static constexpr struct
        {
            const TCHAR* Code;
            const TCHAR* Regular;
            const TCHAR* Bold;
            float DisplayScale;
            bool bCjk;
        } Localized[] = {
            {TEXT("zh-Hans"), TEXT("NotoSansSC-Regular.ttf"), TEXT("NotoSansSC-Bold.ttf"), .9f, true},
            {TEXT("zh-Hant"), TEXT("NotoSansTC-Regular.otf"), TEXT("NotoSansTC-Bold.otf"), .9f, true},
            {TEXT("ja"), TEXT("NotoSansJP-Regular.otf"), TEXT("NotoSansJP-Bold.otf"), .9f, true},
            {TEXT("ko"), TEXT("NotoSansKR-Regular.otf"), TEXT("NotoSansKR-Bold.otf"), .9f, true},
            {TEXT("ru"), TEXT("IBMPlexMono-Regular.ttf"), TEXT("Oswald-Bold.ttf"), .85f, false},
            {TEXT("es"), TEXT("IBMPlexMono-Regular.ttf"), TEXT("Oswald-Bold.ttf"), .85f, false},
            {TEXT("pt-BR"), TEXT("IBMPlexMono-Regular.ttf"), TEXT("Oswald-Bold.ttf"), .85f, false},
            {TEXT("de"), TEXT("IBMPlexMono-Regular.ttf"), TEXT("Oswald-Bold.ttf"), .85f, false},
            {TEXT("fr"), TEXT("IBMPlexMono-Regular.ttf"), TEXT("Oswald-Bold.ttf"), .85f, false}
        };
        const TCHAR* File = bPrompt ? TEXT("Bayon-Regular.ttf") : TEXT("IBMPlexMono-Regular.ttf");
        for (const auto& Locale : Localized)
            if (Language == Locale.Code)
            {
                File = bPrompt ? Locale.Bold : Locale.Regular;
                if (bPrompt) Points = FMath::RoundToFloat(Points * Locale.DisplayScale);
                else if (Locale.bCjk) Points = FMath::Max(Points, bTablet ? 13.f : 12.f);
                break;
            }
        const float FontSize = Points * SlatePerPoint * .75f;
        static TMap<FString, TSharedPtr<const FCompositeFont>> Faces;
        auto* Face = Faces.Find(File);
        if (!Face)
        {
            const FString Path = FPaths::ConvertRelativePathToFull(
                FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
            if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(bPrompt ? TEXT("Bold") : TEXT("Mono"), FontSize);
            Face = &Faces.Add(File,
                MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
        }
        return FSlateFontInfo(*Face, FontSize);
    }

    struct FLegendEntry
    {
        FString Text;
        TOptional<Glyph> Graphic;
    };

    template <std::size_t N>
    std::array<float, N> MeasureEntries(const std::array<FLegendEntry, N>& Entries,
        const FSlateFontMeasure& Measure, const FSlateFontInfo& Font, float SlatePerPoint)
    {
        std::array<float, N> Widths{};
        for (std::size_t I = 0; I < N; ++I)
            Widths[I] = float(Measure.Measure(Entries[I].Text, Font).X) / SlatePerPoint +
                (Entries[I].Graphic.IsSet() ? Menu::GlyphSlot : 0.f);
        return Widths;
    }

    double InkCentre(const FString& Text, const FSlateFontInfo& Font)
    {
        auto& List = FSlateApplication::Get().GetRenderer()->GetFontCache()->GetCharacterList(Font, 1.f);
        double First = TNumericLimits<double>::Max(), Last = -TNumericLimits<double>::Max();
        for (const TCHAR Character : Text)
        {
            if (FChar::IsWhitespace(Character)) continue;
            const auto& GlyphEntry = List.GetCharacter(Character, Font.FontFallback);
            if (!GlyphEntry.Valid || !GlyphEntry.VSize || GlyphEntry.BitmapRenderScale <= 0.f) continue;
            const double Top = (List.GetMaxHeight() + GlyphEntry.GlobalDescender) / GlyphEntry.BitmapRenderScale -
                GlyphEntry.VerticalOffset;
            First = FMath::Min(First, Top);
            Last = FMath::Max(Last, Top + GlyphEntry.VSize * GlyphEntry.BitmapRenderScale);
        }
        return First <= Last ? (First + Last) * .5 : List.GetMaxHeight() * .5;
    }
}

FrontRoomsTitleControlsLegend::EInputDevice FrontRoomsTitleDevice(const APlayerController* Player, EFrontRoomsTitleInput Input)
{
    if (Input != EFrontRoomsTitleInput::Gamepad) return EDevice::KeyboardMouse;
    const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
    const auto* Devices = UInputDeviceSubsystem::Get();
    if (!Devices || !Local) return EDevice::Xbox;
    const auto Hardware = Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId());
    const FString Name = Hardware.HardwareDeviceIdentifier.ToString() + TEXT(" ") + Hardware.InputClassName.ToString();
    if (Name.Contains(TEXT("PlayStation")) || Name.Contains(TEXT("DualSense")) || Name.Contains(TEXT("DualShock")))
        return EDevice::PlayStation;
    if (Name.Contains(TEXT("Nintendo")) || Name.Contains(TEXT("SwitchPro")))
        return EDevice::Nintendo;
    return EDevice::Xbox;
}

void FFrontRoomsTitleHandheldPrompt::Update(double Now, bool bPromptReady,
    const FrontRoomsTouchDisplay::FViewport& Display)
{
    CardMotion.Update(Now, bPromptReady, FrontRoomsTouchDisplay::PrefersReducedMotion(), Menu::MenuWidth(PointView(Display)));
}

void FFrontRoomsTitleHandheldPrompt::PrepareGlyphs(float Density)
{
    const int32 Pixels = Art::GlyphPixels(Density);
    if (RasterSize == Pixels) return;
    RasterSize = Pixels;
    constexpr std::array List{Glyph::Move, Glyph::Drag, Glyph::Run, Glyph::Use, Glyph::Hold, Glyph::SprintButton, Glyph::Slow};
    Glyphs.SetNum(List.size());
    for (const auto Icon : List)
    {
        auto& Item = Glyphs[static_cast<int32>(Icon)];
        Item.Brush.SetResourceObject(nullptr);
        Item.Texture.Reset(FrontRoomsTouchMaskTexture(Art::Rasterize(Icon, Density)));
        Item.Brush.DrawAs = ESlateBrushDrawType::Image;
        Item.Brush.SetResourceObject(Item.Texture.Get());
    }
}

int32 FFrontRoomsTitleHandheldPrompt::Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements,
    int32 Layer, const FrontRoomsTouchDisplay::FViewport& Display, const APlayerController* Player,
    FStringView Language, EFrontRoomsTitleInput Input, bool bBodyDoors) const
{
    const auto& Card = CardMotion.Read();
    const float Alpha = Card.alpha;
    if (Alpha <= 0.f || Display.Points.GetMin() <= 0.) return Layer;
    const float SlatePerPoint = float(Geometry.GetLocalSize().Y / Display.Points.Y);
    if (SlatePerPoint <= 0.f) return Layer;

    const auto View = PointView(Display);
    const auto Translate = [Language](FStringView Text) { return FrontRoomsPhoneText::Translate(Text, Language); };
    const bool bTouch = Input == EFrontRoomsTitleInput::Touch;
    const EDevice Device = FrontRoomsTitleDevice(Player, Input);
    const auto* RunStyle = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.RunWithStick"));
    const bool bRunStick = !RunStyle || RunStyle->GetInt() != 0;
    bool bTapToBreak = false;
    if (GConfig) GConfig->GetBool(TEXT("FrontRooms.Comfort"), TEXT("TapToBreak"), bTapToBreak, GGameUserSettingsIni);

    const auto BodyDoor = Translate(TEXTVIEW("WALK INTO DOORS  ·  STEP BACK TO SHUT"));
    FString Prompt;
    std::array<FLegendEntry, 4> RowA;
    std::array<FLegendEntry, 2> RowB;
    if (bTouch)
    {
        Prompt = Translate(TEXTVIEW("TAP TO START"));
        RowA = {{{Translate(TEXTVIEW("MOVE")), Glyph::Move}, {Translate(TEXTVIEW("DRAG · LOOK")), Glyph::Drag},
            {Translate(bBodyDoors ? TEXTVIEW("SLOW · QUIET STEPS") : TEXTVIEW("SLOW · UNHEARD")), Glyph::Slow},
            {Translate(bRunStick ? TEXTVIEW("PAST THE RING · RUN") : TEXTVIEW("RUN BUTTON")),
                bRunStick ? Glyph::Run : Glyph::SprintButton}}};
        RowB = {{{bBodyDoors ? BodyDoor : Translate(TEXTVIEW("USE · DOOR")), bBodyDoors ? Glyph::Move : Glyph::Use},
            {Translate(bTapToBreak ? TEXTVIEW("TAP USE · BREAK GLASS") : TEXTVIEW("HOLD USE · BREAK GLASS")), Glyph::Hold}}};
    }
    else
    {
        const bool bPad = Input == EFrontRoomsTitleInput::Gamepad;
        const auto Pairs = FrontRoomsTitleControlsLegend::MakePairs(Language, Device, Player);
        const FStringView PadSouth = Device == EDevice::PlayStation ? TEXTVIEW("CROSS") :
            Device == EDevice::Nintendo ? TEXTVIEW("B") : TEXTVIEW("A");
        Prompt = bPad ? FrontRoomsPhoneText::Format(TEXTVIEW("PRESS {0} TO START"), PadSouth, Language) :
            Translate(TEXTVIEW("PRESS SPACE TO START"));
        RowA = {{{Pairs[0], {}}, {bPad ? Pairs[1] : Translate(TEXTVIEW("DRAG · LOOK")), bPad ? TOptional<Glyph>() : Glyph::Drag},
            {Pairs[3], {}}, {Pairs[2], {}}}};
        RowB = {{{bBodyDoors ? BodyDoor : Pairs[4], {}},
            {FrontRoomsPhoneText::Format(bTapToBreak ? TEXTVIEW("TAP {0}") : TEXTVIEW("HOLD {0}"),
                FrontRoomsTitleControlsLegend::GetUseKey(Device, Player), Language) + TEXT("  ") + Translate(TEXTVIEW("BREAK GLASS")), {}}}};
    }

    const auto PromptFont = HandheldFont(Language, true, Menu::PromptSize, SlatePerPoint, View.tablet);
    const auto DetailFont = HandheldFont(Language, false, Menu::LegendSize(View), SlatePerPoint, View.tablet);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const auto WidthsA = MeasureEntries(RowA, *Measure, DetailFont, SlatePerPoint);
    const auto WidthsB = MeasureEntries(RowB, *Measure, DetailFont, SlatePerPoint);
    const auto LinesA = Menu::Wrap(WidthsA, Menu::MenuWidth(View));
    const auto LinesB = Menu::Wrap(WidthsB, Menu::MenuWidth(View));
    auto At = Menu::Place(View, LinesA.count, LinesB.count);
    At.centreX += Card.offset;
    const FLinearColor Paper = FLinearColor(FColor(244, 241, 232)).CopyWithNewOpacity(Alpha);
    const FLinearColor Keyline = FLinearColor(FColor(20, 20, 20)).CopyWithNewOpacity(.7763932f * Alpha);
    const FVector2D Offsets[] = {{1., -1.}, {1., 1.}, {-1., 1.}, {-1., -1.}};
    const auto DrawText = [&](const FString& Words, const FSlateFontInfo& Font, double X, double Y)
    {
        const auto Size = Measure->Measure(Words, Font);
        const FVector2D Start(X * SlatePerPoint, Y * SlatePerPoint - InkCentre(Words, Font));
        for (const auto Offset : Offsets)
            FSlateDrawElement::MakeText(Elements, Layer,
                Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start + Offset * SlatePerPoint)), Words, Font,
                ESlateDrawEffect::None, Keyline);
        FSlateDrawElement::MakeText(Elements, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start)),
            Words, Font, ESlateDrawEffect::None, Paper);
    };
    const auto DrawGlyph = [&](Glyph Graphic, double X, double Y)
    {
        const int32 Index = static_cast<int32>(Graphic);
        if (!Glyphs.IsValidIndex(Index) || !Glyphs[Index].Texture) return;
        const auto& Brush = Glyphs[Index].Brush;
        const FVector2D Size = FVector2D(Menu::GlyphSize, Menu::GlyphSize) * SlatePerPoint;
        const FVector2D Start = FVector2D(X, Y - Menu::GlyphSize * .5) * SlatePerPoint;
        for (const auto Offset : Offsets)
            FSlateDrawElement::MakeBox(Elements, Layer,
                Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start + Offset * SlatePerPoint)), &Brush,
                ESlateDrawEffect::None, Keyline);
        FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start)),
            &Brush, ESlateDrawEffect::None, Paper);
    };
    const auto DrawRow = [&](const auto& Entries, const auto& Widths, const auto& Lines, double StartY)
    {
        for (std::size_t J = 0; J < Lines.count; ++J)
        {
            const auto& Line = Lines.items[J];
            double X = At.centreX - Line.width * .5;
            const double Y = StartY + J * Menu::LineStep;
            for (std::size_t I = Line.first; I < Line.end; ++I)
            {
                const auto& Entry = Entries[I];
                if (Entry.Graphic)
                    DrawGlyph(*Entry.Graphic, X, Y);
                DrawText(Entry.Text, DetailFont, X + (Entry.Graphic ? Menu::GlyphSlot : 0.f), Y);
                X += Widths[I] + Menu::ItemGap;
            }
        }
    };
    DrawText(Prompt, PromptFont, At.centreX - Measure->Measure(Prompt, PromptFont).X / (2. * SlatePerPoint), At.promptY);
    DrawRow(RowA, WidthsA, LinesA, At.firstRowY);
    DrawRow(RowB, WidthsB, LinesB, At.secondRowY);
    return Layer + 2;
}
