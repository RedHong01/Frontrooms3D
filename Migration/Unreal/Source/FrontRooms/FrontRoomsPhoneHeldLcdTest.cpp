#include "FrontRoomsPhoneHeldLcd.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AllOf.h"
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneLcdOptics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneHeldLcdTest, "FrontRooms.Phone.Display.HeldPanel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneHeldLcdTest::RunTest(const FString&)
{
    using namespace FrontRoomsPhoneLcdOptics;
    FFrontRoomsPhoneRecords Records;
    Records.FileChargerCard(1);
    FFrontRoomsPhoneLcdFrame Frame;
    Frame.Page = EFrontRoomsPhonePage::Documents;
    Frame.RecordRevision = Records.GetRevision();
    Frame.Date = 102;
    Frame.Segments = 4;
    const auto Dots = FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
    if (!TestEqual(TEXT("The held document page has the original 144 by 192 dot field"), Dots.Num(), Width * Height))
        return false;
    const FFrontRoomsPhoneLcdFrame Page = Frame;
    TestTrue(TEXT("Only the independent native strip draws the strip rows"),
        Algo::AllOf(MakeArrayView(Dots.GetData(), Width * StripRows), [](uint8 Dot) { return Dot == 0; }));
    TestTrue(TEXT("The real document page draws logical ink"), Dots.Contains(uint8(255)));
    Frame.Backlight = 32;
    Frame.DarkMix = 255;
    TestTrue(TEXT("Darkness and the backlight do not change the coverage mask"),
        FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records) == Dots);
    Frame.PointerDot = FIntPoint(105, 155);
    TestTrue(TEXT("The held pointer adds coverage to the same document page"),
        FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records) != Dots);
    Frame.bDead = true;
    TestFalse(TEXT("A dead handheld LCD does not leave ghost document or pointer dots"),
        FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records).ContainsByPredicate([](uint8 Dot) { return Dot != 0; }));

    if (!FApp::CanEverRender()) return true;
    Frame = Page;
    auto* Widget = NewObject<UFrontRoomsPhoneLcdWidget>();
    Widget->SetVisibility(ESlateVisibility::Collapsed);
    TestFalse(TEXT("The native panel does not also upload the Slate color layer"), Widget->Present(Frame, &Records));
    TestEqual(TEXT("The hidden widget still maps the live document row"), Widget->DocumentRowAt({7, 31}), 0);
    Widget->SetVisibility(ESlateVisibility::Visible);
    TestTrue(TEXT("Returning to the fallback on the same frame restores the Slate texture"), Widget->Present(Frame, &Records));
    TestEqual(TEXT("The fallback retains the same hit target"), Widget->DocumentRowAt({7, 31}), 0);

    constexpr auto NativeKit = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_Phone_Handset/"
        "Kit_Phone_Handset_Kit_Phone_Handset_LOD0.Kit_Phone_Handset_Kit_Phone_Handset_LOD0");
    auto* Kit = LoadObject<UStaticMesh>(nullptr, NativeKit);
    if (!TestNotNull(TEXT("The held filter uses the authored handset mesh"), Kit)) return false;
    auto* Body = NewObject<UStaticMeshComponent>();
    Body->SetStaticMesh(Kit);
    FrontRoomsPhoneHeldLcd::FState Panel;
    int32 Rasterizations = 0;
    const auto Present = [&]()
    {
        return Panel.Present(*Body, Frame, true, [&]()
        {
            ++Rasterizations;
            return FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
        });
    };
    if (!TestTrue(TEXT("Bind the native optics to the actual handset LCD slot"), Present())) return false;
    UMaterialInstanceDynamic* Surface = nullptr;
    UMaterialInterface* Optics = FrontRoomsPhoneDockedPanel::Load();
    for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
        if (auto* Instance = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Slot)); Instance && Instance->Parent == Optics)
            Surface = Instance;
    if (!TestNotNull(TEXT("The authored LCD slot now uses the native optical material"), Surface)) return false;
    float Raised = 0.f, Docked = 1.f;
    TestTrue(TEXT("Only the held LCD instance opts into the raised glass compositor"),
        Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneRaisedOptics")), Raised) && Raised == 1.f &&
        Optics->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneRaisedOptics")), Docked) && Docked == 0.f);
    const auto Texture = [Surface](FName Name)
    {
        UTexture* Value = nullptr;
        Surface->GetTextureParameterValue(FMaterialParameterInfo(Name), Value);
        return Cast<UTexture2D>(Value);
    };
    const auto* Matrix = Texture(TEXT("PhoneDots"));
    const auto* Strip = Texture(TEXT("PhoneStrip"));
    TestTrue(TEXT("Both native textures keep their full mip chains"),
        Matrix && Matrix->GetNumMips() == 8 && Matrix->GetPixelFormat() == PF_G8
        && Strip && Strip->GetNumMips() == 11 && Strip->GetPixelFormat() == PF_R8G8);
    Frame.DarkMix = 255;
    Frame.Backlight = 32;
    TestTrue(TEXT("A lighting-only update does not rerasterize or recreate the optical textures"),
        Present() && Rasterizations == 1 && Matrix == Texture(TEXT("PhoneDots")) && Strip == Texture(TEXT("PhoneStrip")));
    Frame.PointerDot = FIntPoint(105, 155);
    TestTrue(TEXT("A pointer move streams new coverage into the same texture without regenerating the strip"),
        Present() && Rasterizations == 2 && Matrix == Texture(TEXT("PhoneDots")) && Strip == Texture(TEXT("PhoneStrip")));
    return true;
}

#endif
