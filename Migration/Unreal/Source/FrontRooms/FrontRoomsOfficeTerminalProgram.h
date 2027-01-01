#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsPhoneRecords.h"
#include "../../../UnrealCore/FrontRoomsTerminalState.hpp"

class FJsonObject;
struct FFrontRoomsOfficeTerminalLocaleFace;

/** Whose keys the screen names: the period's keyboard, a Mac's, one beside a phone or a tablet, a pad's, or those it draws for a finger. */
enum class EFrontRoomsTerminalKeys : uint8 { Pc, Mac, Handheld, Pad, PlayStation, Touch };

class FFrontRoomsOfficeTerminalProgram final
{
public:
    static constexpr int32 Columns = 80, Rows = 25;
    static constexpr int32 Width = Columns * 9, Height = Rows * 16;

    static TSharedPtr<FFrontRoomsOfficeTerminalProgram> Load(int32 ContentKey, FString& Error);
    const FString& GetSource() const { return Source; }
    const FString& GetScreenLanguage() const { return ScreenLanguage; }
    bool NeedsDisplayLanguage(FStringView Language) const;
    bool SetDisplayLanguage(FStringView Language);
    /** UseKey is the player's own key for using things: a Mac and a phone's or a tablet's keyboard leave with it. */
    void SetKeys(EFrontRoomsTerminalKeys InKeys, FString InUseKey = TEXT("E")) { Keys = InKeys; UseKey = MoveTemp(InUseKey); }
    EFrontRoomsTerminalKeys GetKeys() const { return Keys; }
    /** On a touch screen the bottom row has keys to press, and the help names the gestures. */
    bool HasSoftKeys() const { return Keys == EFrontRoomsTerminalKeys::Touch; }
    /** What a finger on this cell of the screen means. */
    frontrooms::migration::terminal::Spot At(const frontrooms::migration::terminal::State& State, int32 Column, int32 Row) const;
    /** What a page's own token says now, an English key of the language tables: {LOBBY_DOOR} of the reception's terminal. */
    void SetWord(const TCHAR* Token, const TCHAR* Key) { GameWords.Add(Token, Key); }
    frontrooms::migration::terminal::Shape GetShape(FDateTime Now) const;
    void Raster(const frontrooms::migration::terminal::State& State, FDateTime Now, TArray<FColor>& Output) const;
    FFrontRoomsPhoneDocument BuildPhoneMemo(int32 Index, int32 Floor, FDateTime Now, FStringView Language = {}) const;

private:
    FString Source;
    TSharedPtr<FJsonObject> Content;
    TArray<uint8> Face;
    TSharedPtr<const FFrontRoomsOfficeTerminalLocaleFace> LocaleFace;
    TSharedPtr<FJsonObject> LocaleContent;
    TMap<FString, FString> GameWords;
    FString RequestedLanguage = TEXT("en");
    FString ScreenLanguage = TEXT("en");
    FString UseKey = TEXT("E");
    EFrontRoomsTerminalKeys Keys = EFrontRoomsTerminalKeys::Pc;
};
