#pragma once

namespace frontrooms::migration::relay
{
    // FrontRoomsSoundDirector's one pending wall contact after DoorBroken.
    // The clock is gameplay time, so menus and inspection hold the deadline.
    class DoorBreakContact
    {
    public:
        static constexpr float ThrowSeconds = .12f;

        void Begin(double Now) { DueAt = Now + ThrowSeconds; }

        bool Take(double Now)
        {
            if (DueAt < 0. || Now < DueAt) return false;
            Cancel();
            return true;
        }

        void Cancel() { DueAt = -1.; }

    private:
        double DueAt = -1.;
    };
}
