#include "FrontRoomsPhoneCjkFace.h"

#include "Containers/StringConv.h"
#include "Dom/JsonObject.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsPhoneCjk
{
    using namespace frontrooms::migration::phoneCjk;

    bool Supports(FStringView Language)
    {
        return Language.Equals(TEXT("zh-Hans"), ESearchCase::CaseSensitive) ||
            Language.Equals(TEXT("zh-Hant"), ESearchCase::CaseSensitive) ||
            Language.Equals(TEXT("ja"), ESearchCase::CaseSensitive) || Language.Equals(TEXT("ko"), ESearchCase::CaseSensitive);
    }

    std::u16string ToUtf16(FStringView Text)
    {
        if (Text.IsEmpty()) return {};
        const auto Encoded = StringCast<UTF16CHAR>(Text.GetData(), Text.Len());
        return std::u16string(Encoded.Get(), Encoded.Get() + Encoded.Length());
    }

    const Face& Read(FStringView Language)
    {
        static const Face Unavailable;
        if (!Supports(Language)) return Unavailable;

        static FString CurrentLanguage;
        static Face Current;
        if (Language.Equals(CurrentLanguage, ESearchCase::CaseSensitive)) return Current;

        CurrentLanguage = FString(Language);
        Current = {};
        const FString Base = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Phone/Faces") / CurrentLanguage;
        FString Text, Half, Wide;
        TSharedPtr<FJsonObject> Json;
        int32 SlotX = 0, SlotY = 0, SlotsPerRow = 0;
        FImage Image;
        if (FFileHelper::LoadFileToString(Text, *(Base + TEXT(".json"))) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json &&
            Json->TryGetStringField(TEXT("half"), Half) && Json->TryGetStringField(TEXT("wide"), Wide) &&
            Json->TryGetNumberField(TEXT("slotW"), SlotX) && Json->TryGetNumberField(TEXT("slotH"), SlotY) &&
            Json->TryGetNumberField(TEXT("perRow"), SlotsPerRow) && SlotX == SlotWidth && SlotY == SlotHeight &&
            FImageUtils::LoadImage(*(Base + TEXT(".png")), Image) && Image.NumSlices == 1)
        {
            FImage Gray;
            if (Image.Format != ERawImageFormat::G8) Image.CopyTo(Gray, ERawImageFormat::G8, EGammaSpace::Linear);
            const auto Pixels = (Image.Format == ERawImageFormat::G8 ? Image : Gray).AsG8();
            Current = Face::Decode(ToUtf16(Half), ToUtf16(Wide), SlotsPerRow, Image.SizeX, Image.SizeY,
                {Pixels.GetData(), std::size_t(Pixels.Num())});
        }
        if (!Current.Ready())
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms phone face '%s' could not be loaded; text keeps its widths without glyph ink."), *CurrentLanguage);
        return Current;
    }
}
