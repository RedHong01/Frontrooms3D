#include "FrontRoomsDeskFob.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "../../../UnrealCore/FrontRoomsFloorStation.hpp"

namespace
{
    constexpr TCHAR SettingsSection[] = TEXT("FrontRooms");
    constexpr TCHAR LanguageKey[] = TEXT("Language");
    constexpr TCHAR EnglishPrint[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/KeyTagNo/en/M_Prop_KeyTagNo.M_Prop_KeyTagNo");
    constexpr TCHAR ChinesePrint[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/KeyTagNo/zh_Hans/M_Prop_KeyTagNo.M_Prop_KeyTagNo");

    class FVerifyMountedKeyTags : public IAutomationLatentCommand
    {
    public:
        explicit FVerifyMountedKeyTags(FAutomationTestBase& InTest) : Test(InTest) {}

        ~FVerifyMountedKeyTags()
        {
            if (Owner)
            {
                DestroyFrontRoomsExitEnvironment(*Owner, Exit);
                DestroyFrontRoomsStationEnvironment(*Owner, Lower);
                DestroyFrontRoomsStationEnvironment(*Owner, Reception);
            }
            if (World)
            {
                World->DestroyWorld(false);
                GEngine->DestroyWorldContext(World);
            }
            if (!SettingsFile.IsEmpty())
            {
                if (bHadLanguage) GConfig->SetString(SettingsSection, LanguageKey, *PreviousLanguage, SettingsFile);
                else GConfig->RemoveKey(SettingsSection, LanguageKey, SettingsFile);
            }
        }

        bool Update() override
        {
            if (!World) return !Begin();

            static constexpr const TCHAR* Cases[] = {
                TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"), TEXT("ko"),
                TEXT("pt-BR"), TEXT("ru"), TEXT("zh-Hans"), TEXT("zh-Hant")
            };
            if (!bLanguagePending)
            {
                GConfig->SetString(SettingsSection, LanguageKey, Cases[Step], SettingsFile);
                Deadline = FPlatformTime::Seconds() + 3.;
                bLanguagePending = true;
                return false;
            }

            const TCHAR* Expected = FCString::Strcmp(Cases[Step], TEXT("zh-Hans")) == 0 ? ChinesePrint : EnglishPrint;
            const bool bPrinted = FindParentPath(HookTag).Equals(Expected) && FindParentPath(LowerTag).Equals(Expected);
            if (!bPrinted && FPlatformTime::Seconds() < Deadline) return false;

            Test.TestTrue(FString::Printf(TEXT("Both live mounts apply the authored material for %s"), Cases[Step]), bPrinted);
            Test.TestTrue(TEXT("The hook keeps its original atlas crop and pose"), PreservesTag(HookTag, HookPose));
            Test.TestTrue(TEXT("The lower station keeps its original atlas crop and pose"), PreservesTag(LowerTag, LowerPose));
            bLanguagePending = false;
            return ++Step == UE_ARRAY_COUNT(Cases);
        }

    private:
        static UStaticMeshComponent* FindTag(USceneComponent* Parent)
        {
            if (!Parent) return nullptr;
            for (USceneComponent* Child : Parent->GetAttachChildren())
                if (auto* Mesh = Cast<UStaticMeshComponent>(Child); Mesh && Mesh->GetStaticMesh() &&
                    Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_KeyTag_Long_White_")))
                    return Mesh;
            return nullptr;
        }

        static FString FindParentPath(UStaticMeshComponent* Tag)
        {
            const auto* Print = Cast<UMaterialInstanceDynamic>(Tag->GetMaterial(Tag->GetMaterialIndex(TEXT("Prop_KeyTagNo"))));
            return Print ? GetPathNameSafe(Print->Parent.Get()) : FString();
        }

        static bool PreservesTag(UStaticMeshComponent* Tag, const FTransform& Original)
        {
            auto* Print = Tag->GetMaterial(Tag->GetMaterialIndex(TEXT("Prop_KeyTagNo")));
            FLinearColor Actual;
            return Print && Print->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsDeskFob::TagTransform), Actual) &&
                Actual.Equals(FLinearColor(1.f, 1.f, .9f, -.85f), .0001f) &&
                Tag->GetRelativeTransform().Equals(Original, .0001) &&
                Original.GetScale3D().Equals(FVector(1.5), .001);
        }

        bool Begin()
        {
            if (!Test.TestNotNull(TEXT("Engine"), GEngine) || !Test.TestNotNull(TEXT("Game settings"), GConfig)) return false;
            SettingsFile = GGameUserSettingsIni;
            bHadLanguage = GConfig->GetString(SettingsSection, LanguageKey, PreviousLanguage, SettingsFile);
            GConfig->SetString(SettingsSection, LanguageKey, TEXT("zh-Hans"), SettingsFile);
            if (!Test.TestEqual(TEXT("The real settings reader takes the configured locale; run without a locale command-line override"),
                FrontRoomsPhoneText::Language(), FString(TEXT("zh-Hans")))) return false;
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("World for both native key mounts"), World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Owner = World->SpawnActor<AActor>();
            if (!Test.TestNotNull(TEXT("Station art owner"), Owner)) return false;
            auto* Root = NewObject<USceneComponent>(Owner);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();

            FFrontRoomsStationEnvironmentData ReceptionData, LowerData;
            FString Error;
            if (!FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), ReceptionData, Error) ||
                !FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::LowerPath(), LowerData, Error, true))
            {
                Test.AddError(Error);
                return false;
            }
            using namespace frontrooms::migration;
            FloorStationPlan LowerPlan;
            const auto Template = std::find_if(LowerData.Catalog.Modules.begin(), LowerData.Catalog.Modules.end(),
                [](const RoomModuleData& Module)
                {
                    return std::any_of(Module.markers.begin(), Module.markers.end(),
                        [](const ModuleMarker& Marker) { return Marker.kind == ModuleMarkerKind::KeySpot; });
                });
            if (Template == LowerData.Catalog.Modules.end())
            {
                Test.AddError(TEXT("The authored lower station has no key spot."));
                return false;
            }
            LowerPlan.module = *Template;
            LowerPlan.layout.station = {4, 3, Template->width, Template->depth};

