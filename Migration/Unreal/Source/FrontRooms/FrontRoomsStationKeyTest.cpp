#include "FrontRoomsDeskFob.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationKeys, "FrontRooms.Station.TwoKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationKeys::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Station test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };

    AActor* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FString Error;
    FFrontRoomsStationEnvironmentData Data;
    if (!FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error))
    {
        AddError(Error);
        return false;
    }

    FFrontRoomsStationEnvironment Station;
    FFrontRoomsExitEnvironment Exit;
    ON_SCOPE_EXIT { DestroyFrontRoomsExitEnvironment(*Owner, Exit); DestroyFrontRoomsStationEnvironment(*Owner, Station); };
    if (!TestTrue(TEXT("Authored security desk builds"), BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, {}, Station)) ||
        !TestTrue(TEXT("Stair key builds at the authored hook"), BuildFrontRoomsExitEnvironment(*Owner, *Root,
            Station.FloorKeyPose, FTransform::Identity, false, Exit))) return false;
    auto* Desk = Station.KeyPresentation.Get();
    auto* Hook = Exit.StairKeyPresentation.Get();
    if (!TestNotNull(TEXT("Reception key root"), Desk) || !TestNotNull(TEXT("Stair key root"), Hook)) return false;
    TestTrue(TEXT("Security key rests 51 mm from the ledge at the Unity anchor"), Desk->GetRelativeLocation().Equals(FVector(724.3, 914.5, 107.0), .02));
    const auto FindPart = [](const USceneComponent& Parent, const TCHAR* Kit) -> UStaticMeshComponent*
    {
        for (USceneComponent* Child : Parent.GetAttachChildren())
        {
            auto* Part = Cast<UStaticMeshComponent>(Child);
            if (Part && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().StartsWith(Kit)) return Part;
        }
        return nullptr;
    };
    auto* Brass = FindPart(*Desk, TEXT("Kit_Key_RoundBow_"));
    auto* Disc = FindPart(*Desk, TEXT("Kit_KeyTag_Round_White_"));
    auto* Nickel = FindPart(*Hook, TEXT("Kit_Key_Zone_Nickel_"));
    auto* Tag = FindPart(*Hook, TEXT("Kit_KeyTag_Long_White_"));
    if (!TestNotNull(TEXT("O-bow reception blank"), Brass) || !TestNotNull(TEXT("Round white reception fob"), Disc) ||
        !TestNotNull(TEXT("Nickel-silver stair blank"), Nickel) || !TestNotNull(TEXT("Long white stair fob"), Tag)) return false;
    TestTrue(TEXT("The round fob lies flat at double size"), Disc->GetRelativeScale3D().Equals(FVector(2.0), .001));
    TestTrue(TEXT("The long stair fob faces the player squarely at 1.5x"), Tag->GetRelativeRotation().IsNearlyZero(.01) &&
        Tag->GetRelativeScale3D().Equals(FVector(1.5), .001));
    auto* BrassFinish = Brass->GetMaterial(Brass->GetMaterialIndex(TEXT("Prop_Brass")));
    TestTrue(TEXT("Round bow uses the original satin brass"), BrassFinish && BrassFinish->GetName() == TEXT("M_Prop_BrassSatin"));
    auto* Metal = Nickel->GetMaterial(Nickel->GetMaterialIndex(TEXT("Prop_Aluminium")));
    TestTrue(TEXT("Stair blade uses the satin chrome finish"), Metal && Metal->GetName() == TEXT("M_Prop_ChromeSatin"));
    auto* Paper = Tag->GetMaterial(Tag->GetMaterialIndex(TEXT("Prop_KeyTagNo")));
    FLinearColor Actual;
    TestTrue(TEXT("The tag selects the STAIR A print from the source atlas"), Paper &&
        Paper->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsDeskFob::TagTransform), Actual) &&
        Actual.Equals(FLinearColor(1.f, 1.f, .9f, -.85f), .0001f));
    return true;
}
#endif
