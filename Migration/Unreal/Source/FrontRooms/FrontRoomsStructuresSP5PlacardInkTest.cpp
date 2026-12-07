#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5PlacardInk.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsViewportAudit.h"

#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "DynamicRHI.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Text/STextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5PlacardInkTest, "FrontRooms.Structures.SP5.PlacardInk",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP5PlacardInkTest::RunTest(const FString&)
{
    namespace Signs = FrontRoomsStructuresSP5SignHardware;
    auto* World = GEngine ? UWorld::CreateWorld(EWorldType::Game, false) : nullptr;
    if (!TestNotNull(TEXT("Game world to mount both authored placard variants"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    const auto Check = [this](const AActor& Actor, bool bNew)
    {
        const auto* Face = Signs::FindAnchors(Actor).Placard;
        const auto* Board = Actor.FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.PlacardBoard"));
        if (!TestTrue(TEXT("Original mounted placard keeps its authored blocking board"),
            Face && Board && Board->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics &&
            Board->GetRelativeLocation().Equals(FVector(2., 0., bNew ? -62.65 : -69.25), .02)))
            return false;

        const auto* Header = Actor.FindComponentByTag<UWidgetComponent>(TEXT("SP5Sign.PlacardHeading"));
        const auto* Body = Actor.FindComponentByTag<UWidgetComponent>(TEXT("SP5Sign.PlacardBody"));
        const auto CheckWidget = [Face](const UWidgetComponent* Draw, double Top)
        {
            return Draw && Draw->GetAttachParent() == Face &&
                Draw->GetRelativeLocation().Equals(FVector(-.2, -60., -Top), .001) &&
                Draw->GetForwardVector().Equals(-Face->GetForwardVector(), .0001) &&
                Draw->GetWidgetSpace() == EWidgetSpace::World && !Draw->GetTwoSided() &&
                Draw->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Draw->CastShadow;
        };
        if (!TestTrue(TEXT("Two one-sided world text layers preserve front depth and collider"), CheckWidget(Header, 0.) && CheckWidget(Body, 15.)))
            return false;

        const auto Heading = Header->GetSlateWidget();
        const auto Text = Body->GetSlateWidget();
        if (!TestTrue(TEXT("The original compact headline and both complete authored columns are mounted"),
            Heading.IsValid() && Heading->GetChildren()->Num() == 2 && Text.IsValid() &&
            Text->GetChildren()->Num() == (bNew ? 48 : 51))) return false;

        const auto Row = [](SWidget& Canvas, int32 Index) -> const STextBlock&
        {
            return *StaticCastSharedRef<const STextBlock>(Canvas.GetChildren()->GetChildAt(Index));
        };
        if (!TestTrue(TEXT("The exact title, authored greybox variant and final question survive the native bake"),
            Row(*Heading, 0).GetText().EqualTo(FText::FromString(TEXT("SP5"))) &&
            Row(*Heading, 1).GetText().EqualTo(FText::FromString(TEXT("Run!：一路下坡到卸货间"))) &&
            Row(*Text, 16).GetText().EqualTo(FText::FromString(TEXT("灰盒占位"))) &&
            Row(*Text, bNew ? 22 : 25).GetText().EqualTo(FText::FromString(TEXT("要你决定"))) &&
            Row(*Text, bNew ? 47 : 50).GetText().EqualTo(FText::FromString(TEXT("你走过、说可以，才进游戏。）")))))
            return false;
        const auto Greybox = Row(*Text, 17).GetText().ToString();
        if (!TestTrue(TEXT("The selected version uses the original first line of its own left greybox block"),
            Greybox.StartsWith(bNew ? TEXT("卷帘门上的门号") : TEXT("铁丝网储物笼")))) return false;

        int32 Keylines = 0;
        int32 Accents = 0;
        for (const USceneComponent* Child : Face->GetAttachChildren())
        {
            const bool bKeyline = Child->ComponentHasTag(TEXT("SP5Sign.PlacardKeyline"));
            const bool bAccent = Child->ComponentHasTag(TEXT("SP5Sign.PlacardAccent"));
            if (!bKeyline && !bAccent) continue;
            const auto* Quad = Cast<UStaticMeshComponent>(Child);
            const auto* Material = Quad ? Quad->GetMaterial(0) : nullptr;
            if (!TestTrue(TEXT("Render-only and outward original keyline or yellow rule sits six mm in front of the board"),
                Quad && Material && Material->GetFName() == (bAccent ? TEXT("M_KitRowGaugeAccent") : TEXT("M_KitRowKeylineInk")) &&
                Quad->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Quad->CastShadow &&
                FMath::IsNearlyEqual(Quad->GetRelativeLocation().X, -.1, .001) &&
                Quad->GetRelativeTransform().GetRotation().GetUpVector().Equals(-FVector::ForwardVector, .0001))) return false;
            if (bAccent)
            {
                const auto Extent = Quad->CalcBounds(Quad->GetComponentTransform()).GetBox().GetSize();
                if (!TestTrue(TEXT("Question accent is .6 cm wide and 91.6 cm tall"),
                    FMath::IsNearlyEqual(FMath::Max(Extent.X, Extent.Y), .6, .001) &&
                    FMath::IsNearlyEqual(Extent.Z, 91.6, .001))) return false;
                ++Accents;
            }
            else ++Keylines;
        }
        return TestTrue(TEXT("Four white chip edges and one yellow question rule"), Keylines == 4 && Accents == 1);
    };

    FrontRoomsStructuresSP5::FScene Scene;
    if (!TestTrue(TEXT("The production scene mounts the NEW reading surface"), Scene.Build(*World))) return false;
    ON_SCOPE_EXIT { Scene.Reset(); };
    if (!Check(*Scene.GetSceneActor(), true)) return false;

    auto* Alternate = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Alternate, TEXT("PlacardTodayRoot"), RF_Transient);
    Alternate->AddInstanceComponent(Root);
    Alternate->SetRootComponent(Root);
    Root->SetMobility(EComponentMobility::Static);
    Root->RegisterComponent();
    if (!TestTrue(TEXT("The same native hardware and lettering support the authored TODAY variant"),
        Signs::Build(*Alternate, *Root, Signs::EVariant::Today) &&
        FrontRoomsStructuresSP5PlacardInk::Mount(*Alternate, Signs::EVariant::Today))) return false;
    return Check(*Alternate, false);
}


namespace
{
    class FSP5PlacardView final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5PlacardView(FAutomationTestBase& InTest) : Test(InTest) {}
        ~FSP5PlacardView() override
        {
            if (auto* Pawn = PlayerPawn.Get())
                Pawn->SetActorLocationAndRotation(Arrival, ArrivalRotation, false, nullptr, ETeleportType::TeleportPhysics);
            if (auto* Driver = Controller.Get()) Driver->SetControlRotation(ArrivalAim);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(TEXT("The SP5 source reading-position capture timed out."));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Driver = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Driver ? Driver->GetPawn<AFrontRoomsStructuresSP5Walker>() : nullptr;
            const auto* Owner = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            if (!Pawn || !Owner || Driver->GetViewTarget() != Pawn || !Driver->IsLocalController()) return false;
            if (!Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;

            const auto* Face = FrontRoomsStructuresSP5SignHardware::FindAnchors(*Owner).Placard;
            const auto* Board = Owner->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.PlacardBoard"));
            if (!Test.TestTrue(TEXT("Actual SP5 mounts the source board, heading and both columns before the view"),
                Face && Board && Owner->FindComponentByTag<UWidgetComponent>(TEXT("SP5Sign.PlacardHeading")) &&
                Owner->FindComponentByTag<UWidgetComponent>(TEXT("SP5Sign.PlacardBody")))) return true;

            const auto Transform = Face->GetComponentTransform();
            const double Height = Board->GetStaticMesh()->GetBoundingBox().GetSize().Z * Board->GetRelativeScale3D().Z;
            const FCollisionQueryParams Queries(SCENE_QUERY_STAT(SP5PlacardView), false, Pawn);
            if (!PlayerPawn.IsValid())
            {
                // The original close reading stance is 0.90 m from the front face. Keep gameplay collision in the check.
                const FVector Stance = Transform.TransformPosition(FVector(-89.5, 0., 0.));
                const auto Cell = FrontRoomsStructuresSP5::ToLocal(Stance);
                const auto Floor = FrontRoomsStructuresSP5::Source::FloorAt(Cell.z) * 100.;
                const FVector Feet(Stance.X, Stance.Y, Floor);
                FHitResult FloorHit;
                if (!Test.TestTrue(TEXT("The real ramp supports the original reading stance"),
                    World->LineTraceSingleByChannel(FloorHit, Feet + FVector::UpVector * 12.,
                        Feet - FVector::UpVector * 12., ECC_Pawn, Queries) &&
                    FMath::Abs(FloorHit.ImpactPoint.Z - Floor) < 1.)) return true;

                const auto* Capsule = Pawn->GetCapsuleComponent();
                const FVector Spot = FloorHit.ImpactPoint + FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() + 2.2);
                if (!Test.TestFalse(TEXT("The original reading stance has room for the native gameplay capsule"),
                    World->OverlapBlockingTestByProfile(Spot, FQuat::Identity, Capsule->GetCollisionProfileName(),
                        Capsule->GetCollisionShape(), Queries))) return true;

                Arrival = Pawn->GetActorLocation();
                ArrivalRotation = Pawn->GetActorRotation();
                ArrivalAim = Driver->GetControlRotation();
                PlayerPawn = Pawn;
                Controller = Driver;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);

                FMinimalViewInfo View;
                Pawn->CalcCamera(0.f, View);
                const FVector Top = Transform.TransformPosition(FVector(-.2, 0., 0.));
                const FVector Bottom = Transform.TransformPosition(FVector(-.2, 0., -Height));
                Aim = ((Top - View.Location).GetSafeNormal() + (Bottom - View.Location).GetSafeNormal()).Rotation();
                Driver->SetControlRotation(Aim);
                return false;
            }
            if (!bCheckedView)
            {
                FVector Eye;
                FRotator Current;
                Driver->GetPlayerViewPoint(Eye, Current);
                if (!Current.Equals(Aim, .1)) return false;
                FHitResult Hit;
                const FVector BoardCentre = Transform.TransformPosition(FVector(2., 0., -.5 * Height));
                if (!Test.TestTrue(TEXT("Actual camera reads the correct side unobstructed at the source's 90 cm stance"),
                    FMath::IsNearlyEqual(Transform.InverseTransformPosition(Eye).X, -89.5, 1.5) &&
                    World->LineTraceSingleByChannel(Hit, Eye, BoardCentre, ECC_Visibility, Queries) &&
                    Hit.GetComponent() == Board)) return true;
                for (double Y : {-60., 60.})
                    for (double Z : {-Height, 0.})
                    {
                        FVector2D Pixel;
                        if (!Test.TestTrue(TEXT("All four original board corners land inside the real 1080p view"),
                            Driver->ProjectWorldLocationToScreen(Transform.TransformPosition(FVector(-.2, Y, Z)), Pixel) &&
                            Pixel.X >= 0. && Pixel.Y >= 0. && Pixel.X < 1920. && Pixel.Y < 1080.)) return true;
                    }
                Test.AddInfo(FString::Printf(TEXT("SP5 original reading stance eye %s board centre %s."),
                    *Eye.ToString(), *BoardCentre.ToString()));
                bCheckedView = true;
            }
            return Audit.Ready(Test, *Viewport, TEXT("sp5-placard-near"), 0, 12);
        }

    private:
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline = FPlatformTime::Seconds() + 45.;
        TWeakObjectPtr<AFrontRoomsStructuresSP5Walker> PlayerPawn;
        TWeakObjectPtr<APlayerController> Controller;
        FVector Arrival = FVector::ZeroVector;
        FRotator ArrivalRotation = FRotator::ZeroRotator;
        FRotator ArrivalAim = FRotator::ZeroRotator;
        FRotator Aim = FRotator::ZeroRotator;
        bool bCheckedView = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5PlacardViewTest, "FrontRooms.Visual.Play.SP5Placard",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5PlacardViewTest::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12 || !FrontRoomsViewportAudit::FFrame().IsEnabled())
    {
        AddError(TEXT("SP5 placard capture requires a real DX12 client and -FrontRoomsAuditFrames=<fresh path>."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FSP5PlacardView(*this));
    return true;
}
#endif
