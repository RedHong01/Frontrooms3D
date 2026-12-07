#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStairExitPlateData.h"

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairExitPlateDataTest, "FrontRooms.Stair.ExitPlateData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairExitPlateDataTest::RunTest(const FString& Parameters)
{
    namespace Source = frontrooms::migration::stair_exit_plate;
    struct FCase
    {
        const TCHAR* Language;
        int32 Floor, Filter;
        const TCHAR* Albedo;
        const TCHAR* Normal;
        const TCHAR* Mask;
    };
    // Hashes of the complete original Unity C# outputs, y up, before Unreal green-channel import.
    constexpr FCase Cases[]{
        {TEXT("en"), 1, 2, TEXT("a979c7479ea6435586d5ab6704150297a0d3c741"), TEXT("b01c8f991a27ee8f8323065b2ca07988779a7e82"), TEXT("42331dd025910401d480e57b104f86e5c6ec4fb5")},
        {TEXT("en"), 13, 2, TEXT("2fa4d0154dbea697d0f9976ff15d366c645f68dc"), TEXT("3e1c65a7ea4abc8299cfd911ff3342bbedd3f17b"), TEXT("cbe44131e1a8985c5aedcf3c4f9d25b8e45fc339")},
        {TEXT("zh-Hans"), 13, 2, TEXT("cab6ace4fdf8e5a7943ba20dc6a00a4ad65622b0"), TEXT("f35cdfff4a886aa95a11b917109492269fa2a933"), TEXT("6a9c9368f81b9d73ca286f1c8e53a8bcd512ddf9")},
        {TEXT("ja"), 100, 2, TEXT("3971b21a6466fcdcd35a487cdb35a119823b4c18"), TEXT("725708bb5c465a5cd08368042a4f0e621256d4f0"), TEXT("6457221a34e2a7fcba221d5456fbf2a35232da8d")},
        {TEXT("ru"), 200, 4, TEXT("a977603d25c1d6c23e9bdae7744309ab6d846249"), TEXT("c932c363f90e7b4346300ce9221a6b146fb703c3"), TEXT("f011d958cf97b855e51beba3dc694c8306568118")},
        {TEXT("pt-BR"), 200, 4, TEXT("aba9bf5335bdef72bf9e607553a9eb9fbd1c58dc"), TEXT("2a967bddc8438239edcaf3558fe2897011b0d381"), TEXT("f41c50aea4bbd9a9d13deaa0e9a379cef672fd21")},
    };
    const auto Hash = [](const std::vector<Source::Rgba>& Pixels)
    {
        return FSHA1::HashBuffer(Pixels.data(), Pixels.size() * sizeof(Source::Rgba)).ToString().ToLower();
    };
    FString Root = FrontRoomsStairExitPlateData::DefaultRoot();
    FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsStairExitDataRoot="), Root);
    for (const auto& Fixture : Cases)
    {
        FString Error;
        const auto Input = FrontRoomsStairExitPlateData::FSource::Load(
            Root, Fixture.Language, Error);
        if (!TestTrue(FString::Printf(TEXT("Authored %s inputs loaded (%s)"), Fixture.Language, *Error), Input.IsSet())) continue;
        const auto Result = Source::Bake(Input->Slot, Input->View(), Fixture.Floor, Fixture.Filter);
        if (!TestTrue(TEXT("Exact authored EXIT overlay created"), Result.has_value())) continue;
        const auto Name = FString::Printf(TEXT("EXIT %s floor %d reduce %d"), Fixture.Language, Fixture.Floor, Fixture.Filter);
        TestEqual(Name + TEXT(" albedo"), Hash(Result->albedo), FString(Fixture.Albedo));
        TestEqual(Name + TEXT(" engraving normals"), Hash(Result->normal), FString(Fixture.Normal));
        TestEqual(Name + TEXT(" smoothness/cavity mask"), Hash(Result->mask), FString(Fixture.Mask));
    }
    return !HasAnyErrors();
}
#endif
