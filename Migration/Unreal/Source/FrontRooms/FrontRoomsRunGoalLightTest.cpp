#include "FrontRoomsRunGoalLight.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsRunEmergency.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunGoalLightContract, "FrontRooms.Run.GoalLight.SourceContract",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunGoalLightContract::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    using namespace run_goal_light;
    PlainCorridor Corridor;
    Corridor.axis = {0,-1};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({-8,12-I});
    Corridor.beyond = {-8,3};
    const PlainRoomFrame Frame(Corridor);
    const auto PlanData = Plan(Frame,ZoneTheme::Office,ZoneHeight::Low);
    const auto Target = FarCells(Corridor);
    const auto Fixture = FixturePoint(Target[0]);
    TestTrue(TEXT("The two actual far cells and the original map-positive Z troffer offset"),
        Target[0] == GridCoord{-8,3} && Target[1] == GridCoord{-8,2}
        && FMath::IsNearlyEqual(Fixture.z,10.8f));
    AddInfo(FString::Printf(TEXT("Ordinary C42 Office placement (%.8f, %.8f, %.8f) m, intensity %.3f, typed RGB (%.3f, %.3f, %.3f)"),
        PlanData.position.x,PlanData.position.y,PlanData.position.z,PlanData.sourceIntensity,
        PlanData.typedColor[0],PlanData.typedColor[1],PlanData.typedColor[2]));
    constexpr float PoseToleranceMetres = .00001f;
    TestTrue(TEXT("The authored Office spot clears the low ceiling and sits 53 cm beyond the wall centre"),
        FMath::IsNearlyEqual(PlanData.position.y,2.15f,PoseToleranceMetres) &&
        FMath::IsNearlyEqual(PlanData.position.z,11.47f,PoseToleranceMetres));
    TestTrue(TEXT("The authored Office transition keeps its exact six-unit cool palette"),
        PlanData.sourceIntensity == 6.f && PlanData.typedColor == std::array{.90f,.96f,1.f});
    const auto Viewer = [&Frame](float BeforeGoal) { return Frame.ToMap({0.f,1.8f,Frame.Length()-BeforeGoal}); };
    const auto Near = Viewer(4.25f);
    const float Absent = FarLampLevel(Corridor,Near,{NoLamp,NoLamp});
    const float Dark = FarLampLevel(Corridor,Near,{0.f,NoLamp});
    const float Lit = FarLampLevel(Corridor,Near,{.25f,.75f});
    TestTrue(TEXT("An absent lamp tapers near the door, a dark fixture leaves full light, and the brighter live fixture crossfades"),
        Absent == NoLamp && Dark == 0.f &&
        FMath::IsNearlyEqual(Weight(Frame,Near,Absent),.5f) && Weight(Frame,Near,Dark) == 1.f &&
        FMath::IsNearlyEqual(Weight(Frame,Near,Lit),.25f));
    TestTrue(TEXT("The real source settles at full light from the trip line and clears beyond the wall and at long distance"),
        Weight(Frame,Viewer(25.f),FarLampLevel(Corridor,Viewer(25.f),{1.f,1.f})) == 1.f &&
        Weight(Frame,Viewer(-1.f),0.f) == 0.f && Weight(Frame,Viewer(41.f),0.f) == 0.f &&
        Weight(Frame,std::nullopt,std::nullopt) == 1.f);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("C42 test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("C42 test owner"),Owner))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FrontRoomsRunGoalLight::FSpot Spot;
    Spot.Mount(*Owner,*Root,PlanData);
    if (auto* Light = Spot.GetLight())
    {
        TestTrue(TEXT("Native inverse-square unshadowed emitter is mounted away from the leaf at the authored angle"),
            Light->GetRelativeLocation().Equals(FVector(1147.,-2250.,215.),.002) &&
            Light->GetForwardVector().Equals(FVector(PlanData.direction.z,PlanData.direction.x,PlanData.direction.y),.00001) &&
            Light->AttenuationRadius == 800.f && Light->OuterConeAngle == 60.f && Light->InnerConeAngle == 40.f &&
            Light->IntensityUnits == ELightUnits::Candelas && Light->bUseInverseSquaredFalloff && !Light->CastShadows);
        Spot.Update(Weight(Frame,Near,Lit));
        TestTrue(TEXT("A loaded far fixture drives the actual registered light's crossfade"),
            Light->GetVisibleFlag() &&
            FMath::IsNearlyEqual(Light->Intensity,1.5f*FrontRoomsRunEmergency::CandelaPerSourceUnit,.00001f));
        Spot.Update(0.f);
        TestTrue(TEXT("The far-side suppression clears the registered light"),
            !Light->GetVisibleFlag() && Light->Intensity == 0.f);
    }
    else AddError(TEXT("Could not mount the native C42 spot."));
    Spot.Clear();
    TestNull(TEXT("Unloading the route destroys this owned light"),Spot.GetLight());
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
