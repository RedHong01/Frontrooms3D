#pragma once

namespace frontrooms::migration::relay_door_contact
{
    enum class Event { None, Braced, ThrowStopped };

    // Unity's BodySwingBlocked counts the player-limited part of the Relay's motion.
    struct State
    {
        static constexpr float BraceSeconds = .6f;

        Event Advance(float seconds, bool blockedByPlayer, bool relaySwing, bool actualThrow)
        {
            if (!blockedByPlayer)
            {
                ClearBrace();
                return Event::None;
            }
            if (actualThrow && !throwReported)
            {
                throwReported = true;
                return Event::ThrowStopped;
            }
            if (!relaySwing) return Event::None;
            heldSeconds += seconds;
            if (heldSeconds < BraceSeconds || braceReported) return Event::None;
            braceReported = true;
            return Event::Braced;
        }

        void ClearBrace()
        {
            heldSeconds = 0.f;
            braceReported = false;
        }

        bool IsBraced() const { return braceReported; }

        bool WasThrowStopped() const { return throwReported; }

    private:
        float heldSeconds = 0.f;
        bool braceReported = false;
        bool throwReported = false;
    };
}
