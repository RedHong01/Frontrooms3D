#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsLandingPlacardData.h"
#include "FrontRoomsPhoneRecords.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingPlacardDataTest,
    "FrontRooms.Stair.LandingPlacardData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingPlacardDataTest::RunTest(const FString&)
{
    using FrontRoomsLandingPlacard::ReadPrint;
    TestFalse(TEXT("Level 0 uses its own sheets"), ReadPrint(1, false, TEXTVIEW("en")).IsSet());

    struct FSheetCase
    {
        int32 Floor;
        bool bLocked;
        const TCHAR* Language;
        const TCHAR* Level;
        const TCHAR* Condition;
        int32 Pieces;
        FIntRect FirstRect;
    };
    // Floor 59 really has no station in the Unity run with seed 20656951.
    const FSheetCase Cases[] = {
        {2, false, TEXT("en"), TEXT("B1"), TEXT("stairdoor:2"), 0, {}},
        {3, true, TEXT("zh-Hans"), TEXT("B2"), TEXT("key:stair:3"), 2, {3456, 128, 3712, 384}},
        {3, false, TEXT("en"), TEXT("B2"), TEXT("stairdoor:3"), 2, {3712, 128, 3968, 384}},
        {10, true, TEXT("en"), TEXT("B9"), TEXT("key:stair:10"), 2, {3712, 128, 3968, 384}},
        {11, true, TEXT("de"), TEXT("B10+"), TEXT("key:stair:11"), 5, {2688, 128, 3712, 384}},
        {59, false, TEXT("de"), TEXT("B10+"), TEXT("stairdoor:59"), 5, {2688, 128, 3712, 384}},
        {200, true, TEXT("de"), TEXT("B10+"), TEXT("key:stair:200"), 5, {2688, 128, 3712, 384}}
    };
    for (const auto& Case : Cases)
    {
        const FString Label = FString::Printf(TEXT("Floor %d %s %s"), Case.Floor, Case.Language,
            Case.bLocked ? TEXT("locked") : TEXT("Phase 0"));
        const auto Print = ReadPrint(Case.Floor, Case.bLocked, FStringView(Case.Language));
        if (!TestTrue(Label + TEXT(" has a print"), Print.IsSet())) continue;
        TestEqual(Label + TEXT(" printed level"), Print->Level, FString(Case.Level));
        TestEqual(Label + TEXT(" base"), Print->Base, FString(Case.bLocked
            ? TEXT("Surfaces/Textures/Prop_EvacPlan_A_Landing") : TEXT("Surfaces/Textures/Prop_EvacPlan_A_LandingPhase0")));
        TestEqual(Label + TEXT(" glow"), Print->Glow, FString(Case.bLocked
            ? TEXT("Surfaces/Textures/Prop_EvacPlan_Locked_E") : TEXT("Surfaces/Textures/Prop_EvacPlan_E")));
        const FString ItemFour = Case.bLocked ? TEXT("4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
            : TEXT("4 EXIT BY STAIR, ONE FLOOR DOWN.");
        TestTrue(Label + TEXT(" has the matching item 4"), Print->Lines.Contains(ItemFour));
        TestEqual(Label + TEXT(" token pieces"), Print->Pieces.Num(), Case.Pieces);
        if (Print->Pieces.Num() > 0)
            TestTrue(Label + TEXT(" first token rectangle"), Print->Pieces[0].Rect == Case.FirstRect);
        if (Print->Pieces.Num() == 5)
        {
            const auto& Tail = Print->Pieces.Last();
            TestEqual(Label + TEXT(" has the German title extension"), Tail.Texture,
                FString(TEXT("Surfaces/Textures/Prop_EvacPlan_A_Landing_B10plus_Title0~piece0")));
            TestTrue(Label + TEXT(" title extension rectangle"), Tail.Rect == FIntRect(2560, 128, 2688, 384));
        }

        const FName Correct = Case.bLocked ? FFrontRoomsPhoneRecords::StairKeyCondition(Case.Floor)
            : FFrontRoomsPhoneRecords::StairDoorCondition(Case.Floor);
        const FName Other = Case.bLocked ? FFrontRoomsPhoneRecords::StairDoorCondition(Case.Floor)
            : FFrontRoomsPhoneRecords::StairKeyCondition(Case.Floor);
        TestEqual(Label + TEXT(" condition uses the gameplay floor"), Correct, FName(Case.Condition));
        FFrontRoomsPhoneRecords Records;
        FFrontRoomsPhoneDocument Document;
        Document.Id = TEXT("landing:test");
        Document.Floor = Case.Floor;
        Document.Note = ItemFour;
        Document.NoteUse = Correct;
        Records.File(MoveTemp(Document));
        const FFrontRoomsPhoneDocument* Filed = Records.FindDocument(TEXTVIEW("landing:test"));
        if (!TestNotNull(Label + TEXT(" phone record"), Filed)) continue;
        Records.Happened(Other);
        TestFalse(Label + TEXT(" other event leaves the note standing"), Records.IsNoteUsed(*Filed));
        Records.Happened(Correct);
        TestTrue(Label + TEXT(" matching event strikes the note"), Records.IsNoteUsed(*Filed));
    }
    return true;
}

#endif
