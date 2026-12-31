#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

class FFrontRoomsTitleWarmupReuseRun final : public IAutomationLatentCommand
{
public:
    explicit FFrontRoomsTitleWarmupReuseRun(FAutomationTestBase& InTest)
        : Test(InTest), BeganAt(FPlatformTime::Seconds()), Deadline(BeganAt + 155.),
          bLate(FParse::Param(FCommandLine::Get(), TEXT("frontRoomsWarmupReuseLate")))
    {
    }

    ~FFrontRoomsTitleWarmupReuseRun() override
    {
        if (bSpaceHeld) SendKey(EKeys::SpaceBar, IE_Released);
        if (bForwardHeld) SendKey(EKeys::W, IE_Released);
    }

    bool Update() override
    {
        const double Now = FPlatformTime::Seconds();
        auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
        auto* World = Client ? Client->GetWorld() : nullptr;
        auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Local = World ? World->GetFirstPlayerController() : nullptr;
        auto* Title = Local ? Cast<AFrontRoomsTitleCamera>(Local->GetViewTarget()) : nullptr;
        if (Now >= Deadline)
        {
            const auto* Candidate = Title ? Title->WarmSlot.Get() : nullptr;
            const APawn* Pawn = Local ? Local->GetPawn<APawn>() : nullptr;
            Test.AddError(FString::Printf(
                TEXT("Title warmup reuse timed out in step %d after %.2fs. Title phase=%d, prompt=%d, views=%d, slot chunks=%d, campaign=%s, pawn=%s."),
                static_cast<int32>(Step), Now - BeganAt,
                Title ? static_cast<int32>(Title->Warmup.Phase()) : INDEX_NONE,
                Title && Title->ShouldShowStartPrompt(), Title ? Title->WarmViews : INDEX_NONE,
                Candidate ? Candidate->GetLoadedChunkCount() : INDEX_NONE,
                *GetNameSafe(Mode ? Mode->GetRuntimeWorld() : nullptr), *GetNameSafe(Pawn)));
            return true;
        }
        if (!World || !World->IsGameWorld() || !Mode || !Local || !Local->IsLocalController() || !Client->Viewport)
            return false;
        Viewport = Client;
        Controller = Local;
        if (bSpaceHeld)
        {
            SendKey(EKeys::SpaceBar, IE_Released);
            bSpaceHeld = false;
        }

        if (Step == EStep::Title)
        {
            if (!Mode->IsAtTitle() && Mode->GetRuntimeWorld())
            {
                Test.AddError(TEXT("The fixture requires the default campaign title before any Space input."));
                return true;
            }
            if (!Title || !Title->ShouldShowStartPrompt()) return false;
            const auto Handoff = Title->FindHandoff();
            if (!Handoff) return false;
            auto* Slot = Title->WarmSlot.Get();
            if (bLate && (Handoff->doorLine < 40.f || Handoff->doorLine - Handoff->playerPosition < 24.f)) return false;
            if (!Test.TestTrue(TEXT("The visible default prompt reached staged Ready with a reusable slot"),
                Title->Warmup.UsesStagedDependencies() && Title->Warmup.HasReusableSlot() &&
                Title->bWarmPrebuildFinished && Title->CanAcceptStart() && Title->GetCurtainOpacity() <= .01f))
                return true;
            if (!Test.TestTrue(TEXT("The ready title submitted both native door views and still has the actual door proxies"),
                Title->WarmViews >= 2 && Slot && Slot->AreTitleWarmDoorsReady()))
                return true;
            if (!Test.TestTrue(TEXT("The real opening is parked with all 25 chunks, floor 1 and its authored plan"),
                Slot->GetLoadedChunkCount() == 25 && Slot->GetOpeningFloor() == 1 &&
                Slot->GetOpeningPlanHash() != 0 && Slot->ActorHasTag(FName(TEXT("FrontRooms.TitleWarmLamps"))) &&
                !Slot->bFollowPlayer && !Mode->GetRuntimeWorld()))
                return true;

            ParkedCentre = Slot->GetActiveChunk();
            if (bLate)
            {
                constexpr double ChunkCm = frontrooms::migration::MapConstants::ChunkSizeMeters * 100.;
                const FVector Eye = Title->GetCrawlEye();
                const FVector Anchor = Slot->GetEntranceWorldLocation();
                const FVector Shift(Handoff->doorLine * 100. - Anchor.X, Eye.Y - Anchor.Y, 0.);
                const FVector ReuseLocal = Slot->GetActorTransform().InverseTransformPosition(Eye - Shift);
                ExpectedLateCentre = {FMath::FloorToInt32(ReuseLocal.Y / ChunkCm), FMath::FloorToInt32(ReuseLocal.X / ChunkCm)};
                if (ExpectedLateCentre == ParkedCentre || !Slot->IsChunkLoaded(ExpectedLateCentre)) return false;
                Test.AddInfo(FString::Printf(TEXT("Late Space at %.3fm before door %.1fm, rear %.1fm. Parked centre %s, resident target %s."),
                    Handoff->playerPosition, Handoff->doorLine, Handoff->rearLine,
                    *ParkedCentre.ToString(), *ExpectedLateCentre.ToString()));
            }

            ParkedRadius = Slot->ChunkRadius;
            for (int32 X = -ParkedRadius; X <= ParkedRadius; ++X)
                for (int32 Y = -ParkedRadius; Y <= ParkedRadius; ++Y)
                {
                    const FIntPoint Key = ParkedCentre + FIntPoint(X, Y);
                    const auto* Chunk = Slot->GetWallDevices(Key);
                    if (Chunk && Chunk->Root.IsValid()) ParkedChunkAnchors.Add(Key, Chunk->Root);
                }
            if (!Test.TestEqual(TEXT("Every prepared authored chunk has its own runtime anchor"),
                ParkedChunkAnchors.Num(), Slot->GetLoadedChunkCount())) return true;

            if (!Test.TestTrue(TEXT("The prepared station casing has two authored stainless guards with ready scene proxies"),
                ReadStationGuards(*Slot, ParkedGuards)))
                return true;
            for (const auto& Guard : ParkedGuards)
                ParkedGuardLocations.Add(Guard->GetComponentLocation());

            Parked = Slot;
            PlanHash = Slot->GetOpeningPlanHash();
            ParkedOrigin = Slot->GetActorLocation();
            const FIntPoint Resolution = Client->Viewport->GetSizeXY();
            Test.AddInfo(FString::Printf(TEXT("Default title ready after %.2fs at %dx%d. Parked opening %s, seed %d, plan %llu, %d chunks, %d submitted views."),
                Now - BeganAt, Resolution.X, Resolution.Y, *Slot->GetName(), Slot->Seed,
                static_cast<unsigned long long>(PlanHash), Slot->GetLoadedChunkCount(), Title->WarmViews));
            Step = EStep::Handoff;
            Deadline = Now + 20.;
            SendKey(EKeys::SpaceBar, IE_Pressed);
            bSpaceHeld = true;
            return false;
        }

        auto* Runtime = Mode->GetRuntimeWorld();
        if (!Runtime || Mode->IsAtTitle()) return false;
        if (!Test.TestTrue(TEXT("Space hands the same parked UObject to the live campaign"), Runtime == Parked.Get()))
            return true;
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Local->GetPawn());
        if (!Pawn || Pawn->GetController() != Local || Local->GetViewTarget() != Pawn) return false;

