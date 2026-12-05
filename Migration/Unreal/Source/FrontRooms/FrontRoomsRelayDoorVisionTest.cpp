#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsDoorVision.hpp"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDoorVisionTest, "FrontRooms.Doors.RelayVisionLite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayDoorVisionTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::reception_door;
    namespace Vision = frontrooms::migration::door_vision;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door vision test world"), World)) return false;

    const auto Spawn = [&](EFrontRoomsDoorFinish Finish, double Y, float Top = RegularTopCm)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
            FTransform(FRotator(0., Y > 0. ? 19. : 0., 0.), FVector(0., Y, 0.)), Params);
        if (Door) Door->InitializeDoor({}, nullptr, {}, Finish, Top);
        return Door;
    };
    const auto CheckLeaf = [&](AFrontRoomsStreamedDoor& Door, const LiteRect& Rect)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Door);
        auto* Found = Parts.FindByPredicate([](const auto* Part) { return Part->GetFName() == TEXT("LeafMesh"); });
        if (!TestNotNull(TEXT("The real imported leaf owns the glass position"), Found ? *Found : nullptr)) return;
        auto* Leaf = *Found;
        const double MidAlong = (Rect.left + Rect.right) * .5;
        const double MidHeight = (Rect.bottom + Rect.top) * .5;
        const auto Trace = [&](double Along, double Side)
        {
            const auto Frame = Leaf->GetComponentTransform();
            const FVector Centre = Frame.TransformPosition(FVector(Along, 0., MidHeight));
            const FVector Offset = Frame.GetUnitAxis(EAxis::Y) * (40. * Side);
            FHitResult Hit;
            World->LineTraceSingleByChannel(Hit, Centre + Offset, Centre - Offset, ECC_Visibility);
            return Hit;
        };
        const FHitResult Pane = Trace(MidAlong, 1.);
        const FHitResult Reverse = Trace(MidAlong, -1.);
        const FHitResult Rim = Trace(Rect.left + .5, 1.);
        TestTrue(TEXT("The solid box still blocks rays from either physical side of the pane"),
            Pane.GetActor() == &Door && Reverse.GetActor() == &Door && Rim.GetActor() == &Door);
        TestTrue(TEXT("Only the player policy grants vision through the authored pane in both directions"),
            Door.PassesPlayerVisionLite(Pane.GetComponent(), Pane.ImpactPoint) &&
            Door.PassesPlayerVisionLite(Reverse.GetComponent(), Reverse.ImpactPoint));
        TestFalse(TEXT("The 10 mm rim stays opaque"), Door.PassesPlayerVisionLite(Rim.GetComponent(), Rim.ImpactPoint));
        TestFalse(TEXT("The decoration mesh cannot stand in for the owning solid leaf collider"),
            Door.PassesPlayerVisionLite(Leaf, Pane.ImpactPoint));
        TestEqual(TEXT("An intersection with the lited leaf contributes nine even at its opaque rim"),
            Vision::OpeningCost(Door.IsVisionLiteLeaf(Rim.GetComponent()), Door.IsLogicallyOpen()), 9.f);
    };

    auto* const Veneer = Spawn(EFrontRoomsDoorFinish::Office, 0.);
    auto* const Steel = Spawn(EFrontRoomsDoorFinish::BackOfHouse, 500.);
    auto* const Tall = Spawn(EFrontRoomsDoorFinish::Reception, 1000., TallTopCm);
    auto* const Exit = Spawn(EFrontRoomsDoorFinish::Lobby, 1500.);
    if (!TestTrue(TEXT("The main authored door families can be spawned"), Veneer && Steel && Tall && Exit))
    {
        World->DestroyWorld(false);
        return false;
    }

    CheckLeaf(*Veneer, Vision::Ordinary);
    CheckLeaf(*Steel, Vision::Ordinary);
    CheckLeaf(*Tall, GlassRect(TallTopCm));
    FFrontRoomsExitEnvironment Art;
    if (TestTrue(TEXT("The running classic EXIT dresses its original steel leaf"), Exit->UseExitAppearance(Art)))
        CheckLeaf(*Exit, Vision::Exit);

    TestTrue(TEXT("The office steel frame still has a wood leaf, while an unlocked BH leaf uses the steel break family"),
        !Veneer->UsesSteelBreakFamily() && !Steel->IsOpeningLocked() && Steel->UsesSteelBreakFamily());
    TestTrue(TEXT("An ordinary open command can be logically open before its leaf physically rotates"),
        Veneer->TryLegacyUse(Veneer->GetActorLocation() + FVector(40., -80., 0.), false) &&
        Veneer->IsLogicallyOpen() && !Veneer->IsPassable());
    TestEqual(TEXT("A logically-open lited leaf does not muffle the seen Relay"),
        Vision::OpeningCost(true, Veneer->IsLogicallyOpen()), 0.f);

    World->DestroyWorld(false);
    return true;
}

#endif
