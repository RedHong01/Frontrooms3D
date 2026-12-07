#include "FrontRoomsControlsSlate.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchHud.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsControlsBoardRoute.hpp"

namespace FrontRoomsControlsSlate
{
    namespace
    {
        constexpr float PointsPerPixel = .75f;
        constexpr float MinScale = .6f;

        struct FWords
        {
            FString Text;
            FVector2D Size = FVector2D::ZeroVector;
        };

        struct FMask
        {
            TStrongObjectPtr<UTexture2D> Texture;
            FSlateBrush Brush;
        };

        struct FPartDraw
        {
            const Model::Part* Part = nullptr;
            FWords Legend;
            Model::Rect Bounds{};
            Model::Rect GlyphBounds{};
            const FSlateBrush* Fill = nullptr;
            const FSlateBrush* Edge = nullptr;
            const FSlateBrush* Glyph = nullptr;
            TOptional<Model::Row> Hit;
            bool bUsed = false;
            bool bChosen = false;
            bool bDrain = false;
            bool bAsked = false;
        };

        struct FCalloutDraw
        {
            const Model::Callout* Callout = nullptr;
            Model::Typography Place{};
            FWords Title, Note;
            TArray<Model::Leader, TInlineAllocator<12>> Leaders;
            bool bSelected = false;
            bool bLeftAligned = false;
            bool bChanged = false;
            float TargetX = 0.f;
        };

