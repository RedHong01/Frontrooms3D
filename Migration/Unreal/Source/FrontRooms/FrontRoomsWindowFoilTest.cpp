#include "FrontRoomsStreamedWindow.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FFrontRoomsFoilRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsFoilRun(FAutomationTestBase& InTest) : Test(InTest) {}

        ~FFrontRoomsFoilRun()
        {
            if (!World) return;
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Update() override
        {
            if (!World) return CreateWindows();
            World->Tick(LEVELTICK_All, .025f);
            if (++Frames < 104) return false;

            auto* Block = Part(*Fixed, TEXT("FoilBlock"));
            auto* Magnet = Part(*Sash, TEXT("FoilReedMagnet"));
            auto* SashLead = Part(*Sash, TEXT("FoilSashLead"));
            Test.TestTrue(TEXT("A fixed pane loses its glass while the block hangs visibly from its lead"),
                Fixed->IsOpen() && Block && Block->IsVisible() && Block->GetRelativeLocation().Z < 112.5);
            Test.TestTrue(TEXT("The pried sash tears its separate source lead at the frame joint"),
                SashLead && !SashLead->IsVisible() && CleanLeads(*Sash) == 4);
            Test.TestTrue(TEXT("The sheared magnet lies on the room-side sill and clears the pane"),
                Magnet && Magnet->IsVisible() && Magnet->GetRelativeLocation().X > 6.0 &&
                FMath::IsWithinInclusive(Magnet->GetRelativeLocation().Z, 35.0, 37.0));
            Test.TestEqual(TEXT("Exactly one takeoff block sounds from a fixed-pane release"), BlockCues.Num(), 1);
            Test.TestTrue(TEXT("Block cue uses the original foil block position"), BlockCues.Num() == 1 &&
                BlockCues[0].Equals(BlockReleaseOrigin, .01));
            Test.TestEqual(TEXT("Only the first magnet sill contact sounds"), MagnetCues.Num(), 1);
            Test.TestTrue(TEXT("The magnet cue uses the shear origin and waits for the visual sill contact"),
                MagnetCues.Num() == 1 && MagnetCues[0].Z > 190. && FMath::IsWithinInclusive(MagnetContactZ, 35., 37.));
            Test.TestEqual(TEXT("Prying does not sound the sash keeper or the foil block"), UnexpectedPryCues, 0);
            Test.TestEqual(TEXT("A double-sash shatter gives exactly two rail landing sounds"), RailCues.Num(), 2);
            Test.TestEqual(TEXT("No other hardware cue accompanies an unfoiled sash shatter"), UnexpectedBrokenCues, 0);
            Test.TestTrue(TEXT("Both meeting rails use the same recorded midpoint at their fall's first contact"),
                RailCues.Num() == 2 && RailCues[0].Equals(RailCues[1], .01) &&
                RailFirstFrame >= 12 && RailLastFrame <= 23);

            const auto Saved = Sash->CaptureStreamedRest();
            if (!Test.TestTrue(TEXT("The authored pried state is recorded"), Saved.pried && Saved.foilTripped)) return true;
            const FVector Before = Magnet ? Magnet->GetRelativeLocation() : FVector::ZeroVector;
            const auto Key = Sash->GetEdgeKey();
            const auto PreviousPose = Sash->GetActorTransform();
            Sash->Destroy();
            Sash = World->SpawnActor<AFrontRoomsStreamedWindow>(AFrontRoomsStreamedWindow::StaticClass(), PreviousPose);
            int32 RestoredCues = 0;
            const FDelegateHandle Restored = Sash->OnHardwareCue.AddLambda([&](ECue, FVector) { ++RestoredCues; });
            Sash->InitializeWindow(Key, Saved, true, false, true, true);
            World->Tick(LEVELTICK_All, .025f);
            Sash->OnHardwareCue.Remove(Restored);
            Test.TestEqual(TEXT("Restoring settled hardware never replays takeoff or contact cues"), RestoredCues, 0);
            Magnet = Part(*Sash, TEXT("FoilReedMagnet"));
            Test.TestTrue(TEXT("The magnet reloads at the same rest pose"), Magnet && Magnet->GetRelativeLocation().Equals(Before, .01));
            Test.TestEqual(TEXT("Two non-colliding torn frame leads reload"), CleanLeads(*Sash), 2);
            return true;
        }

    private:
        using ECue = AFrontRoomsStreamedWindow::EHardwareCue;

        FAutomationTestBase& Test;
        UWorld* World = nullptr;
        AFrontRoomsStreamedWindow* Fixed = nullptr;
        AFrontRoomsStreamedWindow* Sash = nullptr;
        AFrontRoomsStreamedWindow* BrokenSash = nullptr;
        TArray<FVector> BlockCues, MagnetCues, RailCues;
        FVector BlockReleaseOrigin = FVector::ZeroVector;
        double MagnetContactZ = 0.;
        int32 Frames = 0, RailFirstFrame = INDEX_NONE, RailLastFrame = INDEX_NONE;
        int32 UnexpectedPryCues = 0, UnexpectedBrokenCues = 0;

        static USceneComponent* Part(AActor& Actor, const TCHAR* Name)
        {
            TInlineComponentArray<USceneComponent*> Components(&Actor);
            const auto Found = Components.FindByPredicate([Name](const USceneComponent* Component)
            {
                return Component->GetName().StartsWith(Name);
            });
            return Found ? *Found : nullptr;
        }

        static int32 CleanLeads(AActor& Actor)
        {
            TInlineComponentArray<UDynamicMeshComponent*> Components(&Actor);
            return Components.FilterByPredicate([](const UDynamicMeshComponent* Lead)
            {
                int32 Triangles = 0;
                Lead->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh) { Triangles = Mesh.TriangleCount(); });
                return Lead->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                    Triangles >= 300 && Lead->GetNumMaterials() == 2;
            }).Num();
        }

        bool CreateWindows()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("Foil scene"), World)) return true;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Fixed = World->SpawnActor<AFrontRoomsStreamedWindow>();
            Sash = World->SpawnActor<AFrontRoomsStreamedWindow>();
            BrokenSash = World->SpawnActor<AFrontRoomsStreamedWindow>();
            FFrontRoomsWindowRest Authored;
            Authored.seed = 4242;
            Fixed->InitializeWindow({FIntPoint(1, 0), false}, Authored, true, false, false, true);
            Sash->InitializeWindow({FIntPoint(5, 0), true}, Authored, true, false, true, true);
            Sash->SetActorLocation(FVector(0, 300, 0));
            BrokenSash->InitializeWindow({FIntPoint(9, 0), false}, Authored, true, false, true, false);
            BrokenSash->SetActorLocation(FVector(0, 600, 0));
            World->InitializeActorsForPlay(FURL{}, false);
            World->BeginPlay();
            if (!Fixed->HasActorBegunPlay()) Fixed->DispatchBeginPlay();
            if (!Sash->HasActorBegunPlay()) Sash->DispatchBeginPlay();
            if (!BrokenSash->HasActorBegunPlay()) BrokenSash->DispatchBeginPlay();
            if (!Test.TestTrue(TEXT("Single and double glazing build one or two actual twins"), CleanLeads(*Fixed) == 1 && CleanLeads(*Sash) == 2))
                return true;
            const auto* Block = Part(*Fixed, TEXT("FoilBlock"));
            if (!Test.TestNotNull(TEXT("The fixed window has a real takeoff block"), Block)) return true;
            BlockReleaseOrigin = Block->GetComponentLocation();
            Fixed->OnHardwareCue.AddLambda([this](ECue Cue, FVector At)
            {
                if (Cue == ECue::FoilBlock) BlockCues.Add(At);
            });
            Sash->OnHardwareCue.AddLambda([this](ECue Cue, FVector At)
            {
                if (Cue == ECue::FoilMagnet)
                {
                    MagnetCues.Add(At);
                    if (const auto* Magnet = Part(*Sash, TEXT("FoilReedMagnet"))) MagnetContactZ = Magnet->GetRelativeLocation().Z;
                }
                else ++UnexpectedPryCues;
            });
            BrokenSash->OnHardwareCue.AddLambda([this](ECue Cue, FVector At)
            {
                if (Cue == ECue::SashRailLand)
                {
                    if (RailCues.IsEmpty()) RailFirstFrame = Frames;
                    RailLastFrame = Frames;
                    RailCues.Add(At);
                }
                else ++UnexpectedBrokenCues;
            });

            Fixed->BeginInteraction(EFrontRoomsWindowTarget::Pane, FVector(0, 0, 162), FVector(-100, 0, 162), FVector::ForwardVector);
            Fixed->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, 1.05f);
            Sash->BeginInteraction(EFrontRoomsWindowTarget::FoiledLatch, FVector::ZeroVector, FVector::ZeroVector, FVector::ForwardVector);
            Sash->AdvanceInteraction(EFrontRoomsWindowTarget::FoiledLatch, 4.05f);
            BrokenSash->BeginInteraction(EFrontRoomsWindowTarget::Pane, FVector(0, 600, 162), FVector(-100, 600, 162),
                FVector::ForwardVector);
            BrokenSash->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, 1.05f);
            Test.TestEqual(TEXT("Foil block sounds on the glass release frame"), BlockCues.Num(), 1);
            Test.TestEqual(TEXT("Magnet landing never sounds on the pry frame"), MagnetCues.Num(), 0);
            Test.TestEqual(TEXT("Rail landings never sound on the shatter frame"), RailCues.Num(), 0);
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFoilTest, "FrontRooms.Windows.FoilHardware",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowFoilTest::RunTest(const FString& Parameters)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsFoilRun>(*this));
    return true;
}

#endif
