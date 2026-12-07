#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStationPaperDates.h"
#include "Misc/AutomationTest.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationPaperDatesTest, "FrontRooms.Station.PaperDatePixels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationPaperDatesTest::RunTest(const FString&)
{
    using namespace FrontRoomsStationPaperDates;
    struct FExpected
    {
        FDateTime Clock;
        const TCHAR* Stamp;
        const TCHAR* Sha1[3];
    };
    // Top-left BGRA8 from the exact pinned Unity NightOf/Stamp/Decode/Compose,
    // executed with the original data and Unity's midpoint-to-even ink rounding.
    const FExpected Cases[] = {
        {FDateTime(2026, 12, 6, 6, 59, 59), TEXT("12-04-90"),
            {TEXT("E76A8FD0DBAF45FE0286B9D6554FB6490217B4F3"), TEXT("109C14E244A6B6F2DED8CFEC847930E6244CBCE3"),
             TEXT("3D7D7639374EC4D3578672B1ECC97AB40D11DD13")}},
        {FDateTime(2026, 12, 6, 7), TEXT("12-05-90"),
            {TEXT("ADEAFD0D01CD1945703DDE8F7EBE813F8ECCE20E"), TEXT("CB1D24CD3D482401C8FD4D7BDEB0471B68987635"),
             TEXT("6F81A878D5B50CD0E2BEE1B7E7C7E15908A5EC58")}},
        {FDateTime(2024, 2, 29, 7), TEXT("02-27-90"),
            {TEXT("A749BCD6308BC152E913DE072C4AC545D87F0234"), TEXT("44144366E8D41204CEEC2ECBEF74617DC677B45C"),
             TEXT("36226ABC4A60143EE0312916426FB618CF7058C9")}},
        {FDateTime(2026, 1, 1, 6, 59, 59), TEXT("12-30-89"),
            {TEXT("35AF866DAEB1C5D3B1A4FF2ECB1ECFB9C6645AD0"), TEXT("97B7D1A590502C866BB5E239C33AD58EA7552BF5"),
             TEXT("10307046CC4084E34FEEBA4DB5AEF6D97D776ADC")}},
        {FDateTime(2026, 1, 1, 7), TEXT("12-31-89"),
            {TEXT("78283D4A91C50E23B7C683F717FDAAAE8F551C83"), TEXT("FA9CAD2D8C4C7F26524D562A193E6BAFE2CBE965"),
             TEXT("F51E4D869F8B83F5C5E63AF3308B43A1DA36E30F")}}
    };
    const FName Slots[] = {TEXT("dar_date"), TEXT("register_date"), TEXT("sign_out_date")};
    const FIntRect Rects[] = {
        FIntRect(3145, 126, 3258, 146), FIntRect(59, 92, 132, 111), FIntRect(56, 1128, 134, 1149)
    };
    for (const FExpected& Case : Cases)
    {
        FString Error;
        FRunPrint Paper;
        if (!Compose(Case.Clock, Paper, Error))
        {
            AddError(Error);
            return false;
        }
        TestEqual(TEXT("The fixed shift stamp follows the original 1990 calendar and 07:00 split"), Paper.Stamp, FString(Case.Stamp));
        if (!TestEqual(TEXT("The original supplies all three date layers"), Paper.Patches.Num(), 3)) return false;
        for (int32 Index = 0; Index < Paper.Patches.Num(); ++Index)
        {
            const FPatch& Patch = Paper.Patches[Index];
            TestTrue(TEXT("The exact date layer stays over its original printed field"),
                Patch.Slot == Slots[Index] && Patch.AtlasTexels == Rects[Index] &&
                Patch.Pixels.Num() == Rects[Index].Width() * Rects[Index].Height());
            TArray<uint8> Bgra;
            Bgra.Reserve(4 * Patch.Pixels.Num());
            for (FColor Pixel : Patch.Pixels)
            {
                Bgra.Add(Pixel.B);
                Bgra.Add(Pixel.G);
                Bgra.Add(Pixel.R);
                Bgra.Add(Pixel.A);
            }
            TestEqual(FString::Printf(TEXT("%s %s matches the complete authored date ink and paper bytes"),
                *Paper.Stamp, *Patch.Slot.ToString()), FSHA1::HashBuffer(Bgra.GetData(), Bgra.Num()).ToString(),
                FString(Case.Sha1[Index]));
        }
    }
    return true;
}

#endif
