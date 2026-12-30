#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsWorldPrompt.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWorldPromptTest, "FrontRooms.Interface.WorldPrompt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWorldPromptTest::RunTest(const FString&)
{
    const auto Keys = [](const TCHAR* Stored, const TCHAR* Use, const TCHAR* Language)
    {
        return FrontRoomsWorldPrompt::Display(Stored, Use, Use, false, Language);
    };
    const auto Pad = [](const TCHAR* Stored, const TCHAR* Language)
    {
        return FrontRoomsWorldPrompt::Display(Stored, TEXT("A"), TEXT("B"), true, Language);
    };

    TestEqual(TEXT("English with the default key is the stored line"), Keys(TEXT("E  ·  TAKE KEY"), TEXT("E"), TEXT("en")), TEXT("E  ·  TAKE KEY"));
    TestEqual(TEXT("A rebound key replaces E"), Keys(TEXT("E  ·  UNLOCK"), TEXT("F"), TEXT("en")), TEXT("F  ·  UNLOCK"));
    TestEqual(TEXT("The held key is replaced too"), Keys(TEXT("HOLD E  ·  BREAK GLASS"), TEXT("F"), TEXT("en")), TEXT("HOLD F  ·  BREAK GLASS"));
    TestEqual(TEXT("A line without a control stays"), Keys(TEXT("LOCKED"), TEXT("E"), TEXT("en")), TEXT("LOCKED"));
    TestEqual(TEXT("Words are translated"), Keys(TEXT("E  ·  TAKE KEY"), TEXT("E"), TEXT("zh-Hans")), TEXT("E  ·  拾取钥匙"));
    TestEqual(TEXT("The verb before the key is translated"), Keys(TEXT("HOLD E  ·  BREAK GLASS"), TEXT("E"), TEXT("zh-Hans")), TEXT("按住 E  ·  砸玻璃"));
    TestEqual(TEXT("A line of three parts keeps its warning"), Keys(TEXT("TAP E  ·  PRY SASH  ·  ALARMED"), TEXT("E"), TEXT("zh-Hans")), TEXT("点按 E  ·  撬开窗扇  ·  带警报"));
    TestEqual(TEXT("A word in the control's place is translated"), Keys(TEXT("LOCKED"), TEXT("E"), TEXT("zh-Hans")), TEXT("已上锁"));
    TestEqual(TEXT("A pad names its use button"), Pad(TEXT("E  ·  WATCH TV"), TEXT("en")), TEXT("A  ·  WATCH TV"));
    TestEqual(TEXT("A pad steps back with its own button"), Pad(TEXT("E  ·  BACK"), TEXT("en")), TEXT("B  ·  BACK"));
    TestEqual(TEXT("German puts the pad button before the verb"), Pad(TEXT("HOLD E  ·  BREAK GLASS"), TEXT("de")), TEXT("A HALTEN  ·  GLAS ZERSCHLAGEN"));

    static const TCHAR* Languages[] = {TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("ru"), TEXT("es"), TEXT("pt-BR"), TEXT("de"), TEXT("fr"), TEXT("ja"), TEXT("ko")};
    static const TCHAR* Words[] = {TEXT("TAKE KEY"), TEXT("UNLOCK"), TEXT("LOCKED"), TEXT("READ PLAN"), TEXT("WATCH TV"), TEXT("BACK"), TEXT("PEEK"),
        TEXT("READ SCREEN"), TEXT("BREAK GLASS"), TEXT("PRY SASH"), TEXT("PRY SASH  ·  ALARMED"), TEXT("CHARGE PHONE"), TEXT("TAKE PHONE"), TEXT("TAKE CHARGER"),
        TEXT("HOLD"), TEXT("TAP"), TEXT("HOLD {0}"), TEXT("TAP {0}")};
    for (const TCHAR* Language : Languages)
        for (const TCHAR* Word : Words)
            TestNotEqual(*FString::Printf(TEXT("%s has a row for %s"), Language, Word), FrontRoomsPhoneText::Translate(Word, Language), FString(Word));

    static const TPair<const TCHAR*, const TCHAR*> Devices[] = {{TEXT("en-US"), TEXT("en")}, {TEXT("zh-CN"), TEXT("zh-Hans")}, {TEXT("zh"), TEXT("zh-Hans")},
        {TEXT("zh-Hans-SG"), TEXT("zh-Hans")}, {TEXT("zh-TW"), TEXT("zh-Hant")}, {TEXT("zh-Hant-HK"), TEXT("zh-Hant")}, {TEXT("zh-HK"), TEXT("zh-Hant")},
        {TEXT("pt-PT"), TEXT("pt-BR")}, {TEXT("de-AT"), TEXT("de")}, {TEXT("ja-JP"), TEXT("ja")}, {TEXT("ko"), TEXT("ko")}, {TEXT("nl-NL"), TEXT("en")}, {TEXT(""), TEXT("en")}};
    for (const auto& Device : Devices)
        TestEqual(*FString::Printf(TEXT("A %s device starts in %s"), Device.Key, Device.Value), FrontRoomsPhoneText::FromDevice(Device.Key), FString(Device.Value));
    return true;
}

#endif
