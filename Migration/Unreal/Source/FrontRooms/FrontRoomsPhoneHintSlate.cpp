#include "FrontRoomsPhoneHintSlate.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsTouchHud.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace FrontRoomsPhoneHintSlate
{
    namespace
    {
        constexpr float NominalKeySize = 13.f;
        constexpr float KeyPadding = 8.f;
        constexpr float GlyphGap = 4.f;

        const FLinearColor Paper(FColor(244, 241, 232));
        const FLinearColor Ink(FColor(20, 20, 20));
        const FLinearColor Accent(FColor(244, 223, 59));
        constexpr float RingAlpha = .95f;

        FString HardwareLabel(const FBinding& Binding)
        {
            if (!Binding.DisplayName.IsEmpty()) return Binding.DisplayName.ToUpper();
            if (Binding.Key == EKeys::PageUp) return TEXT("PG UP");
            if (Binding.Key == EKeys::PageDown) return TEXT("PG DN");
            if (Binding.Key == EKeys::LeftBracket) return TEXT("[");
            if (Binding.Key == EKeys::RightBracket) return TEXT("]");
            return Binding.Key.GetDisplayName(false).ToString().ToUpper();
        }

        EMark Direction(const FKey& Key)
        {
            if (Key == EKeys::Up) return EMark::Up;
            if (Key == EKeys::Down) return EMark::Down;
            if (Key == EKeys::Left) return EMark::Left;
            if (Key == EKeys::Right) return EMark::Right;
            return EMark::None;
        }

        EMark DpadAxis(const FKey& Key)
        {
            if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down) return EMark::Vertical;
            if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right) return EMark::Horizontal;
            return EMark::None;
        }

        FKeyCap OneCap(const FBinding& Binding, EDevice Device)
        {
            const auto Key = Binding.Key;
            if (!Key.IsGamepadKey())
            {
                const auto Mark = Direction(Key);
                return {EShape::Key, Mark, Mark == EMark::None ? HardwareLabel(Binding) : FString{}};
            }

            const FKey FaceKeys[] = {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
                EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top};
            constexpr EMark PsMarks[] = {EMark::Cross, EMark::Circle, EMark::Square, EMark::Triangle};
            constexpr const TCHAR* Xbox[] = {TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y")};
            constexpr const TCHAR* Nintendo[] = {TEXT("B"), TEXT("A"), TEXT("Y"), TEXT("X")};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(FaceKeys); ++Index)
                if (Key == FaceKeys[Index])
                    return Device == EDevice::PlayStation ? FKeyCap{EShape::Face, PsMarks[Index], {}}
                        : FKeyCap{EShape::Face, EMark::None, Device == EDevice::Nintendo ? Nintendo[Index] : Xbox[Index]};

            if (Key == EKeys::Gamepad_Special_Right)
                return Device == EDevice::Nintendo ? FKeyCap{EShape::NintendoMenu, EMark::Plus, {}}
                    : FKeyCap{EShape::Menu, EMark::Lines, {}};

            const bool bShoulder = Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder;
            const bool bTrigger = Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_RightTrigger;
            if (bShoulder || bTrigger)
            {
                const bool bLeft = Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_LeftTrigger;
                const TCHAR* Suffix = bTrigger ? (Device == EDevice::PlayStation ? TEXT("2")
                    : Device == EDevice::Nintendo ? TEXT("") : TEXT("T"))
                    : Device == EDevice::PlayStation ? TEXT("1") : Device == EDevice::Nintendo ? TEXT("") : TEXT("B");
                FString Name = bLeft ? TEXT("L") : TEXT("R");
                Name += Suffix;
                if (bTrigger && Device == EDevice::Nintendo) Name = FString(TEXT("Z")) + Name;
                return {bTrigger ? EShape::Trigger : EShape::Shoulder, EMark::None, MoveTemp(Name)};
            }
            return {EShape::Shoulder, EMark::None, HardwareLabel(Binding)};
        }

        FSlateFontInfo MonoFont(FStringView Language, bool bKey, float Size)
        {
            const TCHAR* File = TEXT("IBMPlexMono-Regular.ttf");
            if (bKey) File = TEXT("IBMPlexMono-Bold.otf");
            else if (Language == TEXTVIEW("zh-Hans")) File = TEXT("NotoSansSC-Regular.ttf");
            else if (Language == TEXTVIEW("zh-Hant")) File = TEXT("NotoSansTC-Regular.otf");
            else if (Language == TEXTVIEW("ja")) File = TEXT("NotoSansJP-Regular.otf");
            else if (Language == TEXTVIEW("ko")) File = TEXT("NotoSansKR-Regular.otf");

            const FString Root = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts");
            FString Path = Root / File;
            if (bKey && !FPaths::FileExists(Path)) Path = Root / TEXT("IBMPlexMono-Regular.ttf");
            static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
            if (const auto* Cached = Fonts.Find(Path)) return FSlateFontInfo(*Cached, Size);
            if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(bKey ? TEXT("Bold") : TEXT("Regular"), Size);
            auto Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            Fonts.Add(Path, Face);
            return FSlateFontInfo(Face, Size);
        }

        struct FTextInk
        {
            float Width = 0.f, Height = 0.f, InkMid = 0.f, Baseline = 0.f;
        };

        FTextInk TextInk(FSlateFontCache& Cache, const FString& Words, const FSlateFontInfo& Font)
        {
            if (Words.IsEmpty()) return {};
            auto& Chars = Cache.GetCharacterList(Font, 1.f);
            const float Height = float(Chars.GetMaxHeight());
            float Width = 0.f;
            float Top = TNumericLimits<float>::Max(), Bottom = -TNumericLimits<float>::Max();
            for (TCHAR Ch : Words)
            {
                const auto& Entry = Chars.GetCharacter(Ch, Font.FontFallback);
                if (!Entry.Valid) continue;
                // Unity adds each code unit's advance at the resolved pixel size.
                Width += Entry.XAdvance;
                if (FChar::IsWhitespace(Ch) || Entry.VSize == 0 || Entry.BitmapRenderScale <= 0.f) continue;
                const float Y = -Entry.VerticalOffset + (Height + Entry.GlobalDescender) / Entry.BitmapRenderScale;
                Top = FMath::Min(Top, Y);
                Bottom = FMath::Max(Bottom, Y + Entry.VSize * Entry.BitmapRenderScale);
            }
            return {Width, Height, Bottom >= Top ? (Top + Bottom) * .5f : Height * .5f, Height + Chars.GetBaseline()};
        }

        float Box(FVector2D Point, FVector2D Half)
        {
            const FVector2D Edge(FMath::Abs(Point.X) - Half.X, FMath::Abs(Point.Y) - Half.Y);
            return float(FVector2D(FMath::Max(0., Edge.X), FMath::Max(0., Edge.Y)).Size() +
                FMath::Min(0., FMath::Max(Edge.X, Edge.Y)));
        }

        float Segment(FVector2D At, FVector2D A, FVector2D B)
        {
            const auto AB = B - A;
            const auto T = FMath::Clamp(FVector2D::DotProduct(At - A, AB) / AB.SizeSquared(), 0., 1.);
            return float((At - A - T * AB).Size());
        }

        float ShapeAt(EShape Shape, FVector2D Point, FVector2D Size)
        {
            const auto Half = Size * .5;
            switch (Shape)
            {
            case EShape::Face:
            case EShape::NintendoMenu: return float(Point.Size() - Half.X);
            case EShape::Shoulder:
            case EShape::Menu: return Box(Point, Half - FVector2D(Half.Y)) - float(Half.Y);
            case EShape::Trigger:
            {
                const double Radius = Point.Y < 0. ? 10. : 3.;
                return Box(Point, Half - FVector2D(Radius)) - float(Radius);
            }
            case EShape::Dpad: return FMath::Min(Box(Point, {4., Half.Y}), Box(Point, {Half.X, 4.}));
            default: return Box(Point, Half);
            }
        }

        float MarkAt(EMark Mark, FVector2D P)
        {
            switch (Mark)
            {
            case EMark::Cross:
                return FMath::Min(Segment(P, {-4.25, -4.25}, {4.25, 4.25}),
                    Segment(P, {4.25, -4.25}, {-4.25, 4.25})) - 1.f;
            case EMark::Circle: return float(FMath::Abs(P.Size() - 4.75)) - 1.f;
            case EMark::Square: return FMath::Abs(Box(P, {4., 4.})) - 1.f;
            case EMark::Triangle:
                return FMath::Min3(Segment(P, {0., -4.75}, {5., 3.75}), Segment(P, {5., 3.75}, {-5., 3.75}),
                    Segment(P, {-5., 3.75}, {0., -4.75})) - 1.f;
            case EMark::Lines:
                return FMath::Min3(Segment(P, {-5., -3.}, {5., -3.}), Segment(P, {-5., 0.}, {5., 0.}),
                    Segment(P, {-5., 3.}, {5., 3.})) - .5f;
            case EMark::Plus:
                return FMath::Min(Segment(P, {-4.5, 0.}, {4.5, 0.}), Segment(P, {0., -4.5}, {0., 4.5})) - 1.f;
            case EMark::Vertical:
            case EMark::Horizontal:
            case EMark::AllArms:
            {
                const float V = FMath::Min(Box(P - FVector2D(0., -8.), {4., 4.}), Box(P - FVector2D(0., 8.), {4., 4.}));
                const float H = FMath::Min(Box(P - FVector2D(-8., 0.), {4., 4.}), Box(P - FVector2D(8., 0.), {4., 4.}));
                const float Arms = Mark == EMark::Vertical ? V : Mark == EMark::Horizontal ? H : FMath::Min(V, H);
                return FMath::Max(Arms, ShapeAt(EShape::Dpad, P, {24., 24.}) + 1.f);
            }
            default:
            {
                const FVector2D Dir = Mark == EMark::Up ? FVector2D(0., -1.) :
                    Mark == EMark::Down ? FVector2D(0., 1.) : Mark == EMark::Left ? FVector2D(-1., 0.) : FVector2D(1., 0.);
                const FVector2D Side(-Dir.Y, Dir.X);
                const auto Tip = Dir * 4.5;
                return FMath::Min3(Segment(P, -Tip, Tip),
                    Segment(P, Tip, Tip - Dir * 3.5 + Side * 3.5), Segment(P, Tip, Tip - Dir * 3.5 - Side * 3.5)) - 1.f;
            }
            }
        }

        struct FMeasuredRow
        {
            TArray<float, TInlineAllocator<4>> Widths;
            float Lead = 0.f, Bar = 0.f;
            FTextInk Verb, Head, Dot, Tail, HeadTrim, TailTrim;
            TArray<FTextInk, TInlineAllocator<4>> Legends;
        };

        float CapWidth(EShape Shape, float LegendInBaseUnits)
        {
            switch (Shape)
            {
            case EShape::Key: return FMath::Max(24.f, Layout::RoundEven(LegendInBaseUnits + 2.f * KeyPadding));
            case EShape::Shoulder: return FMath::Max(38.f, Layout::RoundEven(LegendInBaseUnits + 2.f * KeyPadding + 2.f));
            case EShape::Trigger: return 32.f;
            case EShape::Menu: return 30.f;
            default: return 24.f;
            }
        }
    }

    FKeys MakeKeyCaps(TConstArrayView<FBinding> Paths, EDevice Device)
    {
        FKeys Result;
        TArray<FKey, TInlineAllocator<4>> Seen;
        for (const auto& Binding : Paths)
        {
            if (!Binding.Key.IsValid() || Seen.Contains(Binding.Key)) continue;
            Seen.Add(Binding.Key);
            const auto Axis = DpadAxis(Binding.Key);
            if (Axis == EMark::None)
            {
                auto Cap = OneCap(Binding, Device);
                Cap.Pressed = Binding.Pressed;
                Result.Add(MoveTemp(Cap));
            }
            else if (!Result.IsEmpty() && Result.Last().Shape == EShape::Dpad)
            {
                auto& Cap = Result.Last();
                if (Cap.Mark != Axis) Cap.Mark = EMark::AllArms;
                if (Binding.Pressed) Cap.Pressed = Cap.Pressed.Get(false) || *Binding.Pressed;
            }
            else Result.Add({EShape::Dpad, Axis, {}, Binding.Pressed});
        }
        return Result;
    }

    void FRow::SetWords(FStringView TranslatedWords)
    {
        const FString Text(TranslatedWords);
        int32 Split = INDEX_NONE;
        bWords = true;
        Head = Text;
        Dot.Reset();
        Tail.Reset();
        if (Text.FindChar(TCHAR(0x00b7), Split))
        {
            Head = Text.Left(Split);
            Dot = TEXT("·");
            Tail = Text.Mid(Split + 1);
        }
    }

    const FSlateBrush* FPainter::Mask(EShape Shape, EMark Mark, FVector2D Size, float Stroke, float Margin, float Density) const
    {
        const float Samples = Density < 1.f ? FMath::Max(1.f / 64.f, Layout::Snap(Density, 64.f)) : 4.f;
        const FString Key = FString::Printf(TEXT("%d/%d/%.3f/%.3f/%.2f/%.3f/%.4f"),
            int32(Shape), int32(Mark), Size.X, Size.Y, Stroke, Margin, Samples);
        if (const auto* Cached = Masks.Find(Key)) return (*Cached)->Texture ? &(*Cached)->Brush : nullptr;

        const FVector2D RasterSize = Size + FVector2D(Margin * 2.f);
        const int32 W = FMath::Max(1, FMath::CeilToInt(RasterSize.X * Samples));
        const int32 H = FMath::Max(1, FMath::CeilToInt(RasterSize.Y * Samples));
        frontrooms::migration::touchHud::Sprite Pixels;
        Pixels.width = W;
        Pixels.height = H;
        Pixels.alpha.resize(std::size_t(W * H));
        for (int32 Y = 0; Y < H; ++Y)
        for (int32 X = 0; X < W; ++X)
        {
            const FVector2D P((double(X) + .5) * RasterSize.X / W - RasterSize.X * .5,
                (double(Y) + .5) * RasterSize.Y / H - RasterSize.Y * .5);
            const float Distance = Mark != EMark::None ? MarkAt(Mark, P) : ShapeAt(Shape, P, Size);
            const auto Coverage = [Samples](float D) { return FMath::Clamp(.5f - D * Samples, 0.f, 1.f); };
            const float Opacity = Stroke > 0.f ? Coverage(Distance - Stroke) - Coverage(Distance) : Coverage(Distance);
            const auto Alpha = uint8(FMath::RoundHalfToEven(Opacity * 255.f));
            Pixels.alpha[std::size_t((H - 1 - Y) * W + X)] = Alpha;
        }

        auto Art = MakeShared<FMask>();
        Art->Texture.Reset(FrontRoomsTouchMaskTexture(Pixels));
        Art->Brush.DrawAs = ESlateBrushDrawType::Image;
        Art->Brush.SetResourceObject(Art->Texture.Get());
        Masks.Add(Key, Art);
        return Art->Texture ? &Art->Brush : nullptr;
    }

    int32 FPainter::Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FView& Frame, TConstArrayView<FRow> Rows) const
    {
        const auto Pixels = Frame.ViewportPixels;
        const auto Canvas = Geometry.GetLocalSize();
        const int32 Count = FMath::Min(Rows.Num(), int32(Layout::MaxRows));
        if (Count == 0 || Pixels.GetMin() <= 0. || Canvas.GetMin() <= 0. ||
            Frame.BodyPixels.Width() <= 0.f || Frame.GlassPixels.Width() <= 0.f) return Layer;
        bool bAnyVisible = false;
        for (int32 I = 0; I < Count; ++I) bAnyVisible |= Rows[I].Alpha > 0.f;
        if (!bAnyVisible) return Layer;

        const bool bHandheld = Frame.Display.bHandheld;
        const float RawDensity = bHandheld ? Frame.Display.PixelsPerPoint : float(FMath::Sqrt(Pixels.X / 1920. * Pixels.Y / 1080.));
        const float Density = RawDensity > .01f ? RawDensity : 1.f;
        const FVector2D Units = Pixels / Density;
        const FVector2D Slate = Canvas / Units;
        const auto ToUnits = [Density](Layout::Rect R)
        {
            return Layout::Rect{R.left / Density, R.bottom / Density, R.right / Density, R.top / Density};
        };
        const auto& Insets = Frame.Display.BleedInsets;
        const auto Safe = !bHandheld ? Layout::Rect{0.f, 0.f, float(Units.X), float(Units.Y)} :
            Frame.BleedSafePixels.Width() > 0.f && Frame.BleedSafePixels.Height() > 0.f ? ToUnits(Frame.BleedSafePixels)
            : Layout::Rect{Insets.Left, Insets.Bottom, float(Units.X) - Insets.Right, float(Units.Y) - Insets.Top};
        TArray<Layout::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
        for (const auto& Cut : Frame.Display.Cutouts) Cutouts.Add({Cut.X, Cut.Y, Cut.Z, Cut.W});
        const auto Corner = Frame.Display.CornerPoints;
        const Layout::View Model{{float(Units.X), float(Units.Y)}, ToUnits(Frame.BodyPixels), ToUnits(Frame.GlassPixels),
            Safe, {Corner.X, Corner.Y, Corner.Z, Corner.W}, {Cutouts.GetData(), std::size_t(Cutouts.Num())}, Density,
            bHandheld, Frame.Display.IsLarge(), Frame.bDesktopAtRight};

        auto Cache = FSlateApplication::Get().GetRenderer()->GetFontCache();
        const float ToFontPoints = float(Slate.Y) * .75f;
        const float Chip = bHandheld ? Layout::ChipHandheld : 1.f;
        const auto BaseFont = FrontRoomsLocalizedControlFont(Frame.Language, bHandheld ? 17.f : 20.f);
        FSlateFontInfo LabelFont, DotFont, KeyFont;
        std::array<FMeasuredRow, Layout::MaxRows> Measured;
        const auto Measure = [&](float Scale)
        {
            const float CapScale = Chip * Scale;
            LabelFont = BaseFont;
            LabelFont.Size = FMath::Max(1.f, Layout::RoundEven(BaseFont.Size * Scale)) * ToFontPoints;
            DotFont = MonoFont(Frame.Language, false, FMath::Max(1.f, Layout::RoundEven(16.f * Scale)) * ToFontPoints);
            KeyFont = MonoFont({}, true, FMath::Max(1.f, Layout::RoundEven(NominalKeySize * CapScale)) * ToFontPoints);

            Layout::Measurements Widths{};
            for (int32 I = 0; I < Count; ++I)
            {
                const auto& Row = Rows[I];
                auto& Data = Measured[std::size_t(I)];
                if (Row.bWords)
                {
                    Data.Head = TextInk(*Cache, Row.Head, LabelFont);
                    Data.Dot = TextInk(*Cache, Row.Dot, DotFont);
                    Data.Tail = TextInk(*Cache, Row.Tail, LabelFont);
                    Data.HeadTrim = TextInk(*Cache, Row.Head.TrimStartAndEnd(), LabelFont);
                    Data.TailTrim = TextInk(*Cache, Row.Tail.TrimStartAndEnd(), LabelFont);
                    Widths[std::size_t(I)] = {float((Data.Head.Width + Data.Dot.Width + Data.Tail.Width) / Slate.X),
                        float(FMath::Max(Data.HeadTrim.Width, Data.TailTrim.Width) / Slate.X)};
                    continue;
                }
                Data.Verb = TextInk(*Cache, Row.Verb, LabelFont);
                Data.Head = TextInk(*Cache, Row.Head, LabelFont);
                Data.Lead = Row.Head.IsEmpty() ? 0.f : float(Data.Head.Width / Slate.X) + Layout::VerbGap * CapScale;
                Data.Widths.Reset(Row.Keys.Num());
                Data.Legends.Reset(Row.Keys.Num());
                Data.Bar = FMath::Max(0, Row.Keys.Num() - 1) * GlyphGap * CapScale;
                for (const auto& Cap : Row.Keys)
                {
                    const auto Legend = TextInk(*Cache, Cap.Legend, KeyFont);
                    const auto W = CapWidth(Cap.Shape, float(Legend.Width / (Slate.X * CapScale))) * CapScale;
                    Data.Legends.Add(Legend);
                    Data.Widths.Add(W);
                    Data.Bar += W;
                }
                const float Word = float(Data.Verb.Width / Slate.X);
                Widths[std::size_t(I)] = {Data.Lead + Data.Bar + Layout::VerbGap * CapScale + Word, FMath::Max(Data.Bar, Word)};
            }
            return Widths;
        };
        const Layout::Layout Place = Frame.bWayBack
            ? Layout::PlaceBack(Model, Measure(1.f)[0].single, FMath::Max(1.f, Layout::RoundEven(BaseFont.Size)))
            : Layout::Fit(Model, std::size_t(Count), Measure);
#if WITH_DEV_AUTOMATION_TESTS
        PaintedPixels = {Place.bounds.left * Density, Place.bounds.bottom * Density, Place.bounds.right * Density, Place.bounds.top * Density};
#endif
        const float ChipScale = Chip * Place.scale;
        const float ChipDensity = ChipScale * Density;
        const auto Snap = [Density](float X) { return Layout::Snap(X, Density); };

        const auto Box = [&](const FSlateBrush* Brush, float Left, float Middle, float Width, float Height,
            FLinearColor Color, int32 Sublayer)
        {
            if (!Brush) return;
            const auto Top = (Units.Y - Middle - Height * .5f) * Slate.Y;
            FSlateDrawElement::MakeBox(Elements, Layer + Sublayer, Geometry.ToPaintGeometry(
                FVector2D(Width, Height) * Slate, FSlateLayoutTransform(FVector2D(Left * Slate.X, Top))),
                Brush, ESlateDrawEffect::None, Color);
        };
        const auto DrawText = [&](const FString& Words, const FSlateFontInfo& Font, const FTextInk& InkMeasure,
            float Left, float Middle, float Alpha, bool bKey, bool bDot, TOptional<float> SharedInkAboveBaseline = {})
        {
            if (Words.IsEmpty()) return;
            const float InkMid = SharedInkAboveBaseline ? InkMeasure.Baseline + *SharedInkAboveBaseline : InkMeasure.InkMid;
            const float Top = Snap(Middle + InkMid / float(Slate.Y));
            const FVector2D At(Left * Slate.X, (Units.Y - Top) * Slate.Y);
            const FVector2D Size(FMath::Max(1.f, InkMeasure.Width), FMath::Max(1.f, InkMeasure.Height));
            const auto Draw = [&](FVector2D Origin, FLinearColor Color, int32 Sublayer)
            {
                FSlateDrawElement::MakeText(Elements, Layer + Sublayer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Origin)),
                    Words, Font, ESlateDrawEffect::None, Color);
            };
            if (!bKey)
            {
                const float Radius = bDot || bHandheld ? 1.f : 2.f;
                if (bDot)
                {
                    FLinearColor Ring = Ink;
                    Ring.A = Alpha * RingAlpha;
                    for (const FVector2D Offset : {FVector2D(-1., 0.), {1., 0.}, {0., -1.}, {0., 1.},
                        {-1., -1.}, {1., -1.}, {-1., 1.}, {1., 1.}})
                        Draw(At + Offset * Radius * Slate, Ring, 3);
                }
                else
                {
                    FLinearColor Ring = Ink;
                    Ring.A = Alpha * (1.f - FMath::Sqrt(1.f - RingAlpha));
                    for (const FVector2D Offset : {FVector2D(-1., -1.), {1., -1.}, {-1., 1.}, {1., 1.}})
                        Draw(At + Offset * Radius * Slate, Ring, 3);
                }
            }
            FLinearColor Color = bKey ? Ink : Paper;
            Color.A = Alpha;
            Draw(At, Color, 4);
        };

        Elements.PushClip(FSlateClippingZone(Geometry));
        ++Layer;
        for (int32 I = 0; I < Count; ++I)
        {
            const auto& Row = Rows[I];
            const float Alpha = FMath::Clamp(Row.Alpha, 0.f, 1.f);
            if (Alpha <= 0.f) continue;
            const auto& Position = Place.rows[std::size_t(I)];
            const auto& Data = Measured[std::size_t(I)];
            const float Mid = Position.foot + Place.band * .5f;
            if (Row.bWords)
            {
                if (Position.wrapped)
                {
                    DrawText(Row.Head.TrimStartAndEnd(), LabelFont, Data.HeadTrim, Position.x, Mid + Place.band,
                        Alpha, false, false);
                    DrawText(Row.Tail.TrimStartAndEnd(), LabelFont, Data.TailTrim, Position.x, Mid,
                        Alpha, false, false);
                }
                else
                {
                    const auto& Reference = Row.Tail.TrimStartAndEnd().IsEmpty() ? Data.Head : Data.Tail;
                    const float InkMid = Reference.InkMid - Reference.Baseline;
                    DrawText(Row.Head, LabelFont, Data.Head, Position.x, Mid, Alpha, false, false, InkMid);
                    DrawText(Row.Dot, DotFont, Data.Dot, Position.x + Snap(float(Data.Head.Width / Slate.X)),
                        Mid, Alpha, false, true, InkMid);
                    DrawText(Row.Tail, LabelFont, Data.Tail, Position.x + Snap(float((Data.Head.Width + Data.Dot.Width) / Slate.X)),
                        Mid, Alpha, false, false, InkMid);
                }
                continue;
            }

            const float BandMid = Mid + (Position.wrapped ? Snap(Place.band) : 0.f);
            DrawText(Row.Head, LabelFont, Data.Head, Position.x, Mid, Alpha, false, false);
            float Pen = Data.Lead;
            for (int32 K = 0; K < Row.Keys.Num(); ++K)
            {
                const auto& Cap = Row.Keys[K];
                const bool bPressed = Cap.Pressed.Get(Row.bPressed && Row.Keys.Num() == 1);
                const float Drop = bPressed && !Frame.bReducedMotion
                    ? FMath::Max(1.f, Layout::RoundEven(ChipDensity)) / Density : 0.f;
                const float ChipMid = BandMid - Drop;
                const float W = FMath::Max(1.f, Layout::RoundEven(Data.Widths[K] * Density)) / ChipDensity;
                const float SnappedBand = FMath::Max(1.f, Layout::RoundEven(Layout::Band * ChipDensity)) / ChipDensity;
                const float NominalH = Cap.Shape == EShape::Shoulder || Cap.Shape == EShape::Menu ? 18.f : 24.f;
                const float H = SnappedBand - 2.f * Layout::RoundEven((SnappedBand - NominalH) * .5f * ChipDensity) / ChipDensity;
                const FVector2D Body(W, H);
                const float Left = Position.x + Snap(Pen);
                const float Stroke = bPressed ? 2.f : 1.f;
                const float Margin = FMath::CeilToFloat(Stroke * ChipDensity) / ChipDensity;
                FLinearColor Ring = Ink;
                Ring.A = Alpha * RingAlpha;
                Box(Mask(Cap.Shape, EMark::None, Body, Stroke, Margin, ChipDensity), Left - Margin * ChipScale, ChipMid,
                    (W + 2.f * Margin) * ChipScale, (H + 2.f * Margin) * ChipScale, Ring, 0);
                FLinearColor Fill = bPressed ? Accent : Paper;
                Fill.A = Alpha;
                Box(Mask(Cap.Shape, EMark::None, Body, 0.f, 0.f, ChipDensity),
                    Left, ChipMid, W * ChipScale, H * ChipScale, Fill, 1);

                if (Cap.Mark != EMark::None)
                {
                    const FVector2D Mark = Cap.Shape == EShape::Menu ? FVector2D(30., 18.) : FVector2D(24., 24.);
                    FLinearColor MarkColor = Ink;
                    MarkColor.A = Alpha;
                    Box(Mask(Cap.Shape, Cap.Mark, Mark, 0.f, 0.f, ChipDensity),
                        Left + float(W - Mark.X) * ChipScale * .5f, ChipMid,
                        float(Mark.X) * ChipScale, float(Mark.Y) * ChipScale, MarkColor, 2);
                }
                DrawText(Cap.Legend, KeyFont, Data.Legends[K], Left + (W * ChipScale - float(Data.Legends[K].Width / Slate.X)) * .5f,
                    ChipMid, Alpha, true, false);
                Pen += Data.Widths[K] + GlyphGap * ChipScale;
            }

            const float VerbX = Position.x + (Position.wrapped ? 0.f : Snap(Data.Lead + Data.Bar + Layout::VerbGap * ChipScale));
            DrawText(Row.Verb, LabelFont, Data.Verb, VerbX, Mid, Alpha, false, false);
        }
        Elements.PopClip();
        return Layer + 4;
    }
}
