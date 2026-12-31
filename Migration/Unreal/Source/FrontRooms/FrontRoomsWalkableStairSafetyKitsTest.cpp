#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsSafetyPlacardArt.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWalkableStairSafetyKitsTest, "FrontRooms.Stair.AuthoredGuards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWalkableStairSafetyKitsTest::RunTest(const FString& Parameters)
{
    using Geometry = frontrooms::migration::WalkableStairGeometry;
    using Kind = frontrooms::migration::StairColliderKind;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Guard test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AActor* Owner = World->SpawnActor<AActor>();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Owner || !Cube) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FFrontRoomsWalkableStairScene Stair;
    if (!TestTrue(TEXT("Build the normal campaign stair shell"), Stair.Build(*Owner, *Root, *Cube, FTransform::Identity, 2.9f)))
        return false;

    const struct FExpected
    {
        FName Tag;
        const TCHAR* Mesh;
        FVector Position, Forward;
        bool bWorn;
    } Expected[] = {
        {TEXT("FrontRooms.Stair.Guard.Flight1"), TEXT("Kit_StairGuard_Flight"), {174., 77., 0.}, FVector::ForwardVector, true},
        {TEXT("FrontRooms.Stair.Guard.Flight2"), TEXT("Kit_StairGuard_Flight"), {426., -77., -175.}, -FVector::ForwardVector, true},
        {TEXT("FrontRooms.Stair.Guard.ExitLanding"), TEXT("Kit_StairGuard_Landing_1540"), {170.5, -56., 0.}, FVector::ForwardVector, true},
        {TEXT("FrontRooms.Stair.Guard.TurnWell"), TEXT("Kit_StairGuard_Landing_420"), {429.5, 0., -175.}, FVector::ForwardVector, true},
        {TEXT("FrontRooms.Stair.Guard.Headroom"), TEXT("Kit_StairBarrier_2660"), {372., 0., -350.}, FVector::ForwardVector, false},
    };
    constexpr int32 ExpectedCount = static_cast<int32>(UE_ARRAY_COUNT(Expected));
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    const auto Kits = Meshes.FilterByPredicate([](const UStaticMeshComponent* Part)
        { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.SafetyKit")); });
    TestEqual(TEXT("There are exactly four original guards and one headroom barrier"), Kits.Num(), ExpectedCount);
    TArray<FVector> MountedPositions;
    for (const auto& Want : Expected)
    {
        const auto Match = Kits.FindByPredicate([&](const auto* Part) { return Part->ComponentHasTag(Want.Tag); });
        if (!TestNotNull(*Want.Tag.ToString(), Match ? *Match : nullptr)) continue;
        const auto* Part = *Match;
        MountedPositions.Add(Part->GetComponentLocation());
        const FString Name = FString::Printf(TEXT("%s_%s_LOD0"), Want.Mesh, Want.Mesh);
        TestTrue(TEXT("Exact authored mesh and pose, no extra physics or navigation"),
            Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == Name &&
            Part->GetRelativeLocation().Equals(Want.Position, .01) && Part->GetForwardVector().Equals(Want.Forward, .001) &&
            Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation() &&
            !Part->LightingChannels.bChannel0 && Part->LightingChannels.bChannel1);
        TSet<FName> Found;
        for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
            if (const auto* Material = Part->GetMaterial(Slot)) Found.Add(Material->GetFName());
        TestTrue(TEXT("Original steel/rail enamel and authored worn rail finish"),
            Found.Contains(TEXT("M_Stair_SteelEnamel")) && Found.Contains(TEXT("M_Stair_RailEnamel")) &&
            Found.Contains(TEXT("M_Stair_RailWorn")) == Want.bWorn);
    }

    const TInlineComponentArray<UBoxComponent*> OriginalBoxes(Owner);
    const auto ShellShapes = Geometry::Colliders(2.9f);
    TestEqual(TEXT("The original stair collision count is preserved"), OriginalBoxes.Num(), static_cast<int32>(ShellShapes.size()));
    const auto XYZ = [](frontrooms::migration::StairPoint P) { return FVector(P.z, P.x, P.y) * 100.; };
    int32 SafetyShapes = 0;
    for (const auto& Shape : ShellShapes)
    {
        if (Shape.kind != Kind::Guard && Shape.kind != Kind::Headroom) continue;
        ++SafetyShapes;
        const FVector Centre = XYZ(Shape.center);
        const FVector Across = (Shape.size.x < .1f ? FVector::RightVector : FVector::ForwardVector) * 8.;
        FHitResult Hit;
        const bool bHit = World->LineTraceSingleByChannel(Hit, Centre - Across, Centre + Across, ECC_Visibility);
        const auto* Box = Cast<UBoxComponent>(Hit.GetComponent());
        TestTrue(TEXT("Each source guard/headroom obstacle still has its original physical box"),
            bHit && Box && Box->GetOwner() == Owner && Box->GetRelativeLocation().Equals(Centre, .01) &&
            Box->GetUnscaledBoxExtent().Equals(XYZ(Shape.size) * .5, .01));
    }
    TestEqual(TEXT("Five independent physical obstructions"), SafetyShapes, 5);

    const TInlineComponentArray<UDynamicMeshComponent*> DynamicParts(Owner);
    const auto RescueFaces = DynamicParts.FilterByPredicate([](const UDynamicMeshComponent* Part)
        { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.RescueFace")); });
    TestEqual(TEXT("Both landings mount the authored rescue sign"), RescueFaces.Num(), 2);
    const auto* ExpectedPrint = FrontRoomsSafetyPlacardArt::StairRescue::Load(FrontRoomsPhoneText::Language());
    TestNotNull(TEXT("The original rescue face material loads"), ExpectedPrint);
    const FVector RescuePositions[]{{22.595, 88., 184.785}, {22.595, -88., -165.215}};
    for (const FVector& Position : RescuePositions)
    {
        const auto Match = RescueFaces.FindByPredicate([&](const auto* Face)
            { return Face->GetRelativeLocation().Equals(Position, .01); });
        if (!TestNotNull(TEXT("The rescue print is mounted above the original landing ID position"), Match ? *Match : nullptr)) continue;
        const auto* Face = *Match;
        const FBox Print = Face->Bounds.GetBox();
        TestTrue(TEXT("Sign uses original text, size and non-colliding face"),
            Face->GetMaterial(0) == ExpectedPrint && Face->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            !Face->CastShadow && FMath::IsNearlyEqual(Print.Max.X, Face->GetComponentLocation().X, .01) &&
            FVector(0., Print.GetSize().Y, Print.GetSize().Z).Equals(FVector(0., 46.99, 16.51), .01));
    }

    const FVector Delta = Stair.Rebase();
    for (const auto* Face : RescueFaces)
        TestTrue(TEXT("The rescue sign rebases with its landing"),
            Face->GetComponentLocation().Equals(Face->GetRelativeLocation() + Delta, .01));
    if (MountedPositions.Num() == ExpectedCount)
        for (int32 Index = 0; Index < ExpectedCount; ++Index)
        {
            const auto Part = Kits.FindByPredicate([&](const auto* Mesh) { return Mesh->ComponentHasTag(Expected[Index].Tag); });
            TestTrue(TEXT("Each source model rides the existing 3.5m rebase"),
                Part && Delta.Equals(FVector(0., 0., 350.), .01) &&
                (*Part)->GetComponentLocation().Equals(MountedPositions[Index] + Delta, .01));
        }
    Stair.Destroy(*Owner);
    for (const auto* Face : RescueFaces)
        TestFalse(TEXT("Retiring the stair unregisters its rescue signs"), Face->IsRegistered());
    Meshes.Reset();
    Owner->GetComponents(Meshes);
    TestFalse(TEXT("Retiring the shell removes its safety dressing"), Meshes.ContainsByPredicate([](const UStaticMeshComponent* Part)
        { return Part->ComponentHasTag(TEXT("FrontRooms.Stair.SafetyKit")); }));
    return !HasAnyErrors();
}
#endif
