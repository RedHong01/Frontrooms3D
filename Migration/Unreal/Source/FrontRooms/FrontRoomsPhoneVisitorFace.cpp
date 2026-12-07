#include "FrontRoomsPhoneVisitorFace.h"

#include "FrontRoomsPhoneCjkFace.h"
#include "Dom/JsonObject.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsPhoneVisitor
{
    namespace
    {
        using namespace frontrooms::migration::phoneVisitor;

        Face Load()
        {
            const FString Base = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Phone/VisitorFace");
            FString Text, Characters, Fallback;
            TSharedPtr<FJsonObject> Json;
            int32 Columns = 0, CellX = 0, CellY = 0;
            FImage Image;
            if (!FFileHelper::LoadFileToString(Text, *(Base + TEXT(".json"))) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json ||
                !Json->TryGetStringField(TEXT("chars"), Characters) ||
                !Json->TryGetNumberField(TEXT("columns"), Columns) ||
                !Json->TryGetNumberField(TEXT("advance"), CellX) || CellX != Advance ||
                !Json->TryGetNumberField(TEXT("line"), CellY) || CellY != CellHeight ||
                !FImageUtils::LoadImage(*(Base + TEXT(".png")), Image) || Image.NumSlices != 1)
                return {};

            if (!Json->TryGetStringField(TEXT("fallback"), Fallback)) Fallback = TEXT("?");
            FImage Gray;
            if (Image.Format != ERawImageFormat::G8) Image.CopyTo(Gray, ERawImageFormat::G8, EGammaSpace::Linear);
            const auto Pixels = (Image.Format == ERawImageFormat::G8 ? Image : Gray).AsG8();
            return Face::Decode(FrontRoomsPhoneCjk::ToUtf16(Characters), FrontRoomsPhoneCjk::ToUtf16(Fallback),
                Columns, Image.SizeX, Image.SizeY, {Pixels.GetData(), std::size_t(Pixels.Num())});
        }
    }

    const frontrooms::migration::phoneVisitor::HyphenTable& Hyphens()
    {
        static const auto Dictionary = []
        {
            FString Text;
            const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Phone/PhoneHyphens.txt");
            FFileHelper::LoadFileToString(Text, *Path);
            return frontrooms::migration::phoneVisitor::HyphenTable::Parse(FrontRoomsPhoneCjk::ToUtf16(Text));
        }();
        return Dictionary;
    }

    const frontrooms::migration::phoneVisitor::Face& Read()
    {
        static const Face Visitor = []
        {
            Face FaceData = Load();
            if (!FaceData.Ready())
                UE_LOG(LogTemp, Warning, TEXT("FrontRooms VISITOR face could not be loaded; text keeps its widths without glyph ink."));
            return FaceData;
        }();
        return Visitor;
    }
}
