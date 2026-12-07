#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP4Mode.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4PitCubicles.hpp"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "SceneView.h"

namespace
{
    class FSP4BladeAssetsPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP4BladeAssetsPlay(FAutomationTestBase& InTest):Test(InTest) {}
        ~FSP4BladeAssetsPlay() override
        {
            if (GEngine && PreviousScreenMessages.IsSet())
                GEngine->bEnableOnScreenDebugMessagesDisplay=PreviousScreenMessages.GetValue();
        }

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsSP4Walker>():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP4 E5b did not settle after %d toggle(s) at stop %d (TODAY %d)."),
                    Switches,Mode?Mode->GetStop():INDEX_NONE,World?FrontRoomsStructuresGallery::AssetsToday(*World):false));
                return true;
            }
            const auto* Local=Client && GEngine?GEngine->GetFirstGamePlayer(Client):nullptr;
            if (ViewportPlayer.IsValid() && (!Local || Local->PlayerController!=ViewportPlayer.Get()))
            {
                Test.AddError(TEXT("Semicolon changed the real local-player controller. Keep the gallery toggle and remove the engine's Semicolon ToggleDebugCamera binding in project input config."));
                return true;
            }
            if (!Mode || !Walker || !Client->Viewport || Player->GetViewTarget()!=Walker ||
                !Player->IsLocalController() || !Local || Local->PlayerController!=Player ||
                !Walker->GetCharacterMovement()->IsMovingOnGround() || GFrameCounter<WaitUntil) return false;
            ViewportPlayer=Player;
            const auto Tap=[&](const FKey& Key)
            {
                const auto Device=FInputDeviceId::CreateFromInternalId(0);
                Player->InputKey(FInputKeyEventArgs(Client->Viewport,Device,Key,IE_Pressed,FPlatformTime::Cycles64()));
                Player->InputKey(FInputKeyEventArgs(Client->Viewport,Device,Key,IE_Released,FPlatformTime::Cycles64()));
                WaitUntil=GFrameCounter+3;
            };
            if (!Test.TestTrue(TEXT("Real SP4 gallery world supplies shared Semicolon input"),
                World->URL.HasOption(TEXT("StructuresGallery")) &&
                UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())==FrontRoomsStructuresSP4::DryMapPath)) return true;
            // F2's north walk overlooks the blade field. F1's upper tier looks directly across the storefront.
            const int32 TargetStop=bBoardroom?8:10;
            if (Mode->GetStop()!=TargetStop && Switches==0)
            {
                Tap(Mode->GetStop()<TargetStop?EKeys::RightBracket:EKeys::LeftBracket);
                return false;
            }

            const auto& Scene=Mode->GetScene();
            if (bBoardroom && Audit.IsEnabled() && !bPositionedAtGlazing)
            {
                if (!PositionAtGlazing(*World,*Walker,*Player)) return true;
                bPositionedAtGlazing=true;
                WaitUntil=GFrameCounter+6;
                return false;
            }
            const bool bToday=FrontRoomsStructuresGallery::AssetsToday(*World);
            if (Switches==0)
            {
                const double FloorZ=bBoardroom?(bPositionedAtGlazing?420.:450.):780.;
                if (!Test.TestTrue(TEXT("The inspection stands on the original supported Office floor"),
                    Mode->GetStop()==TargetStop && FMath::IsNearlyEqual(
                        Walker->GetCharacterMovement()->CurrentFloor.HitResult.ImpactPoint.Z,FloorZ,1.)))
                    return true;
                bFirstToday=bToday;
                InitialPawn=Walker;
                InitialFeet=Walker->GetActorLocation();
                Player->GetPlayerViewPoint(Eye,Aim);
            }
            if (bToday != (Switches==1 ? !bFirstToday : bFirstToday)) return false;
            if (bBoardroom)
            {
                if (!CheckStorefront(*World,*Walker,Scene,bToday)) return true;
                if (bPositionedAtGlazing && Switches<2)
                {
                    if (!VerifyGlazingView(*Local,*Client,*World,*Walker,Scene,bToday)) return true;
                    if (!PreviousScreenMessages.IsSet())
                    {
                        PreviousScreenMessages=GEngine->bEnableOnScreenDebugMessagesDisplay;
                        GEngine->bEnableOnScreenDebugMessagesDisplay=false;
                    }
                    if (!Audit.Ready(Test,*Client,bToday?TEXT("sp4-f1-boardroom-glazing-today-clean"):
                        TEXT("sp4-f1-boardroom-glazing-new-clean"),0,8))
                        return false;
                    Test.AddInfo(FString::Printf(TEXT("F1 boardroom %s from %s toward the original x=18 glazing."),
                        bToday?TEXT("TODAY"):TEXT("NEW"),*Eye.ToCompactString()));
                }
            }
            else if (!CheckVariant(*World,*Walker,Scene.Blades,bToday) || !CheckCubicles(*World,*Walker,Scene,bToday)) return true;
            FVector CurrentEye;
            FRotator CurrentAim;
            Player->GetPlayerViewPoint(CurrentEye,CurrentAim);
            if (!Test.TestTrue(TEXT("Both source selections preserve the same grounded player, pose and view"),
                InitialPawn.Get()==Walker && Mode->GetStop()==TargetStop &&
                Walker->GetActorLocation().Equals(InitialFeet,1.) && CurrentEye.Equals(Eye,1.) && CurrentAim.Equals(Aim,.1)))
                return true;
            if (Switches==2)
            {
                if (bBoardroom) return true;
                bBoardroom=true;
                Switches=0;
                return false;
            }
            ++Switches;
            Tap(EKeys::Semicolon);
            return false;
        }

    private:
        static FVector BoardroomPoint(float X,float Height,float Z)
        {
            const auto P=frontrooms::structures::sp4::Site+frontrooms::structures::sp4::V{X,Height,Z};
            return FVector(P.z,P.x,P.y)*100.;
        }

        bool PositionAtGlazing(UWorld& World,AFrontRoomsSP4Walker& Walker,APlayerController& Player)
        {
            // Tier 2 is one metre beyond the first tier's short steps, looking west at the real x=18 glazing.
            const FVector Feet=BoardroomPoint(22.f,4.2f,10.5f);
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP4GlazingCaptureFloor),false,&Walker);
            const auto& Capsule=*Walker.GetCapsuleComponent();
            FHitResult Floor;
            if (!Test.TestTrue(TEXT("The storefront viewport uses the actual F1 second tier at 4.20 m"),
                World.LineTraceSingleByChannel(Floor,Feet+FVector::UpVector*35.,Feet-FVector::UpVector*30.,ECC_Pawn,Query) &&
                Floor.ImpactNormal.Z>.9 && FMath::Abs(Floor.Location.Z-Feet.Z)<1.)) return false;
            const FVector Centre=Floor.Location+FVector::UpVector*(Capsule.GetScaledCapsuleHalfHeight()+2.2);
            if (!Test.TestFalse(TEXT("The authored boardroom approach fits the real capsule"),
                World.OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(),Capsule.GetScaledCapsuleHalfHeight()),Query)))
                return false;
            const FVector Viewer=Floor.Location+FVector::UpVector*162.;
            const FRotator AimAt=(BoardroomPoint(18.f,5.8f,10.5f)-Viewer).Rotation();
            Walker.ConsumeMovementInputVector();
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
            if (!Walker.SetActorLocationAndRotation(Centre,FRotator(0.,AimAt.Yaw,0.),false,nullptr,
                ETeleportType::TeleportPhysics)) return false;
            Player.SetControlRotation(AimAt);
            return true;
        }

        bool VerifyGlazingView(const ULocalPlayer& Local,const UGameViewportClient& Client,UWorld& World,
            const AFrontRoomsSP4Walker& Walker,const FrontRoomsStructuresSP4::FScene& Scene,bool bToday)
        {
            FSceneViewProjectionData View;
            const FVector Feet=BoardroomPoint(22.f,4.2f,10.5f);
            const FVector ExpectedEye=Feet+FVector::UpVector*162.;
            if (!Test.TestTrue(TEXT("The actual game viewport uses the F1 pawn eye"),
                Local.GetProjectionData(Client.Viewport,View) && View.ViewOrigin.Equals(ExpectedEye,4.))) return false;
            const auto Matrix=View.ComputeViewProjectionMatrix();
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP4GlazingCaptureView),false,&Walker);
            int32 Clear=0;
            FString HitNames;
            for (const float Z:{6.35f,10.5f,14.65f})
            {
                const FVector Target=BoardroomPoint(18.f,5.8f,Z);
                const FVector4 Clip=Matrix.TransformFVector4(FVector4(Target,1.));
                const FVector Delta=(Target-View.ViewOrigin).GetSafeNormal();
                FHitResult Hit;
                const bool bHit=World.LineTraceSingleByChannel(Hit,View.ViewOrigin,Target+Delta*3.,ECC_Visibility,Query);
                Clear+=Clip.W>0. && FMath::Abs(Clip.X)<.91*Clip.W && FMath::Abs(Clip.Y)<.91*Clip.W &&
                    bHit && Hit.GetComponent()==Scene.StorefrontBarrier.Get();
                HitNames+=GetNameSafe(Hit.GetComponent())+TEXT(" ");
            }
            return Test.TestTrue(FString::Printf(TEXT("%s F1 viewport sees the actual glazing across all three openings. View %s, first hits %s."),
                bToday?TEXT("TODAY"):TEXT("NEW"),*View.ViewOrigin.ToCompactString(),*HitNames),Clear==3);
        }


        bool CheckVariant(UWorld& World,const AFrontRoomsSP4Walker& Walker,
            const FrontRoomsStructuresSP4::FBladeField& Field,bool bToday)
        {
            bool bPassed=true;
            int32 Instances=0,VisibleInstances=0,BodyIndex=0;
            for (const auto& Ref:Field.KitPresentation)
            {
                const auto* Batch=Cast<UInstancedStaticMeshComponent>(Ref.Get());
                if (!Test.TestTrue(TEXT("NEW uses an imported freestanding screen with render-only instances"),
                    Batch && Batch->IsRegistered() && Batch->GetStaticMesh() &&
                    Batch->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_PanelFreestanding_")) &&
                    Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;
                Instances+=Batch->GetInstanceCount();
                if (Batch->GetVisibleFlag()) VisibleInstances+=Batch->GetInstanceCount();
            }
            bPassed &= Test.TestEqual(TEXT("The three NEW families retain 26 authored placements"),Instances,26);
            bPassed &= Test.TestEqual(TEXT("Only NEW shows the stabilizer-foot meshes"),VisibleInstances,bToday?0:26);
            const auto* Draw=Cast<UDynamicMeshComponent>(Field.TodayPresentation.Get());
            if (!Test.TestTrue(TEXT("TODAY alone shows the original fabric planes and metal posts on a render-only mesh"),
                Draw && Draw->IsRegistered() && Draw->GetVisibleFlag()==bToday &&
                Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Draw->GetMaterial(0) && Draw->GetMaterial(1) &&
                Draw->GetMaterial(0)->GetName()==TEXT("M_Prop_FabricCubicle") &&
                Draw->GetMaterial(1)->GetName()==TEXT("M_Painted_Metal"))) return false;
            Draw->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
            {
                int32 Fabric=0,Metal=0;
                const auto* MaterialIds=Mesh.Attributes()->GetMaterialID();
                for (int32 Tid:Mesh.TriangleIndicesItr())
                {
                    Fabric+=MaterialIds->GetValue(Tid)==0;
                    Metal+=MaterialIds->GetValue(Tid)==1;
                }
                bPassed &= Test.TestEqual(TEXT("26 source fabric prisms at 12 triangles each"),Fabric,312);
                bPassed &= Test.TestEqual(TEXT("52 source metal posts at 12 triangles each"),Metal,624);
            });
            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP4BladeAssetsPlay),false,&Walker);
            int32 Blocking=0;
            for (const auto& Ref:Field.Parts)
            {
                auto* Box=Cast<UBoxComponent>(Ref.Get());
                if (!Box) continue;
                if (Switches==0) OriginalBodies.Add(Box);
                else bPassed &= BodyIndex<OriginalBodies.Num() && OriginalBodies[BodyIndex].Get()==Box;
                ++BodyIndex;
                const FVector Centre=Box->GetComponentLocation();
                const FVector Across=Box->GetRightVector()*16.;
                FHitResult Hit;
                Blocking+=World.LineTraceSingleByChannel(Hit,Centre+Across,Centre-Across,ECC_Pawn,Params) &&
                    Hit.GetComponent()==Box && FMath::IsNearlyEqual(Box->GetUnscaledBoxExtent().Y,3.,.01);
            }
            bPassed &= Test.TestEqual(TEXT("All 26 retained 60 mm source panels still block the live Pawn channel"),Blocking,26);
            return Test.TestTrue(TEXT("Both choices keep the same collision primitives, only the geometry above changes"),
                bPassed && BodyIndex==26);
        }

        bool CheckCubicles(UWorld& World,const AFrontRoomsSP4Walker& Walker,const FrontRoomsStructuresSP4::FScene& Scene,bool bToday)
        {
            namespace Source=frontrooms::structures::sp4;
            namespace Pit=Source::pit_cubicles;
            const auto ToWorld=[](Source::V Local)
            {
                const auto P=Source::Site+Local;
                return FVector(P.z,P.x,P.y)*100.;
            };
            const auto* Draw=Cast<UDynamicMeshComponent>(Scene.TodayCubiclePresentation.Get());
            if (!Test.TestTrue(TEXT("TODAY mounts the dry pit and raised cubicle meshes with the original two materials"),
                Draw && Draw->IsRegistered() && Draw->GetVisibleFlag()==bToday && Draw->GetMaterial(0) && Draw->GetMaterial(1) &&
                Draw->GetMaterial(0)->GetName()==TEXT("M_Prop_FabricCubicle") && Draw->GetMaterial(1)->GetName()==TEXT("M_Painted_Metal") &&
                Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;
            bool bPassed=true;
            Draw->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
            {
                int32 Fabric=0,Metal=0;
                const auto* Slots=Mesh.Attributes()->GetMaterialID();
                for (int32 Tid:Mesh.TriangleIndicesItr())
                {
                    Fabric+=Slots->GetValue(Tid)==0;
                    Metal+=Slots->GetValue(Tid)==1;
                }
                bPassed &= Test.TestEqual(TEXT("40 source fabric dividers are drawn in TODAY"),Fabric,480);
                bPassed &= Test.TestEqual(TEXT("36 source posts are drawn in TODAY"),Metal,432);
            });
            int32 New=0,Shared=0;
            for (const auto& Ref:Scene.Components)
            {
                const auto* Batch=Cast<UInstancedStaticMeshComponent>(Ref.Get());
                if (!Batch || !Batch->GetStaticMesh()) continue;
                const FString Name=Batch->GetStaticMesh()->GetName();
                if (Scene.CubicleKitPresentation.Contains(Ref))
                    New+=Batch->GetVisibleFlag()?Batch->GetInstanceCount():0;
                else if (Batch->GetVisibleFlag() &&
                    (Name.StartsWith(TEXT("Kit_CubiclePanel")) || Name.StartsWith(TEXT("Kit_PanelPost"))))
                    Shared+=Batch->GetInstanceCount();
            }
            bPassed &= Test.TestEqual(TEXT("NEW alone displays the eight optional furniture batches"),New,bToday?0:76);
            bPassed &= Test.TestEqual(TEXT("The two original kit bays and fixed 1.52m runs stay visible"),Shared,59);
            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP4CubicleAssetsPlay),false,&Walker);
            int32 Witness=0,PassedBodies=0;
            const auto Check=[&](const Pit::Placement& Placement)
            {
                if (Placement.bodyKind!=Pit::BodyKind::SourcePrism) return;
                const FVector Centre=ToWorld(Placement.bodyCentre);
                const FVector Across(-Placement.bodyForward.x,Placement.bodyForward.z,0.);
                FHitResult Hit;
                UBoxComponent* Body=World.LineTraceSingleByChannel(Hit,Centre+Across*16.,Centre-Across*16.,ECC_Pawn,Params)
                    ? Cast<UBoxComponent>(Hit.GetComponent()) : nullptr;
                if (Switches==0) OriginalCubicleBodies.Add(Body);
                const bool bUnchanged=OriginalCubicleBodies.IsValidIndex(Witness) && OriginalCubicleBodies[Witness].Get()==Body;
                ++Witness;
                PassedBodies+=Body && bUnchanged && Body->GetComponentLocation().Equals(Centre,.02) &&
                    FMath::IsNearlyEqual(Body->GetUnscaledBoxExtent().Y,3.,.01);
            };
            Pit::Build(Check);
            Pit::BuildRaised(Check);
            bPassed &= Test.TestEqual(TEXT("Each original 60mm pit and raised divider still blocks the same Pawn channels"),PassedBodies,40);
            const auto Walkable=[&](Source::V A,Source::V B)
            {
                const auto Capsule=FCollisionShape::MakeCapsule(30.,87.5);
                return !World.SweepTestByChannel(ToWorld(A)+FVector(0.,0.,90.),
                    ToWorld(B)+FVector(0.,0.,90.),FQuat::Identity,ECC_Pawn,Capsule,Params);
            };
            bPassed &= Test.TestTrue(TEXT("Ordinary capsule fits the retained west pit aisle and raised west passage in either mode"),
                Walkable({5.75f,-1.2f,12.f},{5.75f,-1.2f,8.15f}) &&
                Walkable({23.6f,.3f,9.f},{22.35f,.3f,9.f}) &&
                Walkable({22.35f,.3f,9.f},{22.35f,.3f,7.3f}));
            return bPassed;
        }


        bool CheckStorefront(UWorld& World,const AFrontRoomsSP4Walker& Walker,
            const FrontRoomsStructuresSP4::FScene& Scene,bool bToday)
        {
            namespace Source=frontrooms::structures::sp4;
            const auto WorldPoint=[](Source::V Local)
            {
                const auto P=Source::Site+Local;
                return FVector(P.z,P.x,P.y)*100.;
            };
            const auto* Today=Cast<UDynamicMeshComponent>(Scene.TodayStorefrontPresentation.Get());
            const auto* Collider=Scene.StorefrontBarrier.Get();
            if (Switches==0) OriginalStorefrontBarrier=Scene.StorefrontBarrier;
            if (!Test.TestTrue(TEXT("The storefront keeps its original single 12mm box and swaps its render-only TODAY mesh"),
                Today && Today->IsRegistered() && Today->GetVisibleFlag()==bToday &&
                Today->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Collider && Collider->IsRegistered() &&
                Collider==OriginalStorefrontBarrier.Get() &&
                Collider->GetUnscaledBoxExtent().Equals(FVector(450.,.6,90.5),.002))) return false;

            const UDynamicMeshComponent* New=nullptr;
            int32 Jambs=0,Mullions=0;
            for (const auto& Ref:Scene.StorefrontKitPresentation)
            {
                const auto* Part=Cast<UPrimitiveComponent>(Ref.Get());
                if (!Part || Part->GetVisibleFlag()==bToday || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
                    return Test.TestTrue(TEXT("All NEW storefront parts belong exclusively to that visible variant"),false);
                if (const auto* Batch=Cast<UInstancedStaticMeshComponent>(Part); Batch && Batch->GetStaticMesh())
                {
                    const FName Name=Batch->GetStaticMesh()->GetFName();
                    if (Name==TEXT("Kit_StorefrontJamb_Kit_StorefrontJamb_LOD0")) Jambs+=Batch->GetInstanceCount();
                    if (Name==TEXT("Kit_StorefrontMullion_Kit_StorefrontMullion_LOD0")) Mullions+=Batch->GetInstanceCount();
                }
                if (const auto* Geometry=Cast<UDynamicMeshComponent>(Part)) New=Geometry;
            }
            if (!Test.TestTrue(TEXT("NEW supplies six authentic jambs and three mullions around its six glazed lites"),
                Scene.StorefrontKitPresentation.Num()==3 && Jambs==6 && Mullions==3 && New)) return false;

            const auto CheckGlazing=[&](const UDynamicMeshComponent& Draw,int32 WantedGlass,int32 WantedPutty,
                double Thickness,double Span)
            {
                int32 Glass=0,Putty=0;
                FBox Bounds(ForceInit);
                Draw.ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    const auto* MaterialIds=Mesh.Attributes()->GetMaterialID();
                    for (int32 Tid:Mesh.TriangleIndicesItr())
                    {
                        const auto* Material=Draw.GetMaterial(MaterialIds->GetValue(Tid));
                        if (!Material) continue;
                        if (Material->GetFName()==TEXT("M_Prop_SteelPutty")) ++Putty;
                        if (Material->GetFName()!=TEXT("M_Glass_Window")) continue;
                        ++Glass;
                        const auto Triangle=Mesh.GetTriangle(Tid);
                        Bounds+=Mesh.GetVertex(Triangle.A);
                        Bounds+=Mesh.GetVertex(Triangle.B);
                        Bounds+=Mesh.GetVertex(Triangle.C);
                    }
                });
                return Glass==WantedGlass && Putty==WantedPutty && Bounds.IsValid &&
                    FMath::IsNearlyEqual(Bounds.GetSize().Y,Thickness,.003) &&
                    FMath::IsNearlyEqual(Bounds.GetSize().X,Span,.003);
            };
            bool bPassed=Test.TestTrue(TEXT("TODAY has one continuous original glass pane and two opaque putty strips"),
                CheckGlazing(*Today,12,24,1.2,900.));
            bPassed &= Test.TestTrue(TEXT("NEW has six actual 6.35mm glass panes on the original glazing material"),
                CheckGlazing(*New,72,0,.635,885.01));

            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP4StorefrontUse),false,&Walker);
            int32 Hits=0;
            // The plate owns the solid 4 cm returns at each opening end.
            for (float Z:{6.4f,7.5f,8.8f,9.2f,10.5f,12.2f,14.6f})
            {
                const FVector A=WorldPoint({17.6f,5.6f,Z}),B=WorldPoint({18.4f,5.6f,Z});
                FHitResult East,West;
                Hits+=World.LineTraceSingleByChannel(East,A,B,ECC_Pawn,Params) &&
                    World.LineTraceSingleByChannel(West,B,A,ECC_Pawn,Params) &&
                    East.GetComponent()==Collider && West.GetComponent()==Collider &&
                    FMath::IsNearlyEqual(West.ImpactPoint.Y-East.ImpactPoint.Y,1.2,.005);
            }
            bPassed &= Test.TestEqual(TEXT("Both sides of the unchanged twelve-millimetre pane block the seven original lines"),
                Hits,7);
            return bPassed;
        }


        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        TWeakObjectPtr<APlayerController> ViewportPlayer;
        TOptional<bool> PreviousScreenMessages;
        bool bPositionedAtGlazing=false;
        const double Deadline=FPlatformTime::Seconds()+75.;
        TWeakObjectPtr<AFrontRoomsSP4Walker> InitialPawn;
        TArray<TWeakObjectPtr<UBoxComponent>> OriginalBodies,OriginalCubicleBodies;
        FVector InitialFeet,Eye;
        FRotator Aim;
        uint64 WaitUntil=0;
        int32 Switches=0;
        bool bFirstToday=false,bBoardroom=false;
        TWeakObjectPtr<UBoxComponent> OriginalStorefrontBarrier;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP4BladeAssetsPlayTest,"FrontRooms.Structures.SP4.BladeAssets.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP4BladeAssetsPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP4BladeAssetsPlay(*this));
    return true;
}

#endif
