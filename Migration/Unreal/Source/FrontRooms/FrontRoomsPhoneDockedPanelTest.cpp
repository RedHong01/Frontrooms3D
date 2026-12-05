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
    Frame.bDead = true;
    const auto DeadStrip = DockedStrip(Frame);
    if (!TestEqual(TEXT("Dead-panel strip retains physical print mask dimensions"), DeadStrip.Num(), Strip.Num())) return false;
    TestTrue(TEXT("A dead battery does not drive either battery channel"),
        DeadStrip[(69 * StripWidth + 86) * 2] == 0 && DeadStrip[(68 * StripWidth + 121) * 2 + 1] == 0);
    Frame.bDead = false;

    if (!FApp::CanEverRender()) return true;
    const TCHAR* NativeKit = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_Phone_Handset/"
        "Kit_Phone_Handset_Kit_Phone_Handset_LOD0.Kit_Phone_Handset_Kit_Phone_Handset_LOD0");
    auto* Kit = LoadObject<UStaticMesh>(nullptr, NativeKit);
    if (!TestNotNull(TEXT("Load the actual handset mesh and its authored LCD slot"), Kit)) return false;
    auto* Body = NewObject<UStaticMeshComponent>();
    Body->SetStaticMesh(Kit);
    FState NativePanel;
    if (!TestTrue(TEXT("Install the native display on the handset's actual LCD face"), NativePanel.Present(*Body, Frame)))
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
        NativePanel.Present(*Body, Frame) && Texture(DotsKey) == DotsBefore && Texture(StripKey) == StripBefore);
    float Backlight = 0.f;
    TestTrue(TEXT("The actual optical surface receives the independent backlight fade"),
        Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneBacklight")), Backlight) &&
        FMath::IsNearlyEqual(Backlight, 32.f / 255.f));
    Frame.ChargePhase = 1;
    TestTrue(TEXT("A charging beat replaces the matrix but does not recompose the original printed strip"),
        NativePanel.Present(*Body, Frame) && Texture(DotsKey) && Texture(DotsKey) != DotsBefore &&
        Texture(StripKey) == StripBefore);
    return true;
}

#endif
