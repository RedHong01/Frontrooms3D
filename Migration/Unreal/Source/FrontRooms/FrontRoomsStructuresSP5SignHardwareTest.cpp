#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Scene.h"
#include "FrontRoomsStructuresSP5SignHardware.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5SignHardware, "FrontRooms.Structures.SP5.SignHardware",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP5SignHardware::RunTest(const FString&)
{
    namespace Hardware = FrontRoomsStructuresSP5SignHardware;
    auto* World = GEngine ? UWorld::CreateWorld(EWorldType::Game, false) : nullptr;
    if (!TestNotNull(TEXT("The real SP5 assembly has a physics world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FrontRoomsStructuresSP5::FScene Scene;
    if (!TestTrue(TEXT("The normal SP5 scene mounts all signs with the source default variant"), Scene.Build(*World)))
        return false;
    ON_SCOPE_EXIT { Scene.Reset(); };
    const auto* Owner = Scene.GetSceneActor();
    const auto Anchors = Hardware::FindAnchors(*Owner);
    auto* Panel = Owner->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.PlacardBoard"));
    auto* Blade = Owner->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.BladeBoard"));
    if (!TestTrue(TEXT("The placard and two blade text anchors are available before UI decoration"),
        Panel && Blade && Anchors.Placard && Anchors.BladeFront && Anchors.BladeBack))
        return false;
    bool bOk = TestTrue(TEXT("The NEW placard top and its depth-tested text frame face into the corridor"),
        Anchors.Placard->GetComponentLocation().Equals(FVector(356.8, 136., 197.9), .01) &&
        Anchors.Placard->GetForwardVector().Equals(FVector::RightVector, .00001) &&
        Panel->GetAttachParent() == Anchors.Placard && Panel->GetMaterial(0)->GetFName() == TEXT("M_HubPanel"));

    const auto PanelBounds = Panel->CalcBounds(Panel->GetComponentTransform()).GetBox();
    bOk &= TestTrue(TEXT("The original NEW plate is 120 cm wide, 125.3 cm high, 3 cm thick and blocks pawn queries"),
        PanelBounds.GetSize().Equals(FVector(120., 3., 125.3), .02) && !Panel->CastShadow &&
        Panel->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block && Scene.StaticCollisionCount() == 119);
    FHitResult Hit;
    bOk &= TestTrue(TEXT("The thin placard is struck at the original 136.5 cm wall-side face"),
        Panel->LineTraceComponent(Hit, FVector(356.8, 120., 150.), FVector(356.8, 145., 150.), FCollisionQueryParams{}) &&
        FMath::IsNearlyEqual(Hit.ImpactPoint.Y, 136.5, .15));

    bOk &= TestTrue(TEXT("The unblocked blade has original bottom, depth and two opposing face frames"),
        Blade->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Blade->CastShadow &&
        Blade->CalcBounds(Blade->GetComponentTransform()).GetBox().GetSize().Equals(FVector(3., 120., 18.44), .02) &&
        Anchors.BladeFront->GetComponentLocation().Equals(FVector(383.25, 77., 217.84625), .02) &&
        Anchors.BladeBack->GetComponentLocation().Equals(FVector(386.25, 77., 217.84625), .02) &&
        Anchors.BladeFront->GetForwardVector().Equals(FVector::ForwardVector, .00001) &&
        Anchors.BladeBack->GetForwardVector().Equals(-FVector::ForwardVector, .00001));

    TInlineComponentArray<UStaticMeshComponent*> Components;
    Owner->GetComponents(Components);
    int32 Posts = 0, Stays = 0;
    for (auto* Part : Components)
    {
        if (Part->ComponentHasTag(TEXT("SP5Sign.PlacardPost")))
        {
            ++Posts;
            const auto Bounds = Part->CalcBounds(Part->GetComponentTransform()).GetBox();
            bOk &= TestTrue(TEXT("A source placard post reaches the slope datum without a collision body"),
                Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->CastShadow &&
                Part->GetMaterial(0)->GetFName() == TEXT("M_HubPost") &&
                Bounds.GetSize().Equals(FVector(4., 4., 79.7), .02) && FMath::IsNearlyEqual(Bounds.Min.Z, -7.1, .02));
        }
        if (Part->ComponentHasTag(TEXT("SP5Sign.BladeStandoff")))
        {
            ++Stays;
            const auto Bounds = Part->CalcBounds(Part->GetComponentTransform()).GetBox();
            bOk &= TestTrue(TEXT("An original blade standoff reaches its east wall without collision or shadow"),
                Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CastShadow &&
                Part->GetMaterial(0)->GetFName() == TEXT("M_HubPost") &&
                Bounds.GetSize().Equals(FVector(1.8, 5.4, 3.), .02) &&
                FMath::IsNearlyEqual(Bounds.Max.Y, 142.2, .02));
        }
    }
    bOk &= TestTrue(TEXT("Both original sign support pairs mount"), Posts == 2 && Stays == 2);

    const FVector MarkPositions[] =
    {
        FVector(600., 130., 102.5), FVector(945., 130., 115.),
        FVector(1350., 0., 181.25), FVector(3280., 150., -160.)
    };
    UStaticMeshComponent* Lines[4]{};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkPositions); ++Index)
    {
        const auto* Mark = Anchors.Marks[Index];
        if (!TestTrue(TEXT("The exact source mark root starts hidden at its authored anchor"), Mark &&
            Mark->GetComponentLocation().Equals(MarkPositions[Index], .02) && !Mark->IsVisible())) return false;
        for (USceneComponent* Child : Mark->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("SP5Sign.MarkLine"))) Lines[Index] = Cast<UStaticMeshComponent>(Child);
        const auto* Line = Lines[Index];
        if (!TestTrue(TEXT("Each yellow 50-cm plumb line is right under its mark and initially hidden"),
            Line && !Line->IsVisible() && !Line->CastShadow &&
            Line->GetRelativeLocation().Equals(FVector(0., 0., -25.), .01) &&
            Line->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            Line->CalcBounds(Line->GetComponentTransform()).GetBox().GetSize().Equals(FVector(1., 1., 50.), .02) &&
            Line->GetMaterial(0)->GetFName() == TEXT("M_KitRowGaugeAccent"))) return false;
    }
    Hardware::SetMetricsVisible(*Owner, true);
    for (const auto* Line : Lines)
        bOk &= TestTrue(TEXT("The gallery state adapter can reveal the mark subtree"), Line->IsVisible());
    Hardware::SetMetricsVisible(*Owner, false);
    for (const auto* Line : Lines)
        bOk &= TestFalse(TEXT("The same adapter hides the mark subtree again"), Line->IsVisible());

    auto* Today = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("The alternate source layout can be mounted independently"), Today)) return false;
    auto* TodayRoot = NewObject<USceneComponent>(Today);
    Today->AddInstanceComponent(TodayRoot);
    Today->SetRootComponent(TodayRoot);
    TodayRoot->SetMobility(EComponentMobility::Static);
    TodayRoot->RegisterComponent();
    if (!TestTrue(TEXT("TODAY builds its separate authored height"), Hardware::Build(*Today, *TodayRoot, Hardware::EVariant::Today)))
        return false;
    auto* TodayPanel = Today->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.PlacardBoard"));
    bOk &= TestTrue(TEXT("The TODAY placard has the same top edge and is 138.5 cm high"),
        TodayPanel && TodayPanel->CalcBounds(TodayPanel->GetComponentTransform()).GetBox().GetSize().Equals(FVector(120., 3., 138.5), .02) &&
        Hardware::FindAnchors(*Today).Placard->GetComponentLocation().Equals(Anchors.Placard->GetComponentLocation(), .01));
    return bOk;
}

#endif
