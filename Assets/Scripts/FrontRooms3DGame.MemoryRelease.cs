using System.Globalization;
using System.Threading;
using UnityEngine;

// H17, memory hygiene on handhelds, the map line's half (Documentation/research/tech_art/50_handheld.md row H17; Red 2026-12-10
// 16:00:40, all as recommended; the game visual line's asks, structures_assets/handheld/memory_release_asks.md "To the map line",
// items 1 and 2; item 3, the sealed chunk meshes, is FrontRoomsMapWorld's BuildSteps and BuildExitFrame).
// - The floor change (ChangeFloor, both paths: C22's blackout and the walkable stair) asks for a release once the old floor is
//   gone. It runs the next frame, still under the change's cover (C22: shut in the stairwell, its lamp coming back from 0 and its
//   north door held; the walkable stair: inside the shell, the far door held), when the old floor's objects, destroyed at the
//   end of the change's frame, are gone too.
// - Application.lowMemory (iOS sends it before jetsam) only counts; Update serves it at the next quiet moment (a card or a
//   curtain over a still world, a floor start's held door) or after LowMemoryWaitSeconds anyway. From the seal to the change
//   (C22's sealing and blackout, the walk down the stair) and in the change's own frame it waits for the change's release, which
//   takes it along: one release, once the old floor is gone, not a second one up to 0.3 s before it.
// A release: FrontRoomsSurfaces.ReleaseForUnload (the Surfaces cache forgets its Resources materials, so the ones no renderer
// draws any more can go with their textures) right before Resources.UnloadUnusedAssets (asynchronous: its main-thread part comes
// in a later frame, still under the cover), and one log line.
// Gate: FrontRoomsMemoryRelease.On (iOS and Android players; in the Editor only under a harness's FrontRoomsHandheld.Force), so
// desktop and WebGL players and the Editor (its interactive touch preview included) never hook, ask or release: inert there.
public sealed partial class FrontRooms3DGame
{
    /// <summary>The longest a low-memory warning waits for a quiet moment before its release runs anyway (seconds).</summary>
    const float LowMemoryWaitSeconds = 5f;

    bool lowMemoryHooked;
    // Warnings since the last release. The handler only counts them (Interlocked: some platforms may raise it off the main thread).
    int lowMemoryWarnings;
    // When Update first saw the pending warnings (realtime seconds; -1: none pending).
    float lowMemorySeenAt = -1f;
    // The floor change's release: the frame it runs in (-1: none asked) and the floor it was asked for.
    int memoryReleaseFrame = -1, memoryReleaseFloor;

    /// <summary>Awake (Play Mode): the low-memory handler, once, while FrontRoomsMemoryRelease.On.</summary>
    void MemoryReleaseOn()
    {
        if (lowMemoryHooked || !FrontRoomsMemoryRelease.On) return;
        Application.lowMemory -= OnLowMemory;
        Application.lowMemory += OnLowMemory;
        lowMemoryHooked = true;
    }

    /// <summary>OnDestroy: the handler goes with the game.</summary>
    void MemoryReleaseOff()
    {
        if (!lowMemoryHooked) return;
        Application.lowMemory -= OnLowMemory;
        lowMemoryHooked = false;
    }

    void OnLowMemory() => Interlocked.Increment(ref lowMemoryWarnings);

    /// <summary>ChangeFloor, after the old floor is gone (both paths): the release runs the next frame, under the change's cover.</summary>
    void MemoryReleaseAfterFloorChange()
    {
        if (!FrontRoomsMemoryRelease.On) return;
        memoryReleaseFrame = Time.frameCount + 1;
        memoryReleaseFloor = floor;
    }

    /// <summary>Update, every frame of Play Mode: the floor change's release at its frame (warnings pending go with it), else the
    /// pending warnings' release at a quiet moment, or once they have waited LowMemoryWaitSeconds.</summary>
    void UpdateMemoryRelease()
    {
        if (memoryReleaseFrame >= 0 && Time.frameCount >= memoryReleaseFrame)
        {
            memoryReleaseFrame = -1;
            var pending = TakeLowMemoryWarnings();
            ReleaseMemory("floor " + memoryReleaseFloor + " change" + (pending > 0 ? ", " + LowMemoryWarnings(pending) + " pending" : ""));
            return;
        }
        // The change's frame (its release asked for the next one): warnings wait one frame and go with it, not now and again then.
        if (memoryReleaseFrame >= 0) return;
        if (lowMemoryWarnings == 0) return;
        var now = Time.realtimeSinceStartup;
        if (lowMemorySeenAt < 0f) lowMemorySeenAt = now;
        var waited = now - lowMemorySeenAt;
        var quiet = MemoryQuietNow();
        if (!quiet && waited < LowMemoryWaitSeconds) return;
        var warnings = TakeLowMemoryWarnings();
        ReleaseMemory(LowMemoryWarnings(warnings) + (quiet ? ", served at a quiet moment " : ", no quiet moment: served ")
            + waited.ToString("0.0", CultureInfo.InvariantCulture) + " s after the first");
    }

    // A quiet moment: a card or a curtain over a still world (the startup curtain or the held logo, the pause, the caught card, the
    // settings sheet), or a floor start while its door is held (the player shut in the stairwell or the stair shell, the new floor
    // streaming in behind it). A floor change under way (floorSwap not None: C22's sealing and blackout, the walk down the stair)
    // is none: its own release comes within a second or so of the seal and takes the warnings along, LowMemoryWaitSeconds at the
    // most. A card up during the change still is one (the pause holds the change too, so its release is not near).
    bool MemoryQuietNow() =>
        startupCurtainAlpha > 0f || logoHeldOn || phase == Phase.Paused || phase == Phase.Caught || displaySettingsOpen
        || (floor > 1 && floorSwap == FloorSwap.None && !floorDoorOpened);

    int TakeLowMemoryWarnings()
    {
        lowMemorySeenAt = -1f;
        return Interlocked.Exchange(ref lowMemoryWarnings, 0);
    }

    static string LowMemoryWarnings(int n) => n + " low-memory warning" + (n == 1 ? "" : "s");

    // One release: the Surfaces cache lets go right before the unload (a Get in between would take its entry back), one log line.
    void ReleaseMemory(string why)
    {
        if (!FrontRoomsMemoryRelease.On) return;
        var dropped = FrontRoomsSurfaces.ReleaseForUnload();
        Resources.UnloadUnusedAssets();
        Log("MEMORY: " + why + ": the surfaces cache let go of " + dropped + " material" + (dropped == 1 ? "" : "s")
            + ", Resources.UnloadUnusedAssets started (floor " + floor + ", " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s of play)");
    }
}
