#include "FrontRoomsCaughtTv.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Widgets/SWindow.h"

namespace
{
    TSharedPtr<SWidget> FindWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 Index = 0; Index < Children->Num(); ++Index)
                if (auto Child = FindWidget(Children->GetChildAt(Index), Tag)) return Child;
        return nullptr;
    }

    // A real run is caught, looks at the television, clicks TRY AGAIN and is given the next run. The frames are saved when asked for.
    class FCaughtTelevisionRun final : public IAutomationLatentCommand
    {
    public:
        explicit FCaughtTelevisionRun(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Timed out at step %d of the caught television."), int32(Step)));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Television = UFrontRoomsCaughtTv::Get(World);
            const auto Window = Client ? Client->GetWindow() : nullptr;
            if (!Player || !Mode || !Client->Viewport || !Window || !Television) return false;
            const auto Proof = Television->ReadForTest();
            const auto Screen = FindWidget(Window->GetContent(), TEXT("FrontRooms.Caught.Television"));
            Slowest = FMath::Max(Slowest, float(FApp::GetCurrentTime() - FApp::GetLastTime()));

            switch (Step)
            {
                case EStep::Start:
                {
                    if (Mode->IsAtTitle())
                    {
                        const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Camera && Camera->CanAcceptStart() && Now >= NextSpace)
                        {
                            for (const EInputEvent Event : {IE_Pressed, IE_Released}) Press(*Player, *Client, EKeys::SpaceBar, Event);
                            NextSpace = Now + .75;
                        }
                        return false;
                    }
                    const APawn* Pawn = Player->GetPawn();
                    if (!Pawn || Player->GetViewTarget() != Pawn || !Mode->GetRuntimeWorld()) return false;
                    if (ReadyAt < 0.)
                    {
                        ReadyAt = Now;
                        UFrontRoomsCaughtTv::Prepare(World);
                    }
                    if (Now - ReadyAt < 3.) return false;       // what the pursuer's way takes at the least
                    First = World;
                    Seed = World->URL.GetOption(TEXT("Seed="), TEXT(""));
                    Fov = Player->PlayerCameraManager->GetFOVAngle();
                    CaughtAt = Now;
                    Slowest = 0.f;
                    Mode->ShowCaught(*Player, 1, 0);
                    if (!Test.TestTrue(TEXT("The television takes the catch"), Television->IsOn())) return true;
                    Test.TestTrue(TEXT("Without a raised phone the world stands at once"), Player->IsPaused());
                    Test.TestFalse(TEXT("The pad's early press waits"), Mode->TryAgain(*Player, true));
                    Step = EStep::Caught;
                    return false;
                }
                case EStep::Caught:
                {
                    if (!Television->IsOn())
                    {
                        Test.AddError(TEXT("The television gave the catch back to the paper card."));
                        return true;
                    }
                    if (!Screen) return false;
                    if (!bShown)
                    {
                        bShown = true;
                        Test.AddInfo(FString::Printf(TEXT("The screen stands %.0f ms after the catch, slowest frame %.0f ms"), (Now - CaughtAt) * 1000., Slowest * 1000.f));
                        Test.TestFalse(TEXT("The paper card stays away"), FindWidget(Window->GetContent(), TEXT("FrontRooms.Caught")).IsValid());
                        Slowest = 0.f;
                    }
                    static constexpr float Moments[]{.02f, .12f, .25f, .45f, .8f, 1.3f, 2.f, 3.f};
                    if (Shot < UE_ARRAY_COUNT(Moments))
                    {
                        if (Proof.Since >= Moments[Shot] && Audit.Ready(Test, *Client, *FString::Printf(TEXT("television-%d-%03d"), Shot, FMath::RoundToInt(Moments[Shot] * 100.f)), 0, 0)) ++Shot;
                        return false;
                    }
                    if (!Proof.bWordsWhole) return false;
                    Test.AddInfo(FString::Printf(TEXT("Every word stands after %.2f s, slowest frame %.0f ms"), Proof.Since, Slowest * 1000.f));
                    Test.TestTrue(TEXT("The television stands alone, the copy is gone"), Proof.bStands && !Proof.Copy);
                    CheckFilm(Proof.Film);
                    if (!Test.TestTrue(TEXT("TRY AGAIN has its place on the screen"), Proof.Retry && Proof.Retry->Min.X >= 0. && Proof.Retry->Min.Y >= 0. &&
                        Proof.Retry->Max.X <= 1. && Proof.Retry->Max.Y <= 1. && Proof.Retry->GetArea() > 0.)) return true;
                    if (!Audit.Ready(Test, *Client, TEXT("television-settled"), 0, 0)) return false;

                    const FGeometry& Geometry = Screen->GetTickSpaceGeometry();
                    const FVector2D At = FVector2D(Geometry.LocalToAbsolute(FVector2f(Proof.Retry->GetCenter()) * Geometry.GetLocalSize()));
                    auto& Slate = FSlateApplication::Get();
                    AskedAt = Now;
                    Slate.OnMouseDown(Window->GetNativeWindow(), EMouseButtons::Left, At);
                    Slate.OnMouseUp(EMouseButtons::Left, At);
                    const auto After = Television->ReadForTest();
                    Test.TestTrue(TEXT("A click on the line starts the way back"), After.bGoesBack);
                    Test.TestTrue(TEXT("The way back keeps the input"), After.bInputHeld);
                    Step = EStep::Back;
                    Slowest = 0.f;
                    Shot = 0;
                    return false;
                }
                case EStep::Back:
                {
                    if (World != First.Get() && !bArrived)
                    {
                        bArrived = true;
                        Test.TestTrue(TEXT("The next run is the campaign's, with the same seed"), World->URL.HasOption(TEXT("Retry")) &&
                            FString(World->URL.GetOption(TEXT("Seed="), TEXT(""))) == Seed);
                        Test.TestTrue(TEXT("The television outlives the level change"), Television->IsOn() && Screen.IsValid());
                        Test.AddInfo(FString::Printf(TEXT("The new run came %.2f s after TRY AGAIN, slowest frame %.0f ms"), Now - AskedAt, Slowest * 1000.f));
                    }
                    if (Television->IsOn())
                    {
                        static constexpr float Moments[]{.05f, .4f, 1.f, 1.42f};
                        if (Shot < UE_ARRAY_COUNT(Moments))
                        {
                            if (Proof.Back >= Moments[Shot] && Audit.Ready(Test, *Client, *FString::Printf(TEXT("back-%d-%03d"), Shot, FMath::RoundToInt(Moments[Shot] * 100.f)), 0, 0)) ++Shot;
                            return false;
                        }
                        if (Proof.Room < 0.f) return false;
                        if (RoomAt < 0.)
                        {
                            RoomAt = Now;
                            Test.AddInfo(FString::Printf(TEXT("Its first room is on %.2f s after TRY AGAIN"), Now - AskedAt));
                        }
                        static constexpr float Pushes[]{.1f, .8f, 1.5f, 2.f};
                        const int32 Push = Shot - UE_ARRAY_COUNT(Moments);
                        if (Push < UE_ARRAY_COUNT(Pushes))
                        {
                            if (Proof.Back - Proof.Room >= Pushes[Push] && Audit.Ready(Test, *Client, *FString::Printf(TEXT("back-room-%d"), Push), 0, 0)) ++Shot;
                            return false;
                        }
                        if (!bHeld)
                        {
                            bHeld = true;
                            FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::W, FModifierKeysState(), 0, false, 0, 0));
                            Test.TestFalse(TEXT("The game does not hear the key yet"), Player->PlayerInput->IsPressed(EKeys::W));
                        }
                        return false;
                    }
                    Test.AddInfo(FString::Printf(TEXT("The run is the player's %.2f s after TRY AGAIN, slowest frame %.0f ms"), Now - AskedAt, Slowest * 1000.f));
                    Test.TestFalse(TEXT("The screen is gone"), Screen.IsValid());
                    Test.TestFalse(TEXT("The world is drawn"), Client->bDisableWorldRendering);
                    Test.TestFalse(TEXT("The world goes on"), Player->IsPaused());
                    Test.TestFalse(TEXT("The game has its input"), Client->IgnoreInput());
                    Test.TestTrue(TEXT("The key under the hand counts"), bHeld && Player->PlayerInput->IsPressed(EKeys::W));
                    Press(*Player, *Client, EKeys::W, IE_Released);
                    Test.TestEqual(TEXT("The camera has its own field"), Player->PlayerCameraManager->GetFOVAngle(), Fov, .01f);
                    Step = EStep::After;
                    return false;
                }
                default:
                    return Audit.Ready(Test, *Client, TEXT("back-own"), 0, 10);
            }
        }

    private:
        enum class EStep : uint8 { Start, Caught, Back, After };

        static void Press(APlayerController& Player, const UGameViewportClient& Client, const FKey& Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event, FPlatformTime::Cycles64()));
        }

        // The room is dark, the set in it is lit.
        void CheckFilm(UTexture* Picture)
        {
            auto* Target = Cast<UTextureRenderTarget2D>(Picture);
            TArray<FFloat16Color> Pixels;
            if (!Test.TestTrue(TEXT("The room is filmed"), Target && Target->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Pixels) && !Pixels.IsEmpty())) return;
            TArray<float> Light;
            Light.Reserve(Pixels.Num() / 16);
            for (int32 Index = 0; Index < Pixels.Num(); Index += 16) Light.Add(Pixels[Index].GetFloats().GetLuminance());
            Light.Sort();
            const float Dark = Light[Light.Num() / 4], Middle = Light[Light.Num() / 2], Bright = Light[Light.Num() * 99 / 100];
            Test.AddInfo(FString::Printf(TEXT("The film's light: a quarter under %.4f, half under %.4f, a hundredth over %.3f"), Dark, Middle, Bright));
            Test.TestTrue(TEXT("A lit set in a dark room"), Dark < .06f && Bright > .05f && Bright > Dark * 3.f);
        }

        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 170.;
        FrontRoomsViewportAudit::FFrame Audit;
        TWeakObjectPtr<UWorld> First;
        FString Seed;
        EStep Step = EStep::Start;
        double NextSpace = 0., ReadyAt = -1., CaughtAt = 0., AskedAt = 0., RoomAt = -1.;
        float Slowest = 0.f, Fov = 0.f;
        int32 Shot = 0;
        bool bShown = false, bArrived = false, bHeld = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaughtWordsTest, "FrontRooms.UI.Caught.TelevisionWords",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The original's own test (FrontRoomsCaughtTvWordsTests): every page in every language and window, read back from the glyphs that are drawn.
bool FFrontRoomsCaughtWordsTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::caughtTv;
    if (!TestTrue(TEXT("Slate can measure its type"), FSlateApplication::IsInitialized())) return false;
    const FString Languages[]{TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"), TEXT("ko"), TEXT("pt-BR"), TEXT("ru"), TEXT("zh-Hans"), TEXT("zh-Hant")};
    // 16:9, 16:10, 4:3, 21:9 and 32:9.
    const FIntPoint Shapes[]{{1920, 1080}, {1440, 900}, {1024, 768}, {2560, 1080}, {3840, 1080}};
    const Set Sets[]{Set::Cart, Set::Station, Set::Office};
    const TCHAR* const Lines[]{nullptr, TEXT("RULE: IT COMES TO SOUND."), TEXT("REGEL: ES SIEHT DICH IM LICHT, UND ES MERKT SICH, WO DU ZULETZT WARST."),
        TEXT("\x898F\x5247\xFF1A\x5B83\x4F1A\x5FAA\x7740\x58F0\x97F3\x627E\x5230\x4F60\xFF0C\x5E76\x4E14\x8BB0\x5F97\x4F60\x6700\x540E\x51FA\x73B0\x7684\x5730\x65B9\x3002")};
    int32 Pages = 0;
    for (const FString& Language : Languages)
        for (const Set Which : Sets)
            for (const FIntPoint Shape : Shapes)
                for (const TCHAR* Line : Lines)
                {
                    const bool bBeside = Which == Set::Cart, bGlass = Which == Set::Office;
                    if ((bGlass && Shape != Shapes[0]) || (Which == Set::Station && Line)) continue;    // the glass has a sheet of its own, the station no log
                    ++Pages;
                    const FString Page = FString::Printf(TEXT("%s, set %d, %d x %d, %s"), *Language, int32(Which), Shape.X, Shape.Y, Line ? Line : TEXT("no log"));
                    FFrontRoomsCaughtTvFacts Facts = FrontRoomsCaughtTvFactsOf({3, 1286, 137, 1, 12}, bGlass ? EFrontRoomsCaughtVenue::Office : EFrontRoomsCaughtVenue::TallHalls, Language);
                    Facts.Key = TEXT("ENTER");
                    if (Line) Facts.Tell(Line);
                    const auto Plan = PlanFor(Which);
                    FFrontRoomsCaughtTvWords Words;
                    Words.Lay(Plan, Facts, Shape);
                    const float Unit = Words.ReadScale(), Edge = .5f * Unit + 1.f;
                    const FVector2D Sheet(Words.Sheet());
                    // What the rows may use: beside the set its column, under it the content frame, on the glass the width of the four numbers.
                    const double Content = FMath::Min(Sheet.X, (9. * Sheet.X + 16. * Sheet.Y) / 18.), From = Sheet.X - Content;
                    const double Left = bGlass ? 360. * Unit : From + (bBeside ? .6296 * (Content - From) : 0.), Right = bGlass ? 1560. * Unit : Content - (bBeside ? 70. * Unit : 0.);
                    const auto Pieces = Words.ReadForTest();
                    if (!TestTrue(Page + TEXT(": every line is there"), Pieces.Num() >= 13)) return false;
                    double Lowest = 0.;
                    for (int32 Index = 0; Index < Pieces.Num(); ++Index)
                    {
                        const auto& Piece = Pieces[Index];
                        if (!Piece.Ink.bIsValid) continue;
                        Lowest = FMath::Max(Lowest, Piece.Ink.Max.Y);
                        // A letter may begin a little before its own place: the Russian zhe does.
                        const double Over = FMath::Clamp(Piece.Left - Piece.Ink.Min.X, 0., 3. * Unit);
                        if (Piece.Ink.Min.X + Over < Left - Edge || Piece.Ink.Max.X > Right + Edge || Piece.Ink.Min.Y < 24. * Unit)
                            AddError(FString::Printf(TEXT("%s: '%s' stands from %.0f to %.0f, its column is %.0f to %.0f"), *Page, *Piece.Words, Piece.Ink.Min.X, Piece.Ink.Max.X, Left, Right));
                        if (!FMath::IsNearlyEqual(Piece.Baseline, FMath::RoundToFloat(Piece.Baseline), .02f))
                            AddError(FString::Printf(TEXT("%s: '%s' stands between two pixels"), *Page, *Piece.Words));
                        for (int32 Other = 0; Other < Index; ++Other)
                        {
                            const auto& Before = Pieces[Other];
                            const bool bKey = Piece.Card == Before.Card && (Piece.bOnKey || Before.bOnKey);     // the key's own letters
                            if (!bKey && Before.Ink.bIsValid && Piece.Ink.Min.X < Before.Ink.Max.X && Before.Ink.Min.X < Piece.Ink.Max.X &&
                                Piece.Ink.Min.Y < Before.Ink.Max.Y && Before.Ink.Min.Y < Piece.Ink.Max.Y)
                                AddError(FString::Printf(TEXT("%s: '%s' lies over '%s'"), *Page, *Piece.Words, *Before.Words));
                        }
                    }
                    if (Lowest > Sheet.Y - 24. * Unit) AddError(FString::Printf(TEXT("%s: the last line ends at %.0f of %.0f"), *Page, Lowest, Sheet.Y));
                    if (!FBox2D(FVector2D::ZeroVector, Sheet).IsInside(Words.RetryBox())) AddError(Page + TEXT(": TRY AGAIN leaves the page"));
                    if (Line)
                    {
                        FString Said;
                        for (const auto& Piece : Pieces)
                            if (Piece.Card == Pieces.Last().Card - 1) Said += Piece.Words;
                        const FString Told = FString(Line).Replace(TEXT(" "), TEXT(""));
                        TestEqual(Page + TEXT(": the log says all of it"), Said.Replace(TEXT(" "), TEXT("")), Told);
                    }
                    if (ExecutionInfo.GetErrorTotal() > 20) return false;
                }
    AddInfo(FString::Printf(TEXT("%d pages in %d languages stand whole."), Pages, int32(UE_ARRAY_COUNT(Languages))));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCaughtTelevisionTest, "FrontRooms.Visual.Play.CaughtTelevision",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsCaughtTelevisionTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("The television belongs to the desktop"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCaughtTelevisionRun>(*this));
    return true;
}
#endif
