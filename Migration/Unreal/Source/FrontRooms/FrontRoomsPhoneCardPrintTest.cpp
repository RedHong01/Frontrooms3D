#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhoneCardPrint.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneCardPrintTest, "FrontRooms.Phone.ChargerCardPrint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPhoneCardPrintTest::RunTest(const FString&)
{
    constexpr const TCHAR* Meshes[] = {
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_PhoneChargeSet/Kit_PhoneChargeSet_card_LOD0.Kit_PhoneChargeSet_card_LOD0"),
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_PhoneChargeCard/Kit_PhoneChargeCard_Kit_PhoneChargeCard_LOD0.Kit_PhoneChargeCard_Kit_PhoneChargeCard_LOD0"),
    };
    const FName StockName(TEXT("M_Print_PhoneCard"));
    constexpr TCHAR LocalizedPath[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/PhoneCard/M_Print_PhoneCard_zh_Hans.M_Print_PhoneCard_zh_Hans");

    for (const auto* MeshPath : Meshes)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
        if (!TestNotNull(TEXT("The source card mesh exists"), Mesh)) return false;
        TStrongObjectPtr<UStaticMeshComponent> Card(NewObject<UStaticMeshComponent>());
        Card->SetStaticMesh(Mesh);
        const auto Original = Card->GetMaterials();
        const int32 Front = Original.IndexOfByPredicate([StockName](const UMaterialInterface* Material)
        {
            return Material && Material->GetFName() == StockName;
        });
        if (!TestTrue(TEXT("Front and authored back are present"), Front != INDEX_NONE && Original.Num() >= 2))
            return false;
        if (!TestTrue(TEXT("The front supports a localized material"), FrontRoomsPhoneCardPrint::Apply(*Card, TEXTVIEW("zh-Hans"))))
            return false;
        const auto Localized = Card->GetMaterials();
        if (!TestTrue(TEXT("Simplified Chinese uses the verified front package"),
                Localized.IsValidIndex(Front) && Localized[Front] && Localized[Front]->GetPathName() == LocalizedPath))
            return false;
        for (int32 Slot = 0; Slot < Original.Num(); ++Slot)
            if (Slot != Front && !TestTrue(TEXT("Every other card slot retains its original material"), Localized[Slot] == Original[Slot]))
                return false;
        FrontRoomsPhoneCardPrint::Apply(*Card, TEXTVIEW("en"));
        if (!TestTrue(TEXT("Returning to English restores the exact stock card"), Card->GetMaterials() == Original))
            return false;
        FrontRoomsPhoneCardPrint::Apply(*Card, TEXTVIEW("zh-Hans"));
        FrontRoomsPhoneCardPrint::Apply(*Card, TEXTVIEW("unknown"));
        if (!TestTrue(TEXT("An unsupported locale restores the stock card"), Card->GetMaterials() == Original))
            return false;
    }
    return true;
}

#endif
