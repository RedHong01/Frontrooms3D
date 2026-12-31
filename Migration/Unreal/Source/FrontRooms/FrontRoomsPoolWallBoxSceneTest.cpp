#include "FrontRoomsPoolWallBoxScene.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsTracedLight.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolWallBoxSceneTest, "FrontRooms.Pool.WallBoxScene",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolWallBoxSceneTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsPoolWallBoxScene;
    constexpr Source::Room Hall{{-9, 3}, 5, 8, 0.f, 5.4f};
    constexpr Source::StandIn StandIns[] = {
        {Source::StandInKind::Soffit, 7.5f, 1.5f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 6.f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 12.f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 18.f, 0.f, 15.f}
    };
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Scene 4 fixture test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Scene 4 fixture owner"), Owner)) return false;
    auto* RoomRoot = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(RoomRoot);
    RoomRoot->SetWorldLocationAndRotation(FVector(8050., -730., -190.), FRotator(0., 90., 0.));
    RoomRoot->RegisterComponent();
    const int32 InitialParts = Owner->GetInstanceComponents().Num();
    TOptional<FrontRoomsTracedLight::FPaintedForTest> Painted(InPlace);
    FState State;
    TArray<GridCoord> OwnerReads;
    const auto ReadCellLamp = [&OwnerReads](GridCoord Cell)
    {
        OwnerReads.Add(Cell);
        return ModuleLamp::Off;
    };
    if (!TestTrue(TEXT("Build real imported room wall boxes"), State.Build(*RoomRoot, Hall, StandIns, 2554, 3, ReadCellLamp)))
        return false;

    const auto Fixtures = State.GetFixtures();
    if (!TestEqual(TEXT("PC_Hall builds eight wall boxes"), Fixtures.Num(), 8)) return false;
    TestTrue(TEXT("Only cells in the room's owner chunk supply authored lamp modes across negative coordinates"),
        OwnerReads.Num() == 2 && OwnerReads[0] == GridCoord{-9, 4} && OwnerReads[1] == GridCoord{-9, 6} &&
        Fixtures[2].Up.Mode == Source::DefaultMode(2554, Fixtures[2].Placement.cell, Fixtures[2].Placement.up.salt, 3, ModuleLamp::Auto));
    TestEqual(TEXT("The owner registers only its three art components and two spots per mount"),
        Owner->GetInstanceComponents().Num() - InitialParts, 40);
    const auto& First = Fixtures[0];
    const auto& Opposite = Fixtures[4];
    if (!TestTrue(TEXT("The real lamp assets and independent spot components remain registered"),
        First.Housing.IsValid() && First.Lens.IsValid() && First.Glow.IsValid() &&
        First.Up.Light.IsValid() && First.Bounce.Light.IsValid() && Opposite.Up.Light.IsValid())) return false;

    const auto ExpectedMount = RoomRoot->GetComponentTransform().TransformPosition(FVector(437.5, 8., 340.));
    TestTrue(TEXT("The first authored bay follows the rotated and translated room basis"),
        First.Housing->GetComponentLocation().Equals(ExpectedMount, .01) &&
        First.Lens->GetComponentLocation().Equals(ExpectedMount, .01) &&
        Opposite.Housing->GetRelativeLocation().Equals(FVector(437.5, 1492., 340.), .01));
    TestTrue(TEXT("Both lens and LOD0 housing keep the imported model and required light-facing axis"),
        First.Housing->GetStaticMesh()->GetName() == TEXT("ZL_WALLBOX_Housing_L0") &&
        First.Lens->GetStaticMesh()->GetName() == TEXT("ZL_WALLBOX_Lens") &&
        First.Lens->GetRelativeRotation().Vector().Equals(FVector::RightVector) &&
        Opposite.Lens->GetRelativeRotation().Vector().Equals(-FVector::RightVector));
    TestTrue(TEXT("The original ceiling patch sits 2 mm under the ceiling at 4.8 times its base width"),
        First.Glow->GetStaticMesh() == FrontRoomsLampSpecialMaterials::LoadMesh(FrontRoomsLampSpecialMaterials::EPart::WallBoxGlow) &&
        First.Glow->GetRelativeLocation().Equals(FVector(437.5, 8., 539.8), .01) &&
        First.Glow->GetRelativeScale3D().Equals(FVector(4.8, 4.8, 1.), .0001));

    const auto* Up = First.Up.Light.Get();
    const auto* Bounce = First.Bounce.Light.Get();
    TestTrue(TEXT("Twin spots use authored angles in UE half-cone units, ranges, and unshadowed roles"),
        Up->OuterConeAngle == 55.f && Up->InnerConeAngle == 35.f && Up->AttenuationRadius == 1100.f && !Up->CastShadows &&
        Bounce->OuterConeAngle == 85.f && Bounce->InnerConeAngle == 65.f && Bounce->AttenuationRadius == 800.f && !Bounce->CastShadows &&
        Up->GetRelativeRotation().Vector().Equals(FVector(0., .5, .8660254), .0001) &&
        Bounce->GetRelativeRotation().Vector().Equals(FVector::DownVector, .0001));
    if (!TestTrue(TEXT("The HDR lens and ceiling drivers have real material instances"),
        First.LensDrive.IsValid() && First.GlowDrive.IsValid())) return false;
    const float SteadyIntensity = Up->Intensity;
    const float SteadyBounce = Bounce->Intensity;
    TestTrue(TEXT("Owner-chunk Off is a steady wall box and both real lights use the source-calibrated 7:3 intensity"),
        Up->IsVisible() && Bounce->IsVisible() && FMath::IsNearlyEqual(SteadyIntensity, 20.888f, .005f) &&
        FMath::IsNearlyEqual(SteadyIntensity * 3.f / 7.f, Bounce->Intensity, .0001f));

    const auto Steady = [](GridCoord) { return FDrive{}; };
    const FVector Outward = -First.Lens->GetForwardVector();
    const FVector Reference = Up->GetComponentLocation() + FVector::DownVector * 200.;
    const FMaterialParameterInfo LensDriveParameter(TEXT("TitleLensEmission"));
    FLinearColor NearEmission;
    TestTrue(TEXT("The original lens remains luminous with both direct spots active"),
        First.LensDrive->GetVectorParameterValue(LensDriveParameter, NearEmission) && NearEmission.GetMax() > 1.f);
    State.Tick(0.f, Steady, Reference + Outward * 1450.);
    TestTrue(TEXT("The 14.5 m Unity sample fades each beam from its own centre"),
        FMath::IsNearlyEqual(Up->Intensity / SteadyIntensity, .50f, .0001f) &&
        FMath::IsNearlyEqual(Bounce->Intensity / SteadyBounce, .1533333f, .0001f));
    State.Tick(0.f, Steady, Reference + Outward * 1700.);
    FLinearColor FarEmission;
    TestTrue(TEXT("At the 17 m Unity sample both lights are off and the lens remains at its normal glow"),
        !Up->IsVisible() && !Bounce->IsVisible() && Up->Intensity == 0.f && Bounce->Intensity == 0.f &&
        First.LensDrive->GetVectorParameterValue(LensDriveParameter, FarEmission) && FarEmission.Equals(NearEmission));
    State.Tick(0.f, Steady, Reference);
    TestTrue(TEXT("Coming back in range brings both spots back without a restrike"),
        First.Up.Hid.arc && First.Bounce.Hid.arc && FMath::IsNearlyEqual(Up->Intensity, SteadyIntensity) &&
        FMath::IsNearlyEqual(Bounce->Intensity, SteadyBounce));

    Painted.Reset();
    if (FrontRoomsTracedLight::IsLive())
    {
        State.Tick(0.f, Steady, Reference);
        TestTrue(TEXT("Traced light: the up beam has its own shadow and bounce, and the painted bounce and patch are dark"),
            Up->CastShadows && Up->IndirectLightingIntensity == 1.f && FMath::IsNearlyEqual(Up->Intensity, SteadyIntensity) &&
            Bounce->Intensity == 0.f && !First.Glow->IsVisible() && First.Bounce.Hid.arc);
    }
    Painted.Emplace();

    State.Tick(1.f, [](GridCoord)
    {
        FDrive Drive;
        Drive.Mains = .6f;
        return Drive;
    });
    TestTrue(TEXT("The source line dip cools both arcs while the 15% quartz remains on"),
        !First.Up.Hid.arc && !First.Bounce.Hid.arc && First.Up.Hid.cool == 7.f &&
        Up->IsVisible() && FMath::IsNearlyEqual(Up->Intensity, SteadyIntensity * .15f, .0001f));

    FLinearColor Lens;
    FLinearColor Glow;
    TestTrue(TEXT("The real lens and glow MIDs receive the quartz HDR tint from the same authored RGB"),
        First.LensDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")), Lens) &&
        First.GlowDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("LampGlowDrive")), Glow) &&
        FVector3f(Lens.R, Lens.G, Lens.B).Equals(FVector3f(.040642f, .029274f, .016571f), .0001f) &&
        FMath::IsNearlyEqual(Glow.R, Lens.R / 1.5f, .0001f));

    State.Tick(7.f, [](GridCoord) { return FDrive{}; });
    TestTrue(TEXT("The recovered line restrikes without skipping the cold start"),
        First.Up.Hid.arc && First.Up.Hid.warm == 0.f && FMath::IsNearlyEqual(Up->Intensity, SteadyIntensity * .15f, .0001f));
    State.Tick(12.f, [](GridCoord) { return FDrive{}; });
    TestTrue(TEXT("The warm-up runs on the native scene clock"),
        FMath::IsNearlyEqual(Up->Intensity, SteadyIntensity * .525f, .0001f));
    State.Tick(0.f, [](GridCoord)
    {
        FDrive Drive;
        Drive.ModeOverride = ModuleLamp::Dead;
        return Drive;
    });
    TestTrue(TEXT("An authored dead override turns off both spot components"),
        !Up->IsVisible() && !Bounce->IsVisible() && Up->Intensity == 0.f && Bounce->Intensity == 0.f);

    State.Reset();
    TestTrue(TEXT("Reset unregisters only the installed fixture components"),
        State.GetFixtures().IsEmpty() && Owner->GetInstanceComponents().Num() == InitialParts);
    return true;
}

#endif

