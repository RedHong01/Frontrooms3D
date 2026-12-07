#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP5Mode.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;
    using Source::Vec3;

    class FTodayDry final : public IAutomationLatentCommand
    {
    public:
        explicit FTodayDry(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            const AActor* Actor = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
            if (!Actor || !Pawn || Player->GetViewTarget() != Pawn)
            {
                if (FPlatformTime::Seconds() < Deadline) return false;
                Test.AddError(TEXT("SP5 TODAY needs the real Run map and possessed walker."));
                return true;
            }
            if (!Test.TestTrue(TEXT("Standalone gallery URL selects the original TODAY scene"),
                FrontRoomsStructuresGallery::AssetsToday(*World))) return true;

            TInlineComponentArray<UBoxComponent*> Boxes(Actor);
            TInlineComponentArray<UDynamicMeshComponent*> Meshes(Actor);
            const auto OwnsBody = [&](Vec3 Centre, Vec3 Size)
            {
                return Boxes.ContainsByPredicate([&](const UBoxComponent* Box)
                {
                    return Box->IsRegistered() && Box->GetName().StartsWith(TEXT("DrySolid")) &&
                        Box->GetRelativeLocation().Equals(ToWorld(Centre), .05) &&
                        (Box->GetUnscaledBoxExtent() * 2.).Equals(ToWorld(Size), .05);
                });
            };
            const auto Trace = [&](Vec3 From, Vec3 To)
            {
                FHitResult Hit;
                const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP5SourceToday), false, Pawn);
                return World->LineTraceSingleByChannel(Hit, ToWorld(From), ToWorld(To), ECC_Pawn, Query) &&
                    Hit.GetActor() == Actor;
            };
            const auto Uses = [&](const TCHAR* Group, const TCHAR* Material, EBlendMode Blend = BLEND_Opaque)
            {
                return Meshes.ContainsByPredicate([&](const UDynamicMeshComponent* Mesh)
                {
                    if (!Mesh->IsRegistered() || !Mesh->GetName().StartsWith(Group)) return false;
                    bool bDraws = false;
                    Mesh->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Data)
                    {
                        const auto* IDs = Data.Attributes()->GetMaterialID();
                        for (const int32 Triangle : Data.TriangleIndicesItr())
                        {
                            const UMaterialInterface* Slot = Mesh->GetMaterial(IDs->GetValue(Triangle));
                            if (Slot && Slot->GetFName() == FName(Material) && Slot->GetBlendMode() == Blend)
                            {
                                bDraws = true;
                                return;
                            }
                        }
                    });
                    return bDraws;
                });
            };

            Test.TestEqual(TEXT("TODAY mounts all 12 original source kits"), Mode->GetScene().MountedKits(), 12);
            Test.TestEqual(TEXT("TODAY registers the 99 independently replayed static primitive hulls"),
                Boxes.FilterByPredicate([](const UBoxComponent* Box)
                {
                    return Box->IsRegistered() && Box->GetName().StartsWith(TEXT("DrySolid"));
                }).Num(), 99);
            Test.TestTrue(TEXT("The original 50 mm cage blocks the walker behind masked chain link"),
                OwnsBody({1.5f, 1.44f, 1.5f}, {.05f, 2.88f, 3.f}) &&
                Trace({1.35f, 1.f, 1.8f}, {1.65f, 1.f, 1.8f}) &&
                Uses(TEXT("Head"), TEXT("M_SP5TodayChainLink"), BLEND_Masked) &&
                Uses(TEXT("Shaft"), TEXT("M_SP5TodayChainLink"), BLEND_Masked));
            Test.TestTrue(TEXT("Both source fire frames retain their four permanently open leaf bodies and free center line"),
                OwnsBody({-.975f, .44f, 8.46f}, {.05f, 2.08f, .96f}) &&
                OwnsBody({.975f, .44f, 8.46f}, {.05f, 2.08f, .96f}) &&
                OwnsBody({-.975f, -.76f, 17.46f}, {.05f, 2.08f, .96f}) &&
                OwnsBody({.975f, -.76f, 17.46f}, {.05f, 2.08f, .96f}) &&
                !Trace({0.f, .4f, 8.4f}, {0.f, .4f, 9.6f}) &&
                !Trace({0.f, -.8f, 17.4f}, {0.f, -.8f, 18.6f}) &&
                Uses(TEXT("CompartmentWalls"), TEXT("M_Prop_SteelBrown")) &&
                Uses(TEXT("CompartmentWalls"), TEXT("M_Door_Enamel")));
            Test.TestTrue(TEXT("The half-up curtain keeps its 1.2 m clear opening and blocks above it"),
                OwnsBody({4.5f, -1.465f, 39.f}, {3.66f, 3.07f, .06f}) &&
                !Trace({4.5f, -3.4f, 38.85f}, {4.5f, -3.4f, 39.15f}) &&
                Trace({4.5f, -2.7f, 38.85f}, {4.5f, -2.7f, 39.15f}) &&
                Uses(TEXT("DockRoom"), TEXT("M_RunB_GalvSteel")));
            Test.TestTrue(TEXT("The three stock bollards and independent dock gate retain their physical dimensions"),
                OwnsBody({2.45f, -3.65f, 38.7f}, {.17f, 1.1f, .17f}) &&
                OwnsBody({6.55f, -3.65f, 38.7f}, {.17f, 1.1f, .17f}) &&
                OwnsBody({5.9f, -3.65f, 35.7f}, {.17f, 1.1f, .17f}) &&
                OwnsBody({4.5f, -2.47f, 32.9f}, {1.2f, 1.07f, .06f}));
            const auto* Goal = Mode->GetScene().GetGoalCollision();
            Test.TestTrue(TEXT("One original moving slab still owns goal interaction and collision"),
                Goal && Goal->IsRegistered() && Goal->GetUnscaledBoxExtent().Equals(ToWorld(Source::GoalSize) * .5, .05) &&
                Uses(TEXT("GoalDoorTodayPrimitive"), TEXT("M_Door_Enamel")) &&
                Uses(TEXT("GoalDoorTodayPrimitive"), TEXT("M_Prop_StainlessSatin")) &&
                Uses(TEXT("GoalDoorTodayPrimitive"), TEXT("M_SP5GoalLite")));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 25.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5TodayDryTest, "FrontRooms.Structures.SP5.TodayDry",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5TodayDryTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTodayDry(*this));
    return true;
}

#endif