        if (Step == EStep::Handoff)
        {
            if (!Test.TestTrue(TEXT("The same opening plan is attached at Level0 with follow-player streaming enabled"),
                Runtime->GetOpeningPlanHash() == PlanHash && Runtime->GetOpeningFloor() == 1 &&
                Runtime->bFollowPlayer && !Runtime->ActorHasTag(FName(TEXT("FrontRooms.TitleWarmLamps"))) &&
                !Runtime->GetActorLocation().Equals(ParkedOrigin, .1)))
                return true;
            // The far side of the window follows in steps of a few milliseconds, while the player stands in the closed strip.
            if (!Runtime->IsStreamSettled()) return false;
            const FIntPoint LiveCentre = Runtime->GetActiveChunk();
            if (bLate && !Test.TestTrue(TEXT("The late Space recentered on its previously resident neighbouring chunk"),
                LiveCentre == ExpectedLateCentre && LiveCentre != ParkedCentre)) return true;
            const int32 Side = 2 * ParkedRadius + 1;
            const int32 ExpectedRetained = FMath::Max(0, Side - FMath::Abs(ParkedCentre.X - LiveCentre.X)) *
                FMath::Max(0, Side - FMath::Abs(ParkedCentre.Y - LiveCentre.Y));
            int32 Retained = 0;
            for (const auto& Saved : ParkedChunkAnchors)
                if (const auto* Chunk = Runtime->GetWallDevices(Saved.Key);
                    Chunk && Saved.Value.IsValid() && Chunk->Root == Saved.Value) ++Retained;
            Test.AddInfo(FString::Printf(TEXT("Retained %d of %d authored chunk anchors during Space, expected %d."),
                Retained, ParkedChunkAnchors.Num(), ExpectedRetained));
            if (!Test.TestEqual(TEXT("The same chunk components survive on the intersection of prepared and live windows"),
                Retained, ExpectedRetained) ||
                !Test.TestEqual(TEXT("Normal streaming fills the live window"), Runtime->GetLoadedChunkCount(), Side * Side))
                return true;

            TArray<TWeakObjectPtr<UStaticMeshComponent>> LiveGuards;
            if (!Test.TestTrue(TEXT("Space preserves the same two stationary guard components and their casing poses"),
                ReadStationGuards(*Runtime, LiveGuards) && LiveGuards == ParkedGuards))
                return true;
            const FVector OpeningShift = Runtime->GetActorLocation() - ParkedOrigin;
            for (int32 Index = 0; Index < LiveGuards.Num(); ++Index)
                if (!Test.TestTrue(TEXT("Each guard moved with the opening actor from the parked title pose"),
                    (LiveGuards[Index]->GetComponentLocation() - ParkedGuardLocations[Index]).Equals(OpeningShift, .1)))
                    return true;

            if (!Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;

            StartFeet = Pawn->GetActorLocation();
            WalkDirection = FRotator(0., Local->GetControlRotation().Yaw, 0.).Vector();
            Step = EStep::Walk;
            Deadline = Now + 7.;
            SendKey(EKeys::W, IE_Pressed);
            bForwardHeld = true;
            return false;
        }

        const FVector Delta = Pawn->GetActorLocation() - StartFeet;
        const double ForwardCm = FVector::DotProduct(Delta, WalkDirection);
        if (ForwardCm < 30. || !Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;
        SendKey(EKeys::W, IE_Released);
        bForwardHeld = false;
        Test.AddInfo(FString::Printf(TEXT("Space reused opening %s (plan %llu). The possessed pawn walked %.1f cm on floor 1 with W."),
            *Runtime->GetName(), static_cast<unsigned long long>(PlanHash), ForwardCm));
        return true;
    }

private:
    enum class EStep : uint8 { Title, Handoff, Walk };

    static bool ReadStationGuards(AActor& Opening, TArray<TWeakObjectPtr<UStaticMeshComponent>>& Out)
    {
        const FName GuardTag(TEXT("FrontRooms.OpeningStationGuard"));
        const FName GuardMesh(TEXT("Kit_DoorGuard_Casing38_Kit_DoorGuard_Casing38_LOD0"));
        const FName CasingMesh(TEXT("Kit_DoorCasing_StationPair_Kit_DoorCasing_StationPair_LOD0"));
        const FName Steel(TEXT("M_Station_StainlessGuard"));
        Out.SetNum(2);
        const USceneComponent* ParentCasing = nullptr;
        TInlineComponentArray<UStaticMeshComponent*> Meshes(&Opening);
        for (auto* Part : Meshes)
        {
            if (!Part->ComponentHasTag(GuardTag)) continue;
            const auto* Casing = Cast<UStaticMeshComponent>(Part->GetAttachParent());
            const auto* Material = Part->GetMaterial(0);
            if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != GuardMesh ||
                !Casing || !Casing->GetStaticMesh() || Casing->GetStaticMesh()->GetFName() != CasingMesh ||
                (ParentCasing && Casing != ParentCasing) || !Material || Material->GetFName() != Steel ||
                !Part->IsVisible() || !Part->GetSceneProxy() || Part->CastShadow ||
                Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
                return false;

            ParentCasing = Casing;
            const bool bNegative = Part->GetRelativeLocation().Y < 0.;
            const int32 Index = bNegative ? 0 : 1;
            const FVector SourceOffset(3.31, bNegative ? -121.2 : 121.2, 71.);
            const FQuat SourceTurn = bNegative ? FQuat(FVector::ForwardVector, UE_PI) : FQuat::Identity;
            if (Out[Index].IsValid() || !Part->GetRelativeLocation().Equals(SourceOffset, .01) ||
                !Part->GetRelativeScale3D().Equals(FVector::OneVector) || !Part->GetRelativeRotation().Quaternion().Equals(SourceTurn, .001))
                return false;
            Out[Index] = Part;
        }
        return Out[0].IsValid() && Out[1].IsValid();
    }

    void SendKey(FKey Key, EInputEvent Event)
    {
        auto* Local = Controller.Get();
        auto* Client = Viewport.Get();
        if (Local && Client && Client->Viewport)
            Local->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0), Key,
                Event, FPlatformTime::Cycles64()));
    }

    FAutomationTestBase& Test;
    const double BeganAt;
    double Deadline;
    EStep Step = EStep::Title;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<AFrontRoomsProceduralWorld> Parked;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> ParkedGuards;
    TArray<FVector> ParkedGuardLocations;
    TMap<FIntPoint, TWeakObjectPtr<USceneComponent>> ParkedChunkAnchors;
    FIntPoint ParkedCentre, ExpectedLateCentre;
    int32 ParkedRadius = 0;
    const bool bLate;
    uint64 PlanHash = 0;
    FVector ParkedOrigin = FVector::ZeroVector;
    FVector StartFeet = FVector::ZeroVector;
    FVector WalkDirection = FVector::ZeroVector;
    bool bSpaceHeld = false;
    bool bForwardHeld = false;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleWarmupReusePlayTest, "FrontRooms.Title.Play.WarmupReuse",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsTitleWarmupReusePlayTest::RunTest(const FString&)
{
    if (FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
    {
        AddError(TEXT("Title warmup reuse requires the real campaign viewport and render proxies."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FFrontRoomsTitleWarmupReuseRun(*this));
    return true;
}

#endif
