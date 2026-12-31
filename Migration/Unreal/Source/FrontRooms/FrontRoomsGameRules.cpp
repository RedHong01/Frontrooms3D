#include "FrontRoomsGameRules.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"

FFrontRoomsGameRules FFrontRoomsGameRules::Current()
{
    FString Off;
    FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsRulesOff="), Off);
    TArray<FString> Names;
    Off.ParseIntoArray(Names, TEXT("+"));

    FFrontRoomsGameRules Rules;
    for (TFieldIterator<FBoolProperty> It(StaticStruct()); It; ++It)
        It->SetPropertyValue_InContainer(&Rules, !Names.ContainsByPredicate([&](const FString& Name)
        {
            return Name == TEXT("all") || It->GetName() == TEXT("b") + Name;
        }));
    return Rules;
}
