#include "FrontRoomsRunEmergency.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRunEmergencyOptics.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source = frontrooms::migration::run_rooms;
    namespace Optics = FrontRoomsRunEmergencyOptics;

    const auto IgnoreCue = [](Source::AlarmSound) {};
    FVector Cm(Source::AlarmPoint P) { return FVector(P.z,P.x,P.y)*100.; }

    void AdvanceTo(const Source::PlainAlarmLayout& Layout, Source::PlainAlarmRig& Alarm, float Time)
    {
        for (float Remaining = Time; Remaining > 0.f; Remaining -= .05f)
            Alarm.Advance(Layout,FMath::Min(Remaining,.05f),IgnoreCue);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunEmergencyLayoutTest,"FrontRooms.Run.Emergency.Layout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunEmergencyLayoutTest::RunTest(const FString&)
{
    for (const int32 Cells : {7,8,9,10,11,12,13,14})
    {
        const Source::PlainAlarmLayout Layout{Cells};
        const int32 Heads = Layout.HeadCount();
        int32 GoalIndex = INDEX_NONE;
        int32 Trimmed = 0;
        int32 Remotes = 0;
        for (int32 I = 0; I < Heads; ++I)
        {
            const auto Optic = Source::UnitHead(Layout,I);
            const auto Unit = Source::UnitPlacement(Layout,I/2);
            if (I%2 == 0 && Unit.remote) ++Remotes;
            if (FMath::IsNearlyEqual(Optic.sourceIntensity,7.7f)) ++Trimmed;
            const FVector Aim = Cm(Optic.aim)-Cm(Optic.pivot);
            TestTrue(TEXT("The two authentic aims use 30-degree flood and 13-degree goal pitches"),
                FMath::IsNearlyEqual(Aim.Rotation().Pitch,Optic.goal ? -13. : -30.,.0001));
            if (Optic.goal)
            {
                GoalIndex = I;
                TestEqual(TEXT("Goal illuminates the far doorway on the centreline"),Optic.aim.z,Layout.Length());
                TestEqual(TEXT("Goal keeps its authored full illumination level"),Optic.sourceIntensity,50.f);
            }
        }
        TestTrue(TEXT("One goal head, two trimmed pools, remote units between the two real cabinets"),
            GoalIndex >= Heads-2 && Trimmed == 2 && Remotes == Heads/2-2);

        Source::PlainAlarmRig Alarm;
        Alarm.SetBuilt(true,false);
        TestEqual(TEXT("Armed pilots lit with emergency heads off"),Source::UnitDrive(Layout,Alarm,0).pilot,1.f);
        Alarm.Trip(Layout,false,IgnoreCue);
        AdvanceTo(Layout,Alarm,Layout.HeadStart(0,false)+.09f);
        TestTrue(TEXT("Ordinary half-rise is squared to one quarter"),
            FMath::IsNearlyEqual(Source::UnitDrive(Layout,Alarm,0).head,.25f,.00002f));
        if (GoalIndex == INDEX_NONE) return false;
        Source::PlainAlarmRig Reduced;
        Reduced.SetBuilt(true,false);
        Reduced.Trip(Layout,true,IgnoreCue);
        AdvanceTo(Layout,Reduced,.50f);
        TestTrue(TEXT("Reduced flashing uses half light at .50 seconds, including the goal emitter"),
            FMath::IsNearlyEqual(Source::UnitDrive(Layout,Reduced,GoalIndex).head,.50f,.00002f));
        Reduced.Rearm(Layout,true,IgnoreCue,true);
        AdvanceTo(Layout,Reduced,.25f);
        const auto Recovery = Source::UnitDrive(Layout,Reduced,GoalIndex);
        TestTrue(TEXT("Reduced reset crossfades head and pilot on their shared half-second timing"),
            FMath::IsNearlyEqual(Recovery.head,.50f,.00002f) && FMath::IsNearlyEqual(Recovery.pilot,.50f,.00002f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunEmergencyNativeTest,"FrontRooms.Run.Emergency.NativeFixtures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunEmergencyNativeTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!World || !GEngine) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!Owner) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocationAndRotation(FVector(500.,-900.,110.),FRotator(0.,90.,0.));

    Source::PlainCorridor Corridor;
    Corridor.axis = {1,0};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({I,3});
    const Source::PlainRoomFrame Frame(Corridor);
    const Source::PlainAlarmLayout Layout{Frame.cells};
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    FrontRoomsRunEmergency::FState Emergency;
    if (!TestTrue(TEXT("Build actual native cabinets, remote brackets, heads, beam and cookies"),
        Emergency.Build(*Owner,*Root,Frame,Parts))) return false;

    const auto Units = Emergency.GetUnits();
    if (!TestTrue(TEXT("Nine cells carry four twin-head units with two middle remotes"),
        Units.Num() == 4 && !Units[0].bRemote && Units[1].bRemote && Units[2].bRemote && !Units[3].bRemote)) return false;
    int32 Holds = 0, GoalCount = 0;
    const FrontRoomsRunEmergency::FHead* Goal = nullptr;
    for (const auto& Unit : Units)
    {
        const auto* Housing = Unit.Housing.Get();
        if (!TestTrue(TEXT("Exact cabinet/remote art and independent feed/pilot channels"),
            Housing && Housing->GetStaticMesh() && Housing->GetStaticMesh()->GetName().Contains(
                Unit.bRemote ? TEXT("ZL_RPLATE") : TEXT("Kit_EmergencyTwinHead")) &&
                Unit.Feed.IsValid() == !Unit.bRemote && Unit.Pilot.IsValid() == !Unit.bRemote)) return false;
        for (const auto& Head : Unit.Heads)
        {
            const auto* Lamp = Head.Lamp.Get();
            const auto* Light = Head.Light.Get();
            const FVector Pivot = Root->GetComponentTransform().TransformPosition(Cm(Frame.ToMap(Head.Source.pivot)));
            TestTrue(TEXT("Rotated room preserves authored trunnion pivot within .1 mm"),
                Lamp && Lamp->GetComponentLocation().Equals(Pivot,.01));
            if (!TestTrue(TEXT("Raster lamp, cookie, visible cone and native direct shadow light are instantiated"),
                Light && Head.Beam.IsValid() && Head.BeamRadiance.IsValid() && Head.Lens.IsValid() && Light->CastShadows))
                return false;
            TestFalse(TEXT("Emergency light is off while armed"),Light->GetVisibleFlag());
            TestTrue(TEXT("Both full Unity cone angles are converted to Unreal half angles"),
                FMath::IsNearlyEqual(Light->OuterConeAngle,Head.Source.outerFull*.5f) &&
                FMath::IsNearlyEqual(Light->InnerConeAngle,Head.Source.innerFull*.5f));
            const FVector Target = Root->GetComponentTransform().TransformPosition(Cm(Frame.ToMap(Head.Source.aim)));
            TestTrue(TEXT("Head lamp and direct spot share the source aim"),
                FVector::DotProduct(Light->GetForwardVector(), (Target-Pivot).GetSafeNormal()) > .999999);
            TestTrue(TEXT("Native spot emitter retains the sealed beam's .066m front anchor"),
                FMath::IsNearlyEqual(FVector::Dist(Pivot,Light->GetComponentLocation()),6.6,.01));
            if (Head.Source.goal) { Goal = &Head; ++GoalCount; }
            ++Holds;
        }
    }
    if (!TestTrue(TEXT("Eight authored lights are built and only one uses the goal core cookie"), Holds == 8 && GoalCount == 1))
        return false;

    Source::PlainAlarmRig Alarm;
    Alarm.SetBuilt(true,false);
    Alarm.Trip(Layout,false,IgnoreCue);
    AdvanceTo(Layout,Alarm,3.f);
    Emergency.Update(Layout,Alarm,Source::AlarmPoint{90.f,0.f,160.f});
    TestTrue(TEXT("A far viewpoint disables ordinary floods and preserves the mandatory goal head"),
        !Units[0].Heads[0].Light->GetVisibleFlag() && Goal->Light->GetVisibleFlag());
    TestTrue(TEXT("Goal maintains the original 50 source-unit intensity against its measured native unit conversion"),
        FMath::IsNearlyEqual(Goal->Light->Intensity,50.f*FrontRoomsRunEmergency::CandelaPerSourceUnit,.001f));

    auto* HaloMaterial = Optics::Load(Optics::EOptic::Soffit);
    auto* HaloMesh = HaloMaterial ? Optics::CreateMesh(*Owner,*HaloMaterial,Optics::EOptic::Soffit) : nullptr;
    if (!TestTrue(TEXT("Authored additive soffit asset is present"),HaloMesh && HaloMesh->GetNumTriangles(0)==2)) return false;
    const auto Halo = Optics::AttachHalo(*Owner,*Root,*HaloMesh,*HaloMaterial,FVector(0.,0.,290.),FRotator::ZeroRotator,Parts);
    if (!TestTrue(TEXT("Soffit glow is positioned 10mm below the shell"),Halo.Component.IsValid() &&
        Halo.Material.IsValid() && FMath::IsNearlyEqual(Halo.Component->GetRelativeLocation().Z,289.))) return false;
    Halo.Update(0.f,1.f);
    const FLinearColor Red = Halo.Material->K2_GetVectorParameterValue(TEXT("RunSoffitHaloRadiance"));
    TestTrue(TEXT("Red halo uses the native raw author peak .40/0/.0016"),
        Halo.Component->GetVisibleFlag() && Red.Equals(FLinearColor(.40f,0.f,.0016f),.00001f));
    Halo.Update(0.f,0.f);
    return TestFalse(TEXT("Soffit glow leaves no decal or visible proxy during a dark interval"),Halo.Component->GetVisibleFlag());
}

#endif
