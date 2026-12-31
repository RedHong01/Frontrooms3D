#include "FrontRoomsStairExitPlateData.h"

#include "Algo/AllOf.h"
#include "Containers/StringConv.h"
#include "Dom/JsonObject.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsStairExitPlateData
{
    namespace Ink = frontrooms::migration::stair_exit_plate;
    namespace
    {
        // One text of a plate: its files, and the field of its template that holds a floor.
        struct FTextFile
        {
            const TCHAR* Name;
            const char16_t* Field;
            int32 Phases, TallestAtlas;
        };
        struct FSheet
        {
            const TCHAR* Art;
            int32 Width, Height;
            TArray<FTextFile, TInlineAllocator<2>> Texts;
        };

        FSheet SheetOf(EPlate Plate)
        {
            if (Plate == EPlate::LetterA) return {TEXT("stair_letter_A"), 612, 612, {}};
            if (Plate == EPlate::ExitDoor)
                return {TEXT("rt_exit_door"), 1120, 508, {{TEXT("exit_door_to"), u"{to}", 4, 256}}};
            return {TEXT("rt_id"), 1220, 1424,
                {{TEXT("id_floor"), u"{floor}", 1, 4096}, {TEXT("id_terminus"), u"{to}", 4, 1024}}};
        }

        constexpr const TCHAR* Languages[]{TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"),
            TEXT("ko"), TEXT("pt-BR"), TEXT("ru"), TEXT("zh-Hans"), TEXT("zh-Hant")};

        FString RecognizedLanguage(const FString& Requested)
        {
            for (const TCHAR* Name : Languages)
                if (Requested.Equals(Name, ESearchCase::CaseSensitive)) return Name;
            return TEXT("en");
        }

        FString SourceFile(const FString& Root, const FString& Language, const TCHAR* Name)
        {
            const FString Local = FPaths::Combine(Root, Language, Name);
            return FPaths::FileExists(Local) ? Local : FPaths::Combine(Root, TEXT("en"), Name);
        }

        TSharedPtr<FJsonObject> ReadObject(const FString& Path)
        {
            TSharedPtr<FJsonObject> Parsed;
            FString Text;
            if (!FFileHelper::LoadFileToString(Text, *Path) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Parsed)) return {};
            return Parsed;
        }

        std::u16string Utf16(const FString& String)
        {
            const FTCHARToUTF16 Encoded(*String, String.Len());
            std::u16string Result;
            Result.reserve(Encoded.Length());
            for (int32 Index = 0; Index < Encoded.Length(); ++Index)
                Result.push_back(static_cast<char16_t>(Encoded.Get()[Index]));
            return Result;
        }

        bool Text(const FJsonObject& Object, const TCHAR* Field, std::u16string& Value)
        {
            FString String;
            if (!Object.TryGetStringField(Field, String)) return false;
            Value = Utf16(String);
            return true;
        }

        bool Number(const FJsonObject& Object, const TCHAR* Field, float& Value)
        {
            double Raw = 0;
            if (!Object.TryGetNumberField(Field, Raw) || !FMath::IsFinite(Raw) || FMath::Abs(Raw) > 10000.0) return false;
            Value = static_cast<float>(Raw);
            return true;
        }

        template<class T, class Read>
        bool ReadArray(const FJsonObject& Object, const TCHAR* Field, std::vector<T>& Target, Read Convert)
        {
            const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
            if (!Object.TryGetArrayField(Field, Values) || !Values || Values->Num() > 16384) return false;
            Target.reserve(Values->Num());
            for (const auto& Value : *Values)
            {
                T Item{};
                if (!Value || !Convert(*Value, Item)) return false;
                Target.push_back(MoveTemp(Item));
            }
            return true;
        }

        bool ReadFace(const FJsonValue& Value, Ink::Face& Result)
        {
            const TSharedPtr<FJsonObject>* Object = nullptr;
            if (!Value.TryGetObject(Object) || !Object || !*Object) return false;
            const auto& Raw = **Object;
            const auto Float = [](const FJsonValue& Field, float& Out)
            {
                double Content = 0.;
                if (!Field.TryGetNumber(Content) || !FMath::IsFinite(Content) || FMath::Abs(Content) > 10000.) return false;
                Out = static_cast<float>(Content);
                return true;
            };
            const auto Pair = [](const FJsonValue& Field, std::u16string& Out)
            {
                FString Content;
                if (!Field.TryGetString(Content)) return false;
                Out = Utf16(Content);
                return Out.size() == 2;
            };
            return Text(Raw, TEXT("face"), Result.name) && Text(Raw, TEXT("chars"), Result.chars) &&
                Number(Raw, TEXT("track_mm"), Result.trackingMm) &&
                ReadArray(Raw, TEXT("advance_mm"), Result.advanceMm, Float) &&
                ReadArray(Raw, TEXT("ink_mm"), Result.inkMm, Float) &&
                ReadArray(Raw, TEXT("kern_mm"), Result.kernMm, Float) &&
                ReadArray(Raw, TEXT("kern_pairs"), Result.kernPairs, Pair);
        }

        bool ReadSprite(const FJsonValue& Value, Ink::Sprite& Result)
        {
            const TSharedPtr<FJsonObject>* Object = nullptr;
            if (!Value.TryGetObject(Object) || !Object || !*Object) return false;
            const auto& Raw = **Object;
            std::u16string Glyph;
            if (!Text(Raw, TEXT("face"), Result.face) || !Text(Raw, TEXT("ch"), Glyph) || Glyph.size() != 1) return false;
            Result.character = Glyph.front();
            return Raw.TryGetNumberField(TEXT("phase"), Result.phase) && Raw.TryGetNumberField(TEXT("x"), Result.x) &&
                Raw.TryGetNumberField(TEXT("y"), Result.y) && Raw.TryGetNumberField(TEXT("w"), Result.width) &&
                Raw.TryGetNumberField(TEXT("h"), Result.height) && Raw.TryGetNumberField(TEXT("left"), Result.left) &&
                Raw.TryGetNumberField(TEXT("bottom"), Result.bottom);
        }

        bool ReadSlot(const FJsonObject& Raw, const TCHAR* Art, const FTextFile& File, Ink::Slot& Slot)
        {
            FString Plate, Key, Colour;
            if (!Raw.TryGetStringField(TEXT("plate"), Plate) || Plate != Art ||
                !Raw.TryGetStringField(TEXT("slot"), Key) || Key != File.Name ||
                !Raw.TryGetStringField(TEXT("colour"), Colour) || Colour.Len() != 7 || Colour[0] != TCHAR('#'))
                return false;
            for (int32 Index = 1; Index < Colour.Len(); ++Index)
                if (!FChar::IsHexDigit(Colour[Index])) return false;
            const auto InkColor = FColor::FromHex(Colour);
            Slot.ink = {InkColor.R, InkColor.G, InkColor.B, InkColor.A};
            return Text(Raw, TEXT("template"), Slot.textTemplate) && Slot.textTemplate.find(File.Field) != std::u16string::npos &&
                Number(Raw, TEXT("centre_x_mm"), Slot.centreXMm) &&
                Number(Raw, TEXT("baseline_mm_from_bottom"), Slot.baselineMm) &&
                Number(Raw, TEXT("measure_mm"), Slot.measureMm) &&
                Number(Raw, TEXT("px_per_mm_x"), Slot.pixelsPerMmX) &&
                Number(Raw, TEXT("px_per_mm_y"), Slot.pixelsPerMmY) &&
                Raw.TryGetNumberField(TEXT("phases"), Slot.phases) && Slot.phases == File.Phases &&
                Raw.TryGetNumberField(TEXT("atlas_w"), Slot.atlasWidth) && Slot.atlasWidth == 2048 &&
                Raw.TryGetNumberField(TEXT("atlas_h"), Slot.atlasHeight) && Slot.atlasHeight > 0 && Slot.atlasHeight <= File.TallestAtlas &&
                ReadArray(Raw, TEXT("faces"), Slot.faces, ReadFace) &&
                ReadArray(Raw, TEXT("sprites"), Slot.sprites, ReadSprite);
        }

        template<class T, class Pixels, class Convert>
        void CopyBottomUp(int32 InWidth, int32 InHeight, const Pixels& Source, TArray<T>& Result, Convert Read)
        {
            Result.SetNumUninitialized(InWidth * InHeight);
            for (int32 Y = 0; Y < InHeight; ++Y)
                for (int32 X = 0; X < InWidth; ++X)
                    Result[Y * InWidth + X] = Read(Source[(InHeight - Y - 1) * InWidth + X]);
        }

        bool ReadAlbedo(const FString& Path, int32 InWidth, int32 InHeight, TArray<Ink::Rgba>& Pixels)
        {
            FImage Image;
            if (!FImageUtils::LoadImage(*Path, Image) || Image.Format != ERawImageFormat::BGRA8 ||
                Image.SizeX != InWidth || Image.SizeY != InHeight || Image.NumSlices != 1) return false;
            CopyBottomUp(InWidth, InHeight, Image.AsBGRA8(), Pixels,
                [](const FColor& Pixel) -> Ink::Rgba { return {Pixel.R, Pixel.G, Pixel.B, Pixel.A}; });
            return true;
        }

        bool ReadGrey(const FString& Path, int32 InWidth, int32 InHeight, TArray<uint8>& Pixels)
        {
            FImage Image;
            if (!FImageUtils::LoadImage(*Path, Image) || Image.Format != ERawImageFormat::G8 ||
                Image.SizeX != InWidth || Image.SizeY != InHeight || Image.NumSlices != 1) return false;
            CopyBottomUp(InWidth, InHeight, Image.AsG8(), Pixels, [](uint8 Value) { return Value; });
            return true;
        }
    }

    FString DefaultRoot()
    {
        return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/RuntimeData/StairExitPlate"));
    }

    Ink::Art FSource::View() const
    {
        Ink::Art Art{SheetWidth, SheetHeight,
            {Albedo.GetData(), static_cast<std::size_t>(Albedo.Num())},
            {Height.GetData(), static_cast<std::size_t>(Height.Num())},
            {Engraving.GetData(), static_cast<std::size_t>(Engraving.Num())}, PixelsPerMm, {}};
        for (const FText& Text : Texts)
            Art.texts.push_back({&Text.Slot, {Text.Atlas.GetData(), static_cast<std::size_t>(Text.Atlas.Num())}});
        return Art;
    }

    TOptional<FSource> FSource::Load(const FString& Root, const FString& Requested, EPlate Plate, FString& Error)
    {
        const auto Manifest = ReadObject(FPaths::Combine(Root, TEXT("manifest.json")));
        FString Schema, Commit;
        if (!Manifest || !Manifest->TryGetStringField(TEXT("schema"), Schema) ||
            Schema != TEXT("frontrooms.unity.stair-exit-plate-source/1") ||
            !Manifest->TryGetStringField(TEXT("sourceCommit"), Commit) || Commit.Len() != 40 ||
            !Algo::AllOf(Commit, [](TCHAR Digit) { return FChar::IsHexDigit(Digit); }))
        {
            Error = TEXT("Missing or malformed authored EXIT plate input manifest.");
            return {};
        }

        const FSheet Sheet = SheetOf(Plate);
        const FString Language = RecognizedLanguage(Requested);
        const auto File = [&](const TCHAR* Name, const TCHAR* Kind) { return SourceFile(Root, Language, *(FString(Name) + Kind)); };
        FSource Out;
        Out.SheetWidth = Sheet.Width;
        Out.SheetHeight = Sheet.Height;
        Out.PixelsPerMm = Sheet.Width / (frontrooms::migration::stair_plates::Dimensions(Plate).width * 1000.f);
        bool bRead = ReadAlbedo(File(Sheet.Art, TEXT("_albedo.png")), Sheet.Width, Sheet.Height, Out.Albedo) &&
            ReadGrey(File(Sheet.Art, TEXT("_height.png")), Sheet.Width, Sheet.Height, Out.Height) &&
            ReadGrey(File(Sheet.Art, TEXT("_mask.png")), Sheet.Width, Sheet.Height, Out.Engraving);
        for (const FTextFile& Text : Sheet.Texts)
        {
            FText& Read = Out.Texts.AddDefaulted_GetRef();
            const auto Layout = ReadObject(File(Text.Name, TEXT("_glyphs.json")));
            bRead = bRead && Layout && ReadSlot(*Layout, Sheet.Art, Text, Read.Slot) &&
                ReadGrey(File(Text.Name, TEXT("_glyphs.png")), Read.Slot.atlasWidth, Read.Slot.atlasHeight, Read.Atlas);
        }
        if (!bRead)
        {
            Error = FString::Printf(TEXT("Invalid source layout or native PNG for stair plate %s, language %s."), Sheet.Art, *Language);
            return {};
        }
        Error.Reset();
        return Out;
    }
}
