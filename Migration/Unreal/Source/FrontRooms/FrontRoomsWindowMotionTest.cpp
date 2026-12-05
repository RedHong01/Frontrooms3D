#include "FrontRoomsStreamedWindow.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Engine/CollisionProfile.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"

namespace
{
    class FFrontRoomsShardMotionRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsShardMotionRun(FAutomationTestBase& InTest) : Test(InTest) {}

        ~FFrontRoomsShardMotionRun()
        {
            if (!World) return;
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Update() override
        {
            if (!World) return Start();
            World->Tick(LEVELTICK_All, Step);
            if (bRestoring) return VerifyRestore();
            if (!bShattered) return FinishHold();

            Age += Step;
            for (UStaticMeshComponent* Mesh : ShardComponents())
            {
                if (!Mesh->IsSimulatingPhysics()) continue;
                bReleased = true;
                const auto* Body = Mesh->GetStaticMesh()->GetBodySetup();
                bConvex |= Body && Body->AggGeom.ConvexElems.Num() == 1;
                bHasVelocity |= Mesh->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(40.f);
                const FVector* Start = StartPositions.Find(Mesh);
                bMoved |= Start && FVector::DistSquared(Mesh->GetComponentLocation(), *Start) > FMath::Square(15.f);
            }
            if (Age < .04f)
                Test.TestFalse(TEXT("The 50 ms scene stop delays body release"), bReleased);
            if (Age < 1.1f) return false;
            Test.TestTrue(TEXT("A real authored shard entered Chaos simulation"), bReleased && bConvex);
            Test.TestTrue(TEXT("The shard launched with velocity and left its captured pose"), bHasVelocity && bMoved);
            return ReloadAfterFlight();
        }

    private:
        FAutomationTestBase& Test;
        UWorld* World = nullptr;
        AFrontRoomsStreamedWindow* Window = nullptr;
        TMap<UStaticMeshComponent*, FVector> StartPositions;
        static constexpr float Step = .01f;
        double WarmStart = 0.0;
        float Age = 0.f;
        bool bShattered = false;
        bool bReleased = false;
        bool bConvex = false;
        bool bHasVelocity = false;
        bool bMoved = false;
        bool bRestoring = false;
        int32 UnchangedTriangles = 0;
        FFrontRoomsWindowRest Saved;

        TArray<UStaticMeshComponent*> ShardComponents() const
        {
            TInlineComponentArray<UStaticMeshComponent*> All(Window);
            TArray<UStaticMeshComponent*> Shards;
            for (UStaticMeshComponent* Mesh : All)
                if (Mesh->GetCollisionObjectType() == ECC_PhysicsBody) Shards.Add(Mesh);
            return Shards;
        }

        bool Start()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("Glass physics test world"), World)) return true;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Window = World->SpawnActor<AFrontRoomsStreamedWindow>();
            if (!Test.TestNotNull(TEXT("A streamed window lives in the world"), Window)) return true;
            auto* Floor = World->SpawnActor<AActor>();
            UBoxComponent* Collision = NewObject<UBoxComponent>(Floor);
            Floor->SetRootComponent(Collision);
            Collision->SetBoxExtent(FVector(600.f, 600.f, 10.f));
            Collision->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Collision->RegisterComponent();
            Floor->SetActorLocation(FVector(0.f, 0.f, -10.f));

            FFrontRoomsWindowRest Authored;
            Authored.seed = 4242;
            Authored.rotation = 64.2f;
            Window->InitializeWindow(FFrontRoomsDoorEdgeKey{}, Authored, true, false, true, false);
            World->InitializeActorsForPlay(FURL{}, false);
            World->BeginPlay();
            if (!Window->HasActorBegunPlay()) Window->DispatchBeginPlay();
            if (!Test.TestTrue(TEXT("The pane is struck via its normal interaction"),
                Window->BeginInteraction(EFrontRoomsWindowTarget::Pane, FVector(0.f, 0.f, 162.f),
                    FVector(-100.f, 0.f, 162.f), FVector::ForwardVector))) return true;
            Window->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, .72f);
            WarmStart = FPlatformTime::Seconds();
            return false;
        }

        bool ReloadAfterFlight()
        {
            Saved = Window->CaptureStreamedRest();
            if (!Test.TestTrue(TEXT("Unloading during flight records the full authored shattered pane"),
                Saved.IsOpen() && Saved.settledShards.size() > 90 && Saved.debrisEnvironment.has_value())) return true;
            bRestoring = true;
            return !SpawnReturnedWindow();
        }

        bool SpawnReturnedWindow()
        {
            const FTransform Pose = Window->GetActorTransform();
            const FFrontRoomsDoorEdgeKey Key = Window->GetEdgeKey();
            Window->Destroy();
            Window = World->SpawnActor<AFrontRoomsStreamedWindow>(AFrontRoomsStreamedWindow::StaticClass(), Pose);
            if (!Test.TestNotNull(TEXT("The site streams the window again"), Window)) return false;
            Window->InitializeWindow(Key, Saved, true, false, true, false);
            if (!Window->HasActorBegunPlay()) Window->DispatchBeginPlay();
            WarmStart = FPlatformTime::Seconds();
            return true;
        }

        bool VerifyRestore()
        {
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Window);
            const auto* Floor = Meshes.FindByPredicate([](const UStaticMeshComponent* Mesh)
            {
                return Mesh->GetFName() == TEXT("SettledWindowGlass") && Mesh->GetStaticMesh() && Mesh->IsVisible();
            });
            if (!Floor)
            {
                if (FPlatformTime::Seconds() - WarmStart < 8.0) return false;
                Test.AddError(FString::Printf(TEXT("Recorded floor glass did not return (layout changed %d, begun %d, tick %d)."),
                    UnchangedTriangles > 0, Window->HasActorBegunPlay(), Window->IsActorTickEnabled()));
                return true;
            }
            Test.TestTrue(TEXT("Restore keeps the window open and places one collision-free floor mesh"),
                Window->IsOpen() && (*Floor)->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                ShardComponents().IsEmpty() && (*Floor)->GetStaticMesh()->GetBounds().BoxExtent.SizeSquared() > 100.f);
            const int32 Triangles = (*Floor)->GetStaticMesh()->GetRenderData()->LODResources[0].GetNumTriangles();
            if (UnchangedTriangles > 0)
            {
                Test.TestTrue(TEXT("A changed structural collider drops only overlapping source pieces"),
                    Triangles > 0 && Triangles < UnchangedTriangles);
                Test.TestTrue(TEXT("The change keeps the editable glass record and the shattered opening"),
                    Window->IsOpen() && Window->CaptureStreamedRest().settledShards.size() == Saved.settledShards.size());
                return true;
            }
            const auto Reloaded = Window->CaptureStreamedRest();
            if (!Test.TestEqual(TEXT("The restored pane retains the same piece count"), Reloaded.settledShards.size(),
                Saved.settledShards.size())) return true;
            for (std::size_t I = 0; I < Saved.settledShards.size(); ++I)
            {
                const auto& A = Saved.settledShards[I];
                const auto& B = Reloaded.settledShards[I];
                if (!Test.TestTrue(TEXT("Piece and compact position and rotation survive exactly"),
                    A.piece == B.piece && A.position == B.position && A.rotation == B.rotation && A.largest == B.largest))
                    break;
            }
            const auto Near = std::find_if(Saved.settledShards.begin(), Saved.settledShards.end(), [](const auto& Pose)
            {
                const auto Point = Pose.Position();
                return FMath::Abs(Point[0]) < 2.f && Point[1] > 0.f && Point[1] < 1.f && FMath::Abs(Point[2]) < 2.f;
            });
            if (!Test.TestTrue(TEXT("The recorded real shatter left a piece near the shifted layout"), Near != Saved.settledShards.end()))
                return true;

            // Add a genuinely new collision body exactly around one saved
            // centroid. The unaffected pane and its other shards must return.
            const auto Point = Near->Position();
            const FVector Centre(Point[2] * 100.f, Point[0] * 100.f, Point[1] * 100.f);
            auto* NewLayout = World->SpawnActor<AActor>();
            auto* Obstacle = NewObject<UBoxComponent>(NewLayout);
            NewLayout->SetRootComponent(Obstacle);
            Obstacle->SetBoxExtent(FVector(.65f));
            Obstacle->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Obstacle->RegisterComponent();
            NewLayout->SetActorLocation(Centre);
            UnchangedTriangles = Triangles;
            return !SpawnReturnedWindow();
        }

        bool FinishHold()
        {
            const auto Shards = ShardComponents();
            if (Shards.Num() < 20)
            {
                if (FPlatformTime::Seconds() - WarmStart < 8.0) return false;
                Test.AddError(TEXT("Authored shards did not prewarm in the live world."));
                return true;
            }

            for (auto* Mesh : Shards) StartPositions.Add(Mesh, Mesh->GetComponentLocation());
            Window->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, .30f);
            bShattered = Window->IsOpen();
            if (!Test.TestTrue(TEXT("The final strike opens the pane and starts the shard waves"), bShattered))
                return true;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowMotionTest, "FrontRooms.Windows.MovingDebris",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowMotionTest::RunTest(const FString& Parameters)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsShardMotionRun>(*this));
    return true;
}

#endif
