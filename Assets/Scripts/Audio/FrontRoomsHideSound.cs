using System.Collections.Generic;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Hiding's sounds (声音设计, Red's 12-18 round, A + B, 2026-12-19; 教程设计's ask for the floor-1 lesson): 交互设计's hide
    /// events (FrontRooms3DGame.HideEntering / HideLeaving, the run's FrontRoomsMapHunter.HideCheckBegan) and 游戏视觉's closet, a
    /// steel two-door wardrobe (FrontRoomsHideCloset). Going in or out is a 6 m noise to the Relay, so the closet's latch is as
    /// loud as easing a door, and the settle (coats, hangers) sits 9 dB under it: quiet, but plainly a sound the player made.
    /// The closet's latch, unlatch and yank follow its own door (Open01 reaching or leaving 0), so they keep to whatever
    /// timing the hiding session gives the door. A desk has no door: its knock plays as the player goes in or out.
    /// The first floor's nudge (FrontRoomsHideCloset.Nudged: the door easing further open by itself, once) creaks; it is there to
    /// turn the player's head to the closet, so it is no noise to the Relay and no warning of it.
    /// The captions name what sounds; where a storage corner has no closet, the cartons keep the game's own words.
    /// The director adds this to itself.
    /// </summary>
    public sealed class FrontRoomsHideSound : MonoBehaviour
    {
        // The leaf counts as shut under this much of its swing (DefaultOpen, ajar, is 0.1).
        const float ShutBelow = .02f;
        // The body settles a moment after the latch, or after a desk's knock.
        const float SettleAfterLatch = .15f, SettleAfterDesk = .35f;
        // A nudge longer than this is Reduce Motion's (0.6 s and 1 s: FrontRoomsHideCloset.NudgeSeconds, NudgeSecondsReduced).
        const float CreakSlowSeconds = .8f;
        // A closet is found at its spot's Doorway (游戏视觉 builds it there).
        const float ClosetSearchMetres = 1.5f;

        FrontRoomsMapHunter hunter;
        FrontRoomsHideCloset door;
        float lastOpen = -1f, settleAt = -1f, knockAt = -1f;
        Vector3 knockPoint;
        // Under a desk the knee meets the steel half way through the crawl and the body settles at its end, after the walk to the way in
        // (FrontRooms3DGame.Hide: at most 0.6 s at Walk 3.2 m/s, then HideDeskEnterSeconds); audit hide-1.
        const float PlayerWalk = 3.2f;
        Vector3 settlePoint;
        string settleSound;
        bool yanked;
        readonly Dictionary<int, FrontRoomsHideCloset> closets = new Dictionary<int, FrontRoomsHideCloset>();

        void OnEnable()
        {
            FrontRooms3DGame.HideEntering += OnHideEntering;
            FrontRooms3DGame.HideLeaving += OnHideLeaving;
            FrontRooms3DGame.MapRunStarted += OnRunStarted;
            FrontRooms3DGame.MapRunEnded += OnRunEnded;
            FrontRoomsHideCloset.Nudged += OnNudged;
        }

        void OnDisable()
        {
            FrontRooms3DGame.HideEntering -= OnHideEntering;
            FrontRooms3DGame.HideLeaving -= OnHideLeaving;
            FrontRooms3DGame.MapRunStarted -= OnRunStarted;
            FrontRooms3DGame.MapRunEnded -= OnRunEnded;
            FrontRoomsHideCloset.Nudged -= OnNudged;
            Unhook();
        }

        void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
        {
            Unhook();
            hunter = relay;
#if FRONTROOMS_RELAY_V2   // HideCheckBegan exists only in the Relay v2 build (FrontRoomsMapHunter.Hide.cs)
            if (hunter != null) hunter.HideCheckBegan += OnHideCheckBegan;
#endif
        }

        void OnRunEnded() => Unhook();

        void Unhook()
        {
#if FRONTROOMS_RELAY_V2
            if (hunter != null) hunter.HideCheckBegan -= OnHideCheckBegan;
#endif
            hunter = null;
            door = null;
            lastOpen = settleAt = knockAt = -1f;
            yanked = false;
            closets.Clear();   // a new floor builds new closets
        }

        void OnHideEntering(FrontRoomsHideSpot spot)
        {
            if (spot == null || !FrontRoomsFmod.Ready) return;
            if (spot.Kind == FrontRoomsHideKind.Closet)
            {
                if (!Track(spot)) Corner(spot);   // a built closet's latch and settle follow its door
                return;
            }
            var ears = FrontRoomsSoundDirector.Instance != null ? FrontRoomsSoundDirector.Instance.Ears : null;
            var walk = 0f;
            if (ears != null)
            {
                var flat = FrontRooms3DGame.HideWayInFeet - ears.position;
                flat.y = 0f;
                walk = Mathf.Min(.6f, flat.magnitude / PlayerWalk);
            }
            knockAt = Time.time + walk + .5f * FrontRooms3DGame.HideDeskEnterSeconds;
            knockPoint = spot.Opening;
            FrontRoomsFmod.Caption("[DESK CREAKS]", spot.Opening);
            settleAt = Time.time + walk + FrontRooms3DGame.HideDeskEnterSeconds;
            settlePoint = spot.HidePoint + Vector3.up * .4f;
            settleSound = SoundIds.HideSettle;
        }

        void OnHideLeaving(FrontRoomsHideSpot spot)
        {
            if (spot == null || !FrontRoomsFmod.Ready) return;
            settleAt = knockAt = -1f;
            if (spot.Kind == FrontRoomsHideKind.Closet)
            {
                if (Track(spot)) FrontRoomsFmod.OneShot(SoundIds.HideClosetKnob, door.PeekPoint);   // the latch lets go as the leaf moves
                else Corner(spot);
                return;
            }
            FrontRoomsFmod.OneShot(SoundIds.HideDeskKnock, spot.Opening);
            FrontRoomsFmod.Caption("[DESK CREAKS]", spot.Opening);
        }

        void OnHideCheckBegan(FrontRoomsHideSpot spot)
        {
            if (spot == null || !FrontRoomsFmod.Ready) return;
            if (spot.Kind == FrontRoomsHideKind.Closet && !Track(spot))
            {
                FrontRoomsFmod.OneShot(SoundIds.RelayHideCrouch, spot.StandPoint);
                FrontRoomsFmod.Caption("[BOXES SCRAPE]", spot.StandPoint);
                return;
            }
            if (spot.Kind == FrontRoomsHideKind.Closet)
            {
                if (door.Open01 <= ShutBelow)
                {
                    // Latched (someone pulled it to from inside): the latch snapped and the leaf yanked to its stop.
                    FrontRoomsFmod.OneShot(SoundIds.RelayHideYank, door.PeekPoint);
                    yanked = true;
                }
                else FrontRoomsFmod.OneShot(SoundIds.DoorFastSwing, door.PeekPoint);   // ajar: swung wide
                FrontRoomsFmod.Caption("[CLOSET DOOR YANKED OPEN]", door.PeekPoint);
                return;
            }
            FrontRoomsFmod.OneShot(SoundIds.RelayHideCrouch, spot.StandPoint);
            FrontRoomsFmod.Caption("[IT CROUCHES]", spot.StandPoint);
        }

        /// <summary>
        /// The closet's door eases further open by itself (at its free edge): a dry creak as long as its swing. Reduce Motion's is
        /// slower and has its own takes.
        /// </summary>
        static void OnNudged(FrontRoomsHideCloset closet, Vector3 edge, float degrees, float seconds)
        {
            if (!FrontRoomsFmod.Ready) return;
            var swing = seconds > CreakSlowSeconds ? SoundIds.Swing.Slow : SoundIds.Swing.Quick;
            FrontRoomsFmod.OneShot(SoundIds.HideClosetCreak, edge, SoundIds.Param.Swing, (float)swing);
            FrontRoomsFmod.Caption("[CLOSET DOOR CREAKS]", edge);
        }

        /// <summary>A storage room's back corner with no closet built there: the body among the cartons, the game's own words.</summary>
        static void Corner(FrontRoomsHideSpot spot)
        {
            FrontRoomsFmod.OneShot(SoundIds.HideSettle, spot.Opening);
            FrontRoomsFmod.Caption("[BOXES SHIFT]", spot.Opening);
        }

        /// <summary>Follow this spot's closet door from now on; false when no built closet stands there.</summary>
        bool Track(FrontRoomsHideSpot spot)
        {
            if (!closets.TryGetValue(spot.Id, out var found) || found == null)
            {
                found = null;
                var best = ClosetSearchMetres * ClosetSearchMetres;
                foreach (var c in FindObjectsByType<FrontRoomsHideCloset>(FindObjectsSortMode.None))
                {
                    var d = (c.transform.position - spot.Doorway.position).sqrMagnitude;
                    if (d <= best) { best = d; found = c; }
                }
                closets[spot.Id] = found;
            }
            if (found == null) return false;
            if (door != found)
            {
                door = found;
                lastOpen = door.Open01;
                yanked = false;
            }
            return true;
        }

        void LateUpdate()
        {
            if (knockAt >= 0f && Time.time >= knockAt)
            {
                knockAt = -1f;
                var d = FrontRoomsSoundDirector.Instance;
                if (FrontRoomsFmod.Ready && (d == null || !d.Caught)) FrontRoomsFmod.OneShot(SoundIds.HideDeskKnock, knockPoint);   // none after the cut
            }
            if (settleAt >= 0f && Time.time >= settleAt)
            {
                settleAt = -1f;
                if (FrontRoomsFmod.Ready) FrontRoomsFmod.OneShot(settleSound, settlePoint);
            }
            if (door == null) return;
            var open = door.Open01;
            if (lastOpen > ShutBelow && open <= ShutBelow && FrontRoomsFmod.Ready)
            {
                // Pulled to from inside: the latch into the strike, the louvres buzzing once, then the body settling among the coats.
                FrontRoomsFmod.OneShot(SoundIds.HideClosetShut, door.PeekPoint);
                FrontRoomsFmod.Caption("[CLOSET DOOR CLICKS SHUT]", door.PeekPoint);
                settleAt = Time.time + SettleAfterLatch;
                settlePoint = door.PeekPoint - door.transform.forward * .35f;
                settleSound = SoundIds.HideClosetSettle;
            }
            else if (lastOpen <= ShutBelow && lastOpen >= 0f && open > ShutBelow && FrontRoomsFmod.Ready)
            {
                if (!yanked)
                {
                    FrontRoomsFmod.OneShot(SoundIds.HideClosetUnlatch, door.PeekPoint);
                    FrontRoomsFmod.Caption("[CLOSET DOOR CLICKS OPEN]", door.PeekPoint);
                }
                yanked = false;
            }
            lastOpen = open;
        }
    }
}
