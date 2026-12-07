#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Mode.h"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;

    class FSP5ClosetVariantCheck final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5ClosetVariantCheck(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 30.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(TEXT("The normal SP5 standalone scene and walker were not ready for the closet check."));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker = Player ? Player->GetPawn<AFrontRoomsStructuresSP5Walker>() : nullptr;
            const auto* District = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            if (!Walker || !District || !Player->IsLocalController()) return false;

            const bool bToday = FCString::Stricmp(World->URL.GetOption(TEXT("SP5Closet="), TEXT("New")), TEXT("Today")) == 0;
            TInlineComponentArray<UInstancedStaticMeshComponent*> Kits(District);
            const auto HasKit = [&](const TCHAR* Name)
            {
                return Kits.ContainsByPredicate([&](const UInstancedStaticMeshComponent* Part)
                {
                    const UStaticMesh* Model = Part->GetStaticMesh();
                    return Model && Part->IsRegistered() && Part->GetInstanceCount() == 1 &&
                        Model->GetName().StartsWith(FString(Name) + TEXT("_"));
                });
            };
            Test.TestTrue(TEXT("Both closet variants keep the source janitor cart"),
                HasKit(TEXT("Kit_JanitorCart")));
            Test.TestTrue(TEXT("The three NEW fittings and the new rubber wedge are mounted only in NEW"),
                HasKit(TEXT("Kit_MopRack")) == !bToday && HasKit(TEXT("Kit_MopSink")) == !bToday &&
                HasKit(TEXT("Kit_FloorMachine")) == !bToday && HasKit(TEXT("Kit_DoorWedge")) == !bToday);

            const FCollisionQueryParams Queries(SCENE_QUERY_STAT(SP5ClosetProbe), false, Walker);
            const FTransform Anchor = District->GetActorTransform();
            const auto At = [&](Source::Vec3 Local){ return Anchor.TransformPosition(ToWorld(Local)); };
            const auto Blocks = [&](Source::Vec3 Local)
            {
                return World->OverlapBlockingTestByChannel(At(Local), FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeSphere(3.f), Queries);
            };
            Test.TestTrue(TEXT("NEW adds the source sidecar sink/machine blockers; TODAY leaves those points empty"),
                Blocks({-4.115f, .127f, 2.61f}) == !bToday && Blocks({-4.14f, .24f, .40f}) == !bToday);
            Test.TestTrue(TEXT("Both modes keep the cart blocker and the open door slab"),
                Blocks({-3.6f, .485f, 1.2f}) && Blocks({-1.98f, 1.f, 2.4f}));

            const auto* Capsule = Walker->GetCapsuleComponent();
            const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
            const auto Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
            const float Height = (HalfHeight + 2.2f) * .01f;
            FHitResult Hit;
            Test.TestFalse(TEXT("The actual walker capsule clears the original closet opening and enters the room in both variants"),
                World->SweepSingleByChannel(Hit, At({-1.10f, Height, 1.88f}), At({-2.96f, Height, 1.88f}),
                    FQuat::Identity, ECC_Pawn, Body, Queries));

            TInlineComponentArray<UDynamicMeshComponent*> Draws(District);
            const auto* Wedge = Draws.FindByPredicate([](const UDynamicMeshComponent* Part)
                { return Part->GetName().StartsWith(TEXT("SP5ClosetTodayWedge")); });
            Test.TestTrue(TEXT("The greybox wedge is present only in the scoped TODAY build"), (Wedge != nullptr) == bToday);
            if (Wedge)
            {
                const auto Bound = (*Wedge)->Bounds.GetBox();
                const auto* Material = (*Wedge)->GetMaterial(0);
                Test.TestTrue(TEXT("The original 8 x 4 x 14 cm stand-in has its authored pose, material and has no collision"),
                    (*Wedge)->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                    Bound.GetSize().Equals(FVector(14., 8., 4.), .001) &&
                    Bound.GetCenter().Equals(At({-2.4f, .02f, 2.3f}), .001) &&
                    Material && Material->GetFName() == FName(TEXT("M_SP5ClosetTodayWedge")));
            }
            const auto* Board = District->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.PlacardBoard"));
            const auto* BodyInk = District->FindComponentByTag<UWidgetComponent>(TEXT("SP5Sign.PlacardBody"));
            const auto Text = BodyInk ? BodyInk->GetSlateWidget() : nullptr;
            Test.TestTrue(TEXT("The matching original comparison board has its own height and source line count"),
                Board && FMath::IsNearlyEqual(Board->CalcBounds(Board->GetComponentTransform()).GetBox().GetSize().Z,
                    bToday ? 138.5 : 125.3, .02) && Text && Text->GetChildren()->Num() == (bToday ? 51 : 48));
            Test.AddInfo(FString::Printf(TEXT("Live SP5 closet %s, %d authored kits, %d scene colliders."),
                bToday ? TEXT("TODAY") : TEXT("NEW"), Mode->GetScene().MountedKits(), Mode->GetScene().StaticCollisionCount()));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5ClosetVariantTest, "FrontRooms.Structures.SP5.ClosetVariant",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5ClosetVariantTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP5ClosetVariantCheck(*this));
    return true;
}

#endif
