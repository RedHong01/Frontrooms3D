#include "FrontRoomsControlsSlate.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsControlsBoardViewTest, "FrontRooms.UI.Controls.NativeSlateBoards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsControlsBoardViewTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsProofControlsBoards"))) return true;
    namespace Slate = FrontRoomsControlsSlate;
    namespace Board = Slate::Model;

    constexpr Board::Binding Desktop[] = {
        {Board::Action::Forward, "<Keyboard>/w", "<Keyboard>/w"},
        {Board::Action::Left, "<Keyboard>/a", "<Keyboard>/a"},
        {Board::Action::Back, "<Keyboard>/s", "<Keyboard>/s"},
        {Board::Action::Right, "<Keyboard>/d", "<Keyboard>/d"},
        {Board::Action::Sprint, "<Keyboard>/leftCtrl", "<Keyboard>/leftCtrl"},
        {Board::Action::Slow, "<Keyboard>/leftShift", "<Keyboard>/leftShift"},
        {Board::Action::Use, "<Keyboard>/f", "<Keyboard>/e"},
        {Board::Action::Restart, "<Keyboard>/r", "<Keyboard>/r"},
        {Board::Action::Zoom, "<Mouse>/rightButton", "<Mouse>/rightButton"},
    };
    constexpr Board::Text DesktopFixed[] = {"<Keyboard>/escape", "<Keyboard>/space", "<Keyboard>/enter", "<Keyboard>/tab",
        "<Keyboard>/rightCtrl", "<Keyboard>/rightShift", "<Mouse>/leftButton", "<Mouse>/delta", "<Mouse>/scroll/y",
        "<Keyboard>/upArrow", "<Keyboard>/downArrow", "<Keyboard>/leftArrow", "<Keyboard>/rightArrow"};
    constexpr Board::KeyCaption DesktopCaps[] = {{"<Keyboard>/w", "Z"}, {"<Keyboard>/a", "Q"}};
    constexpr Board::Binding Pad[] = {
        {Board::Action::PadUse, "<Gamepad>/buttonSouth", "<Gamepad>/buttonSouth"},
        {Board::Action::PadSprint, "<Gamepad>/leftShoulder", "<Gamepad>/leftShoulder"},
        {Board::Action::PadBack, "<Gamepad>/buttonEast", "<Gamepad>/buttonEast"},
        {Board::Action::PadZoom, "<Gamepad>/rightTrigger", "<Gamepad>/rightTrigger"},
    };
    constexpr Board::Text PadFixed[] = {"<Gamepad>/select", "<Gamepad>/start", "<Gamepad>/rightShoulder",
        "<Gamepad>/leftStick", "<Gamepad>/leftStickPress", "<Gamepad>/rightStick", "<Gamepad>/dpad/up", "<Gamepad>/dpad/down"};
    const Board::InputView ActualDesktop{Desktop, DesktopFixed, DesktopCaps};
    const Board::InputView ActualPad{Pad, PadFixed, {}};

    FString OutputDir;
    if (!FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsControlsBoardsOut="), OutputDir))
        OutputDir = FPaths::ProjectSavedDir() / TEXT("Automation/NativeControlsBoards");
    IFileManager::Get().MakeDirectory(*OutputDir, true);
    if (!TestTrue(TEXT("Live Slate renderer is available"), FSlateApplication::IsInitialized() &&
        FSlateApplication::Get().GetRenderer() != nullptr)) return false;

    auto& App = FSlateApplication::Get();
    const auto BoardWidget = SNew(Slate::SFrontRoomsControlsBoard).Tag(TEXT("FrontRooms.Controls.NativeBoardProof"));
    const auto Window = SNew(SWindow)
        .Title(FText::FromString(TEXT("Frontrooms Controls Board Fixture")))
        .ClientSize(FVector2D(1180., 680.))
        .SupportsMaximize(false)
        .SupportsMinimize(false)
        .FocusWhenFirstShown(false)
        [
            SNew(SBorder).Padding(12.f).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor::FromSRGBColor(FColor(14, 14, 13)))
                .HAlign(HAlign_Center).VAlign(VAlign_Center)
                [BoardWidget]
        ];
    App.AddWindow(Window);

    const auto Screenshot = [&](const TCHAR* Name, int32 MinAccent, int32& Accent, uint32& Hash)
    {
        App.ForceRedrawWindow(Window);
        FlushRenderingCommands();
        TArray<FColor> Pixels;
        FIntVector Size(ForceInit);
        if (!TestTrue(FString::Printf(TEXT("%s actual Slate screenshot"), Name), App.TakeScreenshot(Window, Pixels, Size)))
            return false;
        if (!TestTrue(TEXT("The fixture produced a sizable client surface"), Size.X >= 750 && Size.Y >= 450))
            return false;
        Accent = 0;
        int32 Paper = 0;
        for (FColor Pixel : Pixels)
        {
            if (Pixel.R > 120 && Pixel.G > 100 && int32(Pixel.G) - Pixel.B > 45 && int32(Pixel.R) - Pixel.G < 110) ++Accent;
            if (Pixel.R > 160 && Pixel.G > 160 && Pixel.B > 150 && FMath::Max3(Pixel.R, Pixel.G, Pixel.B) -
                FMath::Min3(Pixel.R, Pixel.G, Pixel.B) < 42) ++Paper;
        }
        TestTrue(TEXT("Settled paper masks and text are visible"), Paper > 2000);
        TestTrue(TEXT("Selected accent and leader are visible"), Accent > MinAccent);
        Hash = FCrc::MemCrc32(Pixels.GetData(), Pixels.Num() * sizeof(FColor));
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, PNG);
        TestTrue(TEXT("Capture was written to requested artifact directory"),
            FFileHelper::SaveArrayToFile(PNG, *(OutputDir / (FString(Name) + TEXT(".png")))));
        return true;
    };

    uint32 KeyboardHash = 0, ListenHash = 0, PSHash = 0, NintendoHash = 0;
    int32 Accent = 0;
    Slate::FView View;
    View.MapScale = 1.f;
    View.Selected = Board::Row::Move;
    BoardWidget->SetBoard(View, ActualDesktop);
    TestEqual(TEXT("Physical captions are projected in Unity MOVE order"), BoardWidget->GetSelectedCopy().Note, FString(TEXT("Z Q S D")));
    TestTrue(TEXT("Selected title was measured in actual Slate font"), BoardWidget->GetSelectedCopy().TitleSize.X > 10.);
    Screenshot(TEXT("controls-keyboard-azerty"), 250, Accent, KeyboardHash);

    View.Capture = Slate::ECapture::Listening;
    View.CaptureStep = 1;
    BoardWidget->SetBoard(View, ActualDesktop);
    BoardWidget->SetMotion({.62f, .5f, 1.f, false});
    TestEqual(TEXT("Listening copy shows actual requested direction"), BoardWidget->GetSelectedCopy().Note,
        FString(TEXT("PRESS A KEY \u00b7 LEFT 2/4")));
    Screenshot(TEXT("controls-keyboard-listening"), 250, Accent, ListenHash);
    TestTrue(TEXT("The requested listening pose changes actual rendered pixels"), KeyboardHash != ListenHash);

    View.Deck = Board::Deck::Controller;
    View.Capture = Slate::ECapture::Idle;
    View.Selected = Board::Row::Back;
    View.Pad = Board::Pad::PlayStation;
    BoardWidget->SetBoard(View, ActualPad);
    TestTrue(TEXT("PlayStation back description names menu CROSS/CIRCLE"),
        BoardWidget->GetSelectedCopy().Explanation.Contains(TEXT("CROSS chooses, CIRCLE goes back")));
    Screenshot(TEXT("controls-pad-playstation"), 250, Accent, PSHash);

    View.Pad = Board::Pad::Nintendo;
    BoardWidget->SetBoard(View, ActualPad);
    TestTrue(TEXT("Nintendo back description names menu A/B"),
        BoardWidget->GetSelectedCopy().Explanation.Contains(TEXT("A chooses, B goes back")));
    Screenshot(TEXT("controls-pad-nintendo"), 250, Accent, NintendoHash);
    TestTrue(TEXT("The source device legends change the rendered board"), PSHash != NintendoHash);

    Window->RequestDestroyWindow();
    return !HasAnyErrors();
}
#endif
