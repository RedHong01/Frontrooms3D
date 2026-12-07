#include "FrontRoomsPhoneDockedPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneDockedPanelTest, "FrontRooms.Phone.Display.DockedPanel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneDockedPanelTest::RunTest(const FString&)
{
    using namespace FrontRoomsPhoneLcdOptics;
    using namespace FrontRoomsPhoneDockedPanel;
    constexpr int32 StripWidth = Width * StripScale, StripHeight = StripRows * StripScale;
    FFrontRoomsPhoneLcdFrame Frame;
    Frame.bDocked = true;
    Frame.Segments = 1;
    Frame.SolidBars = 1;
    Frame.Date = 102;

    const auto Strip = DockedStrip(Frame);
    if (!TestEqual(TEXT("The original plates compose the native 1728 by 144 two-channel strip"),
        Strip.Num(), StripWidth * StripHeight * 2)) return false;
    const auto Pixel = [&Strip](int32 X, int32 Y, int32 Channel) { return Strip[(Y * StripWidth + X) * 2 + Channel]; };
    TestTrue(TEXT("The authored outline and battery segments distinguish lit from ghost"),
        Pixel(86, 69, 0) == 255 && Pixel(86, 69, 1) == 0 && Pixel(121, 68, 0) == 0 && Pixel(121, 68, 1) == 255);
    TestTrue(TEXT("A zero's middle segment is ghost and the same segment in the dash is lit"),
        Pixel(569, 71, 1) == 255 && Pixel(569, 71, 0) == 0 && Pixel(737, 71, 0) == 255);
    TestEqual(TEXT("The original English NO SVC plate composes in its authored place"), Pixel(1361, 52, 0), uint8(255));
    Frame.Language = TEXT("zh-Hans");
    const auto Simplified = DockedStrip(Frame);
    Frame.Language = TEXT("fr");
    const auto French = DockedStrip(Frame);
    Frame.Language = TEXT("de");
    const auto German = DockedStrip(Frame);
    if (!TestTrue(TEXT("All representative markets compose the full two-channel strip"),
            Simplified.Num() == Strip.Num() && French.Num() == Strip.Num() && German.Num() == Strip.Num())) return false;
    const auto At = [](const TArray<uint8>& Data, int32 X, int32 Y, int32 Channel = 0)
    {
        return Data[(Y * StripWidth + X) * 2 + Channel];
    };
    TestTrue(TEXT("Simplified Chinese uses its original legend crop and placement"),
        At(Simplified, 1612, 22) == 255 && At(Simplified, 1402, 72) == 255 &&
        Pixel(1612, 22, 0) == 0 && Pixel(1402, 72, 0) == 0);
    TestTrue(TEXT("French uses its original upper and lower legend rows"),
        At(French, 1479, 17) == 255 && At(French, 1479, 83) == 255 &&
        Pixel(1479, 17, 0) == 0 && Pixel(1479, 83, 0) == 0);
    TestTrue(TEXT("German shifts the first date digit by 61 texels and keeps ghost coverage"),
        At(German, 508, 71, 1) == 255 && At(German, 508, 71) == 0 && Pixel(508, 71, 1) == 0 &&
        At(German, 86, 69) == Pixel(86, 69, 0));
    Frame.Language = TEXT("unknown");
    TestTrue(TEXT("Unknown locale restores the exact English strip"), DockedStrip(Frame) == Strip);
    Frame.Language.Reset();
    Frame.bDead = true;
    const auto DeadStrip = DockedStrip(Frame);
    if (!TestEqual(TEXT("Dead-panel strip retains physical print mask dimensions"), DeadStrip.Num(), Strip.Num())) return false;
    TestTrue(TEXT("A dead battery does not drive either battery channel"),
        DeadStrip[(69 * StripWidth + 86) * 2] == 0 && DeadStrip[(68 * StripWidth + 121) * 2 + 1] == 0);
    Frame.bDead = false;

    constexpr auto Default = ResolveScreenEffects(false, false, false);
    constexpr auto GlobalOnly = ResolveScreenEffects(false, true, false);
    constexpr auto PhoneOnly = ResolveScreenEffects(true, false, false);
    constexpr auto WarningOnly = ResolveScreenEffects(false, false, true);
    TestTrue(TEXT("The default LCD preserves effects, charging motion, and the short warning"),
        !Default.bEffectsOff && !Default.bMotionOff && !Default.bWarningSteady);
    TestTrue(TEXT("Global Reduce Flashing steadies charging and warnings while preserving LCD effects"),
        !GlobalOnly.bEffectsOff && GlobalOnly.bMotionOff && GlobalOnly.bWarningSteady);
    TestTrue(TEXT("Phone Reduce Effects reduces LCD effects and steadies both animations"),
        PhoneOnly.bEffectsOff && PhoneOnly.bMotionOff && PhoneOnly.bWarningSteady);
    TestTrue(TEXT("An explicit steady warning changes only the warning"),
        !WarningOnly.bEffectsOff && !WarningOnly.bMotionOff && WarningOnly.bWarningSteady);

    if (!FApp::CanEverRender()) return true;
    const TCHAR* NativeKit = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_Phone_Handset/"
        "Kit_Phone_Handset_Kit_Phone_Handset_LOD0.Kit_Phone_Handset_Kit_Phone_Handset_LOD0");
    auto* Kit = LoadObject<UStaticMesh>(nullptr, NativeKit);
    if (!TestNotNull(TEXT("Load the actual handset mesh and its authored LCD slot"), Kit)) return false;
    auto* Body = NewObject<UStaticMeshComponent>();
    Body->SetStaticMesh(Kit);
    FState NativePanel;
    if (!TestTrue(TEXT("Install the native display on the handset's actual LCD face"), NativePanel.Present(*Body, Frame, false)))
        return false;

    UMaterialInstanceDynamic* Surface = nullptr;
    for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
        if (auto* Instance = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Slot)); Instance && Instance->Parent == Load())
            Surface = Instance;
    if (!TestNotNull(TEXT("The native instance is installed on the LCD face"), Surface)) return false;
    const FMaterialParameterInfo DotsKey(TEXT("PhoneDots")), StripKey(TEXT("PhoneStrip"));
    const auto Texture = [Surface](const FMaterialParameterInfo& Parameter)
    {
        UTexture* Value = nullptr;
        Surface->GetTextureParameterValue(Parameter, Value);
        return Cast<UTexture2D>(Value);
    };
    const auto* DotsBefore = Texture(DotsKey);
    const auto* StripBefore = Texture(StripKey);
    TestTrue(TEXT("The actual panel instance consumes separate linear matrix and strip mip textures"),
        DotsBefore && DotsBefore->GetNumMips() == 8 && DotsBefore->GetPixelFormat() == PF_G8 &&
        StripBefore && StripBefore->GetNumMips() == 11 && StripBefore->GetPixelFormat() == PF_R8G8 && !StripBefore->SRGB);
    Frame.DarkMix = 255;
    Frame.Backlight = 32;
    TestTrue(TEXT("The visual state can change without recreating either texture"),
        NativePanel.Present(*Body, Frame, false) && Texture(DotsKey) == DotsBefore && Texture(StripKey) == StripBefore);
    float Backlight = 0.f;
    TestTrue(TEXT("The actual optical surface receives the independent backlight fade"),
        Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneBacklight")), Backlight) &&
        FMath::IsNearlyEqual(Backlight, 32.f / 255.f));
    Frame.Language = TEXT("zh-Hans");
    TestTrue(TEXT("Changing the market replaces only the printed strip"), NativePanel.Present(*Body, Frame, false) &&
        Texture(DotsKey) == DotsBefore && Texture(StripKey) && Texture(StripKey) != StripBefore);
    const auto* LocalizedStrip = Texture(StripKey);
    Frame.ChargePhase = 1;
    TestTrue(TEXT("A charging beat replaces the matrix but does not recompose the original printed strip"),
        NativePanel.Present(*Body, Frame, false) && Texture(DotsKey) && Texture(DotsKey) != DotsBefore &&
        Texture(StripKey) == LocalizedStrip);

    Frame.bSteady = GlobalOnly.bMotionOff;
    const auto Charge = FDockCharge::FromFrame(Frame);
    TestTrue(TEXT("Global Reduce Flashing selects a stationary charge outline"), Charge.bSteady && Charge.Phase == 0);
    const auto HasReducedGlass = [Surface](float Expected)
    {
        float Value = 0.f;
        return Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneReduceScreenEffects")), Value) &&
            FMath::IsNearlyEqual(Value, Expected);
    };
    TestTrue(TEXT("Global Reduce Flashing preserves the docked LCD's authored glass effects"),
        NativePanel.Present(*Body, Frame, GlobalOnly.bEffectsOff) && HasReducedGlass(0.f));
    const auto* OutlinedDots = Texture(DotsKey);
    TestTrue(TEXT("Phone Reduce Effects changes the glass while retaining the stationary charge outline"),
        NativePanel.Present(*Body, Frame, PhoneOnly.bEffectsOff) && HasReducedGlass(1.f) &&
        OutlinedDots && Texture(DotsKey) == OutlinedDots && Texture(StripKey) == LocalizedStrip);
    return true;
}

#endif
