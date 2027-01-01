#pragma once

#include "FrontRoomsPhoneRecords.h"
#include "FrontRoomsPhoneText.h"

namespace FrontRoomsPhonePlanText
{
    inline const TCHAR* ItemFour(bool bExitLocked)
    {
        return bExitLocked ? TEXT("4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.") : TEXT("4 EXIT BY STAIR, ONE FLOOR DOWN.");
    }


    struct FStationPrintLine
    {
        const TCHAR* English;
        bool bHeading = false;
        bool bGlow = false;
        bool bRepeatsHeading = false;
    };

    inline const TCHAR* StationPrintArt(bool bExitLocked)
    {
        return bExitLocked
            ? TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Room.Prop_EvacPlan_A_Room")
            : TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_RoomPhase0.Prop_EvacPlan_A_RoomPhase0");
    }

    // FrontRoomsInspectCatalog keeps the four section labels and the glow
    // overlay in the original. The phone files its transcript without labels.
    inline TArray<FStationPrintLine> StationPrint(bool bExitLocked)
    {
        return {
            {TEXT("EVACUATION PLAN \u00b7 LEVEL 0")},
            {TEXT("PLAN"), true},
            {TEXT("YOU ARE HERE")},
            {TEXT("SECURITY DESK")},
            {TEXT("NO REENTRY (the door into this floor)")},
            {bExitLocked ? TEXT("EXIT (over the stair door, padlocked)") : TEXT("EXIT (over the stair door)"), false, true},
            {TEXT("STAIR A")},
            {TEXT("LEGEND"), true},
            {bExitLocked
                ? TEXT("LEGEND: YOU ARE HERE \u00b7 STAIR (EXIT), ONE FLOOR DOWN \u00b7 SECURITY DESK (KEY) \u00b7 WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM")
                : TEXT("LEGEND: YOU ARE HERE \u00b7 STAIR (EXIT), ONE FLOOR DOWN \u00b7 WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM")},
            {TEXT("BEYOND BREAK: NOT TO SCALE")},
            {TEXT("THIS FLOOR MAY DIFFER FROM PLAN")},
            {TEXT("IN CASE OF ALARM"), true},
            {TEXT("IN CASE OF ALARM"), false, false, true},
            {TEXT("ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.")},
            {TEXT("1 WALK SLOWLY AND QUIETLY. DO NOT RUN.")},
            {TEXT("2 CLOSE DOORS BEHIND YOU.")},
            {TEXT("3 IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA.")},
            {ItemFour(bExitLocked)},
            {TEXT("TITLE BLOCK"), true},
            {TEXT("LEVEL 0 \u00b7 SHEET A-2 OF 4 \u00b7 PRINTED 11/89")}
        };
    }
    inline FString TitleLineFor(const FString& PrintedLevel)
    {
        return TEXT("EVACUATION PLAN \u00b7 ") + PrintedLevel;
    }

    inline FString NoteFor(FStringView PrintedLevel, bool bExitLocked, FStringView Language)
    {
        constexpr FStringView Basement = TEXTVIEW("LEVEL B");
        const FString Level = PrintedLevel.StartsWith(Basement, ESearchCase::CaseSensitive) && PrintedLevel.Len() > Basement.Len()
            ? FrontRoomsPhoneText::Format(TEXT("LEVEL B{0}"), PrintedLevel.Mid(Basement.Len()), Language)
            : FrontRoomsPhoneText::Translate(PrintedLevel, Language);
        const FString Instruction = FrontRoomsPhoneText::Translate(ItemFour(bExitLocked), Language);
        int32 Start = 0;
        while (Start < Instruction.Len() && FChar::IsDigit(Instruction[Start])) ++Start;
        if (Start > 0)
            while (Start < Instruction.Len() && FChar::IsWhitespace(Instruction[Start])) ++Start;
        return Level + TEXT(" \u00b7 ") + Instruction.Mid(Start);
    }

    inline void SetRoom(FFrontRoomsPhoneDocument& Document, const FFrontRoomsPhoneFloorRecord* Floor)
    {
        if (!Floor || !Floor->CurrentRoom.IsSet()) return;
        Document.SourceRoom = Floor->CurrentRoom;
        if (const FString* Name = Floor->RoomNames.Find(*Document.SourceRoom)) Document.RoomName = *Name;
    }
}
