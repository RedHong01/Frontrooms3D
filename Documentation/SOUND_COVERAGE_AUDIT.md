# Sound coverage audit

Refreshed 2026-12-19 from main at code 2026-12-19.35, right after the December package landed (A + B, hooks, B3, S3, W1). Updated 2026-12-20 for code 2026-12-20.38 (the steel wardrobe, Red's mix) and for code 2026-12-20.40 (chairs, the pull-out, the black and white, the caught TV's channel): the rows that changed, the counts and the gaps. Earlier versions: 2026-10-22 and 2026-10-02.

This file records what each game moment plays now. All sound goes through FMOD; Unity's built-in audio is off (`m_DisableAudio: 1`). Every recording in the banks is CC0 or made for FrontRooms (`AUDIO_LICENSES.md`). How the Relay is heard is binding, and is set out in `AUDIO_CONTRACT.md`. The audit was read from code and docs only; nothing was played. Asked by Red in the 声音设计 chat (12-19: 「缺口清单要」).

## Status key

| Status | Meaning |
|---|---|
| **Recorded** | A real recording. Some are reshaped: pitched or layered. |
| **Synth** | An FMOD placeholder, to be replaced. |
| **Partial** | Part of the moment has sound and part is missing. |
| **Silent** | Nothing plays: no subscriber or call was found. |
| **Planned** | Decided and scheduled, not built in main. |
| **Mix** | A bus or volume behaviour, not a sound. |

★ marks what the December package added.

Paths, all under `Assets/Scripts/`:
- `Dir` = `Audio/FrontRoomsSoundDirector.cs`, `Relay` = `Audio/FrontRoomsRelaySound.cs`, `HideS` = `Audio/FrontRoomsHideSound.cs`, `PhoneS` = `Audio/FrontRoomsPhoneSound.cs`, `ScreenS` = `Audio/FrontRoomsScreenSound.cs`, `DoorS` = `Audio/FrontRoomsDoorSound.cs`, `Foot` = `Audio/FrontRoomsPlayerFootsteps.cs`.
- `G` = `FrontRooms3DGame.cs`; `G.Hide`, `G.SetPiece`, `G.RelayV2`, `G.Phone`, `G.WalkableStair`, `G.Reception` are its partial files.
- `MW` = `FrontRoomsMap/FrontRoomsMapWorld.cs` (`MWB` .BodyDoors, `MWReception` .Reception, `MWRecDesk` .ReceptionDesk); `MH` = `FrontRoomsMap/FrontRoomsMapHunter.cs` (`MHHide` .Hide, `MHBody` .BodyDoors, `MHV2` .V2, `MHV3b` .V3b, `MHV4b` .V4b).
- Line numbers are the raising or calling line, or the declaration where a helper raises the hook. They drift as files change.

Build state read for this audit: `FRONTROOMS_RELAY_V2` is defined for Standalone, WebGL and iPhone. `FrontRoomsLevel0.asset` has walkableStair, runRooms and bodyDoors on, territoryShed and sashPry off. Foil windows, alarm doors and the receding Run! are off, so their rows are inert.

### 1. Player: movement, climb, stamina, keys, caught

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Walk / run / stop on carpet, office tile, VCT, steel pans | `Foot`:55-71, `Contact` :82-93; surface by cell `Dir`:419-429 (stairwell = Metal, station and Run! room = VCT) | `Foley/Player/Footstep` (Surface x Gait x Dampness) | Recorded |
| Damp-floor layers (moist, peel, squelch) | `Foot` shoe wetness; `Dir`:436-444 stands in zone height for water (the map has no water data) | Footstep Moist / Peel / Squish layers | Recorded |
| Touch slow walk | `PlayerGait` Slow, `Foot`:89 | same step, -15 dB | Recorded |
| Climb through a broken or pried window | `G`:3174 `PlayerClimbed` -> `Dir`:1622 | `Foley/Player/Cloth` only (no hands on the sill, no glass underfoot) | Partial |
| Out of breath | `FrontRooms3DGame.PlayerStamina01/PlayerWinded` -> `Dir`:647, 821-825 | `Subjective/Breath` (Stamina) | Recorded |
| Heartbeat (winded = slow, chase = fast, 3 s fade) | `Dir`:644-660 | `Subjective/Heartbeat` (Arousal) | Recorded |
| Walking into a wall, furniture or a desk | no event exists in `Assets/Scripts/**` | nothing | Silent |
| Take a key | `MW`:2998 `KeyTaken` -> `Dir`:1297 | `Foley/Player/KeyPickup` (2D) | Recorded |
| HUD key flight, land, lock tug, unlock drop, broken-door build and knock | `FrontRoomsKeyHud.SoundCue` (`Rendering/UI/FrontRoomsKeyHud.cs`) -> `Dir`:1605-1620 | `UI/HudKeyFlight`, `HudKeyLand`, `HudLockTug`, `HudUnlockDrop`, `HudBrokenBuild`, `HudBrokenKnock` (2D) | Recorded |
| Caught (contact or sight) | `MH`:914 `Caught` -> `Dir`:1484-1502 | every bus cut, Relay hushed (`Relay.Hush`), `Subjective/Caught` (a contactor, a hand on the coat) under `Subjective/Tinnitus` | Recorded |
| Caught by the Relay's hide check | `MHHide`:1162 `Caught` | same | Recorded |
| Caught by a thrown broken door | `MHBody`:59 `Caught` | same cut and tinnitus; the door's own impact is `DoorSlammedInto` -> `Door/StopLimit` | Partial |
| Caught card, retry bar (`Phase.Caught`), retry (R) | `G`:35, :4294, :4528; `MapRunEnded` `G`:6088 -> `Dir`:828 | nothing on the card; the beds restart silently on the next run | Silent |
| The caught TV changes channel | `FrontRoomsCaughtTvReturn` | `Screen/ChannelChange` | Recorded |
| The player's picture ageing into an old tube, bulging | `FrontRoomsWarnLook.AgeClock`, `Tube` -> `FrontRoomsWarnSound` | `Screen/PictureTurns`, `Screen/OldSet`, the room through `OldTube`, `Screen/PaneCreak`, `PaneGroan` | Recorded |

