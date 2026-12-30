#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsWalkableStairScene.h"
#include "FrontRoomsVestibuleScene.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWalkableStairLightingTest, "FrontRooms.Stair.AuthoredFixtures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWalkableStairLightingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Stair lighting test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Owner = World->SpawnActor<AActor>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Stair owner"), Owner) || !TestNotNull(TEXT("Base stair mesh"), Cube)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FFrontRoomsWalkableStairScene Stair;
    if (!TestTrue(TEXT("Gameplay staircase and both doors build"), Stair.Build(*Owner, *Root, *Cube, FTransform::Identity, 2.9f)))
        return false;
    ON_SCOPE_EXIT { Stair.Destroy(*Owner); };

    TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    TInlineComponentArray<USpotLightComponent*> Spots(Owner);
    TInlineComponentArray<UDynamicMeshComponent*> Procedural(Owner);
    struct FExpectedFixture
    {
        FName Tag;
        FVector Mount, SpotCentre, SpotAxis, Aim;
        float LensGain;
    };
    const FExpectedFixture Expected[] =
    {
        {TEXT("FrontRooms.Stair.Wrap.Exit"), {97, 0, 330}, {97, 0, 321}, FVector::RightVector, FVector::DownVector, 1.f},
        {TEXT("FrontRooms.Stair.Wrap.Turn"), {500, 133, 80}, {500, 124, 80}, FVector::ForwardVector,
            FVector(.1, -.45, -1).GetSafeNormal(), 1.f},
        {TEXT("FrontRooms.Stair.Wrap.Far"), {140, 0, -21}, {140, 0, -30}, FVector::RightVector,
            FRotator(-65, 0, 0).Vector(), .35f}
    };

    const auto ReadEmission = [](const UStaticMeshComponent& Part, FLinearColor& Color)
    {
        for (int32 Index = 0; Index < Part.GetNumMaterials(); ++Index)
            if (const auto* Material = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Index)); Material &&
                Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("StairEmission")), Color)) return true;
        return false;
    };
    const FLinearColor WrapPeak = FLinearColor(1.f, .97f, .92f) * 2.4f;
    for (const auto& Fixture : Expected)
    {
        const auto* Mesh = Meshes.FindByPredicate([&](const auto* Part) { return Part->ComponentHasTag(Fixture.Tag); });
        if (!TestTrue(TEXT("Each of the three source positions has an authored wrap"), Mesh && *Mesh)) return false;
        const auto* Part = *Mesh;
        TestTrue(TEXT("Wrap is imported LOD0 art with the original mounting position and long axis"),
            Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("Kit_WrapFixture_4ft_Kit_WrapFixture_4ft_LOD0") &&
            Part->GetRelativeLocation().Equals(Fixture.Mount, .01) &&
            Part->GetRelativeRotation().RotateVector(FVector::RightVector).Equals(Fixture.SpotAxis, .001) &&
            Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        FLinearColor Emission = FLinearColor::Black;
        TestTrue(TEXT("The authored wrap lens has the correct driven HDR color"),
            ReadEmission(*Part, Emission) && Emission.Equals(WrapPeak * Fixture.LensGain, .001f));

        for (const float End : {-30.f, 30.f})
        {
            const FVector Position = Fixture.SpotCentre + Fixture.SpotAxis * End;
            const auto* Lamp = Spots.FindByPredicate([&](const auto* Spot) {
                return Spot->ComponentHasTag(Fixture.Tag) && Spot->GetRelativeLocation().Equals(Position, .01);
            });
            if (!TestTrue(TEXT("Both desktop cones are 60 cm apart along the authored mount"), Lamp && *Lamp)) return false;
            const auto* Spot = *Lamp;
            TestTrue(TEXT("Source cone faces the landing with its shadows isolated from map lamps"),
                Spot->GetRelativeRotation().Vector().Equals(Fixture.Aim, .001) &&
                FMath::IsNearlyEqual(Spot->AttenuationRadius, 560.f) &&
                FMath::IsNearlyEqual(Spot->InnerConeAngle, 60.f) && FMath::IsNearlyEqual(Spot->OuterConeAngle, 85.f) &&
                Spot->CastShadows && !Spot->LightingChannels.bChannel0 && Spot->LightingChannels.bChannel1 && Spot->Intensity > 0.f);
        }
    }
    TestEqual(TEXT("No bare duplicate spots or extra emergency spotlights"), Spots.Num(), 6);

    const auto Cabinets = Meshes.FilterByPredicate([](const auto* Part) { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.Emergency.Cabinet")); });
    TestEqual(TEXT("Both door landings have a twin-head cabinet"), Cabinets.Num(), 2);
    const auto Yokes = Meshes.FilterByPredicate([](const auto* Part) { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.Emergency.Yoke")); });
    TestEqual(TEXT("All emergency lamp yokes are mounted"), Yokes.Num(), 4);
    const auto Heads = Meshes.FilterByPredicate([](const auto* Part) { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.Emergency.Head")); });
    TestEqual(TEXT("All emergency reflector heads are mounted"), Heads.Num(), 4);
    TestEqual(TEXT("Each cabinet has a fabricated EMT run and coupling"),
        Procedural.FilterByPredicate([](const auto* Part) {
            return Part->ComponentHasTag(TEXT("FrontRooms.Stair.Emergency.Emt")) && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
        }).Num(), 4);
    for (const auto* Cabinet : Cabinets)
    {
        const FVector P = Cabinet->GetRelativeLocation();
        FLinearColor Pilot = FLinearColor::Black;
        TestTrue(TEXT("LED installation uses the two source landing heights and the powered red pilot"),
            Cabinet->GetStaticMesh() && Cabinet->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_EmergencyTwinHead_")) &&
            FMath::IsNearlyEqual(P.X, 72., .01) && FMath::IsNearlyEqual(P.Y, -133., .01) &&
            (FMath::IsNearlyEqual(P.Z, 225., .01) || FMath::IsNearlyEqual(P.Z, -125., .01)) &&
            ReadEmission(*Cabinet, Pilot) && Pilot.Equals(FLinearColor(1.f, .08f, .04f) * 1.4f, .001f));
    }

    Stair.SetLampLevel(.5f);
    for (const auto* Spot : Spots)
        TestTrue(TEXT("All six spots follow the shared power level"), FMath::IsNearlyEqual(Spot->Intensity, FrontRoomsPhotometry::SpotLumens(1.1f, 85.f), .001f));
    for (const auto* Cabinet : Cabinets)
    {
        FLinearColor Pilot = FLinearColor::White;
        TestTrue(TEXT("Emergency AC pilot is dark below the source threshold"),
            ReadEmission(*Cabinet, Pilot) && FMath::IsNearlyZero(Pilot.R));
    }
    Stair.SetLampLevel(0.f);
    for (const auto* Spot : Spots)
        TestTrue(TEXT("No light while the stair circuit is shut off"), !Spot->IsVisible() && FMath::IsNearlyZero(Spot->Intensity));
    TestTrue(TEXT("Structural transition can rebase the installed lighting with its stair shell"),
        Stair.Rebase().Equals(FVector(0, 0, 350), .01));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsVestibuleLightingTest, "FrontRooms.Stair.AuthoredVestibuleFixtures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsVestibuleLightingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Vestibule lighting test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Vestibule owner"), Owner) || !TestNotNull(TEXT("Base vestibule mesh"), Cube)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FFrontRoomsVestibuleScene Scene;
    if (!TestTrue(TEXT("Actual C22 fallback builds"), Scene.Build(*Owner, *Root, *Cube, FTransform::Identity))) return false;
    ON_SCOPE_EXIT { Scene.Destroy(*Owner); };

    const TInlineComponentArray<UDynamicMeshComponent*> DynamicParts(Owner);
    const auto RescueFaces = DynamicParts.FilterByPredicate([](const UDynamicMeshComponent* Part)
        { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.RescueFace")); });
    TestEqual(TEXT("C22 mounts a single rescue sign at its south door"), RescueFaces.Num(), 1);
    if (RescueFaces.Num() == 1)
        TestTrue(TEXT("C22 rescue sign is on the authored south wall above its ID plate"),
            RescueFaces[0]->GetRelativeLocation().Equals(FVector(-127.405, 88., 184.785), .01) &&
            RescueFaces[0]->GetMaterial(0) != nullptr);

    const FName Tag(TEXT("FrontRooms.Vestibule.Wrap"));
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    const auto* Wrap = Meshes.FindByPredicate([Tag](const auto* Part) { return Part->ComponentHasTag(Tag); });
    if (!TestTrue(TEXT("C22 uses the actual 4 ft wrap"), Wrap && *Wrap)) return false;
    TestTrue(TEXT("Wrap on the ceiling of X"),
        (*Wrap)->GetStaticMesh() && (*Wrap)->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_WrapFixture_4ft_")) &&
        (*Wrap)->GetRelativeLocation().Equals(FVector(0, 0, 240), .01));
    const auto* Cabinet = Meshes.FindByPredicate([](const auto* Part) { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.Emergency.Cabinet")); });
    TestTrue(TEXT("C22 twin-head unit is installed at the original wall position"),
        Cabinet && *Cabinet && (*Cabinet)->GetRelativeLocation().Equals(FVector(-95, -133, 198), .01));
    TInlineComponentArray<USpotLightComponent*> Spots(Owner);
    TestEqual(TEXT("Desktop vestibule only has the two spots on its wraparound"), Spots.Num(), 2);
    for (auto* Spot : Spots)
        TestTrue(TEXT("C22 light positions and range"),
            Spot->ComponentHasTag(Tag) && FMath::IsNearlyEqual(Spot->AttenuationRadius, 420.f) &&
            FMath::IsNearlyEqual(FMath::Abs(Spot->GetRelativeLocation().Y), 30.) &&
            FMath::IsNearlyEqual(Spot->GetRelativeLocation().Z, 231.));
    Scene.SetLampGain(0.f);
    for (auto* Spot : Spots) TestTrue(TEXT("C22 blackout gates both replacement lights"), !Spot->IsVisible());
    Scene.SetLampGain(1.f);
    for (auto* Spot : Spots) TestTrue(TEXT("C22 regain restores both replacement lights"), Spot->IsVisible() && Spot->Intensity > 0.f);
    return true;
}

#endif
