#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsGameRules.generated.h"

/**
 * What Unity changed in the rules between revisions 37b356f8 and c6fbf18f, one switch for each.
 * A plain world plays the older floors; the title's slot and the game modes play Current().
 * Set the switches before the world plans its opening or builds its first chunk.
 */
USTRUCT(BlueprintType)
struct FRONTROOMS_API FFrontRoomsGameRules
{
    GENERATED_BODY()

    /** Rooms stop at doorways instead of running on into the next one. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bDoorRooms = false;

    /** A floor is taken only when its EXIT can be reached on foot, through no window. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bExitOnFoot = false;

    /** Floor 1 has the lit hall behind a sealed pane of the reception. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bStartGallery = false;

    // With these four off the older reception stands and works as it did. Its words and prints do not go back: the card on its
    // counter, the wall plan, the papers, the key panel's line and the filed plan say what the original says now.
    /** Floor 1's reception has one way out. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bOneDoor = false;

    /** No door key, and nothing in the reception that only looks like a clue: the last guard's phone lies on the desk, and the terminal
     *  beside it opens the door for a visitor with the stair key. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bDeskTerminal = false;

    /** The phone held up to the reception's terminal signs in, not its first page. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bRaiseSignsIn = false;

    /** Once the stair key is taken the Relay walks the hall behind the reception's glass; the door waits until it has gone. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bHallScene = false;

    /** Run! corridors stand from floor 2 on, near the way to the EXIT, whatever the tier. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bRunRooms = false;

    /** The Relay comes after 60 s, rests 70 to 45 s, passes nearer and sees 15 m; its warning before a lock-on is shorter. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bEncounterPace = false;

    /** A visit that nobody noticed costs no rest and brings the next sweep nearer. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bGuaranteedEncounter = false;

    /** Until the run's second warning the Relay passes close by, but locks on only within 9 m. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bGentleFirstMeeting = false;

    /** Lamps hold steady while the Relay is away and dead ones burn dim, so a flicker always means it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bSteadyLamps = false;

    /** Wall arrows near the Relay turn to point at it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bArrowsToRelay = false;

    /** Round the Relay the place turns black and white, square by square, and the screen of a player inside it grows old. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bWarnLook = false;

    /** The walls keep the mark of where the Relay has stayed. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bRelayTraces = false;

    /** The deepest floor and the rules learned stay from one run to the next. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FrontRooms|Rules")
    bool bKeepRecords = false;

    /** Every rule of c6fbf18f, less those named in -FrontRoomsRulesOff=DoorRooms+RunRooms, or all of them with =all. */
    static FFrontRoomsGameRules Current();
};
