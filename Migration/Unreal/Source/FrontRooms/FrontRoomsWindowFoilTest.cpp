#include "FrontRoomsStreamedWindow.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionConstant3Vector.h"
#endif
#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include <initializer_list>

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
            Test.TestTrue(TEXT("Copper and PVC remain bound to both original sections of the torn lead"),
                HasLeadFinishes(*Sash, 4));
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
            Test.AddInfo(FString::Printf(TEXT("Meeting rail first contacts at %.4f/%.4f seconds; midpoint separation %.5f cm."),
                RailFirstAge, RailLastAge, RailCues.Num() == 2 ? FVector::Dist(RailCues[0], RailCues[1]) : -1.));
            Test.TestTrue(TEXT("Both meeting rails use the same recorded midpoint at their fall's first contact"),
                RailCues.Num() == 2 && RailCues[0].Equals(RailCues[1], .01) &&
                RailFirstAge >= .30 && RailLastAge <= .60);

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
            Test.TestTrue(TEXT("Both exact native lead finishes survive streamed restoration"), HasLeadFinishes(*Sash, 2));
            Test.TestTrue(TEXT("Restored sash retains the authored meshes and exact source face-down sill contact"),
                HasSourceFoilParts(*Sash, true) && Magnet && FMath::IsNearlyEqual(Magnet->GetRelativeLocation().Z, 36.09, .001));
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
        int32 Frames = 0;
        double RailReleasedAt = 0., RailFirstAge = 0., RailLastAge = 0.;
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

        static bool HasSourcePart(AActor& Actor, FName Tag, FName MeshName, int32 Pieces,
            int32 HeroTriangles, int32 LiteTriangles, std::initializer_list<FName> ExpectedFinishes)
        {
            TInlineComponentArray<UStaticMeshComponent*> Components(&Actor);
            int32 Checked = 0;
            for (const UStaticMeshComponent* Piece : Components)
            {
                if (!Piece->ComponentHasTag(Tag)) continue;
                const UStaticMesh* Mesh = Piece->GetStaticMesh();
                if (!Mesh || Mesh->GetFName() != MeshName || Piece->GetCollisionEnabled() != ECollisionEnabled::NoCollision ||
                    !Piece->GetRelativeTransform().Equals(FTransform::Identity, .001) ||
                    Mesh->GetStaticMaterials().Num() != static_cast<int32>(ExpectedFinishes.size()))
                    return false;
                const auto* Render = Mesh->GetRenderData();
                if (!Render || Render->LODResources.Num() != (LiteTriangles == 0 ? 1 : 2) ||
                    Render->LODResources[0].GetNumTriangles() != HeroTriangles)
                    return false;
                if (LiteTriangles > 0)
                {
                    const auto& Lite = Render->LODResources[1];
                    if (Lite.GetNumTriangles() != LiteTriangles ||
                        Lite.Sections.ContainsByPredicate([](const FStaticMeshSection& Section) { return Section.bCastShadow; }))
                        return false;
                }
                int32 Slot = 0;
                for (FName Expected : ExpectedFinishes)
                {
                    const auto* Material = Piece->GetMaterial(Slot++);
                    if (!Material || Material->GetFName() != Expected) return false;
                }
                ++Checked;
            }
            return Checked == Pieces;
        }

        static bool HasSourceFoilParts(AActor& Actor, bool bSash)
        {
            const FName Plastic(TEXT("M_Prop_PlasticPutty")), Clamp(TEXT("M_Prop_ChromeSatin"));
            const FName Slot(TEXT("M_WindowFoilSlotInk")), Tape(TEXT("M_WindowFoilTapeOnBlock")), Copper(TEXT("M_WindowFoilCopper"));
            if (!HasSourcePart(Actor, TEXT("FoilSource_Block"), TEXT("SM_WindowFoilBlock"), bSash ? 2 : 1,
                992, 164, {Plastic, Clamp, Slot, Tape, Copper})) return false;
            if (!bSash)
                return HasSourcePart(Actor, TEXT("FoilSource_Terminal"), TEXT("SM_WindowFoilTerminal"), 1,
                    1008, 172, {Plastic, Clamp, Slot, Copper});
            return HasSourcePart(Actor, TEXT("FoilSource_ContactSwitch"), TEXT("SM_WindowFoilContactSwitch"), 1,
                    1528, 308, {Plastic, Clamp, Slot}) &&
                HasSourcePart(Actor, TEXT("FoilSource_Magnet"), TEXT("SM_WindowFoilMagnet"), 1,
                    780, 148, {Plastic, Clamp, Slot}) &&
                HasSourcePart(Actor, TEXT("FoilSource_Clip"), TEXT("SM_WindowFoilClip"), 3,
                    192, 0, {Plastic, Clamp});
        }


        static bool HasLeadFinishes(AActor& Actor, int32 ExpectedLeadCount)
        {
            const auto Matches = [](const UMaterialInterface* Interface, FName Name, FLinearColor Base, float Metal)
            {
                const auto* Material = Cast<UMaterial>(Interface);
                if (!Material || Material->GetFName() != Name ||
                    !Material->GetShadingModels().HasOnlyShadingModel(MSM_DefaultLit) ||
                    Material->GetBlendMode() != BLEND_Opaque) return false;
#if WITH_EDITOR
                const auto* Data = Material->GetEditorOnlyData();
                const auto* Color = Cast<UMaterialExpressionConstant3Vector>(Data->BaseColor.Expression);
                return Color && Color->Constant.Equals(Base, 2.e-6f) &&
                    !Data->Roughness.Expression && Data->Roughness.UseConstant &&
                    FMath::IsNearlyEqual(Data->Roughness.Constant, .45f) &&
                    !Data->Metallic.Expression && Data->Metallic.UseConstant && Data->Metallic.Constant == Metal;
#else
                return true;
#endif
            };

            int32 Checked = 0;
            TInlineComponentArray<UDynamicMeshComponent*> Components(&Actor);
            for (const UDynamicMeshComponent* Lead : Components)
            {
                if (!Lead->GetName().StartsWith(TEXT("FoilTwinLead")) &&
                    !Lead->GetName().StartsWith(TEXT("FoilSashLead"))) continue;
                if (!Matches(Lead->GetMaterial(0), TEXT("M_WindowFoilLeadPvc"),
                        FLinearColor(.60382734f, .53823552f, .39312313f), 0.f) ||
                    !Matches(Lead->GetMaterial(1), TEXT("M_WindowFoilCopper"),
                        FLinearColor(.57048160f, .19599418f, .07323896f), 1.f)) return false;
                ++Checked;
            }
            return Checked == ExpectedLeadCount;
        }

        bool CreateWindows()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("Foil scene"), World)) return true;
            World->SetShouldTick(false); // The fixture advances this world in fixed .025-second steps.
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
            if (!Test.TestTrue(TEXT("Both mounted lead sections use the original linear PVC and copper, roughness and metal"),
                HasLeadFinishes(*Fixed, 1) && HasLeadFinishes(*Sash, 2))) return true;
            if (!Test.TestTrue(TEXT("Mounted fixed and sash windows use the original source parts and both geometry tiers"),
                HasSourceFoilParts(*Fixed, false) && HasSourceFoilParts(*Sash, true))) return true;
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
                    RailLastAge = World->GetTimeSeconds() - RailReleasedAt;
                    if (RailCues.IsEmpty()) RailFirstAge = RailLastAge;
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
            RailReleasedAt = World->GetTimeSeconds();
            BrokenSash->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, 1.05f);
            Test.TestEqual(TEXT("Foil block sounds on the glass release frame"), BlockCues.Num(), 1);
            Test.TestEqual(TEXT("Magnet landing never sounds on the pry frame"), MagnetCues.Num(), 0);
            Test.TestEqual(TEXT("Rail landings never sound on the shatter frame"), RailCues.Num(), 0);
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFoilTest, "FrontRooms.Windows.FoilHardware",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowFoilTest::RunTest(const FString& Parameters)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsFoilRun>(*this));
    return true;
}

#endif