            if (!Test.TestTrue(TEXT("The native opening station provides the stair key hook pose"),
                BuildFrontRoomsStationEnvironment(*Owner, *Root, ReceptionData, {}, Reception)) ||
                !Test.TestTrue(TEXT("The native exit builder mounts the hook fob"),
                BuildFrontRoomsExitEnvironment(*Owner, *Root, Reception.FloorKeyPose, FTransform::Identity, false, Exit)) ||
                !Test.TestTrue(TEXT("The native lower-station builder mounts the long fob at its authored key spot"),
                BuildFrontRoomsLowerStationEnvironment(*Owner, *Root, LowerData, LowerPlan, Lower))) return false;

            HookTag = FindTag(Exit.StairKeyPresentation.Get());
            LowerTag = FindTag(Lower.KeyPresentation.Get());
            if (!Test.TestNotNull(TEXT("Native exit hook's long tag"), HookTag) ||
                !Test.TestNotNull(TEXT("Native lower station's long tag"), LowerTag)) return false;
            HookPose = HookTag->GetRelativeTransform();
            LowerPose = LowerTag->GetRelativeTransform();
            return Test.TestTrue(TEXT("Both new mounts read the configured Chinese print immediately"),
                FindParentPath(HookTag).Equals(ChinesePrint) && FindParentPath(LowerTag).Equals(ChinesePrint));
        }

        FAutomationTestBase& Test;
        UWorld* World = nullptr;
        AActor* Owner = nullptr;
        UStaticMeshComponent* HookTag = nullptr;
        UStaticMeshComponent* LowerTag = nullptr;
        FFrontRoomsStationEnvironment Reception, Lower;
        FFrontRoomsExitEnvironment Exit;
        FTransform HookPose, LowerPose;
        FString SettingsFile, PreviousLanguage;
        double Deadline = 0.;
        int32 Step = 0;
        bool bHadLanguage = false, bLanguagePending = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDeskFobPrintTest, "FrontRooms.Station.KeyTagPrint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDeskFobPrintTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FVerifyMountedKeyTags>(*this));
    return true;
}
#endif
