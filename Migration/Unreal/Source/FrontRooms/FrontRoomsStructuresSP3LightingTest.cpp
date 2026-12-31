#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "FrontRoomsTracedLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3LightingTest, "FrontRooms.Structures.SP3.Lighting",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3LightingTest::RunTest(const FString& Parameters)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient native lighting world"),World)) return false;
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
    const FVector Origin(5100,4000,750);
    Root->SetWorldLocation(Origin);
    FrontRoomsStructuresSP3::FPlate Plate;
    if (!TestTrue(TEXT("Actual imported SP3 lens and fixtures build"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,{true,true,40})))
    {
        AddError(Plate.Error);
        return false;
    }
    if (!TestTrue(TEXT("Lighting owns all 146 troffers and two lensless V4 fillers"),
        Plate.Lighting.IsValid() && Plate.RenderedTroffers==146 && Plate.Lighting->Num()==148)) return false;

    auto FindLight = [&](FVector Local)->USpotLightComponent*
    {
        for (const auto& Component : Plate.Components)
            if (auto* Light=Cast<USpotLightComponent>(Component.Get()))
                if (Light->GetComponentLocation().Equals(Origin+Local,.02)) return Light;
        return nullptr;
    };
    const auto VisibleLights = [&]()
    {
        int32 Count=0;
        for (const auto& Component : Plate.Components)
            if (const auto* Light=Cast<USpotLightComponent>(Component.Get()))
                Count += Light->IsVisible();
        return Count;
    };
    const auto AlwaysSeen = [](FVector){return true;};
    auto* First=FindLight(FVector(180,150,284));
    auto* Third=FindLight(FVector(180,1350,284));
    auto* Tall=FindLight(FVector(780,4050,1454));
    auto* Fill=FindLight(FVector(1050,4350,1065));
    if (!TestTrue(TEXT("Source-order first and third troffers, tall lens and up-fill have true positions"),
        First && Third && Tall && Fill)) return false;
    Plate.Lighting->Tick(0.f,Origin+FVector(180,750,164),true,false,true,false,AlwaysSeen);
    TestTrue(TEXT("The hub makes the first and third plate fixtures ordinals 40 and 42"),
        First->IsVisible() && !First->CastShadows && Third->IsVisible() && Third->CastShadows);
    TestTrue(TEXT("V4 authentic 20-unit lens holds at view gain with original range and half angles"),
        Tall->IsVisible() && Tall->IntensityUnits==ELightUnits::Candelas && FMath::IsNearlyEqual(Tall->Intensity,59.68f,.002f) &&
        FMath::IsNearlyEqual(Tall->AttenuationRadius,2200.f) &&
        FMath::IsNearlyEqual(Tall->OuterConeAngle,60.f) && FMath::IsNearlyEqual(Tall->InnerConeAngle,40.f));
    TestTrue(TEXT("V4 warm 2.2-unit lensless fixture points up, never takes a shadow turn"),
        Fill->IsVisible() && !Fill->CastShadows && Fill->GetForwardVector().Equals(FVector::UpVector,.001) &&
        Fill->IntensityUnits==ELightUnits::Candelas && FMath::IsNearlyEqual(Fill->Intensity,6.5648f,.002f) &&
        FMath::IsNearlyEqual(Fill->AttenuationRadius,600.f));

    const UInstancedStaticMeshComponent* Lens=nullptr;
    const UInstancedStaticMeshComponent* Housing=nullptr;
    for (const auto& Component : Plate.Components)
    {
        const auto* Candidate=Cast<UInstancedStaticMeshComponent>(Component.Get());
        if (!Candidate || !Candidate->GetStaticMesh()) continue;
        const FString Name=Candidate->GetStaticMesh()->GetName();
        if (Name==TEXT("Troffer_L03_Lens")) Lens=Candidate;
        else if (Name==TEXT("Troffer_L03_Housing_L0")) Housing=Candidate;
    }
    if (!TestTrue(TEXT("Original L03 lens carries per-instance native drive"),
        Lens && Lens->GetInstanceCount()==146 && Lens->PerInstanceSMCustomData.Num()==3*146)) return false;
    if (!TestTrue(TEXT("Both source ceiling fixtures are render only"),Housing &&
        Lens->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Lens->CastShadow &&
        Housing->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Housing->CastShadow))
        return false;
    const FBox LensBounds=Lens->GetStaticMesh()->GetBoundingBox();
    TestTrue(TEXT("The actual imported L03 lens is above the authored pivot before hanging"),
        FMath::IsNearlyEqual(LensBounds.Min.Z,0.1,.01) && FMath::IsNearlyEqual(LensBounds.Max.Z,2.05,.01));
    const auto HasMount=[](const UInstancedStaticMeshComponent& Batch,FVector Wanted)
    {
        for (int32 Index=0;Index<Batch.GetInstanceCount();++Index)
        {
            FTransform Instance;
            if (Batch.GetInstanceTransform(Index,Instance,true) && Instance.GetLocation().Equals(Wanted,.02))
                return true;
        }
        return false;
    };
    for (const auto* Lamp : {First,Tall})
    {
        const FVector CeilingMount=Lamp->GetComponentLocation()+FVector(0,0,6);
        const FVector HungMount=CeilingMount-FVector(0,0,2.15);
        TestTrue(TEXT("Original standard and Tall troffer faces sit 1mm below the ceiling"),
            HasMount(*Lens,HungMount) && HasMount(*Housing,HungMount) &&
            FMath::IsNearlyEqual(HungMount.Z+LensBounds.Max.Z,CeilingMount.Z-.1,.01));
    }
    const auto LensBefore=Lens->PerInstanceSMCustomData;
    const FVector Distant=Origin+FVector(40000,40000,164);
    Plate.Lighting->Tick(.11f,Distant,true,false,true,false,AlwaysSeen);
    TestEqual(TEXT("At a distant viewpoint, only 22 V2 and 14 V4 true view fixtures remain"),VisibleLights(),36);
    TestTrue(TEXT("Distance budget does not dim the actual glass lenses"),Lens->PerInstanceSMCustomData==LensBefore);
    Plate.Lighting->Tick(0.f,Distant,true,true,true,false,AlwaysSeen);
    TestEqual(TEXT("Capture marks this district's active lamps as view lamps before rendering"),VisibleLights(),148);
    Plate.Lighting->Tick(0.f,Distant,false,false,true,false,AlwaysSeen);
    TestEqual(TEXT("Another district gets no direct SP3 light"),VisibleLights(),0);
    Plate.Reset(*Owner);
    return true;
}

#endif