        const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
        const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(14, 14, 13));
        const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(244, 223, 59));

        FString Wide(Model::Text Text)
        {
            if (Text.empty()) return {};
            const FUTF8ToTCHAR Converted(Text.data(), int32(Text.size()));
            return FString(Converted.Length(), Converted.Get());
        }

        FString Translate(Model::Text Key, FStringView Language)
        {
            return FrontRoomsPhoneText::Translate(Wide(Key), Language);
        }

        FString Format(Model::Text Key, FStringView Language, std::initializer_list<FString> Args)
        {
            FString Result = Translate(Key, Language);
            int32 Index = 0;
            for (const FString& Arg : Args)
                Result.ReplaceInline(*FString::Printf(TEXT("{%d}"), Index++), *Arg, ESearchCase::CaseSensitive);
            return Result;
        }

        const TCHAR* NoteFace(FStringView Language)
        {
            if (Language == TEXTVIEW("zh-Hans")) return TEXT("NotoSansSC-Regular.ttf");
            if (Language == TEXTVIEW("zh-Hant")) return TEXT("NotoSansTC-Regular.otf");
            if (Language == TEXTVIEW("ja")) return TEXT("NotoSansJP-Regular.otf");
            if (Language == TEXTVIEW("ko")) return TEXT("NotoSansKR-Regular.otf");
            return nullptr;
        }

        FSlateFontInfo Mono(FStringView Language)
        {
            const TCHAR* LocalizedFace = NoteFace(Language);
            const TCHAR* File = LocalizedFace ? LocalizedFace : TEXT("IBMPlexMono-Regular.ttf");
            const float Points = (LocalizedFace ? 16.f : Model::NoteFontPoints) * PointsPerPixel;
            static TMap<FName, TSharedPtr<const FCompositeFont>> Faces;
            auto& Face = Faces.FindOrAdd(FName(File));
            if (!Face)
            {
                const FString Path = FPaths::ConvertRelativePathToFull(
                    FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
                if (FPaths::FileExists(Path))
                    Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            }
            return Face ? FSlateFontInfo(Face, Points) : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Points);
        }

        float EnglishAdvance(const FString& Value, bool bMono)
        {
            constexpr float Upper[] = {.427f, .464f, .453f, .472f, .420f, .421f, .450f, .475f, .210f,
                .435f, .469f, .397f, .537f, .464f, .457f, .457f, .466f, .482f, .436f, .400f, .460f,
                .433f, .629f, .404f, .401f, .414f};
            constexpr float Digits[] = {.497f, .210f, .439f, .440f, .451f, .433f, .455f, .442f, .449f, .449f};

            if (bMono) return Value.Len() * .6f * Model::NoteFontPoints;
            float Units = 0.f;
            for (const TCHAR C : Value)
            {
                if (C >= 'A' && C <= 'Z') Units += Upper[C - 'A'];
                else if (C >= '0' && C <= '9') Units += Digits[C - '0'];
                else if (C == ' ') Units += .26f;
                else if (C == '-') Units += .303f;
                else Units += .45f;
            }
            return Units * Model::ActionFontPoints;
        }

        bool Matches(const Model::Part& Part, Model::Text Path)
        {
            return !Path.empty() && (Model::SameControl(Part.control, Path) || Model::SameControl(Part.alternate, Path));
        }

        Model::Text Effective(Model::InputView Input, Model::Action Action)
        {
            for (const auto& Binding : Input.actions)
                if (Binding.action == Action) return Binding.effective;
            return {};
        }

        FString ControlName(const FView& View, Model::InputView Input, Model::Text Path)
        {
            if (Path.empty()) return {};
            for (const auto& Caption : Input.keyCaptions)
                if (Model::SameControl(Caption.control, Path) && !Caption.label.empty()) return Wide(Caption.label);
            if (Model::SameControl(Path, "<Mouse>/leftButton")) return Translate("LEFT CLICK", View.Language);
            if (Model::SameControl(Path, "<Mouse>/rightButton")) return Translate("RIGHT CLICK", View.Language);
            for (const auto& Part : Model::Parts(View.Deck))
                if (Matches(Part, Path)) return Wide(Model::KeyLegend(Part, View.Pad, View.Keyboard, Input).text);
            return {};
        }

        Model::Text Direction(Model::Action Action)
        {
            switch (Action)
            {
                case Model::Action::Forward: return "FORWARD";
                case Model::Action::Left: return "LEFT";
                case Model::Action::Back: return "BACK";
                case Model::Action::Right: return "RIGHT";
                default: return {};
            }
        }

        FString CalloutNote(const FView& View, const Model::Callout& Callout,
            Model::InputView Input, bool bSelected, int32 Step)
        {
            if (bSelected && !View.FlashNote.IsEmpty()) return View.FlashNote;
            if (bSelected && Callout.actionCount != 0)
            {
                if (View.Capture == ECapture::Asking) return Format("SWAP WITH {0}?", View.Language, {View.AskedAction});
                if (View.Capture == ECapture::Listening)
                {
                    if (Callout.actionCount > 1)
                    {
                        return Translate("PRESS A KEY", View.Language) + TEXT(" \u00b7 ") +
                            Translate(Direction(Callout.actions[Step]), View.Language) +
                            FString::Printf(TEXT(" %d/%d"), Step + 1, int32(Callout.actionCount));
                    }
                    return Translate(View.Deck == Model::Deck::Controller ? "PRESS A BUTTON" : "PRESS A KEY", View.Language);
                }
            }
            if (Callout.row == Model::Row::Move && Callout.actionCount != 0)
            {
                TArray<FString, TInlineAllocator<4>> Keys;
                for (size_t Index = 0; Index < Callout.actionCount; ++Index)
                {
                    FString Key = ControlName(View, Input, Effective(Input, Callout.actions[Index]));
                    if (!Key.IsEmpty()) Keys.Add(MoveTemp(Key));
                }
                return FString::Join(Keys, TEXT(" "));
            }
            return Translate(Model::NoteKey(Callout, View.bTapToBreak, View.bBodyDoors), View.Language);
        }

        FSelectedCopy SelectedCopy(const FView& View, Model::InputView Input, const FCalloutDraw& Row, int32 Step)
        {
            const auto& Callout = *Row.Callout;
            FSelectedCopy Out{Row.Title.Text, Row.Note.Text, Translate(Callout.explain, View.Language),
                Translate(Callout.fixedNote, View.Language), Row.Title.Size};
            const bool bPad = View.Deck == Model::Deck::Controller;
            const FString Menu = Wide(Model::PadName(View.Pad, Model::PadFace::Menu));
            if (bPad && Callout.row == Model::Row::Settings)
            {
                Out.Explanation = Format(Callout.explain, View.Language,
                    {Menu, Wide(Model::PadName(View.Pad, Model::PadFace::South))});
                Out.FixedNote = Format(Callout.fixedNote, View.Language, {Menu});
            }
            if (bPad && Callout.row == Model::Row::Back)
            {
                Out.Explanation = Format(Callout.explain, View.Language,
                    {Wide(Model::PadName(View.Pad, Model::ConfirmButton(View.Pad))),
                        Wide(Model::PadName(View.Pad, Model::BackButton(View.Pad)))});
            }
            if (Callout.actionCount == 0 || View.Capture != ECapture::Listening) return Out;

            const FString Current = ControlName(View, Input, Effective(Input, Callout.actions[Step]));
            if (bPad)
                Out.Explanation = Format("Press the button you want for {0}. {1} cancels; it keeps {2}.",
                    View.Language, {Out.Title, Menu, Current});
            else if (Callout.actionCount == 1)
                Out.Explanation = Format("Press the key or mouse button you want for {0}. Esc cancels; it keeps {1}.",
                    View.Language, {Out.Title, Current});
            else
            {
                const Model::Text Copy = Step == 0
                    ? "Press the key for {0}, then LEFT, BACK and RIGHT. Esc stops; the keys already set stay."
                    : "Press the key for {0}. Esc stops; the keys already set stay.";
                Out.Explanation = Format(Copy, View.Language, {Translate(Direction(Callout.actions[Step]), View.Language)});
            }
            return Out;
        }

        TSharedPtr<FMask> Raster(const Model::Part* Part, Model::Glyph Glyph, bool bEdge)
        {
            const float Density = Part && Part->shape == Model::Shape::PadBody ? 2.f : 3.f;
            const int32 Width = FMath::CeilToInt((Part ? Part->bounds.width : 13.f) * Density);
            const int32 Height = FMath::CeilToInt((Part ? Part->bounds.height : 13.f) * Density);
            TArray<FColor> Pixels;
            Pixels.SetNumUninitialized(Width * Height);
            for (int32 Y = 0; Y < Height; ++Y)
                for (int32 X = 0; X < Width; ++X)
                {
                    const Model::Point UV{(X + .5f) / Density, (Y + .5f) / Density};
                    float Alpha;
                    if (Part)
                    {
                        const float Distance = Model::PartDistance(*Part, {UV.x + Part->bounds.x, UV.y + Part->bounds.y});
                        Alpha = bEdge ? Model::EdgeAlpha(*Part, Distance) : Model::FillAlpha(*Part, Distance);
                    }
                    else Alpha = Model::GlyphAlpha(Glyph, UV);
                    Pixels[Y * Width + X] = FColor(255, 255, 255, uint8(FMath::RoundToInt(Alpha * 255.f)));
                }
            const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()),
                int64(Pixels.Num()) * sizeof(FColor));
            auto* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bytes);
            if (!Texture) return {};
            Texture->NeverStream = true;
            Texture->SRGB = false;
            Texture->Filter = TF_Bilinear;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->UpdateResource();

            auto Mask = MakeShared<FMask>();
            Mask->Texture.Reset(Texture);
            Mask->Brush.DrawAs = ESlateBrushDrawType::Image;
            Mask->Brush.SetImageSize(FVector2D(Width, Height));
            Mask->Brush.SetResourceObject(Texture);
            return Mask;
        }

        Model::Rect LeaderRect(const Model::Leader& Leader, float Scale)
        {
            const bool bHorizontal = FMath::Abs(Leader.from.x - Leader.to.x) > FMath::Abs(Leader.from.y - Leader.to.y);
            auto Rect = Model::PlacePart({FMath::Min(Leader.from.x, Leader.to.x), FMath::Min(Leader.from.y, Leader.to.y),
                FMath::Max(1.f, FMath::Abs(Leader.from.x - Leader.to.x)),
                FMath::Max(1.f, FMath::Abs(Leader.from.y - Leader.to.y))}, Scale);
            Rect.width = bHorizontal ? FMath::Max(1.f, Rect.width) : 1.f;
            Rect.height = bHorizontal ? 1.f : FMath::Max(1.f, Rect.height);
            return Rect;
        }

        FVector2D TopLeft(Model::Rect Rect) { return {Rect.x, Rect.y}; }
        FVector2D Size(Model::Rect Rect) { return {Rect.width, Rect.height}; }
        bool Contains(Model::Rect Rect, FVector2D Point)
        {
            return Point.X >= Rect.x && Point.X < Rect.Right() && Point.Y >= Rect.y && Point.Y < Rect.Bottom();
        }
    }

    struct SFrontRoomsControlsBoard::FState
    {
        TArray<FPartDraw, TInlineAllocator<83>> Parts;
        TArray<FCalloutDraw, TInlineAllocator<11>> Callouts;
        FSlateFontInfo ActionFont, NoteFont, LegendFont;
        TMap<const Model::Part*, TSharedPtr<FMask>> FillMasks, EdgeMasks;
        TMap<Model::Glyph, TSharedPtr<FMask>> GlyphMasks;
        FSelectedCopy Selected;
        Model::Rect Bounds{};
        float MapScale = Model::DesktopScale;
        bool bShowNotes = true;
        bool bCapture = false;

        const FSlateBrush* PartMask(const Model::Part& Part, bool bEdge)
        {
            auto& Cached = (bEdge ? EdgeMasks : FillMasks).FindOrAdd(&Part);
            if (!Cached) Cached = Raster(&Part, Model::Glyph::None, bEdge);
            return Cached ? &Cached->Brush : nullptr;
        }

        const FSlateBrush* GlyphMask(Model::Glyph Glyph)
        {
            auto& Cached = GlyphMasks.FindOrAdd(Glyph);
            if (!Cached) Cached = Raster(nullptr, Glyph, false);
            return Cached ? &Cached->Brush : nullptr;
        }
    };

    SFrontRoomsControlsBoard::SFrontRoomsControlsBoard() = default;
    SFrontRoomsControlsBoard::~SFrontRoomsControlsBoard() = default;

    void SFrontRoomsControlsBoard::Construct(const FArguments&)
    {
        State = MakeUnique<FState>();
        SetVisibility(EVisibility::HitTestInvisible);
    }

    void SFrontRoomsControlsBoard::SetBoard(const FView& View, Model::InputView Input)
    {
        check(IsInGameThread());
        FState& Board = *State;
        Board.Parts.Reset();
        Board.Callouts.Reset();
        Board.Selected = {};
        Board.MapScale = FMath::Clamp(View.MapScale, MinScale, Model::DesktopScale);
        Board.bShowNotes = View.bShowNotes;
        Board.ActionFont = FrontRoomsLocalizedControlFont(View.Language, Model::ActionFontPoints);
        Board.ActionFont.Size *= PointsPerPixel;
        Board.NoteFont = Mono(View.Language);
        Board.LegendFont = Mono(TEXTVIEW("en"));

        const auto FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const auto Words = [&](FString Text, const FSlateFontInfo& Font)
        {
            return FWords{Text, Text.IsEmpty() ? FVector2D::ZeroVector : FVector2D(FontMeasure->Measure(Text, Font))};
        };
        const auto LabelWidth = [&](const FWords& Label, bool bMono)
        {
            const bool bEnglish = View.Language.IsEmpty() || View.Language == TEXTVIEW("en");
            return bEnglish ? EnglishAdvance(Label.Text, bMono) : float(Label.Size.X);
        };

        auto Rows = Model::PlaceCallouts(View.Deck, View.Keyboard, Input);
        if (View.bOnlyBoundCallouts)
            std::erase_if(Rows, [](const Model::PlacedCallout& Row) { return Row.target.empty(); });
        const Model::PlacedCallout* Selected = Rows.empty() ? nullptr : &Rows.front();
        for (const auto& Row : Rows)
            if (View.Selected.IsSet() && Row.content->row == View.Selected.GetValue()) Selected = &Row;
        const int32 LastStep = Selected ? FMath::Max(0, int32(Selected->content->actionCount) - 1) : 0;
        const int32 Step = FMath::Clamp(View.CaptureStep, 0, LastStep);
        Board.bCapture = Selected && Selected->content->actionCount != 0 && View.Capture != ECapture::Idle;
        const Model::Text Drain = Board.bCapture && View.Capture == ECapture::Listening
            ? Effective(Input, Selected->content->actions[Step]) : Model::Text{};
        const FTCHARToUTF8 AskedUtf8(*View.AskedControl);
        const Model::Text Asked = Board.bCapture && View.Capture == ECapture::Asking
            ? Model::Text(AskedUtf8.Get(), AskedUtf8.Length()) : Model::Text{};

        const auto RowFor = [&](Model::Text Path) -> TOptional<Model::Row>
        {
            if (Path.empty()) return {};
            for (const auto& Row : Rows)
                for (size_t Index = 0; Index < Row.activeCount; ++Index)
                    if (Model::SameControl(Path, Row.active[Index])) return Row.content->row;
            return {};
        };

        FBox2D Bounds(ForceInit);
        const auto Include = [&](Model::Rect Rect)
        {
            Bounds += TopLeft(Rect);
            Bounds += TopLeft(Rect) + Size(Rect);
        };
        for (const auto& Part : Model::Parts(View.Deck))
        {
            auto& Draw = Board.Parts.AddDefaulted_GetRef();
            Draw.Part = &Part;
            Draw.Bounds = Model::PlacePart(Part.bounds, Board.MapScale);
            Include(Draw.Bounds);
            Draw.Hit = RowFor(Part.control);
            if (!Draw.Hit.IsSet()) Draw.Hit = RowFor(Part.alternate);
            Draw.bUsed = Model::IsInUse(Part, Input);
            Draw.bChosen = Selected && Model::IsChosen(Part, *Selected);
            Draw.bDrain = Matches(Part, Drain);
            Draw.bAsked = Matches(Part, Asked);
            if (Part.shape != Model::Shape::Keycap)
            {
                const bool bPadDecor = View.Deck == Model::Deck::Controller && Part.control.empty();
                const bool bMouse = View.Deck == Model::Deck::KeyboardMouse;
                if (!Part.outline) Draw.Fill = Board.PartMask(Part, false);
                if (!bMouse || Part.outline || bPadDecor) Draw.Edge = Board.PartMask(Part, true);
            }
            const auto Legend = Model::KeyLegend(Part, View.Pad, View.Keyboard, Input);
            if (Legend.glyph != Model::Glyph::None)
            {
                const auto Centre = Part.bounds.Centre();
                Draw.GlyphBounds = Model::PlacePart({Centre.x - 6.5f, Centre.y - 6.5f, 13.f, 13.f}, Board.MapScale);
                Draw.Glyph = Board.GlyphMask(Legend.glyph);
            }
            else Draw.Legend = Words(Wide(Legend.text), Board.LegendFont);
        }

        TArray<Model::Rect, TInlineAllocator<11>> LabelWalls;
        for (const auto& Row : Rows)
        {
            auto& Draw = Board.Callouts.AddDefaulted_GetRef();
            Draw.Callout = Row.content;
            Draw.bSelected = &Row == Selected;
            Draw.bLeftAligned = Row.slot->labelOnRight;
            Draw.bChanged = Row.changed;
            for (const auto& Part : Model::Parts(View.Deck))
                if (Matches(Part, Row.target)) { Draw.TargetX = Part.bounds.Centre().x; break; }
            Draw.Title = Words(Translate(Row.content->actionText, View.Language), Board.ActionFont);
            Draw.Note = Words(CalloutNote(View, *Row.content, Input, Draw.bSelected, Step), Board.NoteFont);
            Draw.Place = Model::PlaceLabel(*Row.slot, Board.MapScale, LabelWidth(Draw.Title, false),
                LabelWidth(Draw.Note, true), Board.bShowNotes);
            Include(Draw.Place.bar);
            const auto Rect = Draw.Place.bar;
            LabelWalls.Add({Rect.x / Board.MapScale, Rect.y / Board.MapScale, Rect.width / Board.MapScale, Rect.height / Board.MapScale});
            if (Draw.bSelected) Board.Selected = SelectedCopy(View, Input, Draw, Step);
        }
        const auto Leaders = Model::RouteLeaders(View.Deck, Rows, {LabelWalls.GetData(), size_t(LabelWalls.Num())});
        for (int32 Index = 0; Index < Board.Callouts.Num(); ++Index)
            for (const auto& Leader : Leaders[Index]) Board.Callouts[Index].Leaders.Add(Leader);

        Board.Bounds = {float(Bounds.Min.X), float(Bounds.Min.Y), float(Bounds.GetSize().X), float(Bounds.GetSize().Y)};
        Invalidate(EInvalidateWidgetReason::Layout);
    }

    void SFrontRoomsControlsBoard::SetMotion(const FMotion& InMotion)
    {
        Motion = InMotion;
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    const FSelectedCopy& SFrontRoomsControlsBoard::GetSelectedCopy() const { return State->Selected; }

    TOptional<Model::Row> SFrontRoomsControlsBoard::GetSelectedRow() const
    {
        const auto* Selected = State->Callouts.FindByPredicate([](const FCalloutDraw& Row) { return Row.bSelected; });
        return Selected ? TOptional<Model::Row>(Selected->Callout->row) : TOptional<Model::Row>();
    }

    TOptional<Model::Row> SFrontRoomsControlsBoard::StepSelection(int32 Direction) const
    {
        TArray<const FCalloutDraw*, TInlineAllocator<11>> Rows;
        for (const auto& Row : State->Callouts) Rows.Add(&Row);
        Rows.StableSort([](const FCalloutDraw& A, const FCalloutDraw& B) { return A.TargetX < B.TargetX; });
        const int32 Selected = Rows.IndexOfByPredicate([](const FCalloutDraw* Row) { return Row->bSelected; });
        const int32 Next = Selected + FMath::Sign(Direction);
        return Selected != INDEX_NONE && Direction && Rows.IsValidIndex(Next)
            ? TOptional<Model::Row>(Rows[Next]->Callout->row) : TOptional<Model::Row>();
    }

    TOptional<Model::Row> SFrontRoomsControlsBoard::HitTestBoard(FVector2D LocalPosition) const
    {
        const FVector2D BoardPoint = LocalPosition + TopLeft(State->Bounds);
        for (const auto& Callout : State->Callouts)
            if (Contains(Callout.Place.bar, BoardPoint)) return Callout.Callout->row;
        for (const auto& Part : State->Parts)
            if (Part.Hit.IsSet() && Contains(Part.Bounds, BoardPoint)) return Part.Hit;
        return {};
    }

    FVector2D SFrontRoomsControlsBoard::ComputeDesiredSize(float) const { return Size(State->Bounds); }

    int32 SFrontRoomsControlsBoard::OnPaint(const FPaintArgs&, const FGeometry& Geometry,
        const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
    {
        const FState& Board = *State;
        const auto Reveal = Model::BoardReveal(Motion.OpenSeconds, Motion.bReducedMotion);
        const float Opacity = FMath::Clamp(Motion.Opacity, 0.f, 1.f);
        const FLinearColor StyleColor = Style.GetColorAndOpacityTint();
        const ESlateDrawEffect Effect = ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
        if (Reveal.keylines <= 0.f || Opacity <= 0.f) return Layer;

        const FVector2D Origin = -TopLeft(Board.Bounds);
        const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        const auto Box = [&](Model::Rect Rect, const FSlateBrush* Brush, FLinearColor Tint, int32 Z)
        {
            if (!Brush || Tint.A <= 0.f || Rect.width <= 0.f || Rect.height <= 0.f) return;
            FSlateDrawElement::MakeBox(Elements, Z, Geometry.ToPaintGeometry(Size(Rect),
                FSlateLayoutTransform(Origin + TopLeft(Rect))), Brush, Effect, Tint * StyleColor * FLinearColor(1.f, 1.f, 1.f, Opacity));
        };
        const auto Label = [&](const FWords& Word, const FSlateFontInfo& Font, Model::Rect Rect,
            FVector2D Alignment, FLinearColor Tint, int32 Z)
        {
            if (Word.Text.IsEmpty() || Tint.A <= 0.f) return;
            const FVector2D DrawAt = TopLeft(Rect) + (Size(Rect) - Word.Size) * Alignment;
            FSlateDrawElement::MakeText(Elements, Z, Geometry.ToPaintGeometry(Word.Size,
                FSlateLayoutTransform(Origin + DrawAt)), Word.Text, Font, Effect,
                Tint * StyleColor * FLinearColor(1.f, 1.f, 1.f, Opacity));
        };
        const auto Keyline = [&](Model::Rect Rect, FLinearColor Color, int32 Z)
        {
            Box({Rect.x, Rect.y, Rect.width, 1.f}, White, Color, Z);
            Box({Rect.x, Rect.Bottom() - 1.f, Rect.width, 1.f}, White, Color, Z);
            Box({Rect.x, Rect.y + 1.f, 1.f, Rect.height - 2.f}, White, Color, Z);
            Box({Rect.Right() - 1.f, Rect.y + 1.f, 1.f, Rect.height - 2.f}, White, Color, Z);
        };

        for (const auto& Part : Board.Parts)
        {
            const bool bMouse = Part.Part->control.starts_with("<Mouse>/") || Part.Part->ink == Model::Ink::Media;
            const int32 Z = Layer + (Part.Part->ink == Model::Ink::Media ? 2 : Part.Part->control == "<Mouse>/scroll/y" ? 3 : 1);
            if (Part.Part->ink == Model::Ink::Media)
            {
                Box(Part.Bounds, Part.Fill, Ink.CopyWithNewOpacity(Reveal.keylines), Z);
                continue;
            }
            const bool bInUse = Part.bUsed || Part.bChosen;
            const FLinearColor Fill = Part.bChosen ? Accent : Paper;
            if (bMouse)
            {
                const bool bLook = Part.Part->outline;
                const float InUseFill = bInUse ? FMath::Lerp(.25f, 1.f, Reveal.fills) : .25f;
                const float Idle = bLook ? .5f : InUseFill * (Part.bDrain ? .25f : 1.f);
                const FLinearColor Color = Part.bChosen || Part.bDrain ? Accent : Paper;
                Box(Part.Bounds, bLook ? Part.Edge : Part.Fill,
                    Color.CopyWithNewOpacity((Part.bChosen ? 1.f : Idle) * Reveal.keylines), Z);
                continue;
            }
            if (Part.Part->outline)
            {
                Box(Part.Bounds, Part.Edge, Paper.CopyWithNewOpacity(.25f * Reveal.keylines), Layer);
                continue;
            }
            const float FillAlpha = bInUse && !Part.bDrain ? Reveal.fills : 0.f;
            const FLinearColor Edge = Part.bDrain || Part.bAsked ? Accent :
                Paper.CopyWithNewOpacity((bInUse ? 1.f - Reveal.fills : 1.f) * .25f * Reveal.keylines);
            if (Part.Part->shape == Model::Shape::Keycap)
            {
                Box(Part.Bounds, White, Fill.CopyWithNewOpacity(FillAlpha), Z);
                Keyline(Part.Bounds, Edge, Z + 1);
            }
            else
            {
                Box(Part.Bounds, Part.Fill, Fill.CopyWithNewOpacity(FillAlpha), Z);
                Box(Part.Bounds, Part.Edge, Edge, Z + 1);
            }
            FLinearColor Foreground = FMath::Lerp(Paper.CopyWithNewOpacity(Part.bDrain ? .6f : .35f), Ink,
                FMath::Clamp((FillAlpha - .3f) / .4f, 0.f, 1.f));
            Foreground.A *= Reveal.keylines;
            if (Part.Glyph) Box(Part.GlyphBounds, Part.Glyph, Foreground, Z + 2);
            else Label(Part.Legend, Board.LegendFont, Part.Bounds, FVector2D(.5, .5), Foreground, Z + 2);
        }

        for (const auto& Callout : Board.Callouts)
        {
            const bool bFixed = Callout.Callout->actionCount == 0;
            const FLinearColor Color = Callout.bSelected ? Ink : Paper;
            for (const auto& Leader : Callout.Leaders)
                Box(LeaderRect(Leader, Board.MapScale), White,
                    Callout.bSelected ? Accent.CopyWithNewOpacity(.9f * Reveal.leaders) : Paper.CopyWithNewOpacity(.6f * Reveal.leaders), Layer + 4);
            if (Callout.bSelected) Box(Callout.Place.bar, White, Accent.CopyWithNewOpacity(Reveal.callouts), Layer + 5);
            const FVector2D Align(Callout.bLeftAligned ? 0. : 1., 0.);
            Label(Callout.Title, Board.ActionFont, Callout.Place.action, Align,
                Color.CopyWithNewOpacity(Reveal.callouts * (bFixed && !Callout.bSelected ? .62f : 1.f)), Layer + 6);
            if (Board.bShowNotes)
            {
                float Alpha = Callout.bSelected ? 1.f : .8f;
                if (Callout.bSelected && Board.bCapture && !Motion.bReducedMotion)
                    Alpha = .55f + .45f * (.5f + .5f * FMath::Cos(Motion.ListeningSeconds * UE_TWO_PI));
                Label(Callout.Note, Board.NoteFont, Callout.Place.note, Align,
                    Color.CopyWithNewOpacity(Alpha * Reveal.callouts), Layer + 6);
            }
            if (bFixed)
            {
                for (auto Stroke : Model::PadlockStrokes)
                {
                    Stroke.x += Callout.Place.marker.x;
                    Stroke.y += Callout.Place.marker.y;
                    Box(Stroke, White, Color.CopyWithNewOpacity(.75f * Reveal.callouts), Layer + 6);
                }
            }
            else if (Callout.bChanged) Box(Callout.Place.marker, White, Color.CopyWithNewOpacity(.8f * Reveal.callouts), Layer + 6);
        }
        return Layer + 6;
    }
}
