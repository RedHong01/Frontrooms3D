#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsPhoneRecords.h"
#include "../../../UnrealCore/FrontRoomsTerminalState.hpp"

class FJsonObject;

class FFrontRoomsOfficeTerminalProgram final
{
public:
    static constexpr int32 Columns = 80, Rows = 25;
    static constexpr int32 Width = Columns * 9, Height = Rows * 16;

    static TSharedPtr<FFrontRoomsOfficeTerminalProgram> Load(int32 ContentKey, FString& Error);
    const FString& GetSource() const { return Source; }
    frontrooms::migration::terminal::Shape GetShape(FDateTime Now) const;
    void Raster(const frontrooms::migration::terminal::State& State, FDateTime Now, TArray<FColor>& Output) const;
    FFrontRoomsPhoneDocument BuildPhoneMemo(int32 Index, int32 Floor, FDateTime Now) const;

private:
    FString Source;
    TSharedPtr<FJsonObject> Content;
    TArray<uint8> Face;
};
