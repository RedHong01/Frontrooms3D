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
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Scalability.h"
#include "SceneView.h"

namespace
{
    constexpr float ReferenceTan = .78128563f; // Authored 76-degree vertical lens.
    constexpr float Aspect = 16.f / 9.f;
    const FIntPoint FixtureCell(-14, 5);

    struct FStep
    {
        float ReferenceDistanceCm;
        float TanMultiplier;
        int32 Tier;
    };

    constexpr FStep Steps[] = {
        {300.f, 1.f, 0}, {700.f, 1.f, 1}, {700.f, .5f, 0},
        {700.f, 1.f, 1}, {1500.f, 1.f, 2}, {300.f, 1.f, 0},
    };

    UStaticMeshComponent* FindPart(AActor& Door, const TCHAR* Prefix)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Door);
        for (auto* Part : Parts)
            if (Part->GetName().StartsWith(Prefix)) return Part;
        return nullptr;
    }

    bool HasMesh(const UStaticMeshComponent& Part, const TCHAR* Stem, int32 Tier)
    {
        const FString Name = FString::Printf(TEXT("Kit_DoorFrameBreak_Steel_DA_%s_L%d"), Stem, Tier);
        const FString Path = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorFrameBreak_Steel_DA/") + Name;
        return Part.GetStaticMesh() && Part.GetStaticMesh()->GetOutermost()->GetName() == Path;
    }

    UMaterialInterface* AuthoredMaterial(const TCHAR* Name)
    {
        return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), Name, Name));
    }

    class FFrameLodClient final : public IAutomationLatentCommand
    {
    public:
        explicit FFrameLodClient(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 60.) {}

        ~FFrameLodClient() override
        {
            if (auto* Local = Player.Get(); Local && PreviousTarget.IsValid())
                Local->SetViewTarget(PreviousTarget.Get());
            if (auto* View = Camera.Get()) View->Destroy();
            if (auto* Fixture = Door.Get()) Fixture->Destroy();
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Frame LOD timed out at step %d; eye %s expected %s, vertical tan %.5f expected %.5f; door tick %d."),
                    Step, *LastEye.ToCompactString(), *Eye.ToCompactString(), LastTan, VerticalTan,
                    Door.IsValid() && Door->IsActorTickEnabled()));
                return true;
            }

            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Local = World ? World->GetFirstPlayerController() : nullptr;
            if (!World || !World->HasBegunPlay() || !Client->Viewport || !Local || !Local->GetLocalPlayer()) return false;

            if (!Door.IsValid())
            {
                const auto* Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
                if (!Mode) return Fail(TEXT("The frame client test requires the Level 0 campaign map."));
                const auto Key = [&](EInputEvent Event)
                {
                    Local->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                        EKeys::SpaceBar, Event, FPlatformTime::Cycles64()));
                };
                if (bReleaseStart) { Key(IE_Released); bReleaseStart = false; }
                if (!Mode->GetRuntimeWorld() || !Local->GetPawn() || Local->GetViewTarget() != Local->GetPawn())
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
                return !Start(*World, *Local);
            }

            auto* Fixture = Door.Get();
            auto* Frame = Intact.Get();
            auto* BodyPart = Body.Get();
            auto* InsertPart = Insert.Get();
            auto* Collider = LeafCollision.Get();
            if (!Frame || !BodyPart || !InsertPart || !Collider || !Camera.IsValid() || Local != Player.Get())
                return Fail(TEXT("The live fixture or the local camera was replaced."));
            if (GFrameCounter < BeganStep + 3 || Fixture->IsActorTickEnabled()) return false;

            FSceneViewProjectionData Projection;
            if (!Local->GetLocalPlayer()->GetProjectionData(Client->Viewport, Projection) ||
                !Projection.IsPerspectiveProjection() || Projection.ProjectionMatrix.M[1][1] <= 0.) return false;
            LastEye = Projection.ViewOrigin;
            LastTan = static_cast<float>(1. / Projection.ProjectionMatrix.M[1][1]);
            if (!LastEye.Equals(Eye, .2) || !FMath::IsNearlyEqual(LastTan, VerticalTan, .001f)) return false;

            const int32 ExpectedTier = Steps[Step].Tier;
            Test.AddInfo(FString::Printf(TEXT("Live frame LOD step %d: eye %s, distance %.1f cm, vertical tan %.4f, bias %.2f, expected L%d."),
                Step, *LastEye.ToCompactString(), FVector::Distance(Center, LastEye), LastTan, Bias, ExpectedTier));
            if (!Test.TestTrue(TEXT("The world view changes the same real D2 frame components to their exact authored meshes"),
                BodyPart == FindPart(*Fixture, TEXT("BreakFrameBody")) && InsertPart == FindPart(*Fixture, TEXT("BreakFrameInsert")) &&
                HasMesh(*BodyPart, TEXT("body"), ExpectedTier) && HasMesh(*InsertPart, TEXT("ins_D2"), ExpectedTier) &&
                BodyPart->IsVisible() && InsertPart->IsVisible() && !Frame->IsVisible())) return true;

            const FName BrownSlot(TEXT("Prop_SteelBrown"));
            const FName ChromeSlot(TEXT("Prop_Chrome"));
            const int32 ChromeIndex = BodyPart->GetMaterialIndex(ChromeSlot);
            Test.TestTrue(TEXT("The real stock steel and authored near/mid satin chrome survive switching"),
                BodyPart->GetMaterialByName(BrownSlot) == Brown.Get() &&
                InsertPart->GetMaterialByName(BrownSlot) == Brown.Get() &&
                (ExpectedTier == 2 ? ChromeIndex == INDEX_NONE : ChromeIndex != INDEX_NONE &&
                    BodyPart->GetMaterial(ChromeIndex) == Satin.Get()));
            Test.TestTrue(TEXT("The intact frame and both replacements stay visual-only while the actual leaf keeps its collider"),
                Collider == Fixture->FindComponentByClass<UBoxComponent>() &&
                Collider->GetCollisionEnabled() == OriginalCollision && Collider->GetCollisionProfileName() == OriginalProfile &&
                Collider->GetUnscaledBoxExtent().Equals(OriginalExtent) && Frame->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                BodyPart->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                InsertPart->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

            if (++Step < UE_ARRAY_COUNT(Steps))
            {
                PositionCamera();
                return false;
            }

            Fixture->InitializeDoor({FixtureCell, true}, nullptr, {}, EFrontRoomsDoorFinish::Office);
            Test.TestTrue(TEXT("The normal reinitialization restores the intact frame and unregisters both visual parts"),
                Frame->IsVisible() && !BodyPart->IsRegistered() && !InsertPart->IsRegistered() &&
                Collider->GetCollisionEnabled() == OriginalCollision);
            return true;
        }

    private:
        bool Fail(const TCHAR* Message)
        {
            Test.AddError(Message);
            return true;
        }

        bool Start(UWorld& World, APlayerController& Local)
        {
            const FVector Origin = Local.GetPawn()->GetActorLocation() + FVector(0., 0., 3000.);
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Spawn.ObjectFlags = RF_Transient;
            Player = &Local;
            PreviousTarget = Local.GetViewTarget();
            Door = World.SpawnActor<AFrontRoomsStreamedDoor>(Origin, FRotator::ZeroRotator, Spawn);
            Camera = World.SpawnActor<ACameraActor>(Origin, FRotator::ZeroRotator, Spawn);
            if (!Test.TestTrue(TEXT("The actual client world spawned a streamed door and a view camera"), Door.IsValid() && Camera.IsValid()))
                return false;

            Door->InitializeDoor({FixtureCell, true}, nullptr, {}, EFrontRoomsDoorFinish::Office);
            Intact = FindPart(*Door.Get(), TEXT("FrameMesh"));
            LeafCollision = Door->FindComponentByClass<UBoxComponent>();
            Brown = AuthoredMaterial(TEXT("M_Prop_SteelBrown"));
            Satin = AuthoredMaterial(TEXT("M_Prop_ChromeSatin"));
            if (!Test.TestTrue(TEXT("The intact Office frame, original collider and two actual stock material packages loaded"),
                Door->HasAuthoredAppearance() && Intact.IsValid() && LeafCollision.IsValid() &&
                Intact->GetStaticMesh() && Intact->GetStaticMesh()->GetName().EndsWith(TEXT("Steel_DA_LOD0")) &&
                LeafCollision->GetCollisionEnabled() != ECollisionEnabled::NoCollision && Brown.IsValid() && Satin.IsValid()))
                return false;

            OriginalCollision = LeafCollision->GetCollisionEnabled();
            OriginalProfile = LeafCollision->GetCollisionProfileName();
            OriginalExtent = LeafCollision->GetUnscaledBoxExtent();
            Center = Intact->GetComponentTransform().TransformPosition(FVector(50., 0., 107.43999481201172));
            const float QualityBias[] = {.4f, .7f, 1.f, 2.f};
            Bias = QualityBias[FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality, 0, 3)];

            auto* Projection = Camera->GetCameraComponent();
            Projection->SetAspectRatio(Aspect);
            Projection->SetConstraintAspectRatio(true);
            Local.SetViewTarget(Camera.Get());
            PositionCamera();

            if (!Test.TestTrue(TEXT("A normal Relay impact puts the authored Office frame into D2"),
                Door->StrikeForRelay(2, 4, .5f) && Door->GetRelayDamageStage() == 3 && !Door->IsBroken()))
                return false;
            Body = FindPart(*Door.Get(), TEXT("BreakFrameBody"));
            Insert = FindPart(*Door.Get(), TEXT("BreakFrameInsert"));
            return Test.TestTrue(TEXT("The production damage handler mounted both frame components"), Body.IsValid() && Insert.IsValid());
        }

        void PositionCamera()
        {
            const auto& Next = Steps[Step];
            VerticalTan = ReferenceTan * Next.TanMultiplier;
            Eye = Center + FVector(0., Next.ReferenceDistanceCm * Bias, 0.);
            Camera->SetActorLocationAndRotation(Eye, (Center - Eye).Rotation());
            const float HorizontalFov = FMath::RadiansToDegrees(2.f * FMath::Atan(VerticalTan * Aspect));
            Camera->GetCameraComponent()->SetFieldOfView(HorizontalFov);
            BeganStep = GFrameCounter;
        }

        FAutomationTestBase& Test;
        TWeakObjectPtr<APlayerController> Player;
        TWeakObjectPtr<AActor> PreviousTarget;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        TWeakObjectPtr<ACameraActor> Camera;
        TWeakObjectPtr<UStaticMeshComponent> Intact, Body, Insert;
        TWeakObjectPtr<UBoxComponent> LeafCollision;
        TWeakObjectPtr<UMaterialInterface> Brown, Satin;
        ECollisionEnabled::Type OriginalCollision = ECollisionEnabled::NoCollision;
        FName OriginalProfile;
        FVector OriginalExtent = FVector::ZeroVector;
        FVector Center = FVector::ZeroVector;
        FVector Eye = FVector::ZeroVector;
        FVector LastEye = FVector::ZeroVector;
        float Bias = 1.f;
        float VerticalTan = 0.f;
        float LastTan = 0.f;
        uint64 BeganStep = 0;
        int32 Step = 0;
        double Deadline;
        double NextStart = 0.;
        bool bReleaseStart = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFrameLodClientTest, "FrontRooms.Doors.Play.FrameLod",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFrameLodClientTest::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddError(TEXT("Frame LOD client acceptance requires a real local render viewport."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FFrameLodClient(*this));
    return true;
}

#endif
