#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralWorld.h"
#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace FrontRoomsPlayStart
{
    /**
     * A campaign begins without a phone: the last guard's lies on the desk of floor 1's first room, and the take brings it up on
     * its map once by itself. A test that is about the phone begins with it in the hand and down, and waits for that here.
     */
    class FPhoneInHand
    {
    public:
        /** Ask every frame until it is true. A phone that is in the hand already, as in the older first room, stays as it is. */
        bool Ready(AFrontRoomsProceduralWorld& Map)
        {
            if (bReady) return true;
            const auto* Player = Map.GetWorld()->GetFirstPlayerController();
            auto* Pawn = Player ? Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>() : nullptr;
            auto& Phone = *Map.GetPhone();
            // In the hand or on the desk, it is live once the player's own frames run.
            if (!Pawn || !Phone.IsLiveForTouch()) return false;

            const auto* Desk = Map.GetDesk();
            if (Desk && (Desk->PhoneOnDesk() || Desk->RaisedByTake()))
            {
                bTaken = true;
                if (Desk->PhoneOnDesk()) Map.TakeDeskPhone();
                else if (Phone.GetPose() == EFrontRoomsPhonePose::Up)
                {
                    // The button that a player would press puts it away. With the HOLD setting only the release does.
                    Pawn->SendPhoneTouchButton(true);
                    Pawn->SendPhoneTouchButton(false);
                }
                return false;
            }
            bReady = Phone.IsActive() && (!bTaken || Phone.GetLift() <= 0.f);
            return bReady;
        }

    private:
        bool bTaken = false;
        bool bReady = false;
    };
}

#endif
