#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsSafetyPlacardArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSafetyPlacardMaterialTest, "FrontRooms.Prints.RescueAndAlarmPlacards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSafetyPlacardMaterialTest::RunTest(const FString&)
{
    using namespace FrontRoomsSafetyPlacardArt;
    const FStringView Locales[] = {
        TEXTVIEW("en"), TEXTVIEW("de"), TEXTVIEW("es"), TEXTVIEW("fr"), TEXTVIEW("ja"),
        TEXTVIEW("ko"), TEXTVIEW("pt-BR"), TEXTVIEW("ru"), TEXTVIEW("zh-Hans"), TEXTVIEW("zh-Hant")
    };
    const auto CheckSamples = [&](UMaterialInterface* Material, FStringView Language, int32 ChannelCount,
        FIntPoint SourceSize, FSoftObjectPath (*TexturePath)(FStringView, int32))
    {
        TArray<UTexture*> Textures;
        if (Material) Material->GetUsedTextures(Textures);
        TestEqual(TEXT("The selected authored material uses the exact source channel count"), Textures.Num(), ChannelCount);
        for (int32 Channel = 0; Channel < ChannelCount; ++Channel)
        {
            const FSoftObjectPath Expected = TexturePath(Language, Channel);
            TestTrue(FString::Printf(TEXT("The localized material samples non-streamed original %s"), *Expected.ToString()),
                Textures.ContainsByPredicate([&](UTexture* Used) {
                    const auto* Texture = Cast<UTexture2D>(Used);
                    if (!Texture || !Texture->SRGB || !Texture->NeverStream || FSoftObjectPath(Texture) != Expected)
                        return false;
#if WITH_EDITOR
                    return Texture->Source.GetSizeX() == SourceSize.X && Texture->Source.GetSizeY() == SourceSize.Y;
#else
                    return Texture->GetSizeX() == SourceSize.X && Texture->GetSizeY() == SourceSize.Y;
#endif
                }));
        }
    };

    for (const FStringView Language : Locales)
    {
        auto* Rescue = StairRescue::Load(Language);
        const auto RescuePath = StairRescue::MaterialPath(Language);
        TestEqual(TEXT("The native rescue-face binding resolves the selected locale"), GetPathNameSafe(Rescue), RescuePath.ToString());
        CheckSamples(Rescue, Language, 2, {1880, 660}, StairRescue::TexturePath);
        const auto AlarmPath = AlarmDoor::MaterialPath(Language);
        auto* Alarm = Cast<UMaterialInterface>(AlarmPath.TryLoad());
        TestEqual(TEXT("The native door-placard material resolves the selected locale"), GetPathNameSafe(Alarm), AlarmPath.ToString());
        CheckSamples(Alarm, Language, 1, {2048, 408}, AlarmDoor::TexturePath);
    }
    TestEqual(TEXT("The rescue face uses original English when no source locale exists"),
        GetPathNameSafe(StairRescue::Load(TEXTVIEW("unsupported"))), FString(StairRescue::EnglishMaterialPath));

    for (int32 Lod = 0; Lod < 3; ++Lod)
    {
        const FString Name = FString::Printf(TEXT("Kit_AlarmExit_Placard_Kit_AlarmExit_Placard_LOD%d"), Lod);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Kit_AlarmExit_Placard/%s.%s"), *Name, *Name);
        auto* Stock = LoadObject<UStaticMesh>(nullptr, *Path);
        if (!TestNotNull(TEXT("The original native alarm door placard LOD exists"), Stock)) continue;
        auto* Component = NewObject<UStaticMeshComponent>();
        Component->SetStaticMesh(Stock);
        const int32 Plate = Component->GetMaterialIndex(AlarmDoor::SlotName);
        if (!TestTrue(TEXT("The original LOD always has the print slot and keeps its authored red trim only in LOD0 and LOD1"),
            Plate != INDEX_NONE && (Component->GetMaterialIndex(TEXT("Alarm_BandRed")) != INDEX_NONE) == (Lod < 2))) continue;
        const TArray<UMaterialInterface*> Original = Component->GetMaterials();
        AlarmDoor::Apply(*Component, TEXTVIEW("zh-Hans"));
        TestEqual(TEXT("Only the anchored lettering slot resolves the Simplified Chinese source"),
            GetPathNameSafe(Component->GetMaterial(Plate)), AlarmDoor::MaterialPath(TEXTVIEW("zh-Hans")).ToString());
        for (int32 Slot = 0; Slot < Original.Num(); ++Slot)
            if (Slot != Plate) TestTrue(TEXT("The other actual mounted kit slot keeps its original material"),
                Component->GetMaterial(Slot) == Original[Slot]);
        AlarmDoor::Apply(*Component, TEXTVIEW("en"));
        TestTrue(TEXT("Returning to English recovers the same original stock slot material"),
            Component->GetMaterial(Plate) == Original[Plate]);
    }
    return true;
}

#endif
