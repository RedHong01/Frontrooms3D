#include "FrontRoomsCampaign.h"
#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsOfficeKitLod.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Scalability.h"
#include "SceneView.h"

namespace
{
    constexpr float ReferenceTan = .78128563f;
    constexpr float Aspect = 16.f / 9.f;
    const FIntPoint FixtureCell(-14, 5);
    const FName LiteDark(TEXT("LiteDark"));

    UStaticMeshComponent* PartByName(AActor& Owner, FName Name)
    {
        for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(&Owner))
            if (Part->GetFName() == Name) return Part;
        return nullptr;
    }

    UStaticMeshComponent* RenderTier(AActor& Owner, const FString& MeshName)
    {
        for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(&Owner))
            if (Part->IsVisible() && Part->GetName().StartsWith(TEXT("DoorLeafLod")) &&
                Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == MeshName) return Part;
        return nullptr;
    }

    UMaterialInstanceDynamic* Mask(const UStaticMeshComponent& Part, float& Progress, float& Incoming)
    {
        for (int32 Slot = 0; Slot < Part.GetNumMaterials(); ++Slot)
        {
            auto* Mid = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Slot));
            if (Mid && Mid->GetBlendMode() == BLEND_Masked &&
                Mid->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsOfficeKitLod::FadeProgress), Progress) &&
                Mid->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsOfficeKitLod::FadeIncoming), Incoming)) return Mid;
        }
        return nullptr;
    }

    bool ReadGlass(const UStaticMeshComponent& Part, float& Dark)
    {
        for (int32 Slot = 0; Slot < Part.GetNumMaterials(); ++Slot)
        {
            const auto* Mid = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Slot));
            if (Mid && IsTranslucentBlendMode(Mid->GetBlendMode()) &&
                Mid->GetScalarParameterValue(FMaterialParameterInfo(LiteDark), Dark)) return true;
        }
        return false;
    }

    struct FFixture
    {
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        TWeakObjectPtr<UBoxComponent> Collider;
        FString BodyStem;
        FString CassetteStem;
        FString ArmorStem;
        FString WindowArmor;
        FString LeakMesh;
        FName Profile;
        FVector Extent = FVector::ZeroVector;
        ECollisionEnabled::Type Collision = ECollisionEnabled::NoCollision;

        UStaticMeshComponent* Find(const FString& Stem, int32 Tier) const
        {
            return RenderTier(*Door.Get(), FString::Printf(TEXT("%s%d"), *Stem, Tier));
        }
    };

    class FLeafLodClient final : public IAutomationLatentCommand
    {
    public:
        explicit FLeafLodClient(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 65.) {}

        ~FLeafLodClient() override
        {
            if (auto* Controller = Player.Get(); Controller && PreviousTarget.IsValid())
                Controller->SetViewTarget(PreviousTarget.Get());
            if (auto* View = Camera.Get()) View->Destroy();
            for (auto& Fixture : Fixtures)
                if (auto* Door = Fixture.Door.Get()) Door->Destroy();
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
                return Fail(FString::Printf(TEXT("Door leaf LOD timeout at phase %d. Actual camera %s, expected %s."),
                    Phase, *LastEye.ToCompactString(), *Eye.ToCompactString()));
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
            if (!World || !World->HasBegunPlay() || !Client->Viewport || !Controller || !Controller->GetLocalPlayer())
                return false;
            if (!Camera.IsValid())
            {
                const auto* Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
                if (!Mode) return Fail(TEXT("The leaf LOD client fixture requires Level 0."));
                const auto Key = [&](EInputEvent Event)
                {
                    Controller->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                        EKeys::SpaceBar, Event, FPlatformTime::Cycles64()));
                };
                if (bReleaseStart) { Key(IE_Released); bReleaseStart = false; }
                if (!Mode->GetRuntimeWorld() || !Controller->GetPawn() || Controller->GetViewTarget() != Controller->GetPawn())
                {
                    const double Now = FPlatformTime::Seconds();
                    if (Now >= NextStart)
                    {
                        Key(IE_Pressed);
                        bReleaseStart = true;
                        NextStart = Now + .75;
                    }
                    return false;
                }
                return !Start(*World, *Controller);
            }

            if (!Fixtures[0].Door.IsValid() || !Fixtures[1].Door.IsValid() || Controller != Player.Get())
                return Fail(TEXT("The live door fixture or the local controller disappeared."));
            FSceneViewProjectionData Projection;
            if (!Controller->GetLocalPlayer()->GetProjectionData(Client->Viewport, Projection) ||
                !Projection.IsPerspectiveProjection()) return false;
            LastEye = Projection.ViewOrigin;
            if (!LastEye.Equals(Eye, .2) || GFrameCounter < PlacedFrame + 2) return false;

            if (Phase == 0)
            {
                if (Fixtures[0].Door->IsActorTickEnabled() || Fixtures[1].Door->IsActorTickEnabled()) return false;
                if (!CheckStable(0) || !CheckCollision()) return true;
                Fixtures[1].Door->SetRunGoalLiteReady(true);
                Move(700.f);
            }
            else if (Phase == 1)
            {
                if (!CheckTransition(0, 1)) return false;
                auto* Outgoing = Fixtures[1].Find(Fixtures[1].BodyStem, 0);
                auto* Incoming = Fixtures[1].Find(Fixtures[1].BodyStem, 1);
                const auto* Stock = PartByName(*Fixtures[1].Door.Get(), TEXT("DamagedBody"));
                float Dark0 = -1.f, Dark1 = -1.f, Authored = -1.f;
                Test.TestTrue(TEXT("Both translucent Ward draws receive the current source LiteDark"),
                    Stock && Outgoing && Incoming && ReadGlass(*Stock, Authored) &&
                    ReadGlass(*Outgoing, Dark0) && ReadGlass(*Incoming, Dark1) && Authored >= 0.f && Authored < .999f &&
                    FMath::IsNearlyEqual(Dark0, Authored, .0001f) && FMath::IsNearlyEqual(Dark1, Authored, .0001f));
            }
            else if (Phase == 2)
            {
                if (Fixtures[0].Find(Fixtures[0].BodyStem, 0) || Fixtures[1].Find(Fixtures[1].BodyStem, 0))
                    return false;
                if (!CheckStable(1) || !CheckCollision()) return true;
                Fixtures[0].Door->StrikeForRelay(1, 4, .7f);
                Move(1500.f);
            }
            else if (Phase == 3)
            {
                if (!CheckTransition(1, 2)) return false;
                auto* Leak = RenderTier(*Fixtures[0].Door.Get(), Fixtures[0].LeakMesh);
                auto* Source = PartByName(*Fixtures[0].Door.Get(), TEXT("DoorLeakCard"));
                FLinearColor Stored = FLinearColor::Black, Driven = FLinearColor::Black;
                const FMaterialParameterInfo Color(FrontRoomsDoorLeakMaterial::ColorParameter);
                Test.TestTrue(TEXT("The disappearing leak draws the live source LeakColor during the opacity handoff"),
                    Leak && Source && Leak->GetMaterial(0) && Source->GetMaterial(0) &&
                    Leak->GetMaterial(0)->GetVectorParameterValue(Color, Driven) &&
                    Source->GetMaterial(0)->GetVectorParameterValue(Color, Stored) &&
                    Driven.R > .23f && Driven.Equals(Stored, .001f));
            }
            else if (Phase == 4)
            {
                if (Fixtures[0].Find(Fixtures[0].BodyStem, 1) || Fixtures[1].Find(Fixtures[1].BodyStem, 1))
                    return false;
                if (!CheckStable(2) || !CheckCollision()) return true;
                auto& Door = *Fixtures[0].Door.Get();
                const auto* OldDraw = Fixtures[0].Find(Fixtures[0].BodyStem, 2);
                Door.InitializeDoor({FixtureCell, true}, nullptr, {}, EFrontRoomsDoorFinish::Office);
                const auto* Intact = PartByName(Door, TEXT("LeafMesh"));
                const auto* Lever = PartByName(Door, TEXT("LeverS"));
                Test.TestTrue(TEXT("Reinitializing the streamed door removes the outgoing LOD draw"),
                    OldDraw && !OldDraw->IsRegistered());
                Test.TestTrue(TEXT("Reinitializing restores the intact leaf and its original hardware"),
                    Intact && Intact->IsVisible() && Lever && Lever->IsVisible());
                for (const TCHAR* Name : {TEXT("DamagedBody"), TEXT("DamageCassette"), TEXT("DamagedArmor"), TEXT("DoorLeakCard")})
                {
                    const auto* Damage = PartByName(Door, Name);
                    Test.TestTrue(Name, Damage && !Damage->GetStaticMesh() && !Damage->IsVisible());
                }
                CheckCollision();
                return true;
            }
            ++Phase;
            return false;
        }

    private:
        bool Fail(const FString& Message)
        {
            Test.AddError(Message);
            return true;
        }

        bool Start(UWorld& World, APlayerController& Controller)
        {
            Player = &Controller;
            PreviousTarget = Controller.GetViewTarget();
            const float Quality[] = {.4f, .7f, 1.f, 2.f};
            Bias = Quality[FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality, 0, 3)];
            const FVector Origin = Controller.GetPawn()->GetActorLocation() + FVector(0., 0., 3000.);
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Spawn.ObjectFlags = RF_Transient;
            Camera = World.SpawnActor<ACameraActor>(Origin, FRotator::ZeroRotator, Spawn);
            if (!Test.TestTrue(TEXT("The test has an actual camera in the client world"), Camera.IsValid())) return false;
            auto* Lens = Camera->GetCameraComponent();
            Lens->SetAspectRatio(Aspect);
            Lens->SetConstraintAspectRatio(true);
            Lens->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(ReferenceTan * Aspect)));

            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fixtures); ++Index)
            {
                auto& Fixture = Fixtures[Index];
                const bool bWard = Index == 1;
                FVector Offset(Index * 140. * Bias, 0., 0.);
                Fixture.Door = World.SpawnActor<AFrontRoomsStreamedDoor>(Origin + Offset, FRotator::ZeroRotator, Spawn);
                if (!Fixture.Door.IsValid()) return false;
                Fixture.Door->InitializeDoor({FixtureCell, true}, nullptr, {},
                    bWard ? EFrontRoomsDoorFinish::RunGoal : EFrontRoomsDoorFinish::Office);
                if (!Test.TestTrue(TEXT("The real imported intact leaf is available"), Fixture.Door->HasAuthoredAppearance())) return false;
                if (bWard) Fixture.Door->SetRunGoalLiteReady(false);
                const auto* Leaf = PartByName(*Fixture.Door.Get(), TEXT("LeafMesh"));
                if (!Leaf) return false;
                if (!bWard)
                {
                    Center = Leaf->GetComponentTransform().TransformPosition(FVector(50.01, 0., 105.5));
                    Controller.SetViewTarget(Camera.Get());
                    Move(300.f);
                }
                if (!Test.TestTrue(TEXT("The actual impact leaves a D1 leaf"),
                    Fixture.Door->StrikeForRelay(1, 4, .5f) && Fixture.Door->GetRelayDamageStage() == 2)) return false;
                Fixture.Collider = Fixture.Door->FindComponentByClass<UBoxComponent>();
                if (!Fixture.Collider.IsValid()) return false;
                Fixture.Collision = Fixture.Collider->GetCollisionEnabled();
                Fixture.Profile = Fixture.Collider->GetCollisionProfileName();
                Fixture.Extent = Fixture.Collider->GetUnscaledBoxExtent();
                Fixture.BodyStem = bWard ? TEXT("Kit_DoorLeafBreak_Ward_DA_body_L") : TEXT("Kit_DoorLeafBreak_Veneer_DA_body_L");
                for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Fixture.Door.Get()))
                {
                    if (!Part->GetStaticMesh()) continue;
                    const FString Name = Part->GetStaticMesh()->GetName();
                    if (Name.EndsWith(TEXT("_cas_D1_L0"))) Fixture.CassetteStem = Name.LeftChop(1);
                    if (Name.EndsWith(TEXT("_armor_D1_L0"))) Fixture.ArmorStem = Name.LeftChop(1);
                    if (Name.EndsWith(TEXT("_armor_win_L2"))) Fixture.WindowArmor = Name;
                    if (Name.EndsWith(TEXT("_leak_D1"))) Fixture.LeakMesh = Name;
                }
                if (!Test.TestTrue(TEXT("The exact production stage offers the authored D1 cassette and optional Ward plates"),
                    !Fixture.CassetteStem.IsEmpty() && !Fixture.LeakMesh.IsEmpty() &&
                    (bWard ? !Fixture.ArmorStem.IsEmpty() && !Fixture.WindowArmor.IsEmpty() : Fixture.ArmorStem.IsEmpty())))
                    return false;
            }
            return true;
        }

        void Move(float DistanceCm)
        {
            Eye = Center + FVector(70. * Bias, DistanceCm * Bias, 0.);
            Camera->SetActorLocationAndRotation(Eye, (Center - Eye).Rotation());
            PlacedFrame = GFrameCounter;
        }

        bool CheckCollision()
        {
            for (const auto& Fixture : Fixtures)
            {
                const auto* Collider = Fixture.Collider.Get();
                if (!Test.TestTrue(TEXT("The original leaf owns the unchanged physical collider"),
                    Collider && Collider == Fixture.Door->FindComponentByClass<UBoxComponent>() &&
                    Collider->GetCollisionEnabled() == Fixture.Collision && Collider->GetCollisionProfileName() == Fixture.Profile &&
                    Collider->GetUnscaledBoxExtent().Equals(Fixture.Extent))) return false;
                for (const auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Fixture.Door.Get()))
                    if (Part->GetName().StartsWith(TEXT("DoorLeafLod")) &&
                        !Test.TestTrue(TEXT("A live LOD mesh never owns collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
                        return false;
            }
            return true;
        }

        bool CheckStable(int32 Tier)
        {
            for (const auto& Fixture : Fixtures)
                if (!Test.TestTrue(FString::Printf(TEXT("The live camera selects the real body and D1 cassette meshes at L%d"), Tier),
                    Fixture.Find(Fixture.BodyStem, Tier) && Fixture.Find(Fixture.CassetteStem, Tier) &&
                    (RenderTier(*Fixture.Door.Get(), Fixture.LeakMesh) != nullptr) == (Tier < 2))) return false;
            const auto& Ward = Fixtures[1];
            return Test.TestTrue(TEXT("Ward stage armor occupies the near/mid groups and only the window armor occupies L2"),
                Tier < 2 ? Ward.Find(Ward.ArmorStem, Tier) && !RenderTier(*Ward.Door.Get(), Ward.WindowArmor)
                         : RenderTier(*Ward.Door.Get(), Ward.WindowArmor) && !Ward.Find(Ward.ArmorStem, 0) && !Ward.Find(Ward.ArmorStem, 1));
        }

        bool CheckTransition(int32 From, int32 To)
        {
            for (const auto& Fixture : Fixtures)
            {
                auto* Outgoing = Fixture.Find(Fixture.BodyStem, From);
                auto* Incoming = Fixture.Find(Fixture.BodyStem, To);
                if (!Outgoing || !Incoming) return false;
                float OutProgress = 0.f, OutSign = 0.f, InProgress = 0.f, InSign = 0.f;
                if (!Mask(*Outgoing, OutProgress, OutSign) || !Mask(*Incoming, InProgress, InSign) ||
                    OutProgress <= .10f || OutProgress >= .90f) return false;
                Test.TestTrue(TEXT("Both actual authored opacity masks use the same intermediate coverage with opposite sides"),
                    FMath::IsNearlyEqual(OutProgress, InProgress, .0001f) && OutSign == 0.f && InSign == 1.f &&
                    Fixture.Find(Fixture.CassetteStem, From) && Fixture.Find(Fixture.CassetteStem, To));
            }
            return true;
        }

        FAutomationTestBase& Test;
        FFixture Fixtures[2];
        TWeakObjectPtr<APlayerController> Player;
        TWeakObjectPtr<AActor> PreviousTarget;
        TWeakObjectPtr<ACameraActor> Camera;
        FVector Center = FVector::ZeroVector;
        FVector Eye = FVector::ZeroVector;
        FVector LastEye = FVector::ZeroVector;
        double Deadline;
        double NextStart = 0.;
        uint64 PlacedFrame = 0;
        float Bias = 1.f;
        int32 Phase = 0;
        bool bReleaseStart = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLeafLodClientTest, "FrontRooms.Doors.Play.LeafLod",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLeafLodClientTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddError(TEXT("Door leaf LOD client acceptance requires a local render viewport."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FLeafLodClient(*this));
    return true;
}

#endif
