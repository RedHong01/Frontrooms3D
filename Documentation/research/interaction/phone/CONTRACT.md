# Player phone · the core contract for peers

*交互设计 (line `interaction`, account E, local_8cbd5f41), 2026-12-03. For 关卡设计, 游戏视觉, 叙事设计, 教程设计, 设置菜单与画质预设, 平面视觉 · 信息设计 and 声音设计. The design is 系统设计's spec `Documentation/system_design/player_phone.md` (Red 2026-12-03 "全部按推荐", A64–A73); this file fixes only the code surface between the lines. Status: **LANDED in main 2026-12-03 23:05**, `RoomDark` 23:12 (LANDINGS.md); the screen's graphics are placeholders until 平面视觉 · 信息设计's look lands. Research and the reasons: `20_design.md` in this folder (§1 D1–D8; §4 D9–D18 for what was settled while building, D19 for what the review changed before landing).*

Red, 2026-12-03, in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行".

## 1. Where it lives and how it starts

- Files (rule 3, 交互设计's):
  - `Assets/Scripts/Input/Phone/`:
    - `FrontRoomsPhone.cs`: state, battery, dock, events, and the calls in §4.
    - `FrontRoomsPhoneHost.cs`: runs the phone in a map run (the raise input, the battery tick, the walk-away grab, the phone's own room tracking).
    - `FrontRoomsPhoneRecords.cs`: the phone's memory.
    - `FrontRoomsPhoneView.cs`: the screen UI, the reader, the settings preview, the docked screen.
    - `FrontRoomsPhoneMapGraphic.cs`: the plan drawing.
    - `FrontRoomsPhoneSprites.cs`: the placeholder sprites.
    - `FrontRoomsPhoneSettings.cs`.
  - `Assets/Scripts/Input/FrontRoomsInput.cs`: the Phone action; `PhoneDown` and `PhoneHeld` in the frame; `RawFrame()`; and the world lock in `ReadFrame()` while `FrontRoomsPhone.LocksWorld` and the run is `Live`.
  - Touch:
    - `FrontRoomsTouchLayout.cs`: `PhoneButtonCenter`, its radius and hit radius.
    - `FrontRoomsTouchControls.cs`: the PHONE button, fingers on the phone, BACK in USE's place.
    - `FrontRoomsTouchControlsView.cs`: draws them.
  - The editor test `Assets/Editor/Input/FrontRoomsKeyBindingTests.cs`: Tab, RB and View are PHONE's.
  - Global namespace. The map types are `FrontRooms.Map.GridCoord` and `EdgeKind` as they are.
- **It is off until 关卡设计's binding turns it on.** `FrontRoomsPhone.Enabled` starts false, and the binding's `Bind()` sets it true. Alone, the phone would rise and drain but could never be charged, docked or filed (20_design D19).
- Then it hosts itself. `FrontRooms3DGame.MapRunStarted` makes it (charge = `StartCharge01`, memory empty, lowered) and `MapRunEnded` removes it.
  - It listens to `Paused`, `Inspecting`, `FloorChanged`, and to the Relay's `Caught`. `Caught` is used only to stop and lower the phone at the catch; nothing else of the Relay is read, ever.
  - A run's start and end clear it: queued events drop and `Lift` is 0.
  - Off switch for tests: `-phoneOff` on desktop, or `FrontRoomsPhone.Enabled = false` before the run starts.
- Nothing in it reads, shows or varies with the Relay (rule 11, A69/A70/A72/A73).

## 2. State (read only, every frame)

| Member | Meaning |
|---|---|
| `bool Exists`, `bool Active` | This build has the phone. A run has it now. |
| `FrontRoomsPhone.Pose Current` | `Away` (lowered), `Raising` (0.35 s), `Up`, `Docked` |
| `bool Raised` | `Raising` or `Up`: hands on the phone (slow walk, no run, no USE in the world) |
| `bool LocksWorld` | `Raised` or `ReaderOpen`. While it is true and the run is `Live`, `FrontRoomsInput.ReadFrame()` gives the world the slow walk only: no USE, run or close-up; the look stays. A pause or a close-up entered with the phone up keeps its whole input (its USE and BACK exits); the reader's hold is not a close-up, so the lock stays while reading. |
| `float Lift` | 0..1, the eased pose the layer stands at; 游戏视觉's body uses it as it is. It rises over 0.35 s and falls to 0 in 0.15 s (the player is free at once). The layer stands (1 − `Lift`) × its travel low. It is 0 after the run ends. |
| `bool Docked`, `bool HasCharger`, `bool Dead` | In the cradle; the charging set taken; the charge is 0 (screen dark, memory kept). |
| `bool CanDock` | The charger is taken, the phone is lowered and not docked, and the run is live. Show an outlet's dock prompt only while this is true. |
| `float Charge01`, `int Segments`, `float SecondsLeft` | 0..1; lit segments 0..8 (`ceil(Charge01 * 8)`); raised seconds left (`Charge01 * 240`). |
| `bool Charging` | Docked and below full. |
| `int SegmentsShown` | What the docked screen shows now: the stored segments, and while charging the ones above them fill in turn (steps of 0.3 s). Equals `Segments` otherwise, and with `FrontRoomsPhoneSettings.MotionOff`. |
| `bool LowBatteryShown` | `LOW BATTERY` is on the status line: from the warning until the phone is docked. |
| `bool RechargeShown` | `RECHARGE` is on the status line: raised, in the last 5 raised seconds. |
| `FrontRoomsPhonePage Showing` | `Map`, `Notes` or `Documents`. |
| `bool ReaderOpen` | A document is open full-screen: **the world must be held** (§4, 关卡设计). |
| `bool PointerActive` | The desktop pointer is on the phone (right mouse button held): the look is frozen. |
| `bool BackOffered` | The phone has something for BACK (the reader, an armed stamp). Touch shows BACK in USE's place. |
| `bool Live` | The run is live for the phone: a map run, not paused, not in a close-up, not caught. |
| `Vector3 DockPoint, DockNormal` | Where the cradle sits (world), while `Docked`. |
| `Rect ScreenRect`, `Rect BodyRect` | Where the raised phone's screen and whole body draw, in screen pixels, bottom-left origin (at `Lift` 1). ScreenRect keeps 3 : 4. When the 19 columns need more width, the phone grows taller (closer to the eye) instead of wider. It is wider than 3 : 4 only where the safe height caps it: an iPhone in landscape (about 1.1 at 100 %, wider at larger text) and an iPad at 200 % (about 0.83). With 游戏视觉's body (`DrawBezel` false), BodyRect is that body's box: the screen plus 0.2145 × its height on each side, from the frame bottom up to the antenna knob, which stands 0.430 × the screen height above the screen. It stays within the safe height: at the largest text the screen keeps no less than the status line, one line and the soft keys. |

## 3. Events

Static C# events on `FrontRoomsPhone`. Game code only posts audio events. A70's noise numbers are 关卡设计's to post. The names are stable from this landing on; 声音设计 binds to them.

| Event | When | Relay (A70, 关卡设计 posts) | Sound (声音设计) |
|---|---|---|---|
| `RaiseStarted` | A raise begins. | silent | raise rustle (cosmetic) |
| `Lowered` | The phone is lowered (also on the catch and at run end). | silent | lower (cosmetic) |
| `SegmentLost(int left)` | A segment goes out while raised. | silent | none |
| `LowWarning` | The charge enters the last segment (≤ 12.5 %), once per crossing. | **6 m, +1 Attention** | One beep. The view flickers the backlight once (a steady dim with reduce flashing). |
| `Died` | The charge reaches 0. | silent, triggers nothing | none (the screen goes dark) |
| `DockedAt(Vector3 point, Vector3 normal)` | The cradle is in and the phone is in. 关卡设计 posts the note condition `dock` from it. | **click 3 m, +1**; **hum 3 m, 0** until `Undocked` | click, hum loop |
| `Undocked(bool walkedAway)` | Grabbed by input, or by walking more than 2.7 m from `DockPoint`. | silent | unplug |
| `ChargeFull` | It reaches 100 % while docked. | silent | none |
| `ReaderChanged(bool open)` | A document opens or closes full-screen. | — | page (cosmetic) |
| `ScreenChanged(FrontRoomsPhonePage s)` | Map, Notes or Documents shown. `RaiseOnMap` also posts it when the Map was already showing. | silent | key click (cosmetic) |
| `ChargerGiven`, `PlanStored(int floor)`, `Filed(string id)` | For 教程设计's beats. | — | — |

The dock event is `DockedAt`, not `Docked` as this file first said. C# does not allow an event and the `Docked` state in one class under the same name.

## 4. Calls the hosts make

**关卡设计 (map data, outlets, the set, the noises, the reading pause):**

- **The charger and the start charge.**
  - Call `FrontRoomsPhone.GiveCharger()` when the charging set is taken. It is a pick-up, so the phone is lowered then.
  - `StartCharge01` defaults to **.4375**: 105 raised seconds, three and a half segments (A75, as you set it on 12-03). Set it before the run starts if it changes.
- **Outlets.**
  - Show the dock prompt on an aimed outlet within `Reach` only while `FrontRoomsPhone.CanDock`.
  - On USE call `FrontRoomsPhone.Dock(point, normal)`. The point is the receptacle's face centre and the normal points out of the wall. It returns false when it cannot dock now.
  - While `Docked`, the docked phone is a USE target "TAKE PHONE": USE calls `FrontRoomsPhone.Grab()`.
  - The phone key also grabs (and raises), and walking away grabs on its own.
  - Put `FrontRoomsPhoneView.DockedScreen` on the docked handset's screen (§4, 游戏视觉).
- **While `LocksWorld`, offer no USE target and no prompt.** The input layer already withholds USE from the world while the phone is up (`FrontRoomsInput.ReadFrame().UseDown` is false; the phone reads `RawFrame()`). Two things are yours to do in the game file:
  - hide the world's USE prompt;
  - lift the captions above `BodyRect` while `Raised`.
- **The reading pause.**
  - While `ReaderOpen`, hold the world as a reading close-up does (doors, Relay, timers).
  - Set `FrontRoomsPhone.HostHoldsWorld = true` once your pause does this. Until then the phone holds the world itself with `Time.timeScale` 0.
  - While `HostHoldsWorld`, the pause input (Esc, Start) is the reader's BACK, as a close-up's Esc exits: your game hands it to the page (C6). Without that hold the game's own pause takes it and the page waits under the pause.
  - The phone stops its own drain either way.
- **The reader's gate.**
  - `FrontRoomsPhone.ReaderMayOpen` is a `Func<bool>`. When it is set, it alone decides whether a memo or page opens; false shows `STAND STILL TO READ` for 1.5 s. Your `FrontRoomsPhoneLink.ReaderMayOpen` goes here.
  - When it is null, the phone uses its own check: no move input and under 0.35 m/s.
  - An exception in it is logged, and the phone's own check decides.
- **Raise from code: `FrontRoomsPhone.RaiseOnMap(int floor)`.** This is 教程设计's PH3, the PHONE chip of a stored plan's close-up.
  - Call it as the plan close-up shuts. While the phone is down the close-up sees the raise press in `FrontRoomsInput.ReadFrame().PhoneDown`, so the chip can follow the same key.
  - It closes an open reader, raises the phone (out of the cradle when docked) and shows the Map at that floor.
  - It posts `ScreenChanged(Map)`.
  - In HOLD it stays up until the raise input is pressed again.
- **Memory** (`FrontRoomsPhone.Records`): kept at zero charge, per floor, reset each run.
  - `StorePlan(FrontRoomsPhonePlan p)`: on reading an evacuation plan (the first-room read, the lost-player sheet, a stairwell copy).
    - The fields are arrays:
      - `p.floor`;
      - `p.cells`: what the paper shows, as `FrontRoomsPhoneCell { GridCoord cell, room; EdgeKind east, north, west, south; }`;
      - `p.route`: the printed red route, cells in order;
      - `p.routeContinues`: the route runs on past the paper (an arrowhead at its end);
      - `p.exits`;
      - `p.stairs`;
      - `p.youAreHere` (with `p.hasYouAreHere`);
      - `p.source` (log text).
    - Papers gather. What a paper does not show (null or an empty array) leaves what earlier papers showed: a landing copy, a schematic, sends only YOU ARE HERE and STAIR A.
      - Cells gather.
      - Exits and stairs gather.
      - The route, and whether it runs on, is the latest paper's that prints one.
      - YOU ARE HERE is the latest paper's that marks one.
    - The plan's cells stay under anything walked and come back when a walked cell is dropped.
  - `EnterRoom(int floor, GridCoord room, string name, FrontRoomsPhoneCell[] cells)`: the player stepped into a room (room = the zone id, or what you call a room; `name` = a signed English room word, drawn through the language tables). It sets the current room, the walked rooms and the trail.
    - Your first call ends the phone's own tracking: what it walked is dropped and the plan's copy returns.
    - With `cells`, the room is replaced: its walked cells that are not in the array are dropped, so a room can be re-cut.
    - With null, the room stays as last given.
  - `AddMark(int floor, FrontRoomsPhoneMark kind, GridCoord cell)`: only for things the player saw.
    - `LockedDoor` (tried), `Exit` (seen) and `StairDoor` (seen) take the **cell**.
    - `Station` and `DocumentSource` (the room a read memo or page came from) take the **room**, by the id `EnterRoom` gives it. The phone knows the room, never the spot, so the glyph stands in the room's middle, drawn once the room is known. A read plan drawn to scale that shows the station counts as seen.
- **Floors** follow `FrontRooms3DGame.FloorChanged` by themselves. Each raise opens the Map on the current floor; browsing other floors lasts while the phone is up.
- **The room's darkness: `FrontRoomsPhone.RoomDark`** (your `SetRoomDark`, 12-03). Set it at every room entry, dock and undock, and on a lamp mode change: true when the room the phone is in (the player's, or the dock's while docked) is dark by its lamps' modes.
  - It is one value for the phone. 平面视觉 · 信息设计's looks A and B read it (PHONE_SCREEN_SPEC.md §2.2); the placeholder screen does not.
  - It is false after a run ends. It is not cleared at a run's start, so a first entry sent before the phone's host begins still holds.

**叙事设计, and whoever files a read (关卡设计's close-up exit, 游戏视觉's terminal):**

- **Filing a read: `Records.FileDocument(FrontRoomsPhoneDocument d)`.** The fields:
  - `id`: stable. A second filing of the same id only refreshes the document.
  - `kind`: `Plan`, `Memo` or `Terminal`.
  - `title`, `body`, `floor`, `room`.
  - `roomName`: one of 叙事设计's signed English words (97 §3.1): SECURITY DESK, STAIR A, LANDING, OFFICE, ROOM, CORRIDOR, HALL, POOL. The phone stores the English word and draws it through `FrontRoomsLanguage.T`, so it follows the language setting.
  - `note`: one line for Notes, or null.
  - `noteUse`: the condition that strikes the note, for example `key:stair:2`, `stairdoor:2`, `dock`.
  - The same `note` text on the same floor is listed once in Notes: the first filing. The others carry `NoteRepeats`.
  - A row is struck when any copy's use has happened.
  - Nothing is cut with "…": titles, notes and the floor and room line wrap in full, and the reader's title scrolls with its page.
- **`Records.Happened(string condition)`.** It strikes every note whose `noteUse` matches (case ignored).
  - It is remembered for the run, so a note filed later whose use already happened is filed struck.
  - `Records.HasHappened(condition)` and `Records.NoteStruck(d)` read it.
  - Every condition has one poster: 关卡设计's map posts them all, `dock` included (from `DockedAt`; 教程设计 12-03).
- **Phone events (A73): `FrontRoomsPhone.PlayEvent(FrontRoomsPhoneEvent e, float seconds, string text)`.**
  - When each event plays:
    - `DateWrong` while the phone is up;
    - `PlanGarbled` while the Map shows;
    - `ForeignNote` while Notes shows.
  - None plays with the reader open or the screen dead, or without a run: a call while `Active` is false does nothing, and queued events drop when a run begins or ends.
  - An event waits up to 20 s for its page, then lapses. It never switches pages.
  - It ends when its time is up, or when the phone is lowered, the reader opens, the page changes or the screen dies.
  - It is silent: no sound and no noise. Nothing about it is tied to the Relay; when to call it is yours (97 §6).
  - `DateWrong`'s `text` replaces the date on the status line as written: `MM-DD-YY`, optionally followed by a space and a time ("12-03-90 2:00 AM"). Where the whole text does not fit, the time goes first and the date stays; a date that still does not fit leaves the line with what follows it (the order below).
  - `PlanGarbled` keeps one garble for the whole event, so the wrong picture stands still.
- **The status line's words** (signed in 97 §3), in priority order; what does not fit drops from the end:
  1. `RECHARGE`;
  2. a `DateWrong` date;
  3. `LOW BATTERY`;
  4. today's date from the game clock (`FrontRoomsTerminalContent.Now`, so `ClockOverride` sets it) as `MM-DD-90`; 29 February shows as 02-28, since 1990 had none;
  5. `NO SVC` (fixed).

  There is no time of day (20_design D9).

**教程设计 (`research/tutorial/40_phone_teaching.md`):**

| Item | What the phone gives |
|---|---|
| PH3 | `RaiseOnMap(floor)` (above) |
| PH4 a | `LowBatteryShown` |
| PH4 b and PH7 | the docked screen, `FrontRoomsPhoneView.DockedScreen` (below) |
| PH4 c | `RechargeShown` |
| PH4 d | taken off this list by 教程设计 (12-03): 关卡设计 posts `dock`; the phone gives the `DockedAt`, `ChargerGiven`, `PlanStored` and `Filed` events |
| PH5 | the touch button reads `PHONE` |

**游戏视觉 (the device, A74, and the view around it):**

- Read `Lift`, `Current`, `Dead`, `Segments`, `SegmentsShown`, `LowWarning`, `DockPoint` and `DockNormal`.
- The screen content is drawn by 交互设计 in screen space at `ScreenRect`: a fixed size at the bottom centre that never shrinks with the field of view.
- Proposal (§14 of the spec, yours and ours): the 3D body is yours and frames `ScreenRect`. Set `FrontRoomsPhoneView.DrawBezel = false` once it does; until then a flat placeholder bezel draws.
- If you want the screen in-world instead, `FrontRoomsPhoneView.Target` takes a `RenderTexture` and the UI draws into it at the same layout.
- **Registration with your body.**
  - With `DrawBezel` false, the layer slides (1 − `Lift`) × (ScreenRect.yMax + 0.430 × ScreenRect.height), your BodyTop, so the two move in register.
  - The layer follows `DrawBezel` whenever it flips.
  - The settings preview always draws the 2D placeholder body.
- **Ink only while your body is in** (your ask A of 12-03, inside 系统设计's 21:26 division: the body, the LCD and backlight in 3D, glare and scanlines are yours). With `DrawBezel` false:
  - the layer leaves out its LCD field, scanlines, glare, the warning dim and the dead fill;
  - it draws the ink alone at 92 %;
  - it draws nothing while `Dead`.
  Inverse annunciators, rows and the zoom buttons keep their lit face on an ink block. Your panel does the backlight, the dot grid, the glass, lit / low / dead and the low warning, with the phone's switches:
  - `FrontRoomsPhoneSettings.EffectsOff`: REDUCE SCREEN EFFECTS alone (scanlines and glare off). REDUCE FLASHING alone keeps them (20_design D19).
  - `WarningSteady`: the low warning is one smooth dim, not a flicker.
  - `MotionOff`: either switch; motion such as the charging fill stands still.
- **The names are yours:** your in-world panel (`FrontRoomsPhoneLcd` in your 12-03 message), `FrontRoomsPhoneCharger`, `FrontRoomsPhoneBody` and the PhoneLCD shaders. The phone's page enum is `FrontRoomsPhonePage`: it was `FrontRoomsPhoneScreen` until this landing, so that name is free too.
- **The docked handset's screen: `FrontRoomsPhoneView.DockedScreen`.**
  - A `Texture2D`, 48 × 80, point filtered: a backlit LCD with one big battery and no words, readable from standing height.
  - It shows the stored segments. While charging, the segments above them fill in turn and start again; with REDUCE SCREEN EFFECTS or REDUCE FLASHING (`MotionOff`) they stand still and the one being filled shows in half tone. All eight stay lit at full.
  - It is one texture for the session, redrawn while docked.

**平面视觉 · 信息设计 (the screen's look):**
- Everything `FrontRoomsPhoneView` draws now is a placeholder: the faces, the LCD colours, the map strokes, the stamps, the status line and the docked screen.
- Your layout spec and assets replace it. Where they live and who lands them is agreed in our inboxes.
- `FrontRoomsPhone.RoomDark` is your looks A and B's switch (关卡设计 sets it, above).

**设置菜单与画质预设 (your names from `research/interaction/settings/IA.md` §8.3, kept):**

- **Values.**
  - Your `FrontRoomsSettings` owns the values and `PlayerPrefs`. Push them into the phone at load and on every change with one call: `FrontRoomsPhoneSettings.Set(int textPercent, int sizePercent, bool reduceEffects, bool steadyWarning, bool holdToRaise, bool mapArrow)`. `steadyWarning` is your `PhoneSteadyWarning`.
  - The phone reads only `FrontRoomsPhoneSettings.TextPercent` (100–200), `SizePercent` (80–130), `ReduceEffects`, `SteadyWarning`, `HoldToRaise` and `MapArrow`. The defaults are 100, 100, off, off, off, off.
  - `reduceEffects` alone turns `EffectsOff` on (scanlines, glare). The game's REDUCE FLASHING stills motion (`MotionOff`) and steadies the warning (`WarningSteady`), as before.
  - PHONE MAP ARROW draws the facing arrow at the centre of the room the player is in: the phone knows the room, never the spot (97).
  - 100 % text is the XAG 101 body height measured on the player's screen (`Screen.dpi` ÷ the UIKit scale on iPhone and iPad, 18 px at 1080 on desktop), independent of PHONE SIZE. PHONE TEXT SIZE does not zoom the map: its cells stay at the 100 % size times the map's own zoom (IA §8.2).
- **PHONE SIZE's end.**
  - `FrontRoomsPhoneView.LargestSizePercent` is the largest PHONE SIZE step (80, 90, 100, 115, 130) that still makes the phone taller on this screen at the current text size. `LargestSizePercentFor(textPercent)` gives it for any text size.
  - End the slider there and keep the stored value. The view caps the phone either way.
  - At large text, where the 19 columns already set the phone's height, no step may grow it. `LargestSizePercent` is then 80: grey the row there, or say it is set by PHONE TEXT SIZE.
  - It works on the title screen.
- **Words.** Everything the phone draws goes through `FrontRoomsLanguage.T` by its English key, room words included.
  - The map's KEY stamp uses the row `KEY (door key)` (your rule of 12-03); English shows `KEY`. The plain `KEY` row stays the key map's keyboard key.
  - Rows missing from the tables at landing (they show in English until added): `UNTITLED`, `NO DOCUMENTS`, `NO NOTES` and `{0} NEW` (through `F`). The preview's words are the run's own plan rows, which the tables have.
  - The soft keys share the width equally. Where a translated word would be cut, they take widths in proportion to their words.
- **Rows and names.**
  - `FrontRoomsPhone.Exists` is true in every build that has the phone; hide your rows when it is false.
  - The raise input's names for RAISE PHONE's words:
    - `FrontRoomsPhone.KeyName` (TAB);
    - `FrontRoomsPhone.PadName` (RB, through the pad families);
    - touch: "the phone button" (it reads `PHONE`).
  - The bindings: `FrontRoomsInput.PhoneKeyPath` (`<Keyboard>/tab`), `PhonePadPath` (`<Gamepad>/rightShoulder`) and `PhonePadSecondPath` (`<Gamepad>/select`).
- **Preview: `FrontRoomsPhoneView.Preview(RectTransform parent, Rect rect)`.**
  - It draws the raised phone at the current settings on a fixed sample: a stored plan on the Map with the facing arrow, and two of the run's own sheets (EVACUATION PLAN · LEVEL 0 at STAIR A, · LEVEL B1 at the LANDING) with their item-4 notes in Notes and Documents. It redraws on a language change.
  - Nothing of the run is read or changed: no drain, noise, input, sound or Relay.
  - `rect`, in `parent`'s local space, stands for the player's whole screen. The screen is scaled into it and the phone stands at its bottom centre, so it keeps its in-game share and PHONE SIZE shows. With the whole screen as `rect`, the phone sits exactly where the game draws it.
  - Nothing opaque is drawn behind it.
  - The three screens take turns every 2.6 s; with reduced motion only the Map shows.
  - A second call replaces the first. `Preview(null, default)` removes it.
  - `Preview(parent, rect, FrontRoomsPhonePage screen)` holds one screen: Notes (the B1 sheet's long note reflows) for PHONE TEXT SIZE, the Map for the other rows.
- **HOLD.** Your proposals are taken:
  - Release lowers at once, also mid-raise.
  - Release never closes the open reader: BACK does, then the phone follows the input.
  - After the settings page the phone is down unless the input is held. A raise from code is dropped there too.
  - On touch the map has + and − buttons, and one finger pans.
- **One change: a press while docked grabs.** While docked, the raise input grabs the phone and raises it (TOGGLE), or raises it while held (HOLD), because a press that does nothing reads as broken. The docked phone's own screen shows its charge, so nobody needs to grab it to look.

## 5. Numbers (start values; the spec's §12)

| Value | Start value |
|---|---|
| Full charge | 240 s raised |
| Segments | 8, of 30 s each |
| Warning | entering the last segment (12.5 %) |
| `RECHARGE` | the last 5 raised seconds |
| Start charge | 43.75 %: 105 s, 3.5 segments (A75, 关卡设计 12-03) |
| Dock | 0→75 % in 18 s, then 75→100 % in 60 s |
| Docked screen | steps every 0.3 s |
| Raise / lower | raise 0.35 s; lowering is instant |
| Walk-away grab | 2.7 m (USE reach 2.4 m + .3) |
| Phone events | wait 20 s |

Drain happens only while raised, never while paused, in a close-up or with the reader open. Charging stops with the world too.

## 6. Input (交互设计's, for reference)

- **Raise and lower:**
  - **Tab** on a keyboard;
  - **RB** (and **View / Select**) on a pad;
  - the **PHONE** button on touch: Ø56 pt with an 80 pt hit area, up and inward of USE (mirrored for left-handed play), shown only in a live run.
- **Mode:** toggle by default, hold in settings. Fixed in the first build: it is not yet on the CONTROLS map, and rebinding comes with 平面视觉's key map.
- **While raised:**
  - the slow gait only, with no run (touch's RUN fades out);
  - USE goes to the phone;
  - the look stays live.
- **Desktop:**
  - 1 / 2 / 3 pick the screen;
  - the wheel zooms the map or steps a list;
  - E opens or places;
  - E, S or a right click goes back from the reader; so does Esc while 关卡设计's reading pause holds the world;
  - holding the right mouse button gives a pointer on the phone.
- **The phone's own keys yield to the player's bindings.** 1 2 3, Q, [ ] and the pad's Y, X and d-pad left and right are free on the key map. A key the player binds to the walk, END RUN, USE or BACK stays that binding's, and the phone's action moves to the key the binding left (USE on X: X places, A cycles the stamps). The soft keys' hints and the reader's BACK hint follow.
- **Pad:** Y for the next screen, the d-pad, A to open or place, B for back (Start too in the reader while the host holds the world), X to stamp.
- **Touch:**
  - touch the phone itself; fingers that start on the phone belong to it;
  - BACK takes USE's place when the phone offers it.
  - The resting finger of a pinch is not a tap; a tap in the look zone does not use the world while the phone locks it.
  - With a keyboard or pad in hand on an iPhone or iPad, a finger on the raised phone keeps that mode (a HOLD phone stays up).

Details: `20_design.md` §1.
