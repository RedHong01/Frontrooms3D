#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "FrontRoomsExitSmoke.h"
#include "FrontRoomsRuleGoldens.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "../../../UnrealCore/FrontRoomsRuleGoldens.hpp"

namespace
{
    bool Check(FAutomationTestBase& Test, const TArray<FrontRoomsRuleGoldens::FFile>& Files)
    {
        bool bPassed = true;
        for (const auto& File : Files)
        {
            for (const FString& Line : File.First) Test.AddInfo(File.Name + TEXT(": ") + Line);
            if (!File.Error.IsEmpty()) Test.AddError(File.Error);
            Test.AddInfo(FString::Printf(TEXT("%s: %d records, %d different"), *File.Name, File.Records, File.Different));
            bPassed &= Test.TestTrue(File.Name + TEXT(" equals Unity's export, record for record"), File.Passed());
        }
        return bPassed;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensMapsTest, "FrontRooms.Rules.Goldens.Maps",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensMapsTest::RunTest(const FString&)
{
    return Check(*this, FrontRoomsRuleGoldens::CompareMaps(FrontRoomsRuleGoldens::DefaultFolder()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensFloorsTest, "FrontRooms.Rules.Goldens.Floors",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensFloorsTest::RunTest(const FString&)
{
    return Check(*this, FrontRoomsRuleGoldens::CompareFloors(FrontRoomsRuleGoldens::DefaultFolder()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensPaceTest, "FrontRooms.Rules.Goldens.Pace",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensPaceTest::RunTest(const FString&)
{
    return Check(*this, FrontRoomsRuleGoldens::ComparePace(FrontRoomsRuleGoldens::DefaultFolder()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensWaysTest, "FrontRooms.Rules.Goldens.Ways",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensWaysTest::RunTest(const FString&)
{
    return Check(*this, FrontRoomsRuleGoldens::CompareWays(FrontRoomsRuleGoldens::DefaultFolder()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensFirstRoomTest, "FrontRooms.Rules.Goldens.FirstRoom",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensFirstRoomTest::RunTest(const FString&)
{
    return Check(*this, FrontRoomsRuleGoldens::CompareFirstRoom(FrontRoomsRuleGoldens::DefaultFolder()));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRuleGoldensSelfCheckTest, "FrontRooms.Rules.Goldens.SelfCheck",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRuleGoldensSelfCheckTest::RunTest(const FString&)
{
    namespace Goldens = frontrooms::migration::rule_goldens;
    // The digest in the code is that of Unity's own lines.
    std::vector<std::string> Unity;
    for (const bool bRuns : {false, true})
    {
        TArray<FString> Lines;
        FFileHelper::LoadFileToStringArray(Lines, *(FrontRoomsRuleGoldens::DefaultFolder() / (bRuns ? TEXT("runs.txt") : TEXT("maps.txt"))));
        for (const FString& Line : Lines)
        {
            const std::string Text = TCHAR_TO_UTF8(*Line);
            if (!Text.empty() && Text.front() != '#' && Goldens::IsSelfCheckRecord(Text, bRuns)) Unity.push_back(Text);
        }
    }
    TestEqual(TEXT("The self-check's digest is that of Unity's records"), FString(UTF8_TO_TCHAR(Goldens::DigestOf(Unity).c_str())),
        FString(UTF8_TO_TCHAR(Goldens::SelfCheckDigest)));
    FString Report;
    const bool bPassed = TestTrue(TEXT("The rules give Unity's records"), FrontRoomsRuleGoldens::SelfCheck(Report));
    AddInfo(Report);
    return bPassed;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRulesDescentTest, "FrontRooms.Rules.Descent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRulesDescentTest::RunTest(const FString&)
{
    // Runs in which a Run! room stands from the beginning on two floors and another floor has none.
    constexpr struct { int32 Seed, Floors; } Runs[] = {{20387705, 3}, {20356029, 5}};
    for (const auto& Run : Runs)
    {
        const auto Report = MakeShared<FJsonObject>();
        TestTrue(TEXT("Every floor reached on foot is Unity's, and so is its Run! room"),
            TestFrontRoomsDescent(FrontRoomsRuleGoldens::DefaultFolder(), Run.Seed, Run.Floors, *Report));
        FString Text;
        FJsonSerializer::Serialize(Report, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
        AddInfo(FString::Printf(TEXT("Seed %d: %s"), Run.Seed, *Text));
    }
    return !HasAnyErrors();
}
#endif

#endif
