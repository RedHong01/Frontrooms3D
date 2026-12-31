#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunRecords.hpp"

/** What a player keeps from run to run: how the user settings hold it and how the screens say it. */
namespace FrontRoomsRunRecords
{
    namespace Core = frontrooms::migration::run_records;

    /** Empty in an unattended run, which leaves nothing for the next either. */
    Core::Saved Load();
    void Save(const Core::Saved& Records);

    /** "RECORD B4" for the deepest floor of any run; empty until one got below LEVEL 0. */
    FString DeepestLine(FStringView Language);
    /** "B3 · RECORD B4", "B5 · NEW RECORD" or "RULE · IT COMES TO SOUND." */
    FString LandingLine(const Core::Line& Line, FStringView Language);
    /** "RULE: IT COMES TO SOUND." */
    FString CaughtLine(Core::Rule Rule, FStringView Language);

    /** The phone's page of them: how many rules of all and the deepest floor, then the rules in the order learned, "? ? ?" for the others. */
    FString PageTitle(FStringView Language);
    FString PagePlace(const Core::RunRecords& Records, FStringView Language);
    FString PageBody(const Core::RunRecords& Records, FStringView Language);
}
