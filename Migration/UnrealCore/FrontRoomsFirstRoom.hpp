#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

// Floor 1's first room: the last guard's phone and the terminal on the desk behind the counter. Holding the phone up to the terminal
// signs the visitor in, and the terminal opens the room's one door for a visitor who has the stair key. Places are metres of the
// station module (x east, y up, z north), as its markers are.
namespace frontrooms::migration::first_room {

struct Place final {
    float x = 0.f, y = 0.f, z = 0.f;
};

// The terminal on the desk's far edge with its glass to the north, and the phone beside the keyboard: its foot, its top to the south.
inline constexpr Place TerminalAt{10.44f, .74f, 8.08f}, PhoneAt{10.7435f, .74f, 8.517f};
// The handset lies on its back: so far is its origin over the desk, and so far up its length is the point that is aimed at.
inline constexpr float PhoneBack = .023f, PhoneMiddle = .1f, PhoneOffRay = .12f;
// The guard's side of the counter, x and z.
inline constexpr float GuardWest = 8.9f, GuardSouth = 7.8f, GuardEast = 12.f, GuardNorth = 9.9f;

// A phone held up within this of the glass (level), on the guard's side, for this long signs in.
inline constexpr float ReaderMetres = 1.5f, ReaderSeconds = .5f;
// The lobby door waits at most this long for the floor check.
inline constexpr float HoldSeconds = 50.f;

inline constexpr bool OnGuardSide(float x, float z) {
    return x >= GuardWest && x <= GuardEast && z >= GuardSouth && z <= GuardNorth;
}

inline bool ReachesReader(Place eye, Place glass) {
    const float dx = eye.x - glass.x, dz = eye.z - glass.z;
    return OnGuardSide(eye.x, eye.z) && dx * dx + dz * dz <= ReaderMetres * ReaderMetres;
}

// The terminal's pages: while the phone lies on the desk or still has to be held up, and once the visitor may use them.
inline constexpr int PagesBefore = 20, PagesAfter = 21;
// Of the second set: opening the pass signs in, opening the next unlocks the lobby door, the last calls the desk down the hall.
inline constexpr int PassMemo = 0, UnlockMemo = 1, CallMemo = 5;

enum class LobbyDoor { Locked, Waiting, Open };

inline constexpr const char* Words(LobbyDoor state) {
    return state == LobbyDoor::Open ? "Unlocked." : state == LobbyDoor::Waiting ? "Floor check in progress. The door unlocks after the check."
        : "Locked. Take the stair key first.";
}

class Desk final {
public:
    // What happened since it was last asked, for the host to show, file and hear.
    struct News final {
        bool signedIn = false, byRaise = false;    // Signed in; by the phone held up rather than by opening the pass.
        bool refused = false;                      // The lobby door was asked for without the stair key.
        bool held = false;                         // It has to wait for the floor check.
        bool opened = false;
        std::optional<bool> waited;                // The wait is over: because of the cap, or because the check ended.
    };

    explicit Desk(bool phoneOnDesk = true, bool raiseSignsIn = true) : raiseSignsIn_(raiseSignsIn), phoneOnDesk_(phoneOnDesk) {}

    bool PhoneOnDesk() const { return phoneOnDesk_; }
    bool SignedIn() const { return signedIn_; }
    bool SignedInByRaise() const { return byRaise_; }
    bool Open() const { return open_; }
    bool Waiting() const { return waiting_; }
    bool NeedsRaise() const { return !signedIn_ && !phoneOnDesk_; }
    // The raise in force belongs to the take: it ends with the phone down again and never signs in.
    bool RaisedByTake() const { return takeRaise_; }
    float Progress() const { return std::clamp(readerSeconds_ / ReaderSeconds, 0.f, 1.f); }
    int Pages() const { return phoneOnDesk_ || (Gated() && NeedsRaise()) ? PagesBefore : PagesAfter; }
    // Use on the terminal asks for the phone instead of opening it.
    bool AsksForRaise() const { return Gated() && NeedsRaise(); }
    LobbyDoor Door() const { return open_ ? LobbyDoor::Open : waiting_ ? LobbyDoor::Waiting : LobbyDoor::Locked; }

    bool TakePhone() {
        if (!phoneOnDesk_) return false;
        phoneOnDesk_ = false;
        takeRaise_ = true;
        takeSeen_ = false;
        return true;
    }

    // Once a frame of play, before the floor check: whether the phone is up, whether a raise of the take is still to come, and
    // whether the eye reaches the reader.
    void Hold(bool raised, bool takeComing, bool reaches, float seconds) {
        if (takeRaise_) {
            if (raised) takeSeen_ = true;
            else if (takeSeen_ || !takeComing) takeRaise_ = false;
        }
        if (!Gated()) return;
        if (!NeedsRaise() || !raised || takeRaise_ || !reaches) {
            readerSeconds_ = 0.f;
            return;
        }
        readerSeconds_ += std::max(0.f, seconds);
        if (readerSeconds_ < ReaderSeconds) return;
        readerSeconds_ = 0.f;
        SignIn();
        news_.byRaise = byRaise_ = true;
    }

    // Once a frame of play: whether the scene behind the glass runs.
    void FloorCheck(bool running, float seconds) {
        check_ = running;
        if (!waiting_) return;
        waitSeconds_ += std::max(0.f, seconds);
        const bool cap = waitSeconds_ >= HoldSeconds;
        if (running && !cap) return;
        waiting_ = false;
        waitSeconds_ = 0.f;
        Unlock();
        news_.waited = running;
    }

    // A page of the second set was opened.
    void OpenMemo(int memo, bool hasStairKey) {
        if (phoneOnDesk_) return;
        if (memo == PassMemo) SignIn();
        else if (memo == UnlockMemo) Ask(hasStairKey);
    }

    // Where no terminal stands the key opens the door, so nobody is shut in.
    void OpenWithoutTerminal() {
        if (open_) return;
        if (!phoneOnDesk_) SignIn();
        waiting_ = false;
        Unlock();
    }

    News TakeNews() { return std::exchange(news_, News{}); }

private:
    bool raiseSignsIn_, phoneOnDesk_;
    bool signedIn_ = false, byRaise_ = false, open_ = false, waiting_ = false, check_ = false;
    bool takeRaise_ = false, takeSeen_ = false;
    float readerSeconds_ = 0.f, waitSeconds_ = 0.f;
    News news_;

    bool Gated() const { return raiseSignsIn_ && !phoneOnDesk_; }

    void SignIn() {
        if (signedIn_) return;
        signedIn_ = news_.signedIn = true;
    }

    void Ask(bool hasStairKey) {
        if (open_) return;
        SignIn();
        if (!hasStairKey) {
            news_.refused = true;
            return;
        }
        if (check_) {
            if (waiting_) return;
            waiting_ = news_.held = true;
            waitSeconds_ = 0.f;
            return;
        }
        waiting_ = false;
        Unlock();
    }

    void Unlock() { open_ = news_.opened = true; }
};

} // namespace frontrooms::migration::first_room
