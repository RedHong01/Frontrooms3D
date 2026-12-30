#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "FrontRoomsStructuresSP3Tall.hpp"
#include "FrontRoomsLampSpecialMaterials.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    namespace Tall=frontrooms::migration::structures_sp3::tall;
    FVector Native(frontrooms::migration::structures_sp3::Point P) { return FVector(P.z,P.x,P.y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3V4Test, "FrontRooms.Structures.SP3.V4",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3V4Test::RunTest(const FString& Parameters)
{
    FString OraclePath,Raw;
    if (!TestTrue(TEXT("Pass the actual source reference with -Sp3Oracle"),
        FParse::Value(FCommandLine::Get(),TEXT("Sp3Oracle="),OraclePath) &&
        FFileHelper::LoadFileToString(Raw,*OraclePath))) return false;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Actual pinned V4 stops and collision source"),
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Oracle) && Oracle &&
        Oracle->GetStringField(TEXT("sourceCommit"))==TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1") &&
        Oracle->GetIntegerField(TEXT("district"))==3 && Oracle->GetArrayField(TEXT("stops")).Num()==15)) return false;

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient source comparison world"),World)) return false;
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
    const FVector Origin(750,400,200);
    Root->SetWorldLocation(Origin);
    FrontRoomsStructuresSP3::FPlate Plate;
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bV4=true;
    if (!TestTrue(TEXT("Compose real plate, V4 imported props and fixture materials"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    const auto Pos=[](const FJsonObject& P)
    {
        return FVector(P.GetNumberField(TEXT("z")),P.GetNumberField(TEXT("x")),P.GetNumberField(TEXT("y")))*100.;
    };
    const auto Ray=[&](FVector A,FVector B,FHitResult& Hit)
    {
        return World->LineTraceSingleByChannel(Hit,Origin+A,Origin+B,ECC_Visibility);
    };
    int32 Stops=0, Probes=0;
    for (const auto& Value : Oracle->GetArrayField(TEXT("stops")))
    {
        const auto& S=*Value->AsObject();
        if (!S.GetStringField(TEXT("name")).StartsWith(TEXT("V4 ·"))) continue;
        const FVector Floor=Pos(*S.GetObjectField(TEXT("localFloor")));
        FHitResult Support,Lid;
        const FVector BottomDeck=Floor+FVector(0,0,Tall::Room.max.y);
        TestTrue(TEXT("Actual Unity V4 stop is supported by the native hull"),
            S.GetBoolField(TEXT("arrived")) && Ray(Floor+FVector(0,0,10),Floor-FVector(0,0,10),Support) &&
            Support.ImpactPoint.Equals(Origin+Floor,.15));
        TestTrue(TEXT("Actual V4 stop has a 14.6 m ceiling plane in native geometry"),
            Ray(BottomDeck-FVector(0,0,100),BottomDeck+FVector(0,0,10),Lid) &&
            Lid.ImpactPoint.Equals(Origin+BottomDeck,.15));
        ++Stops;
    }
    for (const auto& Value : Oracle->GetArrayField(TEXT("probes")))
    {
        const auto& S=*Value->AsObject();
        if (!S.GetStringField(TEXT("name")).StartsWith(TEXT("V4 "))) continue;
        FHitResult Actual;
        const bool bHit=Ray(Pos(*S.GetObjectField(TEXT("from"))),Pos(*S.GetObjectField(TEXT("to"))),Actual);
        const bool bExpected=S.GetBoolField(TEXT("expectedHit"));
        TestTrue(TEXT("Exact original V4 clear and blocked spot probes"),
            S.GetBoolField(TEXT("passed")) && bHit==bExpected &&
            (!bHit || Actual.ImpactPoint.Equals(Origin+Pos(*S.GetObjectField(TEXT("localHit"))),1.)));
        ++Probes;
    }
    TestEqual(TEXT("Preserve both actual Unity V4 stops"),Stops,2);
    TestEqual(TEXT("Preserve both actual Unity V4 aperture probes"),Probes,2);

    FHitResult Edge,Head,Player;
    const auto Across=[&](double Z,double Height)
    {
        return Ray(FVector(Z,3840,Height),FVector(Z,3960,Height),Edge);
    };
    TestTrue(TEXT("Off-centre 160 cm slot opens at its exact authored jambs"),
        !Across(Tall::SlotFrom+.5,140.) && !Across(Tall::SlotTo-.5,140.) &&
        Across(Tall::SlotFrom-.5,140.) && Across(Tall::SlotTo+.5,140.));
    TestFalse(TEXT("Below the 2.2 m head is open"),Across(1070.,Tall::SlotHead-.5));
    TestTrue(TEXT("Above the 2.2 m head remains solid"),Ray(FVector(1070,3840,Tall::SlotHead+.5),
        FVector(1070,3960,Tall::SlotHead+.5),Head));
    TestFalse(TEXT("A real source-sized capsule passes into V4"),World->SweepSingleByChannel(Player,
        Origin+FVector(1070,3810,89.5),Origin+FVector(1070,4050,89.5),FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeCapsule(30.,87.5)));

    struct FKitCollision
    {
        FVector Centre, Size;
    };
    const FKitCollision Props[]{
        {{0,0,66.975},{32.6,32.6,133.95}},
        {{-2.953325,-.273383,46.656999},{65.438676,61.713797,93.274003}}
    };
    int32 Kits=0, SoilInstances=0, TallLights=0, KeptViewLights=0;
    bool bSurface=false;
    Plate.Lighting->Tick(0.,Origin+FVector(40000,40000,165),true,false,true,false,[](FVector){return true;});
    for (const auto& Ref : Plate.Components)
    {
        if (const auto* Light=Cast<USpotLightComponent>(Ref.Get()))
        {
            for (const auto& Fixture : Tall::Lights())
            {
                if (!Light->GetComponentLocation().Equals(Origin+Native(Tall::Emitter(Fixture)),.02)) continue;
                ++TallLights;
                if (Light->IsVisible()) ++KeptViewLights;
                TestTrue(TEXT("View light uses authored cone, radius and emitter direction"),
                    Light->GetForwardVector().Equals(Native(Fixture.direction),.001) &&
                    FMath::IsNearlyEqual(Light->Intensity,Fixture.intensity*FrontRoomsPhotometry::CandelaPerUnityIntensity) &&
                    FMath::IsNearlyEqual(Light->AttenuationRadius,Fixture.range) &&
                    FMath::IsNearlyEqual(Light->OuterConeAngle,Fixture.outer*.5f) &&
                    FMath::IsNearlyEqual(Light->InnerConeAngle,Fixture.inner*.5f));
                if (Fixture.noShadow) TestFalse(TEXT("V4 warm fill never uses a shadow slot"),Light->CastShadows);
                break;
            }
        }
        if (const auto* Surface=Cast<UDynamicMeshComponent>(Ref.Get()))
        {
            const auto* Carpet=Surface->GetMaterial(0);
            const auto* Paper=Surface->GetMaterial(1);
            const auto* Grid=Surface->GetMaterial(2);
            bSurface|=Carpet && Paper && Grid && Carpet->GetName()==TEXT("M_L0_Carpet") &&
                Paper->GetName()==TEXT("M_L0_Wallpaper") && Grid->GetName()==TEXT("M_L0_Ceiling");
        }
        const auto* Prop=Cast<UStaticMeshComponent>(Ref.Get());
        if (!Prop || !Prop->GetStaticMesh()) continue;
        const FString Name=Prop->GetStaticMesh()->GetName();
        if (const auto* Batch=Cast<UInstancedStaticMeshComponent>(Prop))
        {
            if (Name!=TEXT("Troffer_L03_Soil")) continue;
            const int32 Slot=FrontRoomsLampSpecialMaterials::FindSlot(*Batch->GetStaticMesh(),
                FrontRoomsLampSpecialMaterials::EPart::TrofferSoil);
            const auto* Mat=Batch->GetMaterial(Slot);
            TestTrue(TEXT("Actual authored multiply-cast soil material and render-only policy"),
                Mat && Mat->GetName()==TEXT("M_Troffer_L03_Soil") && !Batch->CastShadow &&
                Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            SoilInstances+=Batch->GetInstanceCount();
            continue;
        }
        for (std::size_t Index=0;Index<Tall::Furniture.size();++Index)
        {
            const auto& Source=Tall::Furniture[Index];
            const FString Kit=UTF8_TO_TCHAR(Source.kit);
            if (Name!=Kit+TEXT("_")+Kit+TEXT("_LOD0")) continue;
            ++Kits;
            TestTrue(TEXT("Exact original furniture origin and yaw"),
                Prop->GetRelativeLocation().Equals(Native(Source.origin),.02) &&
                FMath::Abs(FMath::FindDeltaAngleDegrees(Prop->GetRelativeRotation().Yaw,double(Source.yaw)))<.02);
            const auto* Body=Prop->GetStaticMesh()->GetBodySetup();
            const bool bBox=Body && Body->AggGeom.BoxElems.Num()==1;
            if (!TestTrue(TEXT("Real imported sidecar collision has its original single shape"),bBox)) continue;
            const auto& Box=Body->AggGeom.BoxElems[0];
            TestTrue(TEXT("Sidecar collider center and dimensions are sourced from original kit definitions"),
                Box.Center.Equals(Props[Index].Centre,.015) && FVector(Box.X,Box.Y,Box.Z).Equals(Props[Index].Size,.015));
            const FVector Center=Prop->GetComponentTransform().TransformPosition(Box.Center)-Origin;
            FHitResult BodyHit;
            TestTrue(TEXT("Real V4 furniture has physical collision"),Ray(Center-FVector(45,0,0),Center+FVector(45,0,0),BodyHit) &&
                BodyHit.GetComponent()==Prop);
        }
    }
    TestTrue(TEXT("Actual surface mesh uses the three authored Level 0 finishes"),bSurface);
    TestEqual(TEXT("Two exact imported V4 furnishings"),Kits,2);
    TestEqual(TEXT("All twelve L03 fixtures have the source desktop stain"),SoilInstances,12);
    TestEqual(TEXT("Source position has twelve troffers and two warm fills"),TallLights,14);
    TestEqual(TEXT("All original V4 view lights stay on with a far district viewer"),KeptViewLights,14);
    Plate.Reset(*Owner);
    return true;
}
#endif
