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
    using EPlate = FrontRoomsStairExitPlateData::EPlate;
    struct FCase
    {
        EPlate Plate;
        const TCHAR* Language;
        int32 Floor, Filter;
        const TCHAR* Albedo;
        const TCHAR* Normal;
        const TCHAR* Mask;
    };
    // Hashes of the complete original Unity C# outputs, y up, before Unreal green-channel import.
    constexpr FCase Cases[]{
        {EPlate::ExitDoor, TEXT("en"), 1, 2, TEXT("a979c7479ea6435586d5ab6704150297a0d3c741"), TEXT("b01c8f991a27ee8f8323065b2ca07988779a7e82"), TEXT("42331dd025910401d480e57b104f86e5c6ec4fb5")},
        {EPlate::ExitDoor, TEXT("en"), 13, 2, TEXT("2fa4d0154dbea697d0f9976ff15d366c645f68dc"), TEXT("3e1c65a7ea4abc8299cfd911ff3342bbedd3f17b"), TEXT("cbe44131e1a8985c5aedcf3c4f9d25b8e45fc339")},
        {EPlate::ExitDoor, TEXT("zh-Hans"), 13, 2, TEXT("cab6ace4fdf8e5a7943ba20dc6a00a4ad65622b0"), TEXT("f35cdfff4a886aa95a11b917109492269fa2a933"), TEXT("6a9c9368f81b9d73ca286f1c8e53a8bcd512ddf9")},
        {EPlate::ExitDoor, TEXT("ja"), 100, 2, TEXT("3971b21a6466fcdcd35a487cdb35a119823b4c18"), TEXT("725708bb5c465a5cd08368042a4f0e621256d4f0"), TEXT("6457221a34e2a7fcba221d5456fbf2a35232da8d")},
        {EPlate::ExitDoor, TEXT("ru"), 200, 4, TEXT("a977603d25c1d6c23e9bdae7744309ab6d846249"), TEXT("c932c363f90e7b4346300ce9221a6b146fb703c3"), TEXT("f011d958cf97b855e51beba3dc694c8306568118")},
        {EPlate::ExitDoor, TEXT("pt-BR"), 200, 4, TEXT("d9558e64536dd74b685e2e704c022d9c84bdfc3c"), TEXT("7477e99c25ad712f8ec316be56719e04e76f560c"), TEXT("fe2a71752a614f2493c1df7a19c90f536fb68972")},
        // The stair's own signs, on the upper and on the lower landing: two texts on one plate.
        {EPlate::IdSign, TEXT("en"), 1, 2, TEXT("d1896fa1d1b52650c8a2e9aa9fb44bff9e02c27b"), TEXT("ca37653171688a51c5a0e7fb59ce6c776674fbe5"), TEXT("49faf22966e9135f290e1766483d7720698ff345")},
        {EPlate::IdSignFar, TEXT("en"), 1, 2, TEXT("2a2a0733d8dccd8fae5b9eccd42754008a01972d"), TEXT("717a45775518cf794998184840c2e6407fb11109"), TEXT("ab8e24380d6eee373822f09d411a69f8b2a030f4")},
        {EPlate::IdSignFar, TEXT("zh-Hans"), 13, 2, TEXT("1fef5f7a8ab318d0b1b1933e4f1fe769f01cf82d"), TEXT("b9de28fe11f3791cbe0a0d3736a6aa76564aabe1"), TEXT("65acba90221347165c42a592a0b02d32d875113a")},
        {EPlate::IdSign, TEXT("fr"), 100, 2, TEXT("6bc9bc7838f2ac5e8a477a784c462e75ed02c461"), TEXT("b67c92fff340d428a3a8e9be7a0bcefe0b39b0d0"), TEXT("5e1b39fe9b8e246b79f372c1600b9dba9adbea5c")},
        {EPlate::IdSign, TEXT("ja"), 2, 4, TEXT("dfee30424e3f8a83f5d24254bed3784e37037721"), TEXT("aab449c1e1327764fc69d6d1b4df2df8230ec3fb"), TEXT("542c11bd79a8219eef85c74478f0393e18dc7e62")},
        {EPlate::IdSignFar, TEXT("ru"), 200, 4, TEXT("a202eda0d54b178da8bad5d2a859933ebb802ecf"), TEXT("27257e6f895fcf694abafcfe3d1e32f3772eb3f5"), TEXT("e3b3c3581e6d9ad93e42e2d66c80e3d3b215cfbc")},
        // The letter on the maze's side has no text to set.
        {EPlate::LetterA, TEXT("en"), 0, 2, TEXT("20a695a34f081774b01b12b078e417989af6fcd5"), TEXT("4a495c7686636a15b00b7978affaf9ace460f00a"), TEXT("87ffef1254f1b738010eb4480769433410646f34")},
        {EPlate::LetterA, TEXT("de"), 0, 4, TEXT("6be357f6022d7bd417b9a5b068792f44f5590b99"), TEXT("e9c999bfad8e3372b83084c0690d8eeb799d7916"), TEXT("f9334c228e090c4e5eee131511d8fe6a779e5a0a")},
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
            Root, Fixture.Language, Fixture.Plate, Error);
        if (!TestTrue(FString::Printf(TEXT("Authored %s inputs loaded (%s)"), Fixture.Language, *Error), Input.IsSet())) continue;
        const auto Result = Source::Bake(Input->View(), Fixture.Floor, Fixture.Plate == EPlate::IdSignFar, Fixture.Filter);
        if (!TestTrue(TEXT("Exact authored overlay created"), Result.has_value())) continue;
        const auto Name = FString::Printf(TEXT("%s %s floor %d reduce %d"),
            Fixture.Plate == EPlate::ExitDoor ? TEXT("EXIT") : Fixture.Plate == EPlate::LetterA ? TEXT("Letter") :
                Fixture.Plate == EPlate::IdSign ? TEXT("Upper sign") : TEXT("Lower sign"),
            Fixture.Language, Fixture.Floor, Fixture.Filter);
        TestEqual(Name + TEXT(" albedo"), Hash(Result->albedo), FString(Fixture.Albedo));
        TestEqual(Name + TEXT(" engraving normals"), Hash(Result->normal), FString(Fixture.Normal));
        TestEqual(Name + TEXT(" smoothness/cavity mask"), Hash(Result->mask), FString(Fixture.Mask));
    }
    return !HasAnyErrors();
}
#endif
