#include "FrontRoomsOpeningEntrance.h"

#if PLATFORM_WINDOWS && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    constexpr const TCHAR* OpenEvent = TEXT("event:/Mechanism/Door/StreamOpen");
    constexpr const TCHAR* CloseEvent = TEXT("event:/Mechanism/Door/StreamClose");
    constexpr const TCHAR* LockEvent = TEXT("event:/Mechanism/Door/StreamLock");

    class FTerminalDoorAudioPlay final : public IAutomationLatentCommand
    {
        struct FCue
        {
            FString Path;
            int32 Leaf = INDEX_NONE;
            FVector Position = FVector::ZeroVector;
            double GameTime = 0.;
            bool bSealed = false;
            bool bMatchesMesh = false;
        };

        FAutomationTestBase& Test;
        const double StartedAt = FPlatformTime::Seconds();
        const bool bOldFixed = FApp::UseFixedTimeStep();
        const double OldDelta = FApp::GetFixedDeltaTime();
        FDelegateHandle PlaybackHook;
        TWeakObjectPtr<APlayerController> Controller;
        TWeakObjectPtr<UGameViewportClient> Viewport;
        TWeakObjectPtr<AFrontRoomsProceduralWorld> Runtime;
        TArray<FCue, TInlineAllocator<6>> Cues;
        FVector Door = FVector::ZeroVector;
        FVector Forward = FVector::ForwardVector;
        double SealedAt = -1.;
        bool bStartPressed = false;
        bool bSpaceHeld = false;
        bool bWalkStarted = false;
        bool bForwardHeld = false;
        bool bOpened = false;
        bool bWalkedPast = false;

        void Key(FKey Button, EInputEvent Event) const
        {
            auto* Player = Controller.Get();
            const auto* Client = Viewport.Get();
            if (Player && Client && Client->Viewport)
                Player->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Button,Event,FPlatformTime::Cycles64()));
        }

        void ObservePlayback(const AActor& Source, const TCHAR* Path, int32 Leaf, FVector Position, bool bSealed)
        {
            const auto* Opening = Runtime.Get();
            if (Opening != &Source) return;
            const FVector Right = Source.GetActorRightVector();
            const FVector Hinge = Door + Right * (Leaf == 0 ? -120. : 120.);
            bool bPositionMatches = Leaf == INDEX_NONE && Position.Equals(Door + FVector::UpVector*105., .1);
            if (Leaf == 0 || Leaf == 1)
            {
                TInlineComponentArray<UStaticMeshComponent*> Components(&Source);
                for (const auto* Mesh : Components)
                {
                    const auto* Parent = Mesh->GetAttachParent();
                    if (!Parent || !Mesh->GetStaticMesh() ||
                        !Mesh->GetStaticMesh()->GetName().Contains(TEXT("Kit_DoorLeaf_Veneer_DA")) ||
                        !Parent->GetComponentLocation().Equals(Hinge,.1)) continue;
                    // Read the registered render bounds independently of the point passed to FMOD.
                    bPositionMatches = Mesh->Bounds.Origin.Equals(Position,.2);
                    if (bPositionMatches) break;
                }
            }
            Cues.Add({Path, Leaf, Position, Source.GetWorld()->GetTimeSeconds(), bSealed, bPositionMatches});
        }

        bool Finish()
        {
            Test.TestTrue(TEXT("The player crosses the open original double door in normal W movement"), bOpened && bWalkedPast);
            for (const auto& Cue : Cues)
                Test.AddInfo(FString::Printf(TEXT("Started FMOD %s Leaf=%d emitter=%s game=%.4f sealed=%d mesh=%d"),
                    *Cue.Path, Cue.Leaf, *Cue.Position.ToString(), Cue.GameTime, Cue.bSealed, Cue.bMatchesMesh));

            if (!Test.TestEqual(TEXT("Only the two real opens, two closes and one terminal lock reach Studio"), Cues.Num(), 5))
                return true;
            for (int32 Index = 0; Index < 4; ++Index)
                Test.TestTrue(TEXT("Each authored Lead/Follow take starts on the live render leaf at the correct side and phase"),
                    Cues[Index].Path == (Index < 2 ? OpenEvent : CloseEvent) && Cues[Index].Leaf == Index % 2 &&
                    Cues[Index].bMatchesMesh && !Cues[Index].bSealed);
            // The latent observer sees the sealing frame within one game tick.
            const auto& Lock = Cues[4];
            Test.TestTrue(TEXT("Only the sealed Lead rest starts the single spatial lock with no Leaf parameter"),
                Lock.Path == LockEvent && Lock.Leaf == INDEX_NONE && Lock.bSealed && Lock.bMatchesMesh &&
                Lock.GameTime > Cues[3].GameTime && Lock.GameTime - SealedAt >= .025 && Lock.GameTime - SealedAt < .15);
            return true;
        }

    public:
        explicit FTerminalDoorAudioPlay(FAutomationTestBase& InTest) : Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
            PlaybackHook=FFrontRoomsOpeningEntrance::TerminalPlaybackForTest().AddRaw(this, &FTerminalDoorAudioPlay::ObservePlayback);
        }

        ~FTerminalDoorAudioPlay() override
        {
            if (bSpaceHeld) Key(EKeys::SpaceBar, IE_Released);
            if (bForwardHeld) Key(EKeys::W, IE_Released);
            FFrontRoomsOpeningEntrance::TerminalPlaybackForTest().Remove(PlaybackHook);
            FApp::SetUseFixedTimeStep(bOldFixed);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() - StartedAt >= 185.)
            {
                Test.AddError(FString::Printf(TEXT("Terminal door audio route timed out. Space=%d walk=%d open=%d passed=%d sealed=%d playbacks=%d feet=%s door=%s."),
                    bStartPressed,bWalkStarted,bOpened,bWalkedPast,SealedAt>=0.,Cues.Num(),
                    Player && Player->GetPawn() ? *Player->GetPawn()->GetActorLocation().ToString() : TEXT("<none>"),*Door.ToString()));
                return true;
            }
            if (!Mode || !Player || !Player->IsLocalController() || !Client->Viewport) return false;
            Controller = Player;
            Viewport = Client;
            if (bSpaceHeld)
            {
                Key(EKeys::SpaceBar, IE_Released);
                bSpaceHeld = false;
            }

            if (!bStartPressed)
            {
                auto* Title = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (!Mode->IsAtTitle() && Mode->GetRuntimeWorld())
                {
                    Test.AddError(TEXT("Run this regression from the fresh campaign title."));
                    return true;
                }
                if (!Title || !Title->ShouldShowStartPrompt() || !Title->CanAcceptStart() || !Title->FindHandoff()) return false;
                for (const auto* Path : {OpenEvent, CloseEvent, LockEvent})
                {
                    FrontRoomsAudioBridge::FEventInfo Description;
                    if (!Test.TestTrue(FString::Printf(TEXT("The real bank exposes the original spatial one-shot %s"),Path),
                        FrontRoomsAudioBridge::InspectEvent(Path,Description) && Description.bSpatial && Description.bOneShot))
                        return true;
                }
                bStartPressed = bSpaceHeld = true;
                Key(EKeys::SpaceBar, IE_Pressed);
                return false;
            }

            auto* Opening = Mode->GetRuntimeWorld();
            auto* Pawn = Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            if (!Opening || Mode->IsAtTitle() || !Pawn || Player->GetViewTarget() != Pawn) return false;

            if (!bWalkStarted)
            {
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;
                Runtime = Opening;
                Door = Opening->GetEntranceWorldLocation();
                Forward = Opening->GetActorForwardVector();
                const FVector Approach = Door - Pawn->GetActorLocation();
                if (!Test.TestTrue(TEXT("The real campaign pawn starts on the title side facing its unsealed terminal"),
                    FVector::DotProduct(Approach,Forward) > 0. && !Opening->IsEntranceSealed())) return true;
                Player->SetControlRotation(FRotator(0.,Approach.Rotation().Yaw,0.));
                bWalkStarted = bForwardHeld = true;
                Key(EKeys::W, IE_Pressed);
                return false;
            }

            bOpened |= Opening->IsEntrancePassable();
            if (bForwardHeld && FVector::DotProduct(Pawn->GetActorLocation()-Door,Forward)>430.)
            {
                bWalkedPast = true;
                Key(EKeys::W, IE_Released);
                bForwardHeld = false;
            }
            if (!Opening->IsEntranceSealed()) return false;
            const double Now = World->GetTimeSeconds();
            if (SealedAt < 0.) SealedAt = Now;
            return Now - SealedAt >= 1.3 ? Finish() : false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTerminalDoorAudioTest,"FrontRooms.Title.Play.TerminalDoorAudio",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsTerminalDoorAudioTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTerminalDoorAudioPlay(*this));
    return true;
}

#endif
