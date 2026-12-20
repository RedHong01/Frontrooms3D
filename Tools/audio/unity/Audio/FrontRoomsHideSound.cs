using System.Collections.Generic;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Hiding's sounds (声音设计, Red's 12-18 round, A + B, 2026-12-19; 教程设计's ask for the floor-1 lesson): 交互设计's hide
    /// events (FrontRooms3DGame.HideEntering / HideLeaving, the run's FrontRoomsMapHunter.HideCheckBegan) and 游戏视觉's steel
    /// supply closet (FrontRoomsHideCloset). Going in or out is a 6 m noise to the Relay, so the closet's latch is as loud as
    /// easing a door, and the settle sits 9 dB under it: quiet, but plainly a sound the player made.
    /// The closet's latch, unlatch and yank follow its own door (Open01 reaching or leaving 0), so they keep to whatever
    /// timing the hiding session gives the door. A desk has no door: its knock plays as the player goes in or out.
    /// The captions replace the game's stand-ins ([BOXES SHIFT], [BOXES SCRAPE]); the desk's keep their words.
    /// The director adds this to itself.
    /// </summary>
    public sealed class FrontRoomsHideSound : MonoBehaviour
    {
        // The leaf counts as shut under this much of its swing (DefaultOpen, ajar, is 0.1).
        const float ShutBelow = .02f;
        // The body settles a moment after the latch, or after a desk's knock.
        const float SettleAfterLatch = .15f, SettleAfterDesk = .35f;
        // A closet is found at its spot's Doorway (游戏视觉 builds it there).
        const float ClosetSearchMetres = 1.5f;

        FrontRoomsMapHunter hunter;
        FrontRoomsHideCloset door;
        float lastOpen = -1f, settleAt = -1f;
        Vector3 settlePoint;
        bool yanked;
        readonly Dictionary<int, FrontRoomsHideCloset> closets = new Dictionary<int, FrontRoomsHideCloset>();

        void OnEnable()
        {
            FrontRooms3DGame.HideEntering += OnHideEntering;
            FrontRooms3DGame.HideLeaving += OnHideLeaving;
            FrontRooms3DGame.MapRunStarted += OnRunStarted;
            FrontRooms3DGame.MapRunEnded += OnRunEnded;
        }

        void OnDisable()
        {
            FrontRooms3DGame.HideEntering -= OnHideEntering;
            FrontRooms3DGame.HideLeaving -= OnHideLeaving;
            FrontRooms3DGame.MapRunStarted -= OnRunStarted;
            FrontRooms3DGame.MapRunEnded -= OnRunEnded;
            Unhook();
        }

        void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
        {
            Unhook();
            hunter = relay;
            if (hunter != null) hunter.HideCheckBegan += OnHideCheckBegan;
        }

        void OnRunEnded() => Unhook();

        void Unhook()
        {
            if (hunter != null) hunter.HideCheckBegan -= OnHideCheckBegan;
            hunter = null;
            door = null;
            lastOpen = settleAt = -1f;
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
            FrontRoomsFmod.OneShot(SoundIds.HideDeskKnock, spot.Opening);
            FrontRoomsFmod.Caption("[DESK CREAKS]", spot.Opening);
            settleAt = Time.time + SettleAfterDesk;
            settlePoint = spot.HidePoint + Vector3.up * .4f;
        }

        void OnHideLeaving(FrontRoomsHideSpot spot)
        {
            if (spot == null || !FrontRoomsFmod.Ready) return;
            settleAt = -1f;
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
            if (settleAt >= 0f && Time.time >= settleAt)
            {
                settleAt = -1f;
                if (FrontRoomsFmod.Ready) FrontRoomsFmod.OneShot(SoundIds.HideSettle, settlePoint);
            }
            if (door == null) return;
            var open = door.Open01;
            if (lastOpen > ShutBelow && open <= ShutBelow && FrontRoomsFmod.Ready)
            {
                // Pulled to from inside: the latch into the strike, the louvre buzzing once, then the body settling.
                FrontRoomsFmod.OneShot(SoundIds.HideClosetShut, door.PeekPoint);
                FrontRoomsFmod.Caption("[CLOSET DOOR CLICKS SHUT]", door.PeekPoint);
                settleAt = Time.time + SettleAfterLatch;
                settlePoint = door.PeekPoint - door.transform.forward * .35f;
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
