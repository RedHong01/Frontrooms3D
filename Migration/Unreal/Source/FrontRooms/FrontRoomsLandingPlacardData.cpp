#include "FrontRoomsLandingPlacardData.h"
#include "FrontRoomsLandingPlacardAtlas.h"

#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsLandingPlacard
{
    namespace
    {
        constexpr int32 PrintWidth = 4096;
        constexpr int32 PrintHeight = 2048;

        TSharedPtr<FJsonObject> LoadManifest()
        {
            FString Json;
            const FString File = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/LandingPlacards/manifest.json");
            if (!FFileHelper::LoadFileToString(Json, *File)) return nullptr;
            TSharedPtr<FJsonObject> Root;
            return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) &&
                Root && Root->GetStringField(TEXT("schema")) == TEXT("frontrooms.unity.landing-placards/1")
                ? Root : nullptr;
        }

        TOptional<FIntRect> ReadRect(const FJsonObject& Object)
        {
            const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
            if (!Object.TryGetArrayField(TEXT("rect"), Values) || Values->Num() != 4) return {};
            TArray<int32, TInlineAllocator<4>> Pixels;
            for (const auto& Value : *Values)
            {
                double Pixel;
                if (!Value->TryGetNumber(Pixel) || Pixel < 0 || Pixel > PrintWidth ||
                    FMath::FloorToDouble(Pixel) != Pixel || static_cast<int32>(Pixel) % 128) return {};
                Pixels.Add(static_cast<int32>(Pixel));
            }
            const int32 X = Pixels[0], Y = Pixels[1], W = Pixels[2], H = Pixels[3];
            if (W <= 0 || H <= 0 || X + W > PrintWidth || Y + H > PrintHeight) return {};
            return FIntRect(X, Y, X + W, Y + H);
        }

        bool AddPieces(const FJsonObject& Sheet, const FJsonObject* Locale, FPrint& Print)
        {
            const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
            if (!Sheet.TryGetArrayField(TEXT("pieces"), Items)) return false;
            TMap<FString, FIntRect> Moved;
            const TArray<TSharedPtr<FJsonValue>>* Patches = nullptr;
            if (Locale && Locale->TryGetArrayField(TEXT("patches"), Patches))
                for (const auto& Item : *Patches)
                {
                    const auto Object = Item->AsObject();
                    if (!Object) return false;
                    const auto Region = ReadRect(*Object);
                    if (!Region) return false;
                    Moved.Add(Object->GetStringField(TEXT("name")), *Region);
                }
            for (const auto& Item : *Items)
            {
                const auto Object = Item->AsObject();
                if (!Object) return false;
                const auto Rect = ReadRect(*Object);
                if (!Rect) return false;
                const FString Asset = Object->GetStringField(TEXT("texture"));
                const auto* Override = Moved.Find(FPaths::GetCleanFilename(Asset));
                Print.Pieces.Add({Asset, Override ? *Override : *Rect});
            }
            if (Locale && Locale->TryGetArrayField(TEXT("extra"), Patches))
                for (const auto& Item : *Patches)
                {
                    const auto Object = Item->AsObject();
                    if (!Object || Object->GetStringField(TEXT("level")) != Print.Level) continue;
                    const auto Rect = ReadRect(*Object);
                    if (!Rect) return false;
                    Print.Pieces.Add({TEXT("Surfaces/Textures/") + Object->GetStringField(TEXT("name")), *Rect});
                }
            return true;
        }
    }

    TOptional<FPrint> ReadPrint(int32 Floor, bool bLocked, FStringView Language)
    {
        if (Floor < 2) return {};
        static const TSharedPtr<FJsonObject> Root = LoadManifest();
        if (!Root) return {};

        const FString Level = Floor >= 11 ? TEXT("B10+") : FString::Printf(TEXT("B%d"), Floor - 1);
        const TArray<TSharedPtr<FJsonValue>>* Sheets = nullptr;
        if (!Root->TryGetArrayField(TEXT("sheets"), Sheets)) return {};
        for (const auto& Value : *Sheets)
        {
            const auto Sheet = Value->AsObject();
            if (!Sheet || Sheet->GetStringField(TEXT("level")) != Level ||
                Sheet->GetBoolField(TEXT("locked")) != bLocked) continue;

            FPrint Print;
            Print.Level = Level;
            Print.Base = Sheet->GetStringField(TEXT("print"));
            Print.Glow = Sheet->GetStringField(TEXT("glow"));
            const TSharedPtr<FJsonObject>* Overrides = nullptr;
            const TSharedPtr<FJsonObject>* Locale = nullptr;
            if (Root->TryGetObjectField(TEXT("overrides"), Overrides))
                (*Overrides)->TryGetObjectField(FString(Language), Locale);
            if (Print.Base.IsEmpty() || Print.Glow.IsEmpty() ||
                !Sheet->TryGetStringArrayField(TEXT("lines"), Print.Lines) ||
                !AddPieces(*Sheet, Locale ? Locale->Get() : nullptr, Print)) return {};
            return Print;
        }
        return {};
    }

    UTexture2D* LoadTexture(const FString& Entry, FStringView Language)
    {
        const FString Root = TEXT("/Game/FrontRooms/UnityImported/Textures/");
        const FString Filename = FPaths::GetCleanFilename(Entry).Replace(TEXT("~"), TEXT("_"));
        if (!Language.Equals(TEXTVIEW("en")))
        {
            const FString Directory = FPaths::GetPath(Entry);
            const FString Localized = Root / TEXT("WorldText") / FString(Language).Replace(TEXT("-"), TEXT("_")) / Directory / Filename;
            if (auto* Texture = LoadObject<UTexture2D>(nullptr, *(Localized + TEXT(".") + Filename),
                nullptr, LOAD_Quiet | LOAD_NoWarn)) return Texture;
        }
        return LoadObject<UTexture2D>(nullptr, *(Root + Filename + TEXT(".") + Filename), nullptr, LOAD_Quiet | LOAD_NoWarn);
    }

    UTexture* MountPrint(AActor& Owner, const FPrint& Print, FStringView Language)
    {
        auto* Original = LoadTexture(Print.Base, TEXTVIEW("en"));
        if (!Original || !FApp::CanEverRender()) return Original;
        auto* Base = FrontRoomsLandingPlacardAtlas::Compose(Owner, *Original, Language, Print.Base);
        if (Print.Pieces.IsEmpty()) return Base;
        TArray<UTexture2D*, TInlineAllocator<5>> Images;
        for (const auto& Piece : Print.Pieces)
        {
            auto* Image = LoadTexture(Piece.Texture, Language);
            if (!Image || Image->GetSizeX() != Piece.Rect.Width() || Image->GetSizeY() != Piece.Rect.Height()) return Base;
            Images.Add(Image);
        }
        auto* Target = UKismetRenderingLibrary::CreateRenderTarget2D(&Owner, PrintWidth, PrintHeight,
            RTF_RGBA8_SRGB, FLinearColor::Black, true);
        if (!Target) return Base;
        UCanvas* Canvas = nullptr;
        FVector2D Size;
        FDrawToRenderTargetContext Context;
        UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(&Owner, Target, Canvas, Size, Context);
        if (!Canvas) return Base;

        const auto Draw = [Canvas](UTexture* Image, FVector2D At, FVector2D Extent)
        {
            Canvas->K2_DrawTexture(Image, At, Extent, FVector2D::ZeroVector, FVector2D::UnitVector,
                FLinearColor::White, BLEND_Opaque, 0.f, FVector2D::ZeroVector);
        };
        Draw(Base, FVector2D::ZeroVector, Size);
        for (int32 Index = 0; Index < Print.Pieces.Num(); ++Index)
        {
            const auto& Rect = Print.Pieces[Index].Rect;
            Draw(Images[Index], FVector2D(Rect.Min), FVector2D(Rect.Size()));
        }
        UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(&Owner, Context);
        return Target;
    }

    FTransform Placement(const FVector& DoorThreshold, const FTransform& Map, bool bWalkableStair)
    {
        const double Sign = bWalkableStair ? -1.0 : 1.0;
        const FVector Relative = Map.InverseTransformPosition(DoorThreshold) + FVector(8.05 * Sign, -173.34 * Sign, 156.);
        const FQuat Facing = bWalkableStair ? FRotator(0., 180., 0.).Quaternion() : FQuat::Identity;
        return FTransform(Facing, Relative) * Map;
    }
}
