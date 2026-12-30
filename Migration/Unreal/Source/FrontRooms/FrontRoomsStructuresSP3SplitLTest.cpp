#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresSP3.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3SplitLTest, "FrontRooms.Structures.SP3.SplitL",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3SplitLTest::RunTest(const FString& Parameters)
{
    FString OraclePath, Raw;
    if (!TestTrue(TEXT("Pass the original 15-stop Unity capture with -Sp3Oracle"),
        FParse::Value(FCommandLine::Get(),TEXT("Sp3Oracle="),OraclePath) &&
        FFileHelper::LoadFileToString(Raw,*OraclePath))) return false;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Read the exact pinned Unity SP3 layout"),
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Oracle) && Oracle &&
        Oracle->GetStringField(TEXT("sourceCommit"))==TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1") &&
        Oracle->GetIntegerField(TEXT("district"))==3 && Oracle->GetArrayField(TEXT("stops")).Num()==15)) return false;
    const auto GetStop=[&](const TCHAR* Name)->TOptional<FVector>
    {
        const auto& Stops=Oracle->GetArrayField(TEXT("stops"));
        const auto* Entry=Stops.FindByPredicate([Name](const TSharedPtr<FJsonValue>& Stop)
        {
            return Stop->AsObject()->GetStringField(TEXT("name"))==Name;
        });
        if (!Entry || !(*Entry)->AsObject()->GetBoolField(TEXT("arrived"))) return {};
        const auto& P=*(*Entry)->AsObject()->GetObjectField(TEXT("localFloor"));
        return FVector(P.GetNumberField(TEXT("z")),P.GetNumberField(TEXT("x")),P.GetNumberField(TEXT("y")))*100.;
    };
    const auto Ground=GetStop(TEXT("分层套间：地面")), Gallery=GetStop(TEXT("分层套间：夹层"));
    if (!TestTrue(TEXT("Distinct finished Unity ground and gallery stops"),
        Ground.IsSet() && Gallery.IsSet() && Ground->Equals(FVector(460,2760,0),.02) &&
        Gallery->Equals(FVector(780,2900,270),.02))) return false;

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
    const FVector Origin(6505,1725,450);
    Root->SetWorldLocation(Origin);

    FrontRoomsStructuresSP3::FPlate Plate;
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bSplitL=true;
    if (!TestTrue(TEXT("Construct actual split gallery and its two true connected runs"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    const FVector Route[]{*Ground,{575,2760,0},{575,3160,0},{540,3160,0},{480,3160,30},{420,3160,60},
        {360,3160,90},{300,3160,120},{220,3160,120},{220,2466,120},{270,2466,120},{330,2466,150},
        {390,2466,180},{450,2466,210},{510,2466,240},{570,2466,270},{630,2466,270},{780,2466,270},*Gallery};
    constexpr double CapsuleRadius=30., CapsuleHalfHeight=87.5, FloorHover=2.15;
    const auto Player=FCollisionShape::MakeCapsule(CapsuleRadius,CapsuleHalfHeight);
    const double NormalZ=1./FMath::Sqrt(1.25);
    // On both ramps, use the capsule's circular foot tangent to the 1:2 plane.
    const FVector CapsuleLift(0,0,CapsuleHalfHeight-CapsuleRadius+CapsuleRadius/NormalZ+FloorHover);
    for (size_t Index=0;Index<UE_ARRAY_COUNT(Route);++Index)
    {
        const FVector Current=Origin+Route[Index];
        FHitResult Support;
        const bool bFloor=World->LineTraceSingleByChannel(Support,Current+FVector(0,0,45),Current-FVector(0,0,55),ECC_Visibility);
        TestTrue(*FString::Printf(TEXT("Measured supporting floor at source-derived route pose %zu"),Index),
            bFloor && Support.ImpactPoint.Equals(Current,.20));
        if (Index==5 || Index==12)
        {
            const FVector ExpectedNormal((Index==5?.5:-.5)*NormalZ,0,NormalZ);
            TestTrue(TEXT("Both stairs have a source-shaped, correctly oriented Chaos ramp"),
                bFloor && Support.ImpactNormal.Equals(ExpectedNormal,.001));
        }
        if (Index==0) continue;
        const FVector Previous=Origin+Route[Index-1];
        FHitResult Forward, Back;
        TestFalse(*FString::Printf(TEXT("Player capsule clears ascending path leg %zu"),Index),
            World->SweepSingleByChannel(Forward,Previous+CapsuleLift,Current+CapsuleLift,FQuat::Identity,ECC_Visibility,Player));
        TestFalse(*FString::Printf(TEXT("Player capsule clears descending path leg %zu"),Index),
            World->SweepSingleByChannel(Back,Current+CapsuleLift,Previous+CapsuleLift,FQuat::Identity,ECC_Visibility,Player));
    }

    FHitResult Rail, Glass;
    TestTrue(TEXT("The actual sloped L side rail blocks crossing at its authored X"),
        World->LineTraceSingleByChannel(Rail,Origin+FVector(400,2490,220),Origin+FVector(400,2570,220),ECC_Visibility) &&
        FMath::IsNearlyEqual(Rail.ImpactPoint.Y-Origin.Y,2527.5,.2));
    TestTrue(TEXT("The real gallery glass blocks its edge separately from the ramp landing"),
        World->LineTraceSingleByChannel(Glass,Origin+FVector(580,2650,345),Origin+FVector(650,2650,345),ECC_Visibility) &&
        FMath::IsNearlyEqual(Glass.ImpactPoint.X-Origin.X,605.,.2));
    TestEqual(TEXT("One L-flight collider complements three existing Plate ramps"),Plate.RampColliders,4);
    TestEqual(TEXT("Twelve upper troffers and four soffit lamps"),Plate.RenderedTroffers,128);
    bool bTall=false,bSoffit=false;
    for (const auto& Component : Plate.Components)
    {
        const auto* Lamp=Cast<USpotLightComponent>(Component.Get());
        if (!Lamp) continue;
        const FVector Local=Lamp->GetComponentLocation()-Origin;
        bTall|=Local.Equals(FVector(180,2550,534),.02) && FMath::IsNearlyEqual(Lamp->Intensity,8.f*FrontRoomsPhotometry::CandelaPerUnityIntensity) &&
            FMath::IsNearlyEqual(Lamp->AttenuationRadius,1200.f);
        bSoffit|=Local.Equals(FVector(780,2550,244),.02) && FMath::IsNearlyEqual(Lamp->Intensity,5.f*FrontRoomsPhotometry::CandelaPerUnityIntensity) &&
            FMath::IsNearlyEqual(Lamp->AttenuationRadius,1000.f);
    }
    TestTrue(TEXT("Source gains, positions and distances distinguish gallery and Tall lamps"),bTall && bSoffit);
    Plate.Reset(*Owner);
    return true;
}

#endif
