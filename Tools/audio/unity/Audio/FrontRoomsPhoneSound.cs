using System.Collections.Generic;
using FMOD.Studio;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// The in-game phone's sounds (声音设计 2026-12-03, Documentation/research/phone_sound/10_research.md), from 交互设计's
    /// FrontRoomsPhone events (CONTRACT.md: game code only posts audio events, A70). Three are the Relay's to hear, and 关卡设计
    /// posts those noises: the cradle's click at the outlet, the charger's hum while docked, the low-battery tone at the hand.
    /// The rest are the player's alone: the raise, the lower, a key on each screen change, READ pressed and let go, the unplug.
    /// Nothing here reads or varies with the Relay (rule 11). The director adds this to itself.
    ///
    /// The phone fires the same events when a run ends or the player is caught (it comes down and out of the cradle then).
    /// Those are not the player's doing, so the sounds wait for the frame's end and play only if the run is still on and
    /// nobody was caught. The reading pause (A67) is the director's: it follows FrontRooms3DGame.ReaderHolding, the world's own
    /// hold (关卡设计), and takes the EXAMINE mix with the Phone bus live.
    /// </summary>
    public sealed class FrontRoomsPhoneSound : MonoBehaviour
    {
        // Phone/Dock seats the handset 0.42 s in: the transformer takes its load there (Phone/ChargerHum rises over 0.35 s).
        const float HumAfterDock = .4f;
        // Phone/Unplug draws the plug 0.2 s in: the hum stops with it.
        const float HumAfterUndock = .2f;
        // Phone/ChargerHum is heard to about 4 m (NRT renders 2026-12-03): its caption stands while the ears are that close.
        const float HumCaptionMetres = 4f, HumCaptionSeconds = 3f, HumCaptionEvery = 2.5f;
        // A phone taken by walking away is beside the player, about hand height under the ears.
        static readonly Vector3 HandBelowEars = new Vector3(0f, -.5f, 0f);

        enum Cue { Raise, Lower, Key, ReadOpen, ReadClose, LowBattery, Dock, Unplug }

        struct Pending
        {
            public Cue cue;
            public Vector3 at;
        }

        readonly List<Pending> pending = new List<Pending>(8);
        FrontRoomsSoundDirector director;
        EventInstance hum;
        Vector3 dockPoint;
        float dockedAt = -1f, humStopAt = -1f, nextHumCaption;

        void Awake()
        {
            director = GetComponent<FrontRoomsSoundDirector>();
        }

        void OnEnable()
        {
            FrontRoomsPhone.RaiseStarted += OnRaiseStarted;
            FrontRoomsPhone.Lowered += OnLowered;
            FrontRoomsPhone.ScreenChanged += OnScreenChanged;
            FrontRoomsPhone.ReaderChanged += OnReaderChanged;
            FrontRoomsPhone.LowWarning += OnLowWarning;
            FrontRoomsPhone.DockedAt += OnDockedAt;
            FrontRoomsPhone.Undocked += OnUndocked;
        }

        void OnDisable()
        {
            FrontRoomsPhone.RaiseStarted -= OnRaiseStarted;
            FrontRoomsPhone.Lowered -= OnLowered;
            FrontRoomsPhone.ScreenChanged -= OnScreenChanged;
            FrontRoomsPhone.ReaderChanged -= OnReaderChanged;
            FrontRoomsPhone.LowWarning -= OnLowWarning;
            FrontRoomsPhone.DockedAt -= OnDockedAt;
            FrontRoomsPhone.Undocked -= OnUndocked;
            pending.Clear();
            FrontRoomsFmod.Stop(ref hum, true);
            dockedAt = humStopAt = -1f;
        }

        void Post(Cue cue, Vector3 at)
        {
            pending.Add(new Pending { cue = cue, at = at });
        }

        void OnRaiseStarted() { Post(Cue.Raise, Vector3.zero); }

        void OnLowered() { Post(Cue.Lower, Vector3.zero); }

        void OnScreenChanged(FrontRoomsPhonePage page) { Post(Cue.Key, Vector3.zero); }

        void OnLowWarning() { Post(Cue.LowBattery, Vector3.zero); }

        void OnReaderChanged(bool open) { Post(open ? Cue.ReadOpen : Cue.ReadClose, Vector3.zero); }

        void OnDockedAt(Vector3 point, Vector3 normal)
        {
            FrontRoomsFmod.Stop(ref hum, true);
            dockPoint = point;
            dockedAt = Time.time;
            humStopAt = -1f;
            Post(Cue.Dock, point);
        }

        void OnUndocked(bool walkedAway)
        {
            dockedAt = -1f;
            humStopAt = Time.time + HumAfterUndock;
            var ears = director != null ? director.Ears : null;
            Post(Cue.Unplug, walkedAway && ears != null ? ears.position + HandBelowEars : dockPoint);
        }

        void LateUpdate()
        {
            var live = FrontRoomsFmod.Ready && FrontRoomsPhone.Active && (director == null || !director.Caught);
            if (pending.Count > 0)
            {
                if (live) Flush();
                pending.Clear();
            }
            UpdateHum(live);
        }

        void Flush()
        {
            var unplugged = false;
            for (var i = 0; i < pending.Count; i++) if (pending[i].cue == Cue.Unplug) unplugged = true;
            for (var i = 0; i < pending.Count; i++)
            {
                var p = pending[i];
                switch (p.cue)
                {
                    // Out of the cradle and up in one press (交互设计: Undocked(false), then RaiseStarted, in one frame): the
                    // unplug is the handling, there is no draw from the jacket.
                    case Cue.Raise:
                        if (!unplugged) FrontRoomsFmod.OneShot2D(SoundIds.PhoneRaise);
                        break;
                    case Cue.Lower:
                        FrontRoomsFmod.OneShot2D(SoundIds.PhoneLower);
                        break;
                    case Cue.Key:
                        if (FrontRoomsPhone.Raised) FrontRoomsFmod.OneShot2D(SoundIds.PhoneKey);
                        break;
                    case Cue.ReadOpen:
                        if (FrontRoomsPhone.ReaderOpen) FrontRoomsFmod.OneShot2D(SoundIds.PhoneReadOpen);
                        break;
                    // A reader shut by the lower is the lower's sound.
                    case Cue.ReadClose:
                        if (FrontRoomsPhone.Raised) FrontRoomsFmod.OneShot2D(SoundIds.PhoneReadClose);
                        break;
                    case Cue.LowBattery:
                        FrontRoomsFmod.OneShot2D(SoundIds.PhoneLowBattery);
                        FrontRoomsFmod.Caption("[LOW-BATTERY TONE]");
                        break;
                    case Cue.Dock:
                        FrontRoomsFmod.OneShot(SoundIds.PhoneDock, p.at);
                        FrontRoomsFmod.Caption("[CRADLE CLICKS]", p.at);
                        break;
                    case Cue.Unplug:
                        FrontRoomsFmod.OneShot(SoundIds.PhoneUnplug, p.at);
                        break;
                }
            }
        }

        /// <summary>The charger hums from the seat to the plug's draw, at the outlet; game time, so a pause holds both.</summary>
        void UpdateHum(bool live)
        {
            if (!live)
            {
                FrontRoomsFmod.Stop(ref hum, true);
                return;
            }
            if (humStopAt >= 0f && Time.time >= humStopAt)
            {
                humStopAt = -1f;
                FrontRoomsFmod.Stop(ref hum);
            }
            if (!FrontRoomsPhone.Docked || dockedAt < 0f || Time.time < dockedAt + HumAfterDock) return;
            if (FrontRoomsFmod.Finished(ref hum))
            {
                hum = FrontRoomsFmod.Create(SoundIds.PhoneChargerHum, dockPoint);
                if (hum.isValid()) hum.start();
                nextHumCaption = 0f;
            }
            var ears = director != null ? director.Ears : null;
            if (ears == null || Time.time < nextHumCaption || Vector3.Distance(ears.position, dockPoint) > HumCaptionMetres) return;
            nextHumCaption = Time.time + HumCaptionEvery;
            FrontRoomsFmod.Caption("[CHARGER HUMS]", dockPoint, HumCaptionSeconds);
        }
    }
}
