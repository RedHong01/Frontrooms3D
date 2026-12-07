#include "FrontRoomsPhoneHeldLcd.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AllOf.h"
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisitorFace.h"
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

    FFrontRoomsPhoneLcdFrame Large = Frame;
    Large.TypeScale = 2;
    const auto LargeDots = FrontRoomsPhoneHeldLcd::DrawMask(Large, &Records);
    TestTrue(TEXT("D21 reflows ink without changing the original 144 by 192 dot grid"),
        LargeDots.Num() == Dots.Num() && LargeDots != Dots);
    TestTrue(TEXT("Large type soft keys start at their own physical dot row"),
        Algo::AllOf(MakeArrayView(LargeDots.GetData() + Width * 164, Width), [](uint8 Dot) { return Dot == 255; }));
    Widget->Present(Large, &Records);
    TestEqual(TEXT("The old small-size row is no longer tappable in the doubled list"), Widget->DocumentRowAt({7, 31}), INDEX_NONE);
    TestEqual(TEXT("D21 identifies the document at the reflowed row"), Widget->DocumentRowAt({7, 45}), 0);
    if (const auto Documents = Records.List(false); !Documents.IsEmpty())
    {
        const auto& Document = *Documents[0];
        int32 Visible = 0;
        const int32 End = UFrontRoomsPhoneLcdWidget::ReaderLastLine(Document, false, &Visible, 2);
        TestTrue(TEXT("D21 scrolls the complete title and body in the same reader"), End > 0 && Visible == 5);
    }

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
    Frame.DotDensity = 2;
    TestTrue(TEXT("The same authored LCD accepts a 288×384 half-dot mask"),
        Panel.Present(*Body, Frame, true, []
        {
            TArray<uint8> Ink;
            Ink.SetNumZeroed(Width * Height * 4);
            Ink[2 * Width * (2 * StripRows + 4)] = 255;
            return Ink;
        }));
    const auto* HalfDots = Texture(TEXT("PhoneDots"));
    TestTrue(TEXT("Changing mask density replaces the matrix without replacing the status strip"),
        HalfDots && HalfDots != Matrix && HalfDots->GetSizeX() == Width * 2 && HalfDots->GetSizeY() == Height * 2 &&
        HalfDots->GetNumMips() == 9 && Strip == Texture(TEXT("PhoneStrip")));
    Frame.Language = TEXT("fr");
    TestTrue(TEXT("A language-only change recomposes the held annunciator"), Present() &&
        Texture(TEXT("PhoneStrip")) && Texture(TEXT("PhoneStrip")) != Strip);
    const auto* LocalizedStrip = Texture(TEXT("PhoneStrip"));
    TestTrue(TEXT("The held annunciator reuses the same resolved market"), Present() &&
        Texture(TEXT("PhoneStrip")) == LocalizedStrip);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneCjkLcdTest, "FrontRooms.Phone.Display.Cjk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneCjkLcdTest::RunTest(const FString&)
{
    using namespace FrontRoomsPhoneLcdOptics;
    struct FCase { const TCHAR* Language; const TCHAR* Heading; };
    const FCase Cases[] = {
        {TEXT("zh-Hans"), TEXT("请沿疏散路线走。")},
        {TEXT("zh-Hant"), TEXT("請沿疏散路線走。")},
        {TEXT("ja"), TEXT("避難経路に沿って歩く。")},
        {TEXT("ko"), TEXT("피난 경로를 따르세요.")}
    };
    for (const auto& Case : Cases)
    {
        if (!TestTrue(Case.Language, FrontRoomsPhoneCjk::Read(Case.Language).Ready())) return false;
        if (!TestNotEqual(TEXT("The real language table supplies a localized map label"),
            FrontRoomsPhoneText::Translate(TEXT("MAP"), Case.Language), FString(TEXT("MAP")))) return false;
        FFrontRoomsPhoneRecords Records;
        FFrontRoomsPhoneDocument Document;
        Document.Id = TEXT("cjk-test");
        Document.Title = Case.Heading;
        Document.Body = FString(Case.Heading) + TEXT("\n\n") + Case.Heading;
        Records.File(MoveTemp(Document));
        FFrontRoomsPhoneLcdFrame Frame;
        Frame.Page = EFrontRoomsPhonePage::Documents;
        Frame.ReaderId = TEXT("cjk-test");
        Frame.Language = Case.Language;
        Frame.DotDensity = 2;
        const auto Normal = FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
        if (!TestEqual(TEXT("The real handset reader retains a 288×384 half-dot mask"),
            Normal.Num(), Width * Height * 4)) return false;
        const auto IsHalfDot = [&Normal](int32 X, int32 Y)
        {
            const int32 P = X * 2 + Y * (Width * 4);
            return Normal[P] != Normal[P + 1] || Normal[P] != Normal[P + Width * 2];
        };
        bool bHasTrueHalfDots = false;
        for (int32 Y = 17; Y < 25 && !bHasTrueHalfDots; ++Y)
            for (int32 X = 4; X < 104 && !bHasTrueHalfDots; ++X)
                bHasTrueHalfDots = IsHalfDot(X, Y);
        TestTrue(TEXT("The localized document contains real glyph half-dots under the title"), bHasTrueHalfDots);
        Frame.TypeScale = 2;
        const auto Large = FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
        TestTrue(TEXT("D21 uses the same half-dot glass and reflows the enlarged native text"),
            Large.Num() == Normal.Num() && Large != Normal);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneVisitorLcdTest, "FrontRooms.Phone.Display.Visitor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneVisitorLcdTest::RunTest(const FString&)
{
    using namespace FrontRoomsPhoneLcdOptics;
    const auto& Face = FrontRoomsPhoneVisitor::Read();
    if (!TestTrue(TEXT("The original VISITOR face covers Russian and precomposed accents"),
        Face.Ready() && Face.HasGlyph(u'Ё') && Face.HasGlyph(u'É'))) return false;
    FFrontRoomsPhoneRecords Records;
    FFrontRoomsPhoneDocument Document;
    Document.Id = TEXT("visitor-test");
    Document.Title = TEXT("ЁÉ");
    Document.Body = TEXT("Проверьте маршрут эвакуации.");
    Records.File(MoveTemp(Document));
    FFrontRoomsPhoneLcdFrame Frame;
    Frame.Page = EFrontRoomsPhonePage::Documents;
    Frame.ReaderId = TEXT("visitor-test");
    Frame.Language = TEXT("ru");
    const auto Dots = FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records);
    if (!TestEqual(TEXT("VISITOR remains on the 144×192 logical screen"), Dots.Num(), Width * Height)) return false;

    int32 Compared = 0;
    int32 Differences = 0;
    const char16_t Glyphs[] = {u'Ё', u'É'};
    for (int32 Glyph = 0; Glyph < UE_ARRAY_COUNT(Glyphs); ++Glyph)
    {
        for (int32 Y = 0; Y < 11; ++Y)
        {
            const uint8 Row = Face.Row(Face.SlotFor(Glyphs[Glyph]), Y);
            for (int32 X = 0; X < 6; ++X)
            {
                const uint8 Want = (Row & (1u << X)) ? 0 : 255;
                Differences += Dots[(15 + Y) * Width + 4 + Glyph * 6 + X] != Want;
                ++Compared;
            }
        }
    }
    return TestTrue(TEXT("All 132 Russian and accented title pixels follow their original atlas cells"),
        Compared == 132 && Differences == 0);
}

#endif
