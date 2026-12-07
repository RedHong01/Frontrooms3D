#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3Computer.hpp"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3ComputerRampTest, "FrontRooms.Structures.SP3.ComputerRamp",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3ComputerRampTest::RunTest(const FString& Parameters)
{
    namespace Source=frontrooms::migration::structures_sp3::computer;
    FString OraclePath, Raw;
    if (!TestTrue(TEXT("Pass the 15-stop Unity capture with -Sp3Oracle"),
        FParse::Value(FCommandLine::Get(),TEXT("Sp3Oracle="),OraclePath) &&
        FFileHelper::LoadFileToString(Raw,*OraclePath))) return false;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Pinned SP3 source fixture"),
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Oracle) && Oracle &&
        Oracle->GetStringField(TEXT("sourceCommit"))==TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1") &&
        Oracle->GetIntegerField(TEXT("district"))==3 && Oracle->GetArrayField(TEXT("stops")).Num()==15)) return false;
    const auto& Stops=Oracle->GetArrayField(TEXT("stops"));
    const auto* SourceEntry=Stops.FindByPredicate([](const TSharedPtr<FJsonValue>& Stop)
    {
        return Stop->AsObject()->GetStringField(TEXT("name"))==TEXT("机房门口");
    });
    if (!TestTrue(TEXT("Actual Unity arrived at the computer doorway"),SourceEntry &&
        (*SourceEntry)->AsObject()->GetBoolField(TEXT("arrived")))) return false;
    const auto& Entry=*(*SourceEntry)->AsObject()->GetObjectField(TEXT("localFloor"));
    const FVector DoorFloor=FVector(Entry.GetNumberField(TEXT("z")),Entry.GetNumberField(TEXT("x")),
        Entry.GetNumberField(TEXT("y")))*100.;
    if (!TestTrue(TEXT("Computer doorway has the true low-level source approach"),
        DoorFloor.Equals(FVector(660,1160,0),.02))) return false;

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient Chaos scene"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AActor* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("Transient SP3 owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(900,450,175);
    Root->SetWorldLocation(Origin);

    FrontRoomsStructuresSP3::FPlate Plate;
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bComputerRamp=true;
    if (!TestTrue(TEXT("Build the original layout using imported access-floor meshes"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    const FVector Route[]{DoorFloor,{60,1050,0},{60,900,0},{60,810,7.5},{60,720,15},
        {60,630,22.5},{60,540,30},{60,480,30}};
    const size_t RouteLength=UE_ARRAY_COUNT(Route);
    const FCollisionShape Character=FCollisionShape::MakeCapsule(30.,87.5);
    const FVector Clearance(0,0,89.5);
    for (size_t Index=0;Index<RouteLength;++Index)
    {
        const FVector WorldAt=Origin+Route[Index];
        FHitResult Support;
        const bool bSupport=World->LineTraceSingleByChannel(Support,WorldAt+FVector(0,0,100),WorldAt-FVector(0,0,50),ECC_Visibility);
        TestTrue(*FString::Printf(TEXT("Exact Unity-derived floor height at path pose %zu"),Index),
            bSupport && Support.ImpactPoint.Equals(WorldAt,.18));
        if (Index>=3 && Index<=5)
        {
            const auto Shape=Source::Ramp();
            const FVector ExpectedNormal(Shape.normal.z,Shape.normal.x,Shape.normal.y);
            TestTrue(TEXT("A walkable oriented Chaos box supports the original 1:12 slope"),
                bSupport && Support.ImpactNormal.Equals(ExpectedNormal,.001));
        }
        if (Index==0) continue;
        FHitResult Block;
        const bool bBlocked=World->SweepSingleByChannel(Block,Origin+Route[Index-1]+Clearance,WorldAt+Clearance,
            FQuat::Identity,ECC_Visibility,Character);
        TestFalse(*FString::Printf(TEXT("A native 30 × 175 cm player capsule clears path leg %zu"),Index),bBlocked);
    }
    TestEqual(TEXT("Computer slope adds one collider to the three existing Plate ramps"),Plate.RampColliders,4);
    TestEqual(TEXT("The two held cells now have their original troffers"),Plate.RenderedTroffers,114);

    int32 FloorMeshes=0, NosingPoses=0, SupplementalLamps=0;
    for (const auto& Component : Plate.Components)
    {
        if (const auto* Lamp=Cast<USpotLightComponent>(Component.Get()))
        {
            const FVector Local=Lamp->GetComponentLocation()-Origin;
            if (Local.Equals(FVector(180,450,284),.02) || Local.Equals(FVector(180,750,284),.02))
                ++SupplementalLamps;
        }
        const auto* Batch=Cast<UInstancedStaticMeshComponent>(Component.Get());
        if (!Batch || !Batch->GetStaticMesh()) continue;
        const FString Name=Batch->GetStaticMesh()->GetName();
        if (!Name.StartsWith(TEXT("Kit_AccessFloor_")) && !Name.StartsWith(TEXT("Kit_FloorTileLifted_"))) continue;
        TestTrue(TEXT("Authored floor panels and their trim are render-only"),
            Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        FloorMeshes+=Batch->GetInstanceCount();
        if (!Name.StartsWith(TEXT("Kit_AccessFloor_RampNosing_1200"))) continue;
        FTransform Instance;
        if (Batch->GetInstanceTransform(0,Instance) && Instance.GetLocation().Equals(FVector(60,540,30),.02) &&
            FMath::IsNearlyEqual(Instance.Rotator().Yaw,90.,.02)) ++NosingPoses;
    }
    TestEqual(TEXT("Original trimmed deck, open panel, perforated tiles and edge pieces"),FloorMeshes,10);
    TestEqual(TEXT("True aluminium ramp nosing sits at the upper pivot"),NosingPoses,1);
    TestEqual(TEXT("The two exact supplemental lamp centres are registered"),SupplementalLamps,2);
    Plate.Reset(*Owner);
    return true;
}

#endif
