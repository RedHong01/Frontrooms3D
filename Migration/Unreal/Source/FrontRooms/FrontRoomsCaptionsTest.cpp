#include "FrontRoomsCaptions.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCampaign.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaptionQueueTest, "FrontRooms.Audio.CaptionRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCaptionQueueTest::RunTest(const FString&)
{
    using namespace FrontRoomsCaptions;
    const FVector At = FVector::ZeroVector, View = FVector::ForwardVector;
    const auto Face = [&](FVector Point) { const TCHAR* D = FQueue::Direction(At, View, Point); return FString(D ? D : TEXT("")); };
    TestEqual(TEXT("Ignore height and omit direction inside 1.5 metres"), Face(FVector(149, 0, 800)), FString());
    TestEqual(TEXT("At the exact distance the source adds a direction"), Face(FVector(150, 0, 0)), FString(TEXT("AHEAD")));
    TestEqual(TEXT("Ahead includes the 45 degree boundary"), Face(FVector(200, 200, 0)), FString(TEXT("AHEAD")));
    TestEqual(TEXT("Behind includes the 135 degree boundary"), Face(FVector(-200, 200, 0)), FString(TEXT("BEHIND")));
    TestEqual(TEXT("Right uses the camera coordinate basis"), Face(FVector(0, 200, 0)), FString(TEXT("RIGHT")));
    TestEqual(TEXT("Left uses the camera coordinate basis"), Face(FVector(0, -200, 0)), FString(TEXT("LEFT")));
    FQueue Queue;
    Queue.Post(TEXT("[A]"), {}, 3.f);
    Queue.Post(TEXT("[B]"));
    Queue.Post(TEXT("[A]"), FVector(0, -220, 0), 1.f);
    TestEqual(TEXT("Repeated entries move to the end"), Queue.Lines.Last().Text, FString(TEXT("[A]")));
    TestEqual(TEXT("Refreshing preserves a longer lifetime"), Queue.Lines.Last().Remaining, 3.f);
    TestEqual(TEXT("Translate the words and direction inside source punctuation"),
        FQueue::Format(Queue.Lines.Last(), At, View, [](const FString& Key) { return Key == TEXT("[A]") ? FString(TEXT("[甲]")) : FString(TEXT("左侧")); }),
        FString(TEXT("[甲  ·  左侧]")));
    Queue.Post(TEXT("[C]"));
    Queue.Post(TEXT("[D]"), {}, .2f);
    TestTrue(TEXT("A fourth distinct sound evicts the oldest"), Queue.Lines.Num() == 3 && Queue.Lines[0].Text == TEXT("[A]"));
    Queue.Advance(.21f);
    TestTrue(TEXT("Expired lines leave without reordering others"), Queue.Lines.Num() == 2 && Queue.Lines.Last().Text == TEXT("[C]"));
    return !HasAnyErrors();
}

namespace
{
    class FPlayCaptions final : public IAutomationLatentCommand
    {
    public:
        explicit FPlayCaptions(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const double Real = FPlatformTime::Seconds();
            if (Real - Start > 35.)
            {
                Test.AddError(TEXT("Timed out waiting for campaign captions"));
                return true;
            }
            if (!Mode || !Player) return false;
            if (!Mode->GetRuntimeWorld())
            {
                Mode->StartFromTitle(*Player);
                return false;
            }
            const auto Find = [&]() { return Mode->GetSoundCaptions().Lines.FindByPredicate(
                [](const auto& Line) { return Line.Text == TEXT("[GLASS CRACKS]"); }); };
            if (Step == 0 && WaitUntil == 0.) WaitUntil = Real + 2.;
            if (Step == 0 && Real < WaitUntil) return false;
            if (Step == 0)
            {
                bOriginal = Mode->AreSoundCaptionsEnabled();
                Mode->SetSoundCaptions(false);
                FVector Eye; FRotator Forward;
                Player->GetPlayerViewPoint(Eye, Forward);
                const FVector Right = FRotationMatrix(Forward).GetUnitAxis(EAxis::Y);
                const auto Play = [&](float Cm) { return FrontRoomsAudioBridge::EmitAt(World, TEXT("event:/Mechanism/Window/Crack"), Eye + Cm * Right); };
                Test.TestTrue(TEXT("Original FMOD crack event is available in a real running client"), Play(400.f));
                Test.TestNull(TEXT("Captions off suppresses that sound's text"), Find());
                Mode->SetSoundCaptions(true);
                Play(2300.f);
                Test.TestNull(TEXT("Outside the original 22 m audibility gate"), Find());
                Play(400.f);
                const auto* Line = Find();
                if (!Test.TestNotNull(TEXT("Emitted in-range window audio posts a caption"), Line))
                {
                    Mode->SetSoundCaptions(bOriginal);
                    return true;
                }
                Test.TestEqual(TEXT("The actual listener sees a right-hand event"),
                    FrontRoomsCaptions::FQueue::Format(*Line, Eye, Forward.Vector(), [](const FString& K){ return K; }),
                    FString(TEXT("[GLASS CRACKS  ·  RIGHT]")));
                FString Shot;
                if (FParse::Value(FCommandLine::Get(), TEXT("CaptionScreenshot="), Shot))
                    FScreenshotRequest::RequestScreenshot(Shot, true, false);
                WaitUntil = Real + .25;
                ++Step;
                return false;
            }
            if (Real < WaitUntil) return false;
            if (Step == 1)
            {
                if (const auto* Line = Find()) Remaining = Line->Remaining;
                Mode->ToggleCampaignPause(*Player);
                Test.TestTrue(TEXT("The normal pause menu froze the game"), Mode->IsCampaignPaused());
                WaitUntil = Real + .4;
                ++Step;
                return false;
            }
            const auto* Held = Find();
            Test.TestTrue(TEXT("The displayed sound retains its time while the menu is open"),
                Held && FMath::IsNearlyEqual(Held->Remaining, Remaining, .001f));
            if (Mode->IsCampaignPaused()) Mode->ToggleCampaignPause(*Player);
            Mode->SetSoundCaptions(false);
            Test.TestTrue(TEXT("Disabling clears all pending lines immediately"), Mode->GetSoundCaptions().Lines.IsEmpty());
            Mode->SetSoundCaptions(bOriginal);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        double Start = FPlatformTime::Seconds(), WaitUntil = 0.;
        float Remaining = 0.f;
        bool bOriginal = false;
        int32 Step = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaptionPlayTest, "FrontRooms.Audio.Play.DirectionalCaptions",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCaptionPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlayCaptions>(*this));
    return true;
}
#endif
