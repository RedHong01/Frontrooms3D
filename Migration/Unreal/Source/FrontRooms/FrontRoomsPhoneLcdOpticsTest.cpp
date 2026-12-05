#include "FrontRoomsPhoneLcdOptics.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneVisuals.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDockedPhoneMaskTest, "FrontRooms.Phone.Display.DockedMask",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDockedPhoneMaskTest::RunTest(const FString&)
{
    using namespace FrontRoomsPhoneLcdOptics;
    FFrontRoomsPhoneLcdFrame Frame;
    Frame.bDocked = true;
    const auto InkAt = [](const TArray<uint8>& Dots, int32 X, int32 Y) { return Dots[Y * Width + X] == 255; };
    constexpr int32 ChargeRows[] = {5, 11, 16, 22};
    for (int32 Phase = 0; Phase < UE_ARRAY_COUNT(ChargeRows); ++Phase)
    {
        Frame.ChargePhase = Phase;
        Frame.SolidBars = 3;
        const auto Mask = DockedDots(FDockCharge::FromFrame(Frame));
        const int32 Top = 114 - ChargeRows[Phase];
        TestTrue(TEXT("A real dock frame drives each of the four bottom-up rise positions"),
            InkAt(Mask, 60, Top) && !InkAt(Mask, 60, Top - 1) && InkAt(Mask, 60, 113));
        TestTrue(TEXT("Previous stored bars are solid, future bars are clear"), InkAt(Mask, 23, 93) && !InkAt(Mask, 72, 113));
        TestTrue(TEXT("The original double outline and positive terminal have the correct position"),
            InkAt(Mask, 19, 88) && InkAt(Mask, 20, 89) && InkAt(Mask, 124, 108) && !InkAt(Mask, 125, 108));
    }

    Frame.bSteady = true;
    const auto Steady = DockedDots(FDockCharge::FromFrame(Frame));
    TestTrue(TEXT("Reduce Effects keeps only the charging bar outline, while the filled bars remain solid"),
        InkAt(Steady, 59, 92) && InkAt(Steady, 59, 100) && !InkAt(Steady, 60, 100) && InkAt(Steady, 48, 100));
    Frame.bFull = true;
    const auto Full = DockedDots(FDockCharge::FromFrame(Frame));
    TestTrue(TEXT("The eighth stored bar is present and clear of the outline"), InkAt(Full, 116, 103) &&
        !InkAt(Full, 117, 103) && InkAt(Full, 119, 103) && InkAt(Full, 120, 103));
    Frame.Backlight = 0;
    Frame.DarkMix = 255;
    TestTrue(TEXT("Fade and palette do not erase or rebuild the actual driven dots"),
        Full == DockedDots(FDockCharge::FromFrame(Frame)));
    Frame.bDead = true;
    TestTrue(TEXT("A dead panel has no driven dots"),
        !DockedDots(FDockCharge::FromFrame(Frame)).Contains(255));

    const auto Mips = MaskMips({Width, Height}, 1, Full);
    if (!TestEqual(TEXT("A physical 144 by 192 matrix contains the complete native mip chain"), Mips.Num(), 8))
        return false;
    TestEqual(TEXT("The non-power-of-two matrix keeps the 9 by 12 level"), Mips[4].Size, FIntPoint(9, 12));
    TestEqual(TEXT("It reduces continuously to one texel"), Mips.Last().Size, FIntPoint(1, 1));
    TestEqual(TEXT("Its distant texel contains the actual averaged silhouette"), Mips.Last().Coverage[0], uint8(21));
    const auto Strip = MaskMips({3, 1}, 2, {0, 255, 0, 0, 255, 255});
    if (TestEqual(TEXT("An odd-width dual-channel texture has a final mip"), Strip.Num(), 2))
    {
        TestEqual(TEXT("The odd trailing column still contributes to lit coverage"), Strip.Last().Coverage[0], uint8(85));
        TestEqual(TEXT("Ghost coverage averages independently from the lit channel"), Strip.Last().Coverage[1], uint8(170));
    }

    if (FApp::CanEverRender())
    {
        const UTexture2D* Texture = MakeMaskTexture(Mips, 1);
        TestTrue(TEXT("The actual native panel mask is linear, mipmapped, clamped and trilinear"),
            Texture && Texture->GetPixelFormat() == PF_G8 && !Texture->SRGB && Texture->GetNumMips() == 8 &&
            Texture->AddressX == TA_Clamp && Texture->AddressY == TA_Clamp && Texture->Filter == TF_Trilinear);
    }
    return true;
}

#endif
