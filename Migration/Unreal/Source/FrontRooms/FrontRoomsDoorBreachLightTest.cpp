#include "FrontRoomsDoorBreachLight.h"
#include "FrontRoomsPhotometry.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorBreachLightTest, "FrontRooms.Doors.BreachLight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorBreachLightTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsDoorBreachLight;
    TestEqual(TEXT("Light starts at D1"), Evaluate(1, 1.f), 0.f);
    TestEqual(TEXT("D1 closed level"), Evaluate(2, 1.f), .18f, .00001f);
    TestEqual(TEXT("D2 closed level"), Evaluate(3, 1.f), .35f, .00001f);
    TestEqual(TEXT("A kept torn leaf retains the same closed level"), Evaluate(4, 1.f), .35f, .00001f);
    TestEqual(TEXT("A live break starts at its actual preceding closed stage"), Evaluate(2, 1.f, 0.f), .18f, .00001f);
    TestEqual(TEXT("Halfway through the 50ms rise"), Evaluate(3, 1.f, .025f), .675f, .00001f);
    TestEqual(TEXT("Peak on the flare plateau"), Evaluate(3, 1.f, .20f), 1.f, .00001f);
    TestEqual(TEXT("Halfway through fade from absolute .30 seconds"), Evaluate(3, 1.f, .80f), .50f, .00001f);
    TestEqual(TEXT("The flare is gone at rest"), Evaluate(3, 1.f, 1.30f), 0.f, .00001f);
    TestEqual(TEXT("Far room lamp scales the whole envelope"), Evaluate(3, .40f, .80f), .20f, .00001f);
    TestEqual(TEXT("A dead far room contributes zero even at flare peak"), Evaluate(3, 0.f, .20f), 0.f);
    TestFalse(TEXT("The original light stays off at its visibility threshold"), IsActive(.001f));
    TestEqual(TEXT("Peak matches the calibrated center candela"), FullBreachCandela(), 6.f * FrontRoomsPhotometry::CandelaPerUnityIntensity, .001f);

    for (const float Side : {-1.f, 1.f})
    {
        const FTransform Pose = LocalTransform(Side);
        TestTrue(TEXT("The emitter stays behind its fixed frame on either strike side"),
            Pose.GetLocation().Equals(FVector(75., -120. * Side, 125.), 1.e-6));
        TestTrue(TEXT("It aims ahead, down and through the gap with the same mirrored depth"),
            Pose.GetRotation().GetForwardVector().Equals(FVector(17., 120. * Side, -15.).GetSafeNormal(), 1.e-6));
    }

#if PLATFORM_DESKTOP
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Breach light fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Breach light owner"), Owner)) return false;
    auto* Frame = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Frame);
    Frame->RegisterComponent();
    auto* Light = Create(*Owner, *Frame, -1.f);
    if (!TestNotNull(TEXT("Desktop creates a native spotlight"), Light)) return false;
    TestTrue(TEXT("The light is registered, shadowed and stays on the fixed frame"),
        Light->IsRegistered() && Light->CastShadows && Light->GetAttachParent() == Frame);
    TestTrue(TEXT("Unity full cones are represented as Unreal half angles in candela mode"),
        Light->GetLightUnits() == ELightUnits::Candelas && Light->bUseInverseSquaredFalloff &&
        Light->InnerConeAngle == 20.f && Light->OuterConeAngle == 37.5f && Light->AttenuationRadius == 500.f);
    TestFalse(TEXT("The component starts with no light"), Light->IsVisible());
    Apply(*Light, Evaluate(3, .5f, .1f));
    TestTrue(TEXT("Native light applies the far-room scale at the peak"),
        Light->IsVisible() && FMath::IsNearlyEqual(Light->Intensity, 3.f * FrontRoomsPhotometry::CandelaPerUnityIntensity, .001f));
    Apply(*Light, Evaluate(3, 0.f, .1f));
    TestTrue(TEXT("When the far-room source goes dark so does the component"),
        !Light->IsVisible() && Light->Intensity == 0.f);
#endif
    return true;
}

#endif