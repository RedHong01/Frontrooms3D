#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"

#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "UDynamicMesh.h"
#if WITH_EDITOR
#include "Engine/Texture.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureBase.h"
#endif

namespace
{
    struct FSideRenderSample
    {
        int32 VisibleBricks=0,TriCount=0,CavityCount=0,Shadows=0,ShadowTriangles=0,VisibleStocks=0;
        bool bRenderOnly=true,bOriginalCavity=true,bShadowOnly=true;
    };

    bool CavityMatches(const UMaterialInterface* Material)
    {
        if(!Material || Material->GetName()!=TEXT("M_RunB_BlockCore_LivingCavity") || Material->GetBlendMode()!=BLEND_Opaque)
            return false;
#if WITH_EDITOR
        const auto decode=[](float V){return FMath::Pow((V+.055f)/1.055f,2.4f);};
        const FLinearColor Tint(decode(.30f),decode(.29f),decode(.28f));
        bool bTint=false,bSize=false,bSmoothness=false;
        TSet<FName> Maps;
        for(const UMaterialExpression* Expr:Material->GetMaterial()->GetExpressions())
        {
            if(const auto* Vector=Cast<UMaterialExpressionConstant3Vector>(Expr))
            {
                bTint|=Vector->Constant.Equals(Tint,1.e-5f);
                bSize|=Vector->Constant.Equals(FLinearColor(.40f,.40f,0.f,0.f),1.e-5f);
                bSize|=Vector->Constant.Equals(FLinearColor(.40f,.40f,0.f,1.f),1.e-5f);
            }
            if(const auto* Scalar=Cast<UMaterialExpressionConstant>(Expr))
                bSmoothness|=FMath::IsNearlyEqual(Scalar->R,.20f,1.e-5f);
            if(const auto* Map=Cast<UMaterialExpressionTextureBase>(Expr);Map && Map->Texture)
                Maps.Add(Map->Texture->GetFName());
        }
        return bTint && bSize && bSmoothness && Maps.Contains(TEXT("Run_BlockCore_A")) &&
            Maps.Contains(TEXT("Run_BlockCore_N")) && Maps.Contains(TEXT("Run_BlockCore_S")) && Maps.Contains(TEXT("MacroWear_M"));
#else
        return true;
#endif
    }

    FSideRenderSample Observe(const AFrontRoomsRecedingRun& Rig)
    {
        FSideRenderSample Result;
        TInlineComponentArray<UPrimitiveComponent*> Parts(&Rig);
        for(auto* Part:Parts)
        {
            if(Part->ComponentTags.Contains(TEXT("SP7LivingSideStock")))
            {
                Result.VisibleStocks+=Part->GetVisibleFlag();
                continue;
            }
            const bool bBrick=Part->ComponentTags.Contains(TEXT("SP7LivingSideBricks"));
            const bool bCavity=Part->ComponentTags.Contains(TEXT("SP7LivingSideCavity"));
            const bool bShadow=Part->ComponentTags.Contains(TEXT("SP7LivingSideMovingShadow"));
            const bool bCove=Part->ComponentTags.Contains(TEXT("SP7LivingSideCove"));
            const bool bBacking=Part->ComponentTags.Contains(TEXT("SP7LivingSideShadow"));
            if(!bBrick && !bCavity && !bShadow && !bCove && !bBacking)continue;
            Result.bRenderOnly&=Part->IsRegistered() && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
            if(!Part->GetVisibleFlag())continue;
            if(bCavity)
            {
                ++Result.CavityCount;
                Result.bOriginalCavity&=CavityMatches(Part->GetMaterial(0));
            }
            if(bBrick || bShadow)
            {
                auto* Draw=Cast<UDynamicMeshComponent>(Part);
                if(!Draw)
                {
                    Result.bRenderOnly=false;
                    continue;
                }
                const int32 Triangles=Draw->GetDynamicMesh()->GetMeshRef().TriangleCount();
                if(bBrick)
                {
                    ++Result.VisibleBricks;
                    Result.TriCount+=Triangles;
                    Result.bShadowOnly&=!Part->CastShadow;
                }
                else
                {
                    ++Result.Shadows;
                    Result.ShadowTriangles+=Triangles;
                    Result.bShadowOnly&=Part->CastShadow && Part->bHiddenInGame && Part->bCastHiddenShadow &&
                        !Part->bRenderInMainPass && !Part->bRenderInDepthPass;
                }
            }
        }
        return Result;
    }

    uint32 BrickPositions(const AFrontRoomsRecedingRun& Rig)
    {
        TInlineComponentArray<UDynamicMeshComponent*> Parts(&Rig);
        uint32 Hash=0;
        for(auto* Part:Parts)
        {
            if(!Part->ComponentTags.Contains(TEXT("SP7LivingSideBricks")))continue;
            const auto& Mesh=Part->GetDynamicMesh()->GetMeshRef();
            for(int32 Vertex:Mesh.VertexIndicesItr())
            {
                const FVector3d Position=Mesh.GetVertex(Vertex);
                Hash=FCrc::MemCrc32(&Position,sizeof(Position),Hash);
            }
        }
        return Hash;
    }

    const UPrimitiveComponent* Support(UWorld& World,FVector From,FVector To,FVector& Point,const AActor* Ignore=nullptr)
    {
        FHitResult Hit;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRunSideSupport),false,Ignore);
        if(!World.LineTraceSingleByChannel(Hit,From,To,ECC_Pawn,Query))return nullptr;
        Point=Hit.ImpactPoint;
        return Hit.GetComponent();
    }

    class FLivingSideR15Client final : public IAutomationLatentCommand
    {
    public:
        explicit FLivingSideR15Client(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+45.) {}
        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Controller=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Controller?Cast<AFrontRoomsRunStudyWalker>(Controller->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 R15 Living Side phase %d timed out."),Stage));
                return true;
            }
            if(!Pawn || !Rig) return false;
            const auto* End=Rig->GetLightLeaves();
            if(!Test.TestNotNull(TEXT("Real Light Leaves runtime"),End)) return true;
            const auto& Side=Mode->GetLivingSideTrial();
            const auto Observed=Observe(*Rig);
            FVector FloorPoint,WallPoint;
            const auto* Floor=Support(*World,{600.,0.,55.},{600.,0.,-25.},FloorPoint);
            const auto* SideWall=Support(*World,{600.,0.,90.},{600.,160.,90.},WallPoint);
            const bool bOriginalSupport=Floor && SideWall && FMath::IsNearlyZero(FloorPoint.Z,.03) &&
                FMath::IsNearlyEqual(WallPoint.Y,142.,.03) && SideWall->ComponentTags.Contains(TEXT("SP7LivingSideStock"));
            if(!Test.TestTrue(TEXT("Original floor and hidden side-wall collider still furnish walk and body support"),bOriginalSupport))
                return true;
            if(!Test.TestTrue(TEXT("All Living Side bricks, beds, coves and shadows are render only"),Observed.bRenderOnly))
                return true;
            if(Stage==0)
            {
                const auto& Layout=Side.GetLayout();
                if(!Test.TestTrue(TEXT("Opt-in R15 row 22 builds the exact pin and support population"),Side.IsActive() &&
                    End->PickIndex()==21 && Rig->GetLightLeavesFinalLine()==42.f && Layout.Bricks==3164 && Layout.Pins==1302 &&
                    Layout.PinnedBricks==1511 && Layout.SupportLinks==5880)) return true;
                Test.AddInfo(FString::Printf(TEXT("SP7 parked: batches=%d tris=%d beds=%d cavityProfile=%d shadowFlags=%d movingShadows=%d stockDraws=%d"),
                    Observed.VisibleBricks,Observed.TriCount,Observed.CavityCount,Observed.bOriginalCavity,Observed.bShadowOnly,
                    Observed.Shadows,Observed.VisibleStocks));
                if(!Test.TestTrue(TEXT("The original parked corridor shows 28 brick batches and two authored dark cavities"),
                    Observed.VisibleBricks==28 && Observed.TriCount==37968 && Observed.CavityCount==2 &&
                    Observed.bOriginalCavity && Observed.bShadowOnly && Observed.Shadows==0 && Observed.VisibleStocks==0))return true;
                ParkedPositions=BrickPositions(*Rig);
                HeldWall=SideWall;
                HeldFloor=Floor;
                bReduced=FrontRoomsProceduralLighting::GetReduceFlashing();
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({1025.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Controller->SetControlRotation(FRotator::ZeroRotator);
                ++Stage;
                return false;
            }
            if(!Test.TestTrue(TEXT("The exactly same floor and sidebar colliders survive the fixture transitions"),
                SideWall==HeldWall.Get() && Floor==HeldFloor.Get()))return true;
            if(Stage==1)
            {
                if(End->Line()<29.f) return false;
                const auto& Frame=Side.GetFrame();
                if(!bReduced && Frame.ShadowBricks==0)return false;
                const bool bMotion=bReduced ? Frame.BricksChanged==0 && Observed.Shadows==0 :
                    Frame.BricksChanged>0 && Observed.ShadowTriangles==12*Frame.ShadowBricks && Observed.Shadows>0;
                if(!Test.TestTrue(TEXT("Actual trip and gaze gate drive native deformation and precisely selected shadow-only bricks"),
                    bMotion && Observed.bShadowOnly && Observed.VisibleStocks==0)) return true;
                const uint32 LivePositions=BrickPositions(*Rig);
                FVector ReservePoint;
                const auto* ReserveWall=Support(*World,{3450.,0.,90.},{3450.,160.,90.},ReservePoint);
                if(!Test.TestTrue(TEXT("Revealed stock reserve collision still blocks an invisible side behind the moving skin"),
                    ReserveWall && !ReserveWall->GetVisibleFlag() &&
                    ReserveWall->ComponentTags.Contains(TEXT("SP7LivingSideStock")))) return true;
                if(!Test.TestTrue(TEXT("Actual bound mesh buffers reflect motion only in the nondamped run"),
                    (LivePositions==ParkedPositions)==bReduced)) return true;
                Mode->ResetLookBackRoom(*Pawn);
                ++Stage;
                return false;
            }
            if(Stage==2)
            {
                FVector ReservePoint;
                const auto* ReserveWall=Support(*World,{3450.,0.,90.},{3450.,160.,90.},ReservePoint);
                if(!Test.TestTrue(TEXT("Source Y reset restores original reserve collision and every native brick vertex"),
                    !ReserveWall && BrickPositions(*Rig)==ParkedPositions)) return true;
                if(!Test.TestTrue(TEXT("Source Y reset restores parked geometry, support and no animated casters"),
                    Side.IsActive() && End->Line()==27.f && Side.GetFrame().BricksChanged==0 &&
                    Observed.VisibleBricks==28 && Observed.Shadows==0 && Observed.VisibleStocks==0))return true;
                Mode->ToggleLookBackTailTiming(true); // Row 21 (End only) owns no side skin.
                ++Stage;
                return false;
            }
            if(Side.IsActive())return false;
            Test.TestTrue(TEXT("Cycling away from row 22 restores stock wall visuals and retires the owned treatment"),
                End->PickIndex()!=21 && Observed.VisibleBricks==0 && Observed.CavityCount==0 &&
                Observed.Shadows==0 && Observed.VisibleStocks==4);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        TWeakObjectPtr<const UPrimitiveComponent> HeldFloor,HeldWall;
        double Deadline;
        uint32 ParkedPositions=0;
        int32 Stage=0;
        bool bReduced=false;
    };

    class FLivingSideSeesClient final : public IAutomationLatentCommand
    {
    public:
        explicit FLivingSideSeesClient(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+40.) {}

        ~FLivingSideSeesClient() override
        {
            if(bWalking) SendWalk(IE_Released);
        }

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Controller=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Controller?Cast<AFrontRoomsRunStudyWalker>(Controller->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 row 23 gameplay phase %d timed out."),int32(Step)));
                return true;
            }
            if(!Pawn || !Rig || !Viewport->Viewport)return false;
            Client=Viewport;
            Player=Controller;
            const auto* End=Rig->GetLightLeaves();
            const auto& Side=Mode->GetLivingSideTrial();
            if(!Test.TestNotNull(TEXT("Native row 23 alarm and head"),End))return true;

            FVector FloorPoint,WallPoint;
            const auto* Floor=Support(*World,{600.,0.,55.},{600.,0.,-25.},FloorPoint,Pawn);
            const auto* Wall=Support(*World,{600.,0.,90.},{600.,160.,90.},WallPoint,Pawn);
            const auto Bow=Side.ReadBrickForTest(BowBrick);
            const auto Breath=Side.ReadBrickForTest(BreathBrick);
            if(Step==EStep::Armed)
            {
                if(!Test.TestFalse(TEXT("This run requires a fresh automation profile with normal motion"),
                    FrontRoomsProceduralLighting::GetReduceFlashing()))return true;
                if(!Test.TestTrue(TEXT("Supported native row 23 owns the same visible brick skin and fixed original wall"),
                    End->PickIndex()==22 && Side.IsSeesActiveForTest() && Side.GetLayout().Bricks==3164 &&
                    Side.GetLayout().SupportLinks==5880 && Floor && Wall && Wall->ComponentHasTag(TEXT("SP7LivingSideStock")) &&
                    FMath::IsNearlyZero(FloorPoint.Z,.03) && FMath::IsNearlyEqual(WallPoint.Y,142.,.03) && Bow && Breath &&
                    FMath::IsNearlyEqual(Bow->pose.center.z,8.40002f,.001f) && FMath::IsNearlyEqual(Breath->pose.center.z,6.f,.001f) &&
                    !Bow->awake && !Breath->awake))return true;
                StartBow=Bow.GetValue();
                StartBreath=Breath.GetValue();
                StartHash=BrickPositions(*Rig);
                HeldFloor=Floor;
                HeldWall=Wall;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({1025.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Controller->SetControlRotation(FRotator::ZeroRotator);
                Step=EStep::Trip;
                return false;
            }
            if(!Test.TestTrue(TEXT("The same original floor and wall block before, during and after Sees motion"),
                Floor==HeldFloor.Get() && Wall==HeldWall.Get() && Observe(*Rig).bRenderOnly))return true;
            if(Step==EStep::Trip)
            {
                if(End->CurrentPhase()!=frontrooms::migration::run_recede::light_leaves::Phase::Tripped)return false;
                // Both sentinels are behind the trigger's wake and far from the head.
                // Here the walker makes their only motion the row's own B7 behavior.
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({365.,70.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                SendWalk(IE_Pressed);
                bWalking=true;
                Step=EStep::Follow;
                return false;
            }
            if(Step==EStep::Follow)
            {
                if(!Bow || Bow->pose.center.x-StartBow.pose.center.x<.020f ||
                    Pawn->GetVelocity().SizeSquared2D()<FMath::Square(40.))return false;
                const auto& A=StartBow.pose.rotation;
                const auto& B=Bow->pose.rotation;
                const float Dot=FMath::Abs(A.x*B.x+A.y*B.y+A.z*B.z+A.w*B.w);
                const bool bRenderMoved=BrickPositions(*Rig)!=StartHash;
                Test.AddInfo(FString::Printf(TEXT("SEES real DX12 bow displacement %.6f m, rotation dot %.8f, speed %.3f cm/s, awake %d, rendered %d."),
                    Bow->pose.center.x-StartBow.pose.center.x,Dot,Pawn->GetVelocity().Size2D(),Bow->awake,bRenderMoved));
                if(!Test.TestTrue(TEXT("Walking while tripped pulls and turns a real brick four metres ahead of the player"),
                   Bow->awake && Dot<.99998f && bRenderMoved))return true;
                SendWalk(IE_Released);
                bWalking=false;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({600.,70.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Step=EStep::Breathe;
                return false;
            }
            if(Step==EStep::Breathe)
            {
                if(!Breath || StartBreath.pose.center.x-Breath->pose.center.x<.006f ||
                   Pawn->GetVelocity().SizeSquared2D()>=FMath::Square(40.))return false;
                if(!Test.TestTrue(TEXT("An adjacent independent brick breathes toward a stationary player with safe clearance"),
                    Breath->awake && Breath->pose.center.x>=1.20f && BrickPositions(*Rig)!=StartHash))return true;
                Mode->ToggleLookBackTailTiming(true);
                if(!Test.TestTrue(TEXT("A different row requested mid-run is queued without changing the active Sees"),
                    End->PickIndex()==22 && End->RunIndex()==22 && Side.IsSeesActiveForTest()))return true;
                Mode->ResetLookBackRoom(*Pawn);
                Step=EStep::Reset;
                return false;
            }
            if(Step==EStep::Reset)
            {
                if(End->CurrentPhase()!=frontrooms::migration::run_recede::light_leaves::Phase::Armed || End->PickIndex()!=21)return false;
                if(!Test.TestTrue(TEXT("Y restores the exact wall surface and applies queued row 22 with no Sees motion"),
                    Side.IsActive() && !Side.IsSeesActiveForTest() && BrickPositions(*Rig)==StartHash))return true;
                Mode->ToggleLookBackTailTiming(false);
                Step=EStep::Select;
                return false;
            }
            if(End->PickIndex()!=22 || !Side.IsSeesActiveForTest())return false;
            Test.TestTrue(TEXT("N re-arms row 23 at rest on the same wall"),
                Side.GetLayout().Bricks==3164 && BrickPositions(*Rig)==StartHash);
            return true;
        }

    private:
        enum class EStep : uint8 { Armed,Trip,Follow,Breathe,Reset,Select };
        static constexpr int32 BowBrick=2341,BreathBrick=2335; // The two unpinned R15 source fixture witnesses.
        void SendWalk(EInputEvent Event)
        {
            auto* Viewport=Client.Get();
            if(auto* Controller=Player.Get();Controller && Viewport && Viewport->Viewport)
                Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport,INPUTDEVICEID_NONE,EKeys::W,Event,FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        double Deadline;
        EStep Step=EStep::Armed;
        uint32 StartHash=0;
        bool bWalking=false;
        TWeakObjectPtr<UGameViewportClient> Client;
        TWeakObjectPtr<APlayerController> Player;
        TWeakObjectPtr<const UPrimitiveComponent> HeldFloor,HeldWall;
        FrontRoomsRunLightLeavesSide::Source::SkinRead StartBow{},StartBreath{};
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLivingSideR15Test,"FrontRooms.Run.LightLeaves.LivingSideR15",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLivingSideR15Test::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLivingSideR15Client(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLivingSideSeesTest,"FrontRooms.Run.LightLeaves.LivingSideSees",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLivingSideSeesTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLivingSideSeesClient(*this));
    return true;
}

#endif
