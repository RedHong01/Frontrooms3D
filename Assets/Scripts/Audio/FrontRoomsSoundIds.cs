namespace FrontRooms.Audio
{
    /// <summary>
    /// FMOD event paths and parameter names. Must match SPEC in
    /// Tools/audio/fmod_frontrooms.py, which builds FMOD/FrontRooms.
    /// </summary>
    public static class SoundIds
    {
        // Ambience
        public const string HumBed = "event:/Ambience/HumBed";
        public const string AirBed = "event:/Ambience/AirBed";
        public const string Fixture = "event:/Ambience/Fixture";
        public const string FixtureEvent = "event:/Ambience/FixtureEvent";
        public const string Vent = "event:/Ambience/Vent";                 // a ceiling diffuser's airflow (FrontRoomsVentSound, 2026-12-20)
        public const string AirHandler = "event:/Ambience/AirHandler";     // the building's air handler, far off (2D)
        public const string Pipe = "event:/Ambience/Pipe";                 // water in a pipe behind a wall, at a few cells

        // Door modules
        public const string DoorHandle = "event:/Mechanism/Door/Handle";
        public const string DoorUnlatch = "event:/Mechanism/Door/Unlatch";
        public const string DoorSwing = "event:/Mechanism/Door/Swing";
        public const string DoorStopLimit = "event:/Mechanism/Door/StopLimit";
        public const string DoorLatchStrike = "event:/Mechanism/Door/LatchStrike";
        public const string DoorLocked = "event:/Mechanism/Door/Locked";
        public const string DoorBlow = "event:/Mechanism/Door/Blow";
        public const string DoorBreak = "event:/Mechanism/Door/Break";
        public const string DoorNorthOpen = "event:/Mechanism/Door/NorthOpen";           // the stairwell's far door leaves its frame
        public const string NorthDoorLeak = "event:/Ambience/NorthDoorLeak";             // air through its gap
        public const string NorthDoorWhistle = "event:/Ambience/NorthDoorWhistle";
        public const string FarDoorSlam = "event:/Ambience/FarDoorSlam";                 // at most once per stairwell
        public const string DoorEaseClick = "event:/Mechanism/Door/EaseClick";           // RELAY 10: an ease's soft latch click
        public const string DoorFastSwing = "event:/Mechanism/Door/FastSwing";           // RELAY 10: BARGE and SLAM, the 0.3 s swing
        public const string DoorSlamBang = "event:/Mechanism/Door/SlamBang";             // RELAY 10: SLAM's frame bang
        public const string DoorExitCloser = "event:/Mechanism/Door/ExitCloser";         // a steel stairwell door going home
        public const string DoorExitChainTug = "event:/Mechanism/Door/ExitChainTug";     // a push on the chained EXIT
        public const string DoorExitChainDrop = "event:/Mechanism/Door/ExitChainDrop";   // the key turn drops the chain
        public const string DoorExitChainSlip = "event:/Mechanism/Door/ExitChainSlip";   // the unlock cut: the end link off the shackle
        public const string DoorExitChainRun = "event:/Mechanism/Door/ExitChainRun";     // the unlock cut: off the bar, through the staple
        public const string DoorExitChainSway = "event:/Mechanism/Door/ExitChainSway";   // the unlock cut: swinging from the staple
        public const string DoorExitChainFloor = "event:/Mechanism/Door/ExitChainFloor"; // the unlock cut: its tail on the carpet
        public const string DoorExitChainHaul = "event:/Mechanism/Door/ExitChainHaul";   // the U1 fall: the long side runs the chain through the staple
        public const string DoorExitChainClink = "event:/Mechanism/Door/ExitChainClink"; // the U1 fall: a link knocks the wall in the sway
        public const string DoorBlowCrack = "event:/Mechanism/Door/BlowCrack";       // a new damage stage, on its swap frame
        public const string DoorBrokenGrind = "event:/Mechanism/Door/BrokenGrind";   // a try at a broken door
        public const string DoorStreamOpen = "event:/Mechanism/Door/StreamOpen";     // per leaf, Leaf
        public const string DoorStreamClose = "event:/Mechanism/Door/StreamClose";   // per leaf, Leaf
        public const string DoorStreamLock = "event:/Mechanism/Door/StreamLock";     // once per pair, terminal door only
        public const string DoorExitBar = "event:/Mechanism/Door/ExitBar";           // the stairwell EXIT door's crash bar
        public const string DoorExitClose = "event:/Mechanism/Door/ExitClose";       // the steel EXIT door latching, Impact

        // The unlock shot's lock (FrontRoomsDoorShot.Beat, ShotKind.Unlock): one recorded key in its moving parts, at the keyhole
        public const string LockKeyInsert = "event:/Mechanism/Lock/KeyInsert";
        public const string LockKeyTurn = "event:/Mechanism/Lock/KeyTurn";
        public const string LockBoltRetract = "event:/Mechanism/Lock/BoltRetract";
        public const string LockKeyWithdraw = "event:/Mechanism/Lock/KeyWithdraw";
        public const string LockKnobTurn = "event:/Mechanism/Lock/KnobTurn";
        public const string LockKnobReturn = "event:/Mechanism/Lock/KnobReturn";
        // The EXIT's unlock micro cut scene (FrontRoomsExitUnlockCut.Cue): its padlock, in place of the lock beats there.
        public const string PadlockKeyIn = "event:/Mechanism/Lock/PadlockKeyIn";       // five pin ticks, one take
        public const string PadlockKeySeat = "event:/Mechanism/Lock/PadlockKeySeat";
        public const string PadlockKeyTurn = "event:/Mechanism/Lock/PadlockKeyTurn";
        public const string PadlockRelease = "event:/Mechanism/Lock/PadlockRelease";   // the EXIT's commit
        public const string PadlockSwivel = "event:/Mechanism/Lock/PadlockSwivel";
        public const string PadlockKnock = "event:/Mechanism/Lock/PadlockKnock";       // the open padlock on the staple
        public const string PadlockTap = "event:/Mechanism/Lock/PadlockTap";           // the U1 fall: the open padlock taps the wall

        // Alarm devices (Relay v2 V7a foil, V7b alarm door; inert until the profile's foil / alarmDoor): the device's own sound
        public const string AlarmFoilBell = "event:/Mechanism/Alarm/FoilBell";         // a foiled window's local bell, a short ring
        public const string AlarmDoorHorn = "event:/Mechanism/Alarm/DoorHorn";         // the exit alarm's horn over an alarm door

        // Window
        public const string WindowStress = "event:/Mechanism/Window/Stress";
        public const string WindowSashStrain = "event:/Mechanism/Window/SashStrain";   // C12: E held on a sash latch (Progress)
        public const string WindowSashGive = "event:/Mechanism/Window/SashGive";       // C12: the sash gives
        public const string WindowSashRailLand = "event:/Mechanism/Window/SashRailLand"; // a shattered sash's meeting rail on the sill
        public const string WindowFoilMagnet = "event:/Mechanism/Window/FoilMagnet";   // V7a: the sheared reed magnet lands on the sill
        public const string WindowFoilBlock = "event:/Mechanism/Window/FoilBlock";     // V7a: a takeoff block pops off the glass
        public const string WindowCrack = "event:/Mechanism/Window/Crack";
        public const string WindowShatter = "event:/Mechanism/Window/Shatter";

        // Player
        public const string Footstep = "event:/Foley/Player/Footstep";
        public const string Cloth = "event:/Foley/Player/Cloth";
        public const string KeyPickup = "event:/Foley/Player/KeyPickup";

        // The Relay
        public const string RelayFootstep = "event:/Relay/Footstep";
        public const string RelayPresence = "event:/Relay/Presence";
        public const string RelayClicks = "event:/Relay/Clicks";
        // B3 (Red 12-19 09:00; Documentation/Course/CHASE_SIGNALS_RESEARCH.md 4.3-4.4): Relay/Stinger, C10's 2D state stings, is retired.
        public const string RelayChaseStart = "event:/Relay/ChaseStart"; // its body as a chase starts, 3D, heard as its steps are
        public const string RelayChaseBed = "event:/Relay/ChaseBed";     // 2D, through a chase: in 0.5 s, out 3 s
        public const string RelayWallDamage = "event:/Relay/WallDamage"; // W1: the wall giving way near it, heard only near
        public const string RelayHum = "event:/Relay/Hum";               // C30: the stage-gated low hum (W2), when HumByStage is on
        public const string RelayLockOn = "event:/Relay/LockOn";         // RELAY 9.4: thunk + the only chime, from TargetAcquired
        public const string RelayLockOnShort = "event:/Relay/LockOnShort"; // RELAY 8: a re-acquisition, the thunk alone
        public const string RelayWindowStep = "event:/Relay/WindowStep";   // RELAY 5 / C12: the frame step over a window
        // Red's mix of 2026-12-19 22:52: its body besides the steps, heard as the steps are
        public const string RelayCeilingBrush = "event:/Relay/CeilingBrush"; // the rig's CeilingBrush: its load on the ceiling grid
        public const string RelayDoorSqueeze = "event:/Relay/DoorSqueeze";   // the rig's Squeeze: forcing through a door frame
        public const string RelayDoorLean = "event:/Relay/DoorLean";         // DoorWalled: the wood under its hand as it listens
        public const string RelayChairShove = "event:/Relay/ChairShove";     // its boot sweeping a chair away before it reaches in
        public const string RelayPullGrab = "event:/Relay/PullGrab";         // the pull-out: its hands close on the player
        public const string RelayPullHaul = "event:/Relay/PullHaul";         // the pull-out: dragged out (Spot: Closet, Desk)
        // The black and white round the Relay (FrontRoomsWarnSound, from FrontRoomsWarnLook)
        public const string TurnPatch = "event:/Relay/TurnPatch";             // a patch of a square taking one step, where it happens (TurnStep)
        public const string TurnFar = "event:/Relay/TurnFar";                 // the front farther off, one loop a direction (Amount)
        public const string TurnEdge = "event:/Relay/TurnEdge";               // the edge in a doorway, alive
        public const string PictureTurns = "event:/Screen/PictureTurns";      // the picture ageing, the flips on the glass (Paper..Still, Height)
        public const string OldSet = "event:/Screen/OldSet";                  // the aged picture at rest (Age)
        public const string PaneCreak = "event:/Screen/PaneCreak";            // the aged picture bulging as the Relay comes near (Bulge)
        public const string PaneGroan = "event:/Screen/PaneGroan";
        public const string ChannelChange = "event:/Screen/ChannelChange";    // the caught TV's channel switch (FrontRoomsCaughtTvReturn)
        // Office chairs on casters (FrontRoomsChairSound, from FrontRoomsCasterChair)
        public const string ChairRoll = "event:/Mechanism/Chair/Roll";       // one voice a rolling chair, Speed
        public const string ChairCasters = "event:/Mechanism/Chair/Casters"; // a push begins
        public const string ChairBump = "event:/Mechanism/Chair/Bump";       // it meets something, Impact and ChairHit
        // Run! B rooms (FrontRoomsRunRig, CR-S3): the devices' own sounds, no bell.
        public const string RunMainsDrop = "event:/Mechanism/Run/MainsDrop";
        public const string RunTransferRelay = "event:/Mechanism/Run/TransferRelay";
        public const string RunReset = "event:/Mechanism/Run/Reset";

        // HUD B (FrontRoomsKeyHud.SoundCue): 2D cues on the UI bus, on the HUD's own clock
        public const string HudKeyFlight = "event:/UI/HudKeyFlight";
        public const string HudKeyLand = "event:/UI/HudKeyLand";
        public const string HudLockTug = "event:/UI/HudLockTug";
        public const string HudUnlockDrop = "event:/UI/HudUnlockDrop";
        public const string HudBrokenBuild = "event:/UI/HudBrokenBuild";
        public const string HudBrokenKnock = "event:/UI/HudBrokenKnock";

        // Sounding screens (tutorial T6 / S1-S5, FrontRoomsScreenSound)
        public const string ScreenTitleTV = "event:/Screen/TitleTV";
        public const string ScreenWhine = "event:/Screen/Whine";
        public const string ScreenPowerOn = "event:/Screen/PowerOn";
        public const string ScreenPowerOff = "event:/Screen/PowerOff";
        // The office terminals' boot (FrontRoomsTerminalSound, from FrontRoomsTerminalScreen.BootSound)
        public const string TerminalPowerOn = "event:/Screen/TerminalPowerOn"; // the switch and the tube
        public const string TerminalDisk = "event:/Screen/TerminalDisk";       // the disk as DOS loads

        // Subjective
        public const string Breath = "event:/Subjective/Breath";
        public const string Heartbeat = "event:/Subjective/Heartbeat";
        public const string Tinnitus = "event:/Subjective/Tinnitus";
        public const string CaughtGrab = "event:/Subjective/Caught";           // the catch: a contactor and a hand on the coat, under the ring

        // Music
        public const string MusicTitle = "event:/Music/Title";

        // The in-game phone (FrontRoomsPhoneSound, from 交互设计's FrontRoomsPhone events; research/phone_sound/10_research.md)
        public const string PhoneRaise = "event:/Phone/Raise";
        public const string PhoneLower = "event:/Phone/Lower";
        public const string PhoneKey = "event:/Phone/Key";                   // a screen change: a rubber-dome key, never a beep
        public const string PhoneReadOpen = "event:/Phone/ReadOpen";
        public const string PhoneReadClose = "event:/Phone/ReadClose";
        public const string PhoneLowBattery = "event:/Phone/LowBattery";     // the phone's only tone; the Relay hears it at 6 m
        public const string PhoneDock = "event:/Phone/Dock";                 // at the outlet; the Relay hears the seat at 3 m
        public const string PhoneChargerHum = "event:/Phone/ChargerHum";     // while docked; the Relay hears it at 3 m
        public const string PhoneUnplug = "event:/Phone/Unplug";
        // Red's 12-18 round (A + B, 2026-12-19): hiding (交互设计's hide events, 游戏视觉's supply closet) and the starved ballast
        public const string HideClosetShut = "event:/Foley/Hide/ClosetShut";       // going in: the latch into the strike
        public const string HideClosetKnob = "event:/Foley/Hide/ClosetKnob";       // coming out: the knob from inside
        public const string HideClosetUnlatch = "event:/Foley/Hide/ClosetUnlatch"; // coming out: the latch lets go
        public const string HideClosetCreak = "event:/Foley/Hide/ClosetCreak";     // its door easing further open by itself (the nudge)
        public const string HideClosetSettle = "event:/Foley/Hide/ClosetSettle";   // the body settling among its coats and hangers
        public const string HideSettle = "event:/Foley/Hide/Settle";               // the body settling under a desk or in a corner
        public const string HideDeskKnock = "event:/Foley/Hide/DeskKnock";         // under a desk, going in or out
        public const string RelayHideYank = "event:/Relay/HideYank";               // the Relay yanks a closet open
        public const string RelayHideCrouch = "event:/Relay/HideCrouch";           // the Relay crouches to look under a desk
        public const string BallastStarve = "event:/Ambience/BallastStarve";       // a warning's first sag: the lamps' starved ballast

        // Buses
        public const string BusMaster = "bus:/";
        public const string BusAmbience = "bus:/AMB";
        public const string BusSfx = "bus:/SFX";
        public const string BusMusic = "bus:/Music";
        public const string BusSubjective = "bus:/Subjective";
        // The SFX group's children (Tools/audio/fmod_frontrooms.py buses), for the EXAMINE close-up (S1).
        public const string BusFoley = "bus:/SFX/Foley";
        public const string BusMechanism = "bus:/SFX/Mechanism";
        public const string BusRelay = "bus:/SFX/Relay";
        public const string BusScreen = "bus:/SFX/Screen";
        public const string BusReverb = "bus:/Room Reverb";   // the room's return: muted with the catch's cut (audit mix-4)
        public const string BusPhone = "bus:/SFX/Phone";     // the handset in the hand: live through the reading pause

        public static class Param
        {
            // global
            public const string Tension = "Tension";
            public const string Zone = "Zone";             // labels: Low, Standard, Tall, Office, Stair (append-only)
            public const string Tier = "Tier";
            // local
            public const string Openness = "Openness";
            public const string AngularVelocity = "AngularVelocity";
            public const string Impact = "Impact";
            public const string Damage = "Damage";
            public const string Stage = "Stage";           // door break: 0 E, 1 M, 2 D1, 3 D2, 4 FINAL
            public const string DoorType = "DoorType";     // labels: Wood, Steel
            public const string Progress = "Progress";
            public const string Level = "Level";
            public const string Stamina = "Stamina";
            public const string Proximity = "Proximity";
            public const string Occlusion = "Occlusion";   // Relay: the muffle (low-pass only since W2)
            public const string PathGain = "PathGain";     // Relay steps / hum: level from the path distance F (W2), 0..1
            public const string Behind = "Behind";         // Relay steps: 0 in front .. 1 straight behind the ears (darker, not quieter)
            public const string BeaconGain = "BeaconGain";     // Screen/TitleTV: the station TV's level from the path (S2), dB
            public const string BeaconCutoff = "BeaconCutoff"; // Screen/TitleTV: its low-pass from the path and shut doors (S2), Hz
            public const string Groan = "Groan";           // HumBed: 1 = a warning sag (M6: -15 dB, -150 cents), 2 = the first burst's dropout (-30 dB)
            public const string Arousal = "Arousal";       // Heartbeat: exertion (slow beat) .. chase (fast), never distance
            public const string Dampness = "Dampness";     // 0 dry .. 0.4 Level 0 carpet .. >0.75 waterlogged
            public const string Surface = "Surface";       // Carpet, CarpetTile, Metal, VCT (append-only)
            public const string Gait = "Gait";             // Walk, Run, Stop
            public const string RelayGait = "RelayGait";   // Walk, Run, Drag
            public const string ChaseCue = "ChaseCue";     // ChaseStart: Full, Short
            public const string WallKind = "WallKind";     // WallDamage: Crack (the live change), Settle (a trace left)
            public const string Swing = "Swing";           // ClosetCreak: Quick, Slow (Reduce Motion's longer swing)
            public const string FixtureEvent = "FixtureEvent"; // Strike, Tick, Pop
            public const string Speed = "Speed";           // Chair/Roll: 1 at 1.6 m/s
            public const string ChairHit = "ChairHit";     // Chair/Bump: Soft, Steel (a desk)
            public const string Spot = "Spot";             // PullHaul: Closet, Desk
            public const string Pulled = "Pulled";         // Caught: Yes after a pull-out, whose grab has just sounded
            public const string TurnStep = "TurnStep";     // TurnPatch: Paper, Colour, Contact, Still
            public const string Amount = "Amount";         // TurnFar: its level, 0..1
            public const string Paper = "Paper";           // PictureTurns: each step's level, 0..1
            public const string Colour = "Colour";
            public const string Contact = "Contact";
            public const string Still = "Still";
            public const string Height = "Height";         // PictureTurns: the row now turning, 0 bottom .. 1 top
            public const string Age = "Age";               // OldSet: AgeClock / AgeSeconds
            public const string Bulge = "Bulge";           // PaneCreak, PaneGroan: FrontRoomsWarnLook.Tube
            public const string OldTube = "OldTube";       // global: the room through the old set's speaker
            public const string Leaf = "Leaf";             // Lead, Follow: the two leaves of a stream double door
            public const string Flow = "Flow";             // Vent: the diffuser's strength, 0.6..1 from its cell
            public const string VentTake = "VentTake";     // Vent: A, B, C (which recording)
        }

        // Labeled parameter values are sent as their index.
        public enum Surface { Carpet = 0, CarpetTile = 1, Metal = 2, VCT = 3 }
        public enum Gait { Walk = 0, Run = 1, Stop = 2 }
        public enum RelayGait { Walk = 0, Run = 1, Drag = 2 }
        public enum ChaseCue { Full = 0, Short = 1 }
        public enum WallKind { Crack = 0, Settle = 1 }
        public enum Swing { Quick = 0, Slow = 1 }
        public enum ChairHit { Soft = 0, Steel = 1 }
        public enum Spot { Closet = 0, Desk = 1 }
        public enum TurnStep { Paper = 0, Colour = 1, Contact = 2, Still = 3 }
        public enum FixtureKind { Strike = 0, Tick = 1, Pop = 2 }
        public enum Zone { Low = 0, Standard = 1, Tall = 2, Office = 3, Stair = 4, Corridor = 5 }
        public enum Leaf { Lead = 0, Follow = 1 }
    }
}