### 2. Hiding (closet and desk) ★ December

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| ★ Go into the supply closet | `G.Hide`:300 `HideEntering`; the leaf reaches Open01 0 -> `HideS`:161-168 | `Foley/Hide/ClosetShut` + `HideSettle` 0.15 s later. Captions `[CLOSET DOOR CLICKS SHUT]` (the closet's words come from `FrontRoomsHideSound` alone; the game captions only desks now, `G.Hide`:655/:689) | Recorded |
| The first floor's wardrobe door eases further open by itself | `FrontRoomsHideCloset.Nudged` -> `HideS` | `Foley/Hide/ClosetCreak`, `[CLOSET DOOR CREAKS]` | Recorded |
| ★ Storage corner with no closet built | `HideS`:122-127 `Corner` | `HideSettle`, `[BOXES SHIFT]` | Recorded |
| ★ Come out of the closet | `G.Hide`:316 `HideLeaving`; `HideS`:88, :169-176 | `ClosetKnob` + `ClosetUnlatch`, `[CLOSET DOOR CLICKS OPEN]` | Recorded |
| ★ Go under a desk | `G.Hide`:300 -> `HideS`:70-80 | `Foley/Hide/DeskKnock` + `HideSettle` 0.35 s later, `[DESK CREAKS]` | Recorded |
| ★ Come out from under a desk | `G.Hide`:316 -> `HideS`:92-93 | `DeskKnock`, `[DESK CREAKS]` | Recorded |
| ★ The Relay yanks a latched closet | `MHHide`:1098 `HideCheckBegan` -> `HideS`:96-114 | `Relay/HideYank`, `[CLOSET DOOR YANKED OPEN]` | Recorded |
| The Relay swings an ajar closet wide | same, `HideS`:113 | `Mechanism/Door/FastSwing` (reused, no closet-specific take) | Recorded |
| ★ The Relay crouches to look under a desk | same, `HideS`:117-118 | `Relay/HideCrouch`, `[IT CROUCHES]` | Recorded |
| The check ends (the Relay leaves, or finds the player) | `MHHide`:1117, :1120 `HideCheckEnded` | nothing | Silent |
| Inside the hiding place (muffled room, held breath) | `G.Hide` hide phases; no audio binding | the room mix does not change while hidden | Silent |
| First hide of a run | `G.Hide`:352 `HideFirstTime` | nothing | Silent |

### 3. Doors (map doors, title doors, EXIT, broken doors)

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Open a map door: handle lever | `MW`:6824, `MWB`:376, :395, :499, :1071 `DoorHandleTurned` -> `Dir`:1110-1119 | `Mechanism/Door/Handle` at the lock point (EXIT from the maze side and alarm doors: `Door/ExitBar`) | Recorded |
| Leaf leaves the frame, swings | hinge rotation, `DoorS`:198; hinge name `Door hinge*` found at `Dir`:384 | `Door/Unlatch`; `Door/Swing` bed is empty (`fmod_frontrooms.py`: tracks=[], silent by design) | Recorded |
| Shut and latch | `MW`:7594, `MWB`:668 `DoorLatched` -> `Dir`:1142-1151 | `Door/LatchStrike` (Impact); Slam: `SlamBang`; Ease: `EaseClick`; EXIT: `ExitClose` | Recorded |
| Barge or slam swing (0.3 s) | `MW`:6666 `DoorSwingStarted` -> `Dir`:1156-1161 | `Door/FastSwing` | Recorded |
| Barge draws the latch | `MWB`:396 `DoorLatchBurst` -> `Dir`:1121-1132 | `Door/Handle` (+ `ExitBar` on the EXIT and alarm doors) | Recorded |
| Body blocked by a door, door slammed into | `MWB`:479 and :1096 -> `Dir`:1134-1138 | `Door/StopLimit` (Impact 0.65) | Recorded |
| Door held against the Relay | `MWB`:1101 `DoorHeldAgainstRelay` | nothing | Silent |
| A thrown door stopped by the player | `MWB`:1095 `DoorThrowStoppedByPlayer` | nothing | Silent |
| Try a locked or keyless door, and prop doors that never open | `MW`:6432 `DoorLocked` (also fired for `FrontRoomsLockedDoor`, `Rendering/FrontRoomsLockedDoor.cs`:253) -> `Dir`:1282-1288 | `Door/Locked` (handle rattling on the bolt) | Recorded |
| Unlock with a key (the unlock shot) | `FrontRoomsDoorShot.cs`:572 `Beat` -> `Dir`:1512-1543 | `Lock/KeyInsert`, `KeyTurn`, `BoltRetract`, `KeyWithdraw`, `KnobTurn`, `KnobReturn` (was Silent on 10-22) | Recorded |
| Reception door refused a key | `MWReception`:279 `DoorKeyRefused` | nothing (the rattle plays from `DoorLocked`) | Partial |
| Try a broken door | `MW`:6278 `DoorBrokenTried` -> `Dir`:996-999 | `Door/BrokenGrind` (was Silent on 10-22) | Recorded |
| Title-stream double doors | hinges `double door left/right hinge`, `Dir`:386-396; `DoorS` Stream mode | `Door/StreamOpen`, `StreamClose` (683823, Lead then Follow 28 ms later), `StreamLock` once. The swing is silent by design | Recorded |
| Locked prop door in the title rooms | `Rendering/FrontRoomsLockedDoor.cs`:253 via `MW`:6432 | `Door/Locked` | Recorded |
| Stairwell EXIT: crash bar, close, closer | `Dir`:1112-1116, :1145, :1268-1274 `UpdateExitCloser` | `Door/ExitBar`, `ExitClose`, `ExitCloser` | Recorded |
| EXIT chained, then unlocked with the floor key | `Dir`:1282-1295; `FrontRoomsExitUnlockCut.cs`:248, :467 `Cue` -> `Dir`:1572-1599 | `ExitChainTug`, `ExitChainDrop`, 14 padlock and chain cues (`Lock/Padlock*`, `Door/ExitChain*`) | Recorded |
| EXIT sealed for the floor change | `MW`:2572 `ExitDoorSealed` | nothing of its own (the EXIT's latch plays) | Silent |
| Stairwell (C22) north door: open, shut, latch | `FrontRoomsStairwell.cs`:306, :394, :422 -> `Dir`:1221-1232 | `Door/NorthOpen`, `ExitCloser`, `ExitClose` | Recorded |
| Walkable-stair far door (on in Level 0: `FrontRoomsLevel0.asset`:63) | `G.WalkableStair`:37, :40, raised :400-420. No subscriber in `Assets/Scripts/Audio` | only the shell's hinge `Door hinge stairwell far (walkable)` (`FrontRoomsStairShell.cs`:1323) reaches `DoorS`: unlatch and the angle fallback latch. No steel close, no closer, no handle. Exact result not verifiable from code | Partial |
| Alarm door horn (profile `alarmDoor`; inert in Level 0) | `MW`:8887 `DeviceTripped` -> `Dir`:1171-1178 | `Alarm/DoorHorn`, `[DOOR ALARM]` | Recorded |

### 4. Windows and glass

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Hold E on glass | `MW`:7224 `GlassHold` -> `Dir`:883-895 | `Window/Stress` loop (Progress). Synthesized: `window_stress_loop.wav` is not a recording | Synth |
| Let go early | `MW`:7259, :7274 `GlassHoldReleased` -> `Dir`:897 | stress stops | Synth |
| A crack per stage | `MW`:7234 `GlassCracked` -> `Dir`:1007-1012 | `Window/Crack`, `[GLASS CRACKS]` | Recorded |
| Window breaks | `MW`:7249 `GlassBroken` -> `Dir`:976-981 | `Window/Shatter`, `[GLASS SHATTERS]` | Recorded |
| Shards hit the floor, teeth snap off | `Rendering/Glass/FrontRoomsGlassDebris.cs`:60 `ShardImpact`, :44 `TeethSnap` (published for sound, no subscriber) | nothing | Silent |
| Glass crunch underfoot | `FrontRoomsGlassDebris.IsGlassAt` (the API for it), not read by `Foot` | nothing; the step stays carpet | Silent |
| Sash pry: strain, release, give (profile `sashPry` = 0, inert) | `MW`:7350, :7339, :7365 -> `Dir`:902-929 | `Window/SashStrain`, `SashGive`, `[SASH SLIDES UP]` | Recorded |
| Sash rails land on the sill (inert) | `FrontRoomsWindowSash.cs`:255 `RailsDropped` -> `Dir`:917 | `Window/SashRailLand` x2 | Recorded |
| Foil window: magnet, takeoff block, bell (profile `foil` off, inert) | `FrontRoomsWindowFoil.cs`:586, :606; `MW`:8758 | `Window/FoilMagnet`, `FoilBlock`, `Alarm/FoilBell`, `[WINDOW ALARM]` | Recorded |

### 5. The Relay

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| It appears (vent, doorway, step-in) | `MHV2`:303 / `MH`:1402 `Arrived` | nothing; steps and hum begin by warning stage | Silent |
| ★ Its steps (heavier, from warning stage 1, direction readable) | `FrontRoomsRelayRig.cs`:337 `Step` -> `Relay`:140-153 | `Relay/Footstep` (RelayGait, PathGain, Occlusion, Behind, Dampness). Captions `[DISTANT HEAVY STEPS]`, `[MUFFLED HEAVY STEPS]`, `[HEAVY STEPS]` | Recorded |
| Steps coming at you | `Relay`:189-219 | +0.10 PathGain, -0.15 muffle, `[HEAVY STEPS, COMING CLOSER]` | Recorded |
| Steps seen through a door's lite, a peek | `Relay`:288-304 | muffle by shut leaves on the line | Recorded |
| Steps behind the reception glass (set piece) | `Relay`:63-70, :273-284 `ScriptedBehindGlass` | as seen, the pane's muffle | Recorded |
| Low hum | `Relay` `UpdateHum` | `Relay/Hum` at the entry of its path (glided), darker behind, kept 2 s; `[LOW HUM]` renewed every 4 s from there: a recorded transformer with the synthesized beat under it | Recorded |
| Warning stage rises | `MH`:2529 `WarnStageChanged` | no cue by design (Tension 0.05 / 0.2 / 0.4 and step audibility only) | Partial |
| Lock-on ("you are seen") | `MHV4b`:547 `TargetAcquired` -> `Dir`:1344-1351 | `Relay/LockOn` (thunk recorded, chime synthesized by design) or `LockOnShort`, `[ALARM CHIME: YOU ARE SEEN]` | Recorded |
| ★ Chase starts (B3) | `MH`:2677 `StateChanged` -> `Dir`:1401-1431 -> `Relay`:355-374 | `Relay/ChaseStart` Full or Short from its chest, `[ELECTRIC CLANG: IT GIVES CHASE]` (muffled variants) | Recorded |
| ★ Chase bed | `Dir`:1429, :1476-1482 | `Relay/ChaseBed` (2D, in 0.5 s, out 3 s) | Recorded |
| Chase ends | `Dir`:1476-1482 | bed and heartbeat fade over 3 s; no sting by design (G7) | Recorded |
| It almost saw you | `MHV4b`:456 `AlmostSeen` -> `Dir`:1354-1358 | one scuff (Footstep Drag), `[IT STOPS AND TURNS]` | Recorded |
| It stops at the stairwell door | `MH`:1173 -> `Dir`:1335-1338 | one dragged step | Recorded |
| It hits a door | `MH`:2381 `DoorBlow` -> `Dir` `OnDoorBlow` -> `Relay` `HeardWorld` | `Door/Blow` (Damage, Stage, DoorType, Occlusion, Behind) + `BlowCrack`, heard by its path (entry, muffle without the struck leaf, extra length as volume), `[DOOR BLOWS]` within 36 m of path (audit 12-20) | Recorded |
| A door gains a damage stage | `FrontRoomsDoorBreakVisual.cs`:693, :918 -> `Dir`:1326 | `Door/BlowCrack` | Recorded |
| It breaks a door | `MW`:4391 `DoorBroken` -> `Dir` `OnDoorBroken` -> `Relay` `HeardWorld` | `Door/Break` heard by its path, then `StopLimit` at the wall, `[DOOR BREAKS]` within 40 m of path (audit 12-20) | Recorded |
| It opens a door (latch, 1.0 s push) | `MHV3b`:637 `RelayDoorOpened` (marked a sound design hook) | no binding. Hinge Foley only; whether `DoorHandleTurned` is raised for it is not verifiable from code | Partial |
| It pushes through an ajar door | `MHV3b`:685 `RelayDoorPushed` | no binding; hinge Foley only | Partial |
| It meets a wall door and listens | `MHV3b`:649 `DoorWalled` -> `Dir` -> `Relay` `ListenAt` | `Relay/DoorLean` twice, `[DOOR CREAKS]` | Recorded |
| Frame step over a window | `MH`:1927 `WindowStepped` -> `Dir` -> `Relay` `WindowStep` (a body sound: path, gain, muffle, Behind) | `Relay/WindowStep` (landings 0.35 / 0.58 s), `[IT CLIMBS THROUGH A WINDOW]` in the near half; inert while `sashPry` is 0 | Recorded |
| Squeezes through a door frame | `FrontRoomsRelayRig.cs`:339 `Squeeze` -> `Relay` `OnSqueeze` | `Relay/DoorSqueeze`, `[DOOR CREAKS]` | Recorded |
| The giant brushes the ceiling | `FrontRoomsRelayRig.cs`:338 `CeilingBrush` -> `Relay` `OnCeilingBrush` | `Relay/CeilingBrush`, `[CEILING RATTLES]` | Recorded |
| Alarm panel tick when a call goes out | `G.RelayV2`:438 `RelayCallTick` -> `Dir`:1366-1373 | `Relay/Clicks`, `[ALARM PANEL CLICKS]`. Placeholder `relay_clicks` takes | Synth |
| Annunciator buzz for the first three calls | `Dir`:1364 ("waits for a recording") | none yet | Planned |
| The hum returns after it leaves (RESTORE) | `G.RelayV2`:452 `RelayHumReturns`, `Dir`:1382-1398 | room hum -3 dB / -40 cents eased in 2 s, back in 1.5 s, `[HUM RETURNS]` | Recorded |
| ★ S3 first-floor charge at the glass | `G.SetPiece`:578 `SetPieceChargeStarted` -> `Dir`:1443-1449 | `ChaseStart(false)` through the pane, then `WallDamage` Crack 0.35 s later | Recorded |
| ★ W1 wall tearing near it, settle where it stayed | `FrontRoomsRelayTraces.cs`:138 `WallMarked` -> `Dir`:1460-1466 -> `Relay` `WallDamage` | `Relay/WallDamage` Crack / Settle, `[WALL TEARS]`, `[CHIPS FALL]`, heard at its path's entry, none past the path field | Recorded |
| ★ A second binding: a wall piece breaking off after a trace | `Rendering/WallDamage/FrontRoomsWallDamage.cs`:877-891 (游戏视觉's file) plays `Relay/WallDamage` itself | Crack / Settle by straight distance (+5 m if blocked), `[WALL TEARS]`. It bypasses `RelaySound.WallDamage`'s gate (path, catch, stairwell). Asked of its owner: raise `PieceBroke` and let the director play it (audit truth-2) | Recorded (ungated) |
| It leaves or gives up | `MHV2`:115-119 `GaveUp`, `Withdrew`, `WentAway` | nothing by design | Silent |
| It shoves a chair aside before a desk | `FrontRoomsCasterChair.Pushed` RelayShove -> `Relay` `ChairShove` | `Relay/ChairShove`, `[CHAIR SHOVED ASIDE]` | Recorded |
| The pull-out: its grab, the haul | `FrontRoomsRelayBody.PullBeatReached` -> `FrontRoomsChairSound` | `Relay/PullGrab`, `Relay/PullHaul` (a knee on the steel under a desk) | Recorded |
| The black and white spreading round it | `FrontRoomsWarnLook.NumberAt` -> `FrontRoomsWarnSound` | `Relay/TurnPatch` where each square turns, `Relay/TurnFar`, `Relay/TurnEdge`, `[CLATTER RUNS OVER THE WALLS]` | Recorded |

### 6. Lamps, lighting and Run! rooms

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Lamp hum, four nearest voices | `Dir`:463-522 | `Ambience/Fixture` (Level) | Recorded |
| Ceiling diffusers, the far air handler, a pipe in the wall (2026-12-20) | `FrontRoomsVentSound` | `Ambience/Vent` (Zone, Flow, VentTake), `Ambience/AirHandler`, `Ambience/Pipe` | Recorded |
| Lamp strike and ballast tick from intensity | `Dir`:524-551 | `Ambience/FixtureEvent` Strike / Tick | Recorded |
| Failing, stuttering or dead tubes (tier odds in `FrontRoomsLevel0.asset`) | no event; only intensity reaches `LampEvents`. `FixtureKind.Pop` is never sent (`SoundIds.cs`:195) | ticks and strikes for the four nearest lamps. The pop in the bank is never triggered | Partial |
| Warning burst: the room hum sags | `FrontRoomsWarnLamps.cs`:308 `WarnBurst` (+`G`:1261) -> `Dir`:664-687 | `HumBed` Groan 1 (-15 dB, -150 cents), `[LIGHTS DIP]` or `[HUM DROPS]` | Recorded |
| ★ First burst: dropout | `FrontRoomsWarnLamps.cs`:330 `WarnPhase` -> `Dir`:710-714 | `HumBed` Groan 2 (about -30 dB) | Recorded |
| ★ First burst: starved ballast buzz | `Dir`:715-721, :744-753 | `Ambience/BallastStarve` at the two nearest voiced lamps | Recorded |
| ★ First burst: restrike, home | `Dir`:722-726, :705 | two `FixtureEvent` Strikes; the buzz fades | Recorded |
| Hum strain while a warning is held | `Dir`:1382-1390 | HumBed -3 dB, -40 cents | Recorded |
| Territory shed and relight of a lamp circuit (profile `territoryShed` = 0; the set piece calls `ShedNow`) | `FrontRoomsTerritoryLamps.cs`:112, :114 `CircuitShed`, `CircuitRelit` (no subscriber) | only lamp ticks through `LampEvents`, for the nearest four lamps | Partial |
| Emergency twin-head units come on after a shed (inert) | `FrontRoomsShedLook.cs`:131 `HeadsOn`, `HeadsOff` | nothing | Silent |
| Run! wraparound tubes: hum, tick, strike | `Dir`:397, :556-572 | `Fixture`, `FixtureEvent` | Recorded |
| Run! room: mains drop, transfer relay, reset | `FrontRoomsRunRig.cs`:903-916 -> `Dir`:941-974 | `Run/MainsDrop`, `TransferRelay`, `Reset` | Recorded |
| Run! alarm: red strips strike (one click per cell) | `FrontRoomsRunRig.cs`:2611 `RedStrike` | nothing | Silent |
| Run! B pulses leave the entrance | `FrontRoomsRunRig.cs`:2616 `PulseStarted` | nothing | Silent |
| Receding Run! (16 cues: magnets, unlatch, trolley, sweep, whump, seat, mortar...; `runRecede` is off in main, `FrontRoomsLevelProfile.cs`:77) | `FrontRoomsRunRecede.cs`:278 `Cue` | nothing | Silent |

### 7. Screens, TVs, terminals, desk phone, the player's phone

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Title TV and the station TV: loop, 15.7 kHz whine, power on and off | `Dir`:360-367; `ScreenS` | `Screen/TitleTV`, `Whine`, `PowerOn`, `PowerOff`, `[TV]`, `[TV SWITCHES OFF]` | Recorded |
| Station TV heard through doors (S2), ducked under warnings (S3), muted after the terminal (R3) | `ScreenS`; `Dir`:585; `G.Reception`:350 `BeaconMuted` | TitleTV with BeaconGain / BeaconCutoff, `[TV, MUFFLED]` | Recorded |
| Station key take powers the TV off | `FrontRoomsStationDress.cs`:81, :86 (read through `IsPoweredOn`) | `Screen/PowerOff`, `[TV SWITCHES OFF]` | Recorded |
| Office desk CRTs (no sound role) | `FrontRoomsOfficeKit.cs`:1054 `AttachDesk` | no hum, no whine | Silent |
| W7 screen interference, sync tear | `FrontRoomsInterference.cs`:62 `TearBegan` ("sound may listen") | nothing | Silent |
| Office terminal: key accepted | `FrontRoomsTerminalScreen.cs`:63, :422 `TerminalKey` | nothing | Silent |
| Office terminal: refused request | `FrontRoomsTerminalScreen.cs`:61, :421 `TerminalRefused` | nothing ("O-1: no tone in v1") | Silent |
| Office terminal: power-on (switch, POST beep 2.45 s, disk seek 2.55 s) | `FrontRoomsTerminalScreen.cs`:77, :827 `BootSound`, :73 `BootDone` -> `FrontRoomsTerminalSound` | `Screen/TerminalPowerOn`, `Screen/TerminalDisk`; the POST beep is silent | Partial |
| Terminal memo read, floor-plan page, reception sign-in | `FrontRoomsTerminalScreen.cs`:66, :70; `MWRecDesk`:433 `ReceptionSignedInSet` | nothing | Silent |
| Reception cabinet: solenoid unlatch | `MWRecDesk`:143 `CabinetUnlatched` (its comment: sound design is to play it) | nothing | Planned |
| Reception cabinet: swings open, tried while shut | `MWRecDesk`:201, :944 `CabinetOpened`, `CabinetTried` | nothing | Silent |
| Desk phone rings (first-floor encounter, and the RingingPhone anomaly) | `FrontRoomsDeskPhoneRing.cs`:145 `RingBurst`, `AnyRingBurst`; `FrontRoomsAnomalies.RingHeard` is never set by audio (`G.SetPiece` header: "the project has no desk-phone ring yet") | nothing | Silent |
| The guard's phone taken from the desk, its take shot | `MWRecDesk`:855 `LoosePhoneTaken`; `FrontRoomsPhoneTakeShot.cs`:1386 `Beat` | nothing | Silent |
| A CRT shows the player from behind (anomaly) | `FrontRoomsBackFeed.FeedChanged` | nothing | Silent |
| Phone: raise, lower, key press, reader open and close | `FrontRoomsPhone.cs`:242-273 -> `PhoneS`:51-57, :117-155 | `Phone/Raise`, `Lower`, `Key`, `ReadOpen`, `ReadClose` (2D) | Recorded |
| Phone: low-battery tone | `FrontRoomsPhone.LowWarning` -> `PhoneS`:144-147 | `Phone/LowBattery`, `[LOW-BATTERY TONE]` | Recorded |
| Phone: dock, charger hum, unplug | `DockedAt`, `Undocked` -> `PhoneS`:89-105, :148-155 | `Phone/Dock`, `ChargerHum`, `Unplug`, `[CRADLE CLICKS]`, `[CHARGER HUMS]` | Recorded |
| Phone: battery segment lost, died, charge full, charger given | `FrontRoomsPhone.cs`:263, :266, :271, :274 | nothing | Silent |
| Phone: filed, plan stored, set-aside drag | `FrontRoomsPhone.cs`:257, :275, :276 | nothing | Silent |
| An office chair pushed, rolling, bumping | `FrontRoomsCasterChair.Pushed`, `Bumped` -> `FrontRoomsChairSound` | `Mechanism/Chair/Casters`, `Roll`, `Bump` | Recorded |

### 8. Menus, title, pause, EXAMINE, tutorial, stairwell and floor changes

| Moment | Trigger | Sound now | Status |
|---|---|---|---|
| Title screen | `FrontRoomsRoomStream.cs`:2669 (legacy sound gated off); `Music/Title` has no stems | room hum and air only. Music event exists, empty | Planned |
| Title rooms connect (stream rooms) | `FrontRoomsRoomStream.TitleRooms.cs`:1067 `TitleRoomConnected` | nothing (the doors sound) | Silent |
| Menus, settings rows, restart, return to title | `FrontRoomsSettingsMenu.cs`:151, `FrontRoomsDesktopSettingsView.cs`:3038-3040, `FrontRoomsTouchControls.cs`:158-168 | nothing | Silent |
| Volume or mute setting | no volume control exists (grep of `FrontRoomsSettings*`, `FrontRoomsSettingsMenu`, `FrontRoomsDesktopSettingsView`: only the word VOLUMETRIC) | none | Silent |
| Pause | `G`:5415 `Paused` -> `Dir`:1017-1030 | SFX, AMB, Music, Subjective pause and resume | Mix |
| EXAMINE close-up, phone reader hold | `G`:3020, :3033 `Inspecting`; `G.Phone`:182, :246 `ReaderHolding` -> `Dir`:1052-1094 | Foley, Mechanism, Music, Subjective pause; Relay -6 dB, AMB -10 dB | Mix |
| Inside the stairwell (safe zone) | `Dir`:641-642, :1236-1264 | Zone Stair reverb, Metal steps, `NorthDoorLeak`, `NorthDoorWhistle`, one `FarDoorSlam` (`[FAR DOOR SLAMS]`), Tension floor | Recorded |
| Floor change: seal, change, new floor | `G`:2219 `FloorChanged`; `G`:2033-2076 sealing and blackout | no cue of its own; the EXIT door and (C22 only) the north door sound | Partial |
| Rule learned, flash lines, new record | `FrontRoomsCodex.cs`:60 `Learned`, :299 `NewRecord` | nothing | Silent |
| Distant building sounds (pipes, vents, far doors, far phones) | no event or ambience one-shot exists | nothing | Silent |

COUNTS {'Recorded': 68, 'Partial': 12, 'Silent': 37, 'Synth': 4, 'Planned': 3, 'Mix': 2} 126
DEC rows 15
1. Player: movement, climb, stamina, keys, caught {'Recorded': 7, 'Partial': 4, 'Silent': 3}
2. Hiding (closet and desk) ★ December {'Recorded': 8, 'Silent': 3}
3. Doors (map doors, title doors, EXIT, broken doors) {'Recorded': 15, 'Silent': 3, 'Partial': 2}
4. Windows and glass {'Synth': 2, 'Recorded': 5, 'Silent': 2}
5. The Relay {'Silent': 5, 'Recorded': 17, 'Synth': 2, 'Partial': 3, 'Planned': 1}
6. Lamps, lighting and Run! rooms {'Recorded': 9, 'Partial': 2, 'Silent': 4}
7. Screens, TVs, terminals, desk phone, the player's phone {'Recorded': 6, 'Silent': 12, 'Planned': 1}
8. Menus, title, pause, EXAMINE, tutorial, stairwell and floor changes {'Planned': 1, 'Silent': 5, 'Mix': 2, 'Recorded': 1, 'Partial': 1}

## Counts

133 moments: 81 Recorded, 11 Partial, 32 Silent (8 of them by design or behind an off profile flag), 3 Synth, 3 Planned, 3 Mix. The December package added 15 rows, all bound and Recorded; 2026-12-20 (the wardrobe, Red's mix) added one row and changed eight; 2026-12-20 (chairs, the pull-out, the black and white, the caught TV's channel) added five rows and changed one.

| Area | Rec. | Part. | Sil. | Synth | Plan. | Mix |
|---|---|---|---|---|---|---|
| 1 Player | 11 | 2 | 2 | 0 | 0 | 0 |
| 2 Hiding | 9 | 0 | 3 | 0 | 0 | 0 |
| 3 Doors | 15 | 2 | 3 | 0 | 0 | 0 |
| 4 Windows | 5 | 0 | 2 | 2 | 0 | 0 |
| 5 Relay | 24 | 3 | 2 | 1 | 1 | 0 |
| 6 Lamps and Run! | 9 | 2 | 4 | 0 | 0 | 0 |
| 7 Screens and phones | 7 | 1 | 11 | 0 | 1 | 0 |
| 8 Menus and flow | 1 | 1 | 5 | 0 | 1 | 3 |

## What changed since 2026-10-22

- Bound since then (were Silent): the key-unlock beats (`Lock/*`), the broken-door try (`Door/BrokenGrind`), the stairwell door set (`NorthOpen`, `ExitCloser`, `ExitClose`), the EXIT chain and padlock cues, Relay v2's lock-on, panel tick, hum return and door verbs.
- Recorded since then (were Synth): breath and heartbeat.
- Still Synth: `Relay/Clicks`, `Window/Stress`, `Subjective/Tinnitus`. Still unused: `FixtureKind.Pop`. `Door/Swing` stays empty by design.
- The game still posts its own desk caption beside the audio layer's, and the two merge. A closet's words come from `FrontRoomsHideSound` alone: `[CLOSET DOOR CLICKS SHUT]`. `[BOXES SHIFT]` shows only for a storage corner with no closet.

## Ranked gaps

Closed on 2026-12-20 (Red's mix): P1 4 (the catch), P1 11 (the Relay at a door frame and under the ceiling), the hum of P1 3, the power-on of P1 6 (its beep and the key clicks are still open), and the listening of P0 2.

### P0 (hurts play or fairness)

1. **The desk phone's bell.** A 1990 key-system desk phone ringing (two seconds of bell, four of silence) with the handset buzzing in its cradle, from the phone, loud enough to carry across the reception glass; the handset lifting when the Relay "answers". Bind `FrontRoomsDeskPhoneRing.AnyRingBurst` and set `FrontRoomsAnomalies.RingHeard`. It is the first-floor set piece's turn cue and the RingingPhone anomaly's only audible sign.
2. **The Relay's hand on a door** (`RelayDoorOpened`, `RelayDoorPushed`, not bound; `DoorWalled` is bound: `Relay/DoorLean`): a heavier, slower lever press and latch release than the player's, then a slow one-second push; a short shoulder push through an ajar leaf; while it listens at a wall door, one weight-settling footfall and wood creaking under a hand. It is what a hider behind a door hears. Check first which hinge cues already play for its opens.

### P1 (hurts polish)

1. No volume or mute setting anywhere (master, music, effects): a mix control, not a sound.
2. The walkable-stair far door (`StairFarDoorMoved`, `StairFarDoorLatched`, on in Level 0) has no subscriber: a binding job with the steel sounds that exist.
3. The four placeholders: the Relay's hum (a big laminated transformer or ballast coil with a sub-harmonic), the alarm-panel ticks (dry exchange-relay armatures), the window stress loop (a pane flexing under a palm, glazing rubber stick-slip, glass ticks), the tinnitus tone.
4. The catch: a heavy body impact with a cloth grab and a short sub thud under the cut, before the ring.
5. Hiding from inside: a low-passed, ducked room while hidden, cloth and breath close; `HideCheckEnded` plays nothing (steps receding, or the leaf pulled to again).
6. Office terminals: a key click per key, a soft dry thunk for a refused request (no tone), power-on (degauss thump, relay clunk, POST beep at 2.45 s, disk seek at 2.55 s).
7. The reception cabinet: the solenoid clack (`CabinetUnlatched`), a steel door swinging open on keys hanging from hooks, the locked door tried.
8. Glass on the floor: a small crunch per step on glass (`FrontRoomsGlassDebris.IsGlassAt` exists), shard ticks from `ShardImpact` (muffled on carpet) and the teeth snapping; hands on the sill for the climb.
9. Run! rooms: a battery-relay click as each red strip strikes (`RedStrike`), a low contactor-and-hum pulse per B pulse (`PulseStarted`); 16 more cues if the receding Run! is turned on.
10. Territory shed: ballast ticks and hum dropping out along a circuit, a contactor thunk, the emergency units' relay click and hum; the unused tube `Pop` and a dying-starter stutter for failing tubes.
11. The Relay's body: steel and cable scraping a door jamb (`Squeeze`), a dull drag on ceiling tile or conduit (`CeilingBrush`), both under the steps' path-gain and muffle rules so they never say "near" through walls.
12. The phone's loose ends: the guard's phone lifted from a laminate desk and pocketed, a dull thump and power-down click for a lost segment and a dead phone (never a beep), a small click at full charge.
13. Door odds and ends: a leaf held against the Relay creaking under load, a thrown door stopped by the player, the reception door refusing a key (key on brass).
14. (Closed 2026-12-20, code .40.) Office chairs (游戏视觉's caster component, contract sent 2026-12-19): casters rolling on carpet, the casters' swivel clatter, bumps into steel desks, walls and chairs, and the Relay's shove (`[CHAIR SHOVED ASIDE]`).

### P2 (nice to have)

Distant building sounds (a far HVAC thump, pipe ticks, a far door, a far phone); desk CRTs' mains hum and 15.7 kHz whine within a metre; the W7 interference tear; the rear-view CRT's hum; menu and settings clicks; a paper rustle when a rule is learned; a player scrape along a wall or a bump on a desk; the title music (`Music/Title` is empty); a map-door swing bed if Red ever wants one; a floor-change seal cue; a first-hide cue.

## Candidates in progress

The gap round (Red, 12-19) downloads CC0 candidates for these gaps from the sources used before (Freesound, BigSoundBank) into `~/FrontRoomsSoundWork/downloads/gap_round/` and measures them silently; Red picks in a listening page. Nothing from it is in the banks until a pick is built and lands.
