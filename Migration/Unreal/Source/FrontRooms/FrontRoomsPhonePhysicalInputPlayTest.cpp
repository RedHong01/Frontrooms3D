#include "FrontRoomsPhoneVisuals.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FPhonePhysicalInputPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FPhonePhysicalInputPlay(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 60.0)
        {
        }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Player ? Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>() : nullptr;
            auto* Visuals = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;

            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Phone physical input timed out in stage %d, progress %.4f, layout input %d."),
                    int32(Phase), Phone ? Phone->GetRaiseProgress() : 0.f, Visuals && Visuals->CanUsePhysicalRecords()));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;

            const bool bPointerWasActive = Visuals && Visuals->IsPhonePointerActive();
            for (const FKey& Key : PendingReleases) Input(*Player, *Viewport, Key, IE_Released);
            PendingReleases.Reset();

            if (!Phone || !PhoneInHand.Ready(*Runtime) || !Phone->IsActive() || !Visuals || !Visuals->HasAuthoredAssets())
            {
                if (Phase == EPhase::Start && Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextSpace)
                {
                    Press(*Player, *Viewport, EKeys::SpaceBar);
                    NextSpace = FPlatformTime::Seconds() + .75;
                }
                return false;
            }

            switch (Phase)
            {
            case EPhase::Start:
                if (!Phone->IsLiveForPhone()) break;
                // Use the real possession and input stack, with the settings independent of the machine's profile.
                Phone->SetHoldToRaise(false);
                File(*Phone, MemoId, false);
                Press(*Player, *Viewport, EKeys::Tab);
                Phase = EPhase::EarlyNavigation;
                break;
            case EPhase::EarlyNavigation:
                if (!Phone->IsRaised()) break;
                if (!CheckEarly(*Phone, *Visuals)) return true;
                Test.TestTrue(TEXT("The run starts on its map"), Visuals->PageForInputTest() == EFrontRoomsPhonePage::Map);
                Press(*Player, *Viewport, EKeys::Two);
                Press(*Player, *Viewport, EKeys::Gamepad_FaceButton_Top);
                Press(*Player, *Viewport, EKeys::RightMouseButton);
                Phase = EPhase::CheckEarlyNavigation;
                break;
            case EPhase::CheckEarlyNavigation:
                Test.TestTrue(TEXT("Pre-readable keyboard and pad navigation leave the page unchanged"),
                    Visuals->PageForInputTest() == EFrontRoomsPhonePage::Map);
                Test.TestFalse(TEXT("A pre-readable right click cannot open the screen pointer"), bPointerWasActive);
                Phase = EPhase::ReadableNavigation;
                break;
            case EPhase::ReadableNavigation:
                if (!Visuals->CanUsePhysicalRecords()) break;
                Press(*Player, *Viewport, EKeys::Gamepad_FaceButton_Top);
                Phase = EPhase::ReadableKeyboardPage;
                break;
            case EPhase::ReadableKeyboardPage:
                Test.TestTrue(TEXT("The normal pad page cycle reaches Notes once readable"),
                    Visuals->PageForInputTest() == EFrontRoomsPhonePage::Notes);
                Press(*Player, *Viewport, EKeys::Three);
                Phase = EPhase::Lower;
                break;
            case EPhase::Lower:
                Test.TestTrue(TEXT("A readable keyboard page key reaches Documents"),
                    Visuals->PageForInputTest() == EFrontRoomsPhonePage::Documents);
                Press(*Player, *Viewport, EKeys::Tab);
                Phase = EPhase::RaiseAgain;
                break;
            case EPhase::RaiseAgain:
                if (Phone->GetLift() > 0.f || Phone->IsRaised()) break;
                Test.TestFalse(TEXT("The lowered handset releases physical input"), Visuals->CanUsePhysicalRecords());
                Press(*Player, *Viewport, EKeys::Tab);
                Phase = EPhase::EarlyRead;
                break;
            case EPhase::EarlyRead:
                if (!Phone->IsRaised()) break;
                if (!CheckEarly(*Phone, *Visuals)) return true;
                Press(*Player, *Viewport, EKeys::E);
                Phase = EPhase::CheckEarlyRead;
                break;
            case EPhase::CheckEarlyRead:
                Test.TestFalse(TEXT("Early E does not open or mark the selected memo"), Visuals->IsReaderOpen() || Opened(*Phone, MemoId));
                Test.TestFalse(TEXT("Early E does not activate the reading pause"), World->IsPaused());
                Phase = EPhase::ReadableUse;
                break;
            case EPhase::ReadableUse:
                if (!Visuals->CanUsePhysicalRecords()) break;
                Press(*Player, *Viewport, EKeys::E);
                Phase = EPhase::Memo;
                break;
            case EPhase::Memo:
                if (!Visuals->IsReaderOpen() || !World->IsPaused()) break;
                Test.TestTrue(TEXT("A readable E opens and marks the memo"), Opened(*Phone, MemoId));
                Press(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Back;
                break;
            case EPhase::Back:
                if (Visuals->IsReaderOpen() || World->IsPaused()) break;
                Test.TestTrue(TEXT("Esc exits the reader back to its Documents page"),
                    Visuals->PageForInputTest() == EFrontRoomsPhonePage::Documents && !Mode->IsCampaignPaused());
                File(*Phone, PlanId, true);
                Press(*Player, *Viewport, EKeys::E);
                Phase = EPhase::Plan;
                break;
            case EPhase::Plan:
                Test.TestTrue(TEXT("A stored plan is marked read and switches to the live map without a reading pause"),
                    Opened(*Phone, PlanId) && Visuals->PageForInputTest() == EFrontRoomsPhonePage::Map &&
                    !Visuals->IsReaderOpen() && !World->IsPaused());
                return true;
            }
            return false;
        }

    private:
        enum class EPhase : uint8
        {
            Start, EarlyNavigation, CheckEarlyNavigation, ReadableNavigation, ReadableKeyboardPage, Lower,
            RaiseAgain, EarlyRead, CheckEarlyRead, ReadableUse, Memo, Back, Plan
        };

        static constexpr const TCHAR* MemoId = TEXT("physical_input_test_memo");
        static constexpr const TCHAR* PlanId = TEXT("physical_input_test_plan");

        static bool Opened(const UFrontRoomsPlayerPhoneComponent& Phone, const TCHAR* Id)
        {
            const auto* Document = Phone.GetRecords().FindDocument(Id);
            return Document && Document->bOpened;
        }

        static void File(UFrontRoomsPlayerPhoneComponent& Phone, const TCHAR* Id, bool bPlan)
        {
            FFrontRoomsPhoneDocument Document;
            Document.Id = Id;
            Document.Title = bPlan ? TEXT("Phone input test plan") : TEXT("Phone input test memo");
            Document.Body = TEXT("This is a new test document.");
            Document.bPlan = bPlan;
            Phone.FilePhoneDocument(MoveTemp(Document));
        }

        bool CheckEarly(const UFrontRoomsPlayerPhoneComponent& Phone, const UFrontRoomsPhoneVisualsComponent& Visuals)
        {
            return Test.TestTrue(TEXT("Physical input is refused at a live, strictly intermediate pre-readable pose"),
                Phone.IsLiveForPhone() && Phone.GetRaiseProgress() > 0.f && Phone.GetRaiseProgress() < .72f &&
                !Visuals.CanUsePhysicalRecords());
        }

        void Press(APlayerController& Player, UGameViewportClient& Viewport, const FKey& Key)
        {
            Input(Player, Viewport, Key, IE_Pressed);
            PendingReleases.Add(Key);
        }

        static void Input(APlayerController& Player, UGameViewportClient& Viewport, const FKey& Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        double Deadline;
        double NextSpace = 0.0;
        EPhase Phase = EPhase::Start;
        TArray<FKey, TInlineAllocator<3>> PendingReleases;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhonePhysicalInputPlayTest, "FrontRooms.Phone.Play.PhysicalReadability",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhonePhysicalInputPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhonePhysicalInputPlay>(*this));
    return true;
}
#endif
