#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsDoorDebris.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontRoomsDoorBreakKits.generated.h"

struct FStreamableHandle;

// Everything a breaking door or window shows is loaded in the background while it still stands: the first blow must not wait
// for the disk. What was loaded once stays loaded; all the kits together are about 11 MB.
UCLASS()
class UFrontRoomsDoorBreakKits : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    struct FDoor
    {
        TArray<FString, TInlineAllocator<2>> Bodies;   // the broken leaf's kit; a tall reception leaf has one for either side
        FString Face;                                  // the finish of the leaf
        EFrontRoomsDoorDebrisFamily Family = EFrontRoomsDoorDebrisFamily::Veneer;
        int32 Motif = 0, Throw = 0;
        bool bWoodFrame = true, bWard = false;
    };

    static void Prepare(const UWorld* World, const FDoor& Door);
    static void PrepareDust(const UWorld* World);
    bool IsLoading() const;

protected:
    void Deinitialize() override;

private:
    void Load(TArray<FSoftObjectPath> Paths);
    void LoadFades(TArray<FSoftObjectPath> Loaded);

    TSet<FString> Kinds;
    TSet<FSoftObjectPath> Asked;
    TArray<TSharedPtr<FStreamableHandle>> Held;
};
