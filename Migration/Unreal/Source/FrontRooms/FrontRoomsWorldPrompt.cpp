#include "FrontRoomsWorldPrompt.h"

#include "FrontRoomsPhoneText.h"

namespace FrontRoomsWorldPrompt
{
    FString Display(FStringView Stored, FStringView UseKey, FStringView BackKey, bool bPad, FStringView Language, FStringView PhoneKey)
    {
        constexpr FStringView Dot = TEXTVIEW("  ·  ");
        const int32 At = Stored.Find(Dot);
        if (At == INDEX_NONE) return FrontRoomsPhoneText::Translate(Stored, Language);

        // A pad reads "HOLD {0}" as one phrase; a keyboard keeps the verb first and its key behind it.
        const auto Hold = [&](FStringView Verb, FStringView Phrase)
        {
            if (UseKey.IsEmpty()) return FrontRoomsPhoneText::Translate(Verb, Language);
            return bPad ? FrontRoomsPhoneText::Format(Phrase, UseKey, Language)
                : FrontRoomsPhoneText::Translate(Verb, Language) + TEXT(" ") + FString(UseKey);
        };
        const FStringView Head = Stored.Left(At);
        FString Control;
        if (bPad && Stored == TEXTVIEW("E  ·  BACK")) Control = BackKey;
        else if (Head == TEXTVIEW("E")) Control = UseKey;
        else if (Head == TEXTVIEW("PHONE")) Control = PhoneKey;
        else if (Head == TEXTVIEW("HOLD E")) Control = Hold(TEXTVIEW("HOLD"), TEXTVIEW("HOLD {0}"));
        else if (Head == TEXTVIEW("TAP E")) Control = Hold(TEXTVIEW("TAP"), TEXTVIEW("TAP {0}"));
        else Control = FrontRoomsPhoneText::Translate(Head, Language);

        const FString Words = FrontRoomsPhoneText::Translate(Stored.RightChop(At + Dot.Len()), Language);
        return Control.IsEmpty() ? Words : Control + FString(Dot) + Words;
    }
}
