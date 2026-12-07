#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP3.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3NativeSlice, "FrontRooms.Structures.SP3.NativeSlice",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3NativeSlice::RunTest(const FString& Parameters)
{
    FString OraclePath, Raw;
    TestTrue(TEXT("Pass the actual Unity capture with -Sp3Oracle"), FParse::Value(FCommandLine::Get(),TEXT("Sp3Oracle="),OraclePath));
    if (!TestTrue(TEXT("Unity reference is readable"),FFileHelper::LoadFileToString(Raw,*OraclePath))) return false;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Unity SP3 JSON parsed"),FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Oracle) && Oracle))
        return false;
    if (!TestTrue(TEXT("Actual pinned Unity SP3 district reference"),
        Oracle->GetStringField(TEXT("schema"))==TEXT("frontrooms.unity.structures.sp3-reference") &&
        Oracle->GetIntegerField(TEXT("version"))==1 &&
        Oracle->GetStringField(TEXT("sourceCommit"))==TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1") &&
        Oracle->GetStringField(TEXT("profile"))==TEXT("NEW") &&
        Oracle->GetIntegerField(TEXT("district"))==3 &&
        Oracle->GetArrayField(TEXT("stops")).Num()==15 &&
        Oracle->GetArrayField(TEXT("probes")).Num()==6)) return false;

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient Chaos world"),World)) return false;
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
    Root->SetWorldLocation(FVector(3150,-2430,120));
    FrontRoomsStructuresSP3::FPlate Plate;
    if (!TestTrue(TEXT("Build actual materials, meshes and collision"),FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,{true})))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    const FVector Origin=Root->GetComponentLocation();
    const auto PathPoint = [Origin](const FJsonObject& Point)
    {
        return Origin+FVector(Point.GetNumberField(TEXT("z")),Point.GetNumberField(TEXT("x")),Point.GetNumberField(TEXT("y")))*100.;
    };
    for (const auto& Field : Oracle->GetArrayField(TEXT("probes")))
    {
        const auto& Spec=*Field->AsObject();
        const FString Name=Spec.GetStringField(TEXT("name"));
        TestTrue(*FString::Printf(TEXT("Unity witness passed: %s"),*Name),Spec.GetBoolField(TEXT("passed")));
        FHitResult Hit;
        const bool bHit=World->LineTraceSingleByChannel(Hit,PathPoint(*Spec.GetObjectField(TEXT("from"))),
            PathPoint(*Spec.GetObjectField(TEXT("to"))),ECC_Visibility);
        const bool bExpected=Spec.GetBoolField(TEXT("expectedHit"));
        TestEqual(*FString::Printf(TEXT("Native witness: %s"),*Name),bHit,bExpected);
        if (bHit && bExpected)
        {
            const FVector Expected = PathPoint(*Spec.GetObjectField(TEXT("localHit")));
            TestTrue(*FString::Printf(TEXT("Native hit agrees with Unity: %s"),*Name),Hit.ImpactPoint.Equals(Expected,1.));
        }
    }
    auto Walk = [&](const TCHAR* Label, FVector Up, FVector Down, FVector Expected)
    {
        FHitResult Hit;
        const bool bHit=World->LineTraceSingleByChannel(Hit,Origin+Up,Origin+Down,ECC_Visibility);
        TestTrue(Label,bHit && Hit.ImpactPoint.Equals(Origin+Expected,.15));
    };
    Walk(TEXT("V2 main support is the nosing-line ramp"), FVector(1530,2700,20), FVector(1530,2700,-260), FVector(1530,2700,-165));
    Walk(TEXT("V2 east secondary route ramps from the dais"), FVector(2292,3450,20), FVector(2292,3450,-165), FVector(2292,3450,-75));
    Walk(TEXT("V2 real underside blocker protects the route"), FVector(1320,2700,-135), FVector(1160,2700,-135), FVector(1270,2700,-135));
    Walk(TEXT("V1 cut's original rail collider spans the ledge"), FVector(1375,565,80), FVector(1375,640,80), FVector(1375,589.5,80));

    const FCollisionShape Player=FCollisionShape::MakeCapsule(30.,87.5);
    FHitResult Hit;
    const FVector Arrival(1050,150,89.5), Junction(1050,3850,89.5);
    TestFalse(TEXT("A player capsule can walk from the original arrival along the full spine"),
        World->SweepSingleByChannel(Hit,Origin+Arrival,Origin+Junction,FQuat::Identity,ECC_Visibility,Player));
    const FVector Passage(1070,3850,89.5), Inside(1070,3950,89.5);
    TestFalse(TEXT("A real player capsule clears the authored 160 cm V4 aperture"),
        World->SweepSingleByChannel(Hit,Origin+Passage,Origin+Inside,FQuat::Identity,ECC_Visibility,Player));
    const auto MeshIs = [&](const TCHAR* Asset, int32 Count)
    {
        for (const auto& Part : Plate.Components)
            if (const auto* Batch=Cast<UInstancedStaticMeshComponent>(Part.Get()))
                if (Batch->GetStaticMesh() && Batch->GetStaticMesh()->GetName()==Asset && Batch->GetInstanceCount()==Count &&
                    Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision) return true;
        return false;
    };
    TestTrue(TEXT("Original L03 lens and housing packages are mounted without prop collision"),
        MeshIs(TEXT("Troffer_L03_Lens"),134) && MeshIs(TEXT("Troffer_L03_Housing_L0"),134));
    TestTrue(TEXT("Original ceiling cable kit is used once without collision"),
        MeshIs(TEXT("Kit_CableWhips_Kit_CableWhips_LOD0"),1));
    bool bShell = false, bLamp = false;
    for (const auto& Part : Plate.Components)
    {
        if (const auto* Surface=Cast<UDynamicMeshComponent>(Part.Get()))
        {
            const auto* Carpet=Surface->GetMaterial(0);
            const auto* Wallpaper=Surface->GetMaterial(1);
            const auto* Ceiling=Surface->GetMaterial(2);
            bShell = Carpet && Wallpaper && Ceiling && Carpet->GetName()==TEXT("M_L0_Carpet") &&
                Wallpaper->GetName()==TEXT("M_L0_Wallpaper") && Ceiling->GetName()==TEXT("M_L0_Ceiling");
        }
        if (const auto* Lamp=Cast<USpotLightComponent>(Part.Get()))
            bLamp |= Lamp->GetComponentLocation().Equals(Origin+FVector(1080,150,284),.01) &&
                FMath::IsNearlyEqual(Lamp->AttenuationRadius,1000.f) &&
                FMath::IsNearlyEqual(Lamp->InnerConeAngle,48.f) && FMath::IsNearlyEqual(Lamp->OuterConeAngle,81.f);
    }
    TestTrue(TEXT("Native architecture binds the three real L0 surface packages"),bShell);
    TestTrue(TEXT("Arrival troffer is at the original north offset, height and source cone"),bLamp);
    TestEqual(TEXT("Plate, cut, patch and V2 L03 fixture counts"),Plate.RenderedTroffers,134);
    TestEqual(TEXT("Each installed L03 has its own direct light"),Plate.DirectTroffers,Plate.RenderedTroffers);
    TestEqual(TEXT("Three standard step ramps and two V2 ramps"),Plate.RampColliders,5);
    TestEqual(TEXT("V1 cut and level-change painted guard spans plus V2 stage"),Plate.RailSpans,12);
    TestTrue(TEXT("Real native physical boxes are present"),Plate.BoxColliders>140);

    Plate.Reset(*Owner);
    Hit=FHitResult{};
    TestFalse(TEXT("Reset destroys live physics"),World->LineTraceSingleByChannel(Hit,
        Origin+FVector(1050,150,15),Origin+FVector(1050,150,-10),ECC_Visibility));
    return true;
}

#endif
