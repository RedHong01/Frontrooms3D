#include "FrontRoomsPhoneVisuals.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsViewportAudit.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Hints = frontrooms::migration::phone_hints;

    class FPhoneHintInputPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FPhoneHintInputPlay(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 60.)
        {
        }

        ~FPhoneHintInputPlay() override
        {
            if (auto* Visuals = Observed.Get())
                Visuals->OnPhoneHintUsed.Remove(Listener);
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
                Test.AddError(FString::Printf(TEXT("Phone hint input timed out at phase %d; reader %d, paused %d."),
                    int32(Step), Visuals && Visuals->IsReaderOpen(), World && World->IsPaused()));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;

            if (PendingRelease.IsValid())
            {
                Send(*Player, *Viewport, PendingRelease, IE_Released);
                PendingRelease = {};
                return false;
            }

            if (Step == EStep::Start)
            {
                if (!Phone || !Visuals || !PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone() || !Visuals->HasAuthoredAssets())
                {
                    if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextSpace)
                    {
                        NextSpace = FPlatformTime::Seconds() + .75;
                        return Act(*Player, *Viewport, EKeys::SpaceBar, EStep::Start);
                    }
                    return false;
                }
                if (!Test.TestTrue(TEXT("Use the normal floor-one campaign after the fixed-seed title handoff"),
                    Runtime->Seed == 20656951 && Runtime->GetOpeningFloor() == 1 && !Phone->IsRaised())) return true;
                Phone->SetHoldToRaise(false);
                SeedRecords(*Phone);
                Observed = Visuals;
                Listener = Visuals->OnPhoneHintUsed.AddLambda([this](Hints::Device Device, Hints::Hint Hint)
                {
                    Uses.Add({Device, Hint});
                    Learning.MarkUsed(Device, Hint);
                });
                return Act(*Player, *Viewport, EKeys::Tab, EStep::AwaitMap);
            }
            if (!Test.TestTrue(TEXT("The same local handset handles all hint input"),
                Phone && Visuals && Observed.Get() == Visuals)) return true;

            switch (Step)
            {
            case EStep::AwaitMap:
            {
                const auto Frame = Visuals->GetPhoneHintFrame(Hints::Device::Keyboard);
                if (!Frame.raised || !Visuals->CanUsePhysicalRecords()) return false;
                if (!Audit.Ready(Test, *Viewport, TEXT("phone-hints-keyboard-map"), Runtime->Seed, 44)) return false;
                const Hints::Mask MapActions = Hints::Bit(Hints::Hint::Zoom) | Hints::Bit(Hints::Hint::Floor);
                if (!Expect(TEXT("Raising the handset does not learn PHONE")) ||
                    !Test.TestTrue(TEXT("The raised map draws stored cells and can reach a second mapped floor"),
                        Frame.sheet == Hints::Sheet::Map && (Frame.available & MapActions) == MapActions)) return true;
                return Act(*Player, *Viewport, EKeys::One, EStep::SamePage);
            }
            case EStep::SamePage:
                if (!Expect(TEXT("Pressing the already selected map key does not learn SCREENS"))) return true;
                return Act(*Player, *Viewport, EKeys::MouseScrollUp, EStep::FirstZoom);
            case EStep::FirstZoom:
                if (!Expect(TEXT("The wheel zooms the visible map for keyboard only"), Hints::Device::Keyboard, Hints::Hint::Zoom))
                    return true;
                RearmKeyboard(Hints::Hint::Zoom);
                return Act(*Player, *Viewport, EKeys::MouseScrollUp, EStep::ClampedZoom);
            case EStep::ClampedZoom:
                if (!Expect(TEXT("A zoom command clamped at maximum leaves the rearmed hint unlearned"))) return true;
                return Act(*Player, *Viewport, EKeys::MouseScrollDown, EStep::ReverseZoom);
            case EStep::ReverseZoom:
                if (!Expect(TEXT("A wheel command that can zoom again learns the rearmed hint"),
                    Hints::Device::Keyboard, Hints::Hint::Zoom)) return true;
                return Act(*Player, *Viewport, EKeys::Gamepad_DPad_Right, EStep::PadFloor);
            case EStep::PadFloor:
                if (!Audit.Ready(Test, *Viewport, TEXT("phone-hints-pad-map"), Runtime->Seed, 44)) return false;
                if (!Expect(TEXT("D-pad Right changes a known floor without learning keyboard LEVEL or pad ZOOM"),
                    Hints::Device::Pad, Hints::Hint::Floor)) return true;
                return Act(*Player, *Viewport, EKeys::Gamepad_DPad_Right, EStep::FloorClamp);
            case EStep::FloorClamp:
                if (!Expect(TEXT("D-pad Right cannot teach at the last known floor"))) return true;
                return Act(*Player, *Viewport, EKeys::LeftBracket, EStep::KeyFloor);
            case EStep::KeyFloor:
                if (!Expect(TEXT("The bracket returns to floor one and learns keyboard LEVEL"),
                    Hints::Device::Keyboard, Hints::Hint::Floor)) return true;
                return Act(*Player, *Viewport, EKeys::Gamepad_FaceButton_Top, EStep::PadScreens);
            case EStep::PadScreens:
                if (!Expect(TEXT("The north pad button changes the actual screen and learns pad SCREENS"),
                    Hints::Device::Pad, Hints::Hint::Screens) ||
                    !Test.TestTrue(TEXT("The normal pad route arrives at Notes"),
                        Visuals->PageForInputTest() == EFrontRoomsPhonePage::Notes)) return true;
                return Act(*Player, *Viewport, EKeys::Three, EStep::KeyScreens);
            case EStep::KeyScreens:
                if (!Expect(TEXT("The keyboard Documents key learns keyboard SCREENS independently"),
                    Hints::Device::Keyboard, Hints::Hint::Screens) ||
                    !Test.TestTrue(TEXT("The actual list publishes a selectable memo"),
                        Visuals->PageForInputTest() == EFrontRoomsPhonePage::Documents &&
                        (Visuals->GetPhoneHintFrame(Hints::Device::Keyboard).available & Hints::Bit(Hints::Hint::Open)))) return true;
                return Act(*Player, *Viewport, EKeys::E, EStep::OpenReader);
            case EStep::OpenReader:
            {
                if (!World->IsPaused() || !Visuals->IsReaderOpen()) return false;
                if (!Audit.Ready(Test, *Viewport, TEXT("phone-hints-reader-paused"), Runtime->Seed, 44)) return false;
                const auto Frame = Visuals->GetPhoneHintFrame(Hints::Device::Keyboard);
                const auto* Memo = Phone->GetRecords().FindDocument(MemoId);
                if (!Expect(TEXT("A successful keyboard Open learns OPEN"), Hints::Device::Keyboard, Hints::Hint::Open) ||
                    !Test.TestTrue(TEXT("The actual memo freezes gameplay while its native reader offers PAGE"),
                        !Mode->IsCampaignPaused() && Memo && Memo->bOpened && Frame.sheet == Hints::Sheet::Reader &&
                        (Frame.available & Hints::Bit(Hints::Hint::Page)))) return true;
                return Act(*Player, *Viewport, EKeys::PageUp, EStep::TopOfReader);
            }
            case EStep::TopOfReader:
                if (!Expect(TEXT("PageUp at the first line does not learn PAGE"))) return true;
                return Act(*Player, *Viewport, EKeys::PageDown, EStep::ReaderPage);
            case EStep::ReaderPage:
                if (!Expect(TEXT("PageDown moves the real reader and learns keyboard PAGE while the world is paused"),
                    Hints::Device::Keyboard, Hints::Hint::Page) ||
                    !Test.TestTrue(TEXT("Reading still owns the pause after navigating"), World->IsPaused() &&
                        Visuals->IsReaderOpen() && !Mode->IsCampaignPaused())) return true;
                RearmKeyboard(Hints::Hint::Page);
                return Act(*Player, *Viewport, EKeys::MouseScrollDown, EStep::ReaderWheel);
            case EStep::ReaderWheel:
                if (!Expect(TEXT("The wheel inside the reader does not learn the PAGE keys"))) return true;
                return Act(*Player, *Viewport, EKeys::Gamepad_FaceButton_Right, EStep::ReaderBack);
            case EStep::ReaderBack:
                if (Visuals->IsReaderOpen() || World->IsPaused()) return false;
                if (!Expect(TEXT("The pad Back button closes the real reader and learns pad BACK"),
                    Hints::Device::Pad, Hints::Hint::Back) ||
                    !Test.TestTrue(TEXT("Back returns to Documents without opening the pause menu"),
                        Visuals->PageForInputTest() == EFrontRoomsPhonePage::Documents && !Mode->IsCampaignPaused())) return true;
                return Act(*Player, *Viewport, EKeys::Tab, EStep::Lower);
            case EStep::Lower:
                if (Phone->IsRaised()) return false;
                Expect(TEXT("Putting the handset away teaches keyboard PHONE once"),
                    Hints::Device::Keyboard, Hints::Hint::Phone);
                return true;
            case EStep::Start:
                break;
            }
            return false;
        }

    private:
        enum class EStep : uint8
        {
            Start, AwaitMap, SamePage, FirstZoom, ClampedZoom, ReverseZoom, PadFloor, FloorClamp, KeyFloor,
            PadScreens, KeyScreens, OpenReader, TopOfReader, ReaderPage, ReaderWheel, ReaderBack, Lower
        };

        struct FUse
        {
            Hints::Device Device;
            Hints::Hint Hint;
        };

        static constexpr const TCHAR* MemoId = TEXT("n30-real-input-memo");

        static void SeedRecords(UFrontRoomsPlayerPhoneComponent& Phone)
        {
            FFrontRoomsPhoneMapCell Cell;
            Cell.Cell = Cell.Room = FIntPoint(1, 1);
            Phone.WalkMapCell(1, Cell, TEXT("KNOWN ROOM"));
            FFrontRoomsPhoneMapPlan Second;
            Second.Floor = 2;
            Second.Cells.Add(Cell);
            Phone.StoreMapPlan(MoveTemp(Second));

            FFrontRoomsPhoneDocument Memo;
            Memo.Id = MemoId;
            Memo.Title = TEXT("PHONE HINT INPUT");
            for (int32 Row = 0; Row < 80; ++Row)
                Memo.Body += FString::Printf(TEXT("The written route continues past bay %02d.\n"), Row);
            Phone.FilePhoneDocument(MoveTemp(Memo));
        }

        void RearmKeyboard(Hints::Hint Hint)
        {
            Learning.SetTaught(Hints::Device::Keyboard, Hint, false);
            Expected.keyboard = static_cast<Hints::Mask>(Expected.keyboard & ~Hints::Bit(Hint));
        }

        bool Expect(const TCHAR* Label, Hints::Device Device = Hints::Device::None, Hints::Hint Hint = Hints::Hint::Count)
        {
            if (Device == Hints::Device::Keyboard) Expected.keyboard |= Hints::Bit(Hint);
            if (Device == Hints::Device::Pad) Expected.pad |= Hints::Bit(Hint);

            const bool bTyped = Device == Hints::Device::None ? Uses.IsEmpty() :
                Uses.Num() == 1 && Uses[0].Device == Device && Uses[0].Hint == Hint;
            const bool bEventMatches = Test.TestTrue(Label, bTyped);
            if (!bEventMatches)
            {
                Test.AddInfo(FString::Printf(TEXT("Expected device %d, hint %d. Observed %d use events."), int32(Device),
                    int32(Hint), Uses.Num()));
                for (const auto& Use : Uses)
                    Test.AddInfo(FString::Printf(TEXT("Observed device %d, hint %d."), int32(Use.Device), int32(Use.Hint)));
            }
            Uses.Reset();
            const auto Actual = Learning.Masks();
            const bool bKeyboardMatches = Test.TestEqual(FString::Printf(TEXT("%s (keyboard mask)"), Label),
                int32(Actual.keyboard), int32(Expected.keyboard));
            const bool bPadMatches = Test.TestEqual(FString::Printf(TEXT("%s (pad mask)"), Label),
                int32(Actual.pad), int32(Expected.pad));
            return bEventMatches && bKeyboardMatches && bPadMatches;
        }

        bool Act(APlayerController& Player, UGameViewportClient& Viewport, FKey Key, EStep Next)
        {
            Step = Next;
            Send(Player, Viewport, Key, IE_Pressed);
            PendingRelease = Key;
            return false;
        }

        static void Send(APlayerController& Player, UGameViewportClient& Viewport, const FKey& Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        double Deadline;
        double NextSpace = 0.;
        EStep Step = EStep::Start;
        FKey PendingRelease;
        TWeakObjectPtr<UFrontRoomsPhoneVisualsComponent> Observed;
        FDelegateHandle Listener;
        Hints::Learning Learning;
        Hints::LearnedMasks Expected;
        TArray<FUse, TInlineAllocator<2>> Uses;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneHintInputPlayTest, "FrontRooms.Phone.Play.HintSuccess",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneHintInputPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhoneHintInputPlay>(*this));
    return true;
}
#endif
