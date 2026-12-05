# Player phone · the core contract for peers

*交互设计 (line `interaction`, account E, local_8cbd5f41; since 12-04 16:17 account B, local_fd71ff98), 2026-12-03. For 关卡设计, 游戏视觉, 叙事设计, 教程设计, 设置菜单与画质预设, 平面视觉 · 信息设计 and 声音设计. The design is 系统设计's spec `Documentation/system_design/player_phone.md` (Red 2026-12-03 "全部按推荐", A64–A73); this file fixes only the code surface between the lines. Status: **LANDED in main 2026-12-03 23:05**, `RoomDark` 23:12, the handheld package 2026-12-04 00:15, the fixed dot grid **LANDED 12-04 08:30**, the key hints beside the phone 12-04 17:18, the double type past the fit 12-04 18:54 (LANDINGS.md): the screen is 平面视觉 · 信息设计's look on 144 × 192 dots, shaded by 游戏视觉's `FrontRooms/PhoneDots`. Research and the reasons: `20_design.md` in this folder (§1 D1–D8; §4 D9–D18 for what was settled while building, D19 for what the review changed before landing, D20 for the handheld package, D21 for the text size past the fit (answered C: the double type), D22 for the fixed dot grid, D23 for two fixes after it, D24 for the room's row giving way and the toast, D25 for the key hints beside the phone, D26 for 游戏视觉's four asks of 12-04 13:53).*

Red, 2026-12-03, in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行".

## 1. Where it lives and how it starts

- Files (rule 3, 交互设计's):
  - `Assets/Scripts/Input/Phone/`:
    - `FrontRoomsPhone.cs`: state, battery, dock, events, and the calls in §4.
    - `FrontRoomsPhoneHost.cs`: runs the phone in a map run (the raise input, the battery tick, the walk-away grab, the phone's own room tracking).
    - `FrontRoomsPhoneRecords.cs`: the phone's memory.
    - `FrontRoomsPhoneView.cs`: the screen layer (one RawImage over the glass, shaded by 游戏视觉's `FrontRooms/PhoneDots`), input, the reader, the settings preview, the docked screen and the strip.
    - `FrontRoomsPhoneScreens.cs`: every page drawn into the dots (the warn bar, Map, Notes, Documents, the reader, the docked screen), and the touch targets from the same layout.
    - `FrontRoomsPhoneCanvas.cs` and `FrontRoomsPhoneCanvas.Type.cs`: the 144 × 192 dot canvas and its type.
    - `FrontRoomsPhoneAssets.cs` and `FrontRoomsPhoneJson.cs`: 平面视觉 · 信息设计's faces and icons, read from `Assets/Resources/Phone/`.
    - `FrontRoomsPhoneMapDots.cs`: the plan in dots.
    - `FrontRoomsPhoneStrip.cs`: the strip (the battery, the date, `NO SVC`).
    - `FrontRoomsPhoneMapGraphic.cs`: the old plan drawing; nothing draws it now (kept in main).
    - `FrontRoomsPhoneSprites.cs`: the placeholder handset's sprites.
    - `FrontRoomsPhoneSettings.cs`.
    - `FrontRoomsPhoneHints.cs`: the key hints beside the raised phone (keyboard and pad), their learned flags, and PHONE HINTS' read and write (§4, 设置菜单).
  - `Assets/Resources/Phone/` (平面视觉 · 信息设计's, landed with the grid): `VisitorFace`, `Faces/<code>` (ja, ko, zh-Hans, zh-Hant), `PhoneIcons`, `PhoneStrip`, `PhoneLegends` and `Phone.json`. Beside them since the double type (20_design D21): `PhoneHyphens.txt`, 叙事设计's phone-only soft hyphens (their 97 §3.5; §4 under their name).
  - `Assets/Scripts/Input/FrontRoomsInput.cs`: the Phone action; `PhoneDown` and `PhoneHeld` in the frame; `RawFrame()`; and the world lock in `ReadFrame()` while `FrontRoomsPhone.LocksWorld` and the run is `Live`.
  - `Assets/Scripts/Input/FrontRoomsPromptBar.cs`, the game's key chips: the hints draw their keys with it (`Role.Paths`; `PixelDensity`, which only the hints set). Every other bar draws as before.
  - Touch:
    - `FrontRoomsTouchLayout.cs`: `PhoneButtonCenter`, its radius and hit radius.
    - `FrontRoomsTouchControls.cs`: the PHONE button, fingers on the phone (the glass itself before PHONE's hit circle), BACK in USE's place.
    - `FrontRoomsTouchControlsView.cs`: draws them.
  - The editor test `Assets/Editor/Input/FrontRoomsKeyBindingTests.cs`: Tab, RB and View are PHONE's.
  - The editor test `Assets/Editor/Input/FrontRoomsPhoneHintsTests.cs` (FrontRooms/Tests/Phone Hints): the hints' flags, words and key chips.
  - The editor test `Assets/Editor/Input/FrontRoomsPhoneHyphensTests.cs` (FrontRooms/Tests/Phone Hyphens): the hyphen list's counts, and its marks breaking a German word.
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
| `bool Raised` | `Raising` or `Up`: hands on the phone (slow walk, no USE in the world). RUN puts it away (A79, §6). |
| `bool LocksWorld` | `Raised` or `ReaderOpen`. While it is true and the run is `Live`, `FrontRoomsInput.ReadFrame()` gives the world the slow walk only: no USE, run or close-up; the look stays. A pause or a close-up entered with the phone up keeps its whole input (its USE and BACK exits); the reader's hold is not a close-up, so the lock stays while reading. A RUN press never meets the lock: the host puts the phone away at the press first, so the run reaches the world in that frame (A79); only a run held into the raise, or refused while winded, is still swallowed. |
| `float Lift` | 0..1, the eased pose the layer stands at; 游戏视觉's body uses it as it is. It rises over 0.35 s and falls to 0 in 0.15 s (the player is free at once). Once 游戏视觉's body has its static `FrontRoomsPhoneBody.ScreenLight` and frames the screen, it holds where it stands for `ScreenOffSeconds` (0.10 s) after `LowerStarted` while their screen goes dark, then falls (A79); a raise inside that hold rises from where the phone stands, not from 0. The layer stands (1 − `Lift`) × its travel low. It is 0 after the run ends. It is set once a frame, early (the phone host's Update, order −480), so an Update at the default order reads this frame's value. |
| `bool Docked`, `bool HasCharger`, `bool Dead` | In the cradle; the charging set taken; the charge is 0 (screen dark, memory kept). |
| `bool CanDock` | The charger is taken, the phone is lowered and not docked, and the run is live. Show an outlet's dock prompt only while this is true. |
| `float Charge01`, `int Segments`, `float SecondsLeft` | 0..1; lit segments 0..8 (`ceil(Charge01 * 8)`); raised seconds left (`Charge01 * 240`). |
| `bool Charging` | Docked and below full. |
| `int SegmentsShown` | Kept for old readers; nothing draws it now. It still counts the old docked chase: the stored segments, and while charging the ones above them in turn every 0.3 s; `Segments` otherwise and with `MotionOff`. The docked screen is `FrontRoomsPhoneView.DockedScreen` (§4, 游戏视觉). |
| `bool LowBatteryShown` | `LOW BATTERY` stands in the warn bar under the strip: from the warning until the phone is docked. Taken from the cradle still in the last segment (a short dock), it is on again at once, with no new `LowWarning` (no flicker, no beep). |
| `bool RechargeShown` | `RECHARGE` takes the warn bar in `LOW BATTERY`'s place: raised, in the last 5 raised seconds. The strip's battery then shows no bar. |
| `FrontRoomsPhonePage Showing` | `Map`, `Notes` or `Documents`. |
| `bool ReaderOpen` | A document is open full-screen: **the world must be held** (§4, 关卡设计). |
| `bool PointerActive` | The desktop pointer is on the phone (right mouse button held): the look is frozen. |
| `bool BackOffered` | The phone has something for BACK (the reader, an armed stamp). Touch shows BACK in USE's place. |
| `bool Live` | The run is live for the phone: a map run, not paused, not in a close-up, not caught. |
| `bool ScreenDark` | The screen shows look B (lit dots on black): PHONE SCREEN DARK, or AUTO while `RoomDark` (the dock room's while docked). LIGHT keeps look A. It is the look peers draw; `RoomDark` stays 关卡设计's input (§4). |
| `Vector3 DockPoint, DockNormal` | Where the cradle sits (world), while `Docked`. |
| `Rect ScreenRect`, `Rect BodyRect` | Where the raised phone's screen and whole body draw, in screen pixels, bottom-left origin (at `Lift` 1). ScreenRect is the glass: 144 × 192 dots of P px each, in whole pixels, so always 3 : 4. It stands at the bottom centre of the safe area (the whole view on a desktop), 2.6 % of the view's height above the safe area's bottom. On a handheld that is the bleed safe area the HUD and the touch layout keep to (`FrontRoomsHandheld.BleedSafeAreaPixels`: iOS's, less a camera band iOS folded in; only the Duo's displays differ), so the glass stands where the touch layout leaves room for it (since 12-04 09:01, 20_design D23). P = max(1, min(P_text, P_fit)): P_text is XAG 101's body height ÷ 9 dots × PHONE TEXT SIZE; P_fit keeps the glass within 85 % of the view's height, the safe height less that gap, and 92 % of the safe width. Past P_fit the glass stops growing: every iPhone held sideways is there at 100 %, and a larger PHONE TEXT SIZE doubles the type on the same glass (§4; 20_design D21). A78's `FrontRoomsPhoneView.HandheldGlassCap` (§4; `None` now) can hold P_fit lower on an iPad and the Duo, the glass still at the bottom centre. On a desktop a CJK screen's P is at least min(2, P_fit), so its half-dots are a pixel or more wherever the glass fits at P 2 (信息设计's N21): at 720p and 100 % its glass is 288 × 384 px, as at 1080p. With 游戏视觉's body (`DrawBezel` false), BodyRect is that body's box by its own rule (`FrontRoomsPhoneBody.Pose`). Its 3 : 4 panel stretches across by at most 1.12 and grows whole to cover the rest, up to 1.6 view heights: it is `min(max(h, w ÷ (0.75 × stretch)), 1.6 × the view's height)` tall, the stretch being the screen's aspect ÷ 0.75 held within 1/1.12 and 1.12. The body reaches 0.60893 × that height × the stretch left of the screen's centre and 0.58929 right, from the frame bottom up to the antenna knob, 0.43036 × the panel's height above the panel: the kit's own bounds (34.1, 33.0 and 24.1 mm round a screen 56 mm tall), each rounded up at the fifth place, and the box's edges rounded outward to whole pixels, so the box always holds your drawn body and your shell never narrows to fit it (your ask of 12-04 13:53). On the grid's 3 : 4 glass the stretch is 1 and the panel is the glass: about 0.22 × its height of shell on each side and the knob 0.43 × its height above it. |

## 3. Events

Static C# events on `FrontRoomsPhone`. Game code only posts audio events. A70's noise numbers are 关卡设计's to post. The names are stable from this landing on; 声音设计 binds to them.

| Event | When | Relay (A70, 关卡设计 posts) | Sound (声音设计) |
|---|---|---|---|
| `RaiseStarted` | A raise begins. | silent | raise rustle (cosmetic) |
| `LowerStarted` | A lower begins: once at the press of every lower (the raise input in TOGGLE or HOLD, a pad, RUN per A79, the catch, run end), in the frame the rules switch, just before `Lowered`. 游戏视觉's body runs the screen's 0.10 s off curve on it (A79, 系统设计's ruling 12-04). | silent | none (the lower's sound stays on `Lowered`, the same frame) |
| `Lowered` | The phone is lowered (also on the catch and at run end). | silent | lower (cosmetic) |
| `SegmentLost(int left)` | A segment goes out while raised. | silent | none |
| `LowWarning` | The charge enters the last segment (≤ 12.5 %), once per crossing. | **6 m, +1 Attention** | One beep. The backlight flickers once, 33 ms and two frames at the least (one steady dim with `WarningSteady`: STEADY WARNING, REDUCE FLASHING or REDUCE SCREEN EFFECTS). 游戏视觉's panel does it under their body, the view's placeholder elsewhere. |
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
  - The docked handset's screen is 游戏视觉's cradle, which reads `FrontRoomsPhoneView.DockedScreen` and `StripTexture` itself (§4, 游戏视觉): nothing to put there.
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
  - 关卡设计's `PhoneChipPressed` calls it as the plan close-up shuts (12-03 23:29). The close-up sees the raise press in `FrontRoomsInput.ReadFrame().PhoneDown`: Tab, RB / View, and on touch the close-up's own PHONE chip.
  - **The touch chip** (`FrontRoomsTouchControls.Button.PhoneChip`, 12-04): a pill reading PHONE at the bottom centre of the close-up's free area, where desktop and pad players read `TAB · PHONE`, level with BACK. It shows while `FrontRooms3DGame.PhoneChipOffered` is true, once the close-up's hint line has been quiet (no text, no fade) for 0.3 s, and not in the full view or with a keyboard or pad in hand. It fades in with the hints and takes a press only after 0.25 s; the press arrives as `PhoneDown` on release, like every touch button. Its touch area runs 12 pt past its sides and down to the frame's bottom, so a near miss is neither the hidden stick's pull-back nor the full view.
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
    - `LockedDoor` (tried), `Exit` (seen) and `StairDoor` (seen) take the **cell**; a lock's is the cell in front of its door on the side it was tried from (your `PhoneLockCell`), never the door's edge. The icon stands on that cell at once, before its room is known, and the map's pan reaches it. Two kinds on one cell stand side by side (a locked EXIT). A seen `Exit` or `StairDoor` within one cell of a read plan's exit or stair glyph is not drawn again. A room's row (its station and document marks, the stamps, the facing arrow) gives way to a cell's icon and to a plan glyph: where the row on its room's centre would touch one, it moves by half cells to the nearest place in its room that touches none (信息设计's §7.4, 20_design D24). Where no place clears them all, it takes the nearest place that touches nothing on another room's cells, or failing that the centre, and its own room's icons that it touches join it, after its marks and before its stamps. The cells' icons draw first and the rooms' rows over them, so no cell's icon covers the arrow or a stamp.
    - `Station` and `DocumentSource` (the room a read memo or page came from) take the **room**, by the id `EnterRoom` gives it. The phone knows the room, never the spot, so the glyph stands in the room's row, on the room's middle unless the row gives way (above), drawn once the room is known. A read plan drawn to scale that shows the station counts as seen.
- **Floors** follow `FrontRooms3DGame.FloorChanged` by themselves. Each raise opens the Map on the current floor; browsing other floors lasts while the phone is up.
- **The room's darkness: `FrontRoomsPhone.RoomDark`** (your `SetRoomDark`, 12-03). Set it at every room entry, dock and undock, and on a lamp mode change: true when the room the phone is in (the player's, or the dock's while docked) is dark by its lamps' modes.
  - It is one value for the phone. Under PHONE SCREEN AUTO it picks 平面视觉 · 信息设计's look (PHONE_SCREEN_SPEC.md §2.2) through `FrontRoomsPhone.ScreenDark`: look B while it is true. LIGHT and DARK hold one look in every room.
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
  - Nothing is cut with "…": titles, notes and the floor and room line wrap in full. The reader's head (the title, the floor and room) stays at the top while the page scrolls under it; in double type (LARGE: 20_design D21) it scrolls away with the page, as 信息设计's spec §3.4 has it. The Documents list leaves off a title's last part when it is the floor the page was found on (EVACUATION PLAN · LEVEL 0 found on LEVEL 0 lists as EVACUATION PLAN); the reader shows the whole title.
  - **Long words** (your 97 §3.5): your phone-only list ships as `Assets/Resources/Phone/PhoneHyphens.txt`, your block byte for byte, since the double type (20_design D21). In de, es, fr, pt-BR and ru the phone marks a word the list holds where that word is longer than its line, at either type scale, and breaks it there; a word the list lacks breaks as before (at its own hyphen, else before the line's last column, a hyphen added). The words are yours: change them by a CLAIM, as we said at 12-04 14:35. Its Editor test counts the list (5 languages, 87 words, 114 marks today), so tell us in the same go and we move the test's numbers. Keep U+00AD out of the language tables and the memo sets: the close-up's TEXT panel, the settings LANGUAGE preview and the OFFICE MEMO terminal would draw it.
  - **CJK line ends** (信息设计's spec §5.3, since 12-04 20:50): in ja, zh-Hans and zh-Hant a character no line may start with (。，、）」』 and the like, ー, the small kana) takes the character before it down to the next line instead of hanging past the column. Nothing in your words needs to change.
- **`Records.Happened(string condition)`.** It strikes every note whose `noteUse` matches (case ignored).
  - It is remembered for the run, so a note filed later whose use already happened is filed struck.
  - `Records.HasHappened(condition)` and `Records.NoteStruck(d)` read it.
  - Every condition has one poster: 关卡设计's map posts them all, `dock` included (from `DockedAt`; 教程设计 12-03).
- **`Records.DocumentsVersion`** goes up only when the documents change: a filing or refresh, a use that strikes a note, an opening, a clear. Notes and Documents redraw on it. `Records.Version` still goes up on every change, walked cells and rooms included; the map and the reader use it.
- **Phone events (A73): `FrontRoomsPhone.PlayEvent(FrontRoomsPhoneEvent e, float seconds, string text)`.**
  - When each event plays:
    - `DateWrong` while the phone is up;
    - `PlanGarbled` while the Map shows;
    - `ForeignNote` while Notes shows.
  - None plays with the reader open or the screen dead, or without a run: a call while `Active` is false does nothing, and queued events drop when a run begins or ends.
  - An event waits up to 20 s for its page, then lapses. It never switches pages.
  - It ends when its time is up, or when the phone is lowered, the reader opens, the page changes or the screen dies.
  - It is silent: no sound and no noise. Nothing about it is tied to the Relay; when to call it is yours (97 §6).
  - `DateWrong`'s `text` replaces the strip's date: its first 8 characters fill the 8 seven-segment places (`MM-DD-YY`). Digits and '-' show as written; any other character is a blank place, and a shorter text leaves the rest blank. A time after the date has no places and is dropped ("12-03-90 2:00 AM" shows 12-03-90).
  - `PlanGarbled` keeps one garble for the whole event, so the wrong picture stands still.
- **The strip and the warn bar** (平面视觉 · 信息设计's bake; the words signed in 97 §3):
  - The strip on top always prints the battery, 8 date places and `NO SVC`.
  - The battery's 8 bars are the lit segments; none while `RECHARGE` shows.
  - The date is a `DateWrong` text (above), else today's date from the game clock (`FrontRoomsTerminalContent.Now`, so `ClockOverride` sets it) as `MM-DD-90`; 29 February shows as 02-28, since 1990 had none.
  - `NO SVC` is fixed, baked per language from its row.
  - Under the strip, the warn bar shows `RECHARGE`, else `LOW BATTERY`, else nothing. While it shows, the page below moves down a line.

  There is no time of day (20_design D9).

**教程设计 (`research/tutorial/40_phone_teaching.md`):**

| Item | What the phone gives |
|---|---|
| PH3 | `RaiseOnMap(floor)` (above), called by 关卡设计's `PhoneChipPressed`; on touch the close-up's PHONE chip |
| PH4 a | `LowBatteryShown` |
| PH4 b and PH7 | the docked screen, `FrontRoomsPhoneView.DockedScreen` with `StripTexture` (below) |
| PH4 c | `RechargeShown` |
| PH4 d | taken off this list by 教程设计 (12-03): 关卡设计 posts `dock`; the phone gives the `DockedAt`, `ChargerGiven`, `PlanStored` and `Filed` events |
| PH5 | the touch button reads `PHONE` |
| PH12 (N30) | the key hints beside the raised phone with a keyboard or a pad, on your 08:52 rules (20_design D25); `FrontRoomsPhoneHints.Taught(hint, pad)` reads whether a hint is learned |

**游戏视觉 (the device, A74, and the view around it):**

- Read `Lift`, `Current`, `Dead`, `Segments`, `LowWarning`, `DockPoint`, `DockNormal` and `ScreenDark` (the look; `RoomDark` only through it), and the view's `LooksAB`, `StripTexture` and `DockedScreen`. `SegmentsShown` no longer describes the docked screen.
- The screen content is drawn by 交互设计 in screen space at `ScreenRect`: a fixed size at the bottom centre that never shrinks with the field of view.
- The key hints beside the raised phone (20_design D25) have their own overlay canvas at order −1 (`FrontRoomsPhoneHints.SortingOrder`): under the HUD (0), the phone (50) and the touch layer (490), over your EXIT unlock's still cut (−50), as the phone is. They show only while the phone is up and the run live.
- Proposal (§14 of the spec, yours and ours): the 3D body is yours and frames `ScreenRect`. Set `FrontRoomsPhoneView.DrawBezel = false` once it does; until then a flat placeholder bezel draws.
- `FrontRoomsPhoneView.Target` is reserved for an in-world screen and not built: nothing draws into it. Say if you want it.
- **Registration with your body.**
  - With `DrawBezel` false, the layer slides (1 − `Lift`) × your body's top: the screen's centre plus 0.93 × your panel's height (`coverH` in your `Pose`, held to 1.6 view heights as you hold `h`; on the grid's 3 : 4 glass, the glass's height). So the two move in register on every screen. A change to your stretch, cover or cap rule needs the same change here (20_design D20).
  - `Lift` is set in the phone host's Update (order −480), before yours, so your Update reads this frame's value (until 12-04 it read the frame before's).
  - The layer follows `DrawBezel` whenever it flips.
  - The settings preview always draws the 2D placeholder body.
- **The dots while your body is in** (your ask A of 12-03, inside 系统设计's 21:26 division: the body, the LCD and backlight in 3D, glare and scanlines are yours). With `DrawBezel` false:
  - the layer is one RawImage over the glass, drawn through your `FrontRooms/PhoneDots`. `_MainTex` is the dot mask (R8: 0 off, 1 ink, 2 the walked rooms' pattern; 144 × 192, or 288 × 384 half-dots on a CJK screen) and `_StripTex` is `StripTexture`;
  - its material sets no state of its own, so your global `_FR_PhoneScreen` shades it (x = 1 − backlight, y = the A/B mix, z = dead);
  - it draws no field, scanlines, glare, warning dim or dead fill, and hides the dots while `Dead`;
  - `FrontRoomsPhoneView.LooksAB` (your C1) is true while that material exists: in a run, once the shader is found. Without the shader it is false and the layer shows a look-A copy of its mask, the ink opaque and the rest clear (your ask of 12-04 13:53; 20_design D26), so your panel, which your body then keeps in A, shows its field, off-dot tint, dim, vignette and glare between the ink. It is false outside a run too;
  - where no 3D panel is under the dots (the placeholder handset, the settings preview), the layer's own material sets your override pair (your 05:48 method): `_FR_ScreenOverride` 1 and `_FR_ScreenValue` (1 − backlight, the look, 0, 0), over a field in that look that dims as your panel does: flat under the placeholder, and in the settings preview with your panel's vignette (0.07 in A, 0.10 in B; your ask of 12-04 13:53; 20_design D26), so the preview's glass reads as the held one.
  Inverse parts (the warn bar, the active soft key, a selected row, the lit room) are ink with their glyphs knocked out, the same in looks A and B. Your panel and PhoneDots do the backlight, the dot grid, the glass, lit / low / dead and the low warning, with the phone's switches:
  - `FrontRoomsPhoneSettings.EffectsOff`: REDUCE SCREEN EFFECTS alone. Your panel drops its glare and your body makes the A/B swap a 0.4 s crossfade. REDUCE FLASHING alone keeps them (20_design D19). The layer has no scanlines or glare of its own.
  - `WarningSteady`: the low warning is one smooth dim, not a flicker: STEADY WARNING, REDUCE FLASHING, or since the grid REDUCE SCREEN EFFECTS too (PHONE_SCREEN_SPEC §9). The flicker lasts 33 ms and two frames at the least (信息设计 §8, 20_design D20); two frames alone are 17 ms at 120 fps. This layer's placeholder does so, and so does your panel's `Warn`, in unscaled time; your check at a fast frame rate is still to come (05:48).
  - `MotionOff`: either switch; the docked screen's charging bar stands still as an outline.
- **PhoneDots is warmed before the first raise** (your ask f of 12-04 13:53; 20_design D26). At the run's first frame with the phone down the layer draws the dots once as a raise draws them (the same RawImage, material, mask, strip and clip rect), with the vertex alpha at 0, so PhoneDots' shader variant and Metal pipeline exist before any raise. It rests on PhoneDots multiplying its premultiplied output by the vertex alpha (`FrontRoomsPhoneDots.shader` line 159 at f50e21aa): keep that, or the warm frame shows.
- **The names are yours:** your in-world panel (`FrontRoomsPhoneLcd` in your 12-03 message), `FrontRoomsPhoneCharger`, `FrontRoomsPhoneBody` and the PhoneLCD shaders. The phone's page enum is `FrontRoomsPhonePage`: it was `FrontRoomsPhoneScreen` until this landing, so that name is free too. The grid takes these global names: `FrontRoomsPhoneScreens`, `FrontRoomsPhoneCanvas`, `FrontRoomsPhoneBits`, `FrontRoomsPhoneAssets`, `FrontRoomsPhoneJson`, `FrontRoomsPhoneMapDots`, `FrontRoomsPhoneStrip` and `FrontRoomsPhoneScreenLook`.
- **The docked handset's screen: `FrontRoomsPhoneView.DockedScreen`, with `StripTexture`.**
  - A `Texture2D`, R8, 144 × 192 dots (density 1 in every language: it has no words), point filtered, readable, in Unity's orientation: a mask like the held one, for your cradle to shade. One big battery, readable from standing height: 信息设计's §6.7 with their O4.1, a double outline 102 × 30 dots from x 19 and 8 bars of 10 × 22 at x 23 + 12k, each 2 dots clear of the outline.
  - The whole segments stored are solid: `floor(Charge01 × 8)`, 0 to 7 below full. While charging, the next one (the strip's part-lit bar) rises from its bottom in four steps of 0.4 s of game time, then again; with `MotionOff` it stands as a still outline. All eight are solid only at full. Until 12-04 09:01 the solid count was `Segments`, which rounds a part-filled segment up, so from 87.5 % on a charging phone showed eight solid bars and nothing rising (教程设计, 20_design D23).
  - Your charger's own drawing, for when no mask comes, has the same outline since your 12-04 08:29 landing: 102 from x 19, the bars at x 23 + 12k.
  - It is one texture for the session, uploaded only when it changes. The phone host updates it while docked, and reading `DockedScreen` updates it too.
  - `FrontRoomsPhoneView.StripTexture` is the strip: RG16 (RGBA32 where RG16 is missing), 1728 × 144 px, 12 px a dot, linear, box mips, trilinear, clamp; since your 08:29 landing PhoneDots reads it as a 4 × 4 box of taps at the mip a quarter of the pixel (VL522). R is lit, G is ghost, and v = 1 is the strip's top. It is null until first composed, then updated in place, so a reference you keep stays good. While docked it shows `Segments` (a part-filled segment as a bar, as in the hand; 8 at full), today's date and `NO SVC`.
  - Both are released when the application quits.

**平面视觉 · 信息设计 (the screen's look):**
- The screen is your look on the fixed grid: a C# port of your `lcd_render.py` as frozen at 76a6ae91 (with `lcd_face.py` at da1fdec9; your ee48c0bd changes one comment only), the same dots for the same input except the differences named in 20_design D22 and D24. Your d0a605b7 (12-04 11:46) draws the window ends and a room's stamps as the game does, and nothing else that draws differs from 76a6ae91. The port was checked against it as it stands: your 7,398 cases equal case for case, the 1,145 map cases equal but for the map's extent, and 753 of 780 screens equal, the other 27 designed (20_design D24). Your later references are 4731c5d0 (12-04 13:19, the rooms with stamps in the game's order), 536f02f1 (14:44, the phone-only soft hyphens) and a886b5fb (15:01, the least door or arch in `door_between`, at our ask). Against a886b5fb as it stands, main's port, its map as landed at 15:13, counts as above, and no trail door differs: it equals your reference but for the designed differences (20_design D24); the soft hyphens, open at that check, are in the port since the double type (20_design D21): your list's marks break a long word as your `mark_word` does at T = 1 and T = 2 (the strings audit's 3,600 wraps equal), and in double type the port draws 1,962 screens of 536f02f1 (VL518's set in ten languages, with long words) dot for dot but 136, each designed (20_design D24); a stamped room's order after a revisit shift was ours and is fixed since 12-04 18:07 (below).
- Double type is your spec §3.4 (20_design D21): past the fit the type doubles at the fit's dot (T = 2 where a step above 100 % asks for over 2 % more than P_fit); the docked screen stays single, and so does the desktop pointer's arrow, which is not type and stands with no words (asked of you, 12-04). A78's cap, as a parameter, is your floored closed form (§4, `HandheldGlassCap`).
- Your assets are in `Assets/Resources/Phone/` (§1); they landed with the grid. The code reads the faces, the icons and the strip's bake. A rebake with the same names, formats and GUIDs needs no code; a `PhoneIcons` atlas of another size also needs `FrontRoomsPhoneAssets`' `IconsW` and `IconsH`. `Phone.json`'s numbers are carried in the code as constants, so a change there needs the code too.
- The strip's `NO SVC` is baked from its table row: a change to that row needs a rebake.
- Your answers of 12-04 06:12 are in this port: N14 (on touch, six keys under the map, one to each 24-dot column), O4.1 (the docked outline 102 wide), N40 (a Latin run wider than a CJK line breaks as a Latin word) and N21 (§2). Your N30 is in too, since 12-04 17:18 (§6; 20_design D25): the keys named beside the phone, off the glass, in the USE line's chips and words. The chips are `FrontRoomsPromptBar`'s with `PixelDensity` set, so their ring stays even under 1 px a unit; every other bar leaves it 0 and draws as before.
- Your answer of 12-04 09:32 (VL523) is in this port (20_design D24): a room's row gives way to what stands on a cell (your §7.4), and the toast covers the note or document USE acted on, over whole lines and whole items (your §6.3, §6.6). A room's stamps draw in the palette's order, door, key, note, ?: the records keep them as bits. You signed that order, and the ink winning where a window meets another edge (D22's Q2), at 12-04 11:46 (VL524). You signed the game's order of the rooms with stamps too, at 13:19: by room id, south to north, then west to east. Your 4731c5d0 takes each room by the south-west-most cell it holds, which is the cell its id names until a revisit shift gives that cell to a newer room. Since 12-04 18:07 the port takes each stamped room by that cell too (`FrontRoomsPhoneMapDots.cs` ea6cab05), so the two agree after a revisit shift as well (20_design D24).
- Your 37a22d76 (12-04 15:24; your spec §7.3, VL525): the trail walks the rooms' own cells, so no leg leaves its room or crosses a wall. The port follows it since 12-04 19:41 (`FrontRoomsPhoneMapDots.cs` aea1f85e): equal to 37a22d76 on your 400 trail floors and on ours, but for two designed differences on game data your floors never hold (a run that falls back takes the port's DoorBetween; a room that follows itself is ignored) (20_design D24).
- Your e972b2af (12-04 19:03; your spec §5.3, §6.2) is in the port since 12-04 20:50 (20_design D21): the switcher shows the floor alone where its LEVEL row would come within 2T dots of a triangle (double type only: fr from NIVEAU B10, en, de, es and pt-BR from B100), and a CJK character no line may start with carries the token before it down, so no line hangs past its column but where your rule still lets it (a run that would take the whole line, white space before it, a run wider than the line). Equal to e972b2af in 3,600 phone-string wraps, 728,849 type cases, 7,980 switcher screens (ten languages, T = 1 and 2, floors B199 to 199) and your 240 single-type cases; the 780 and the double-type screens as before. Your CARD[3]'s no-break spaces change only your sample: the game's card always had them.
- `FrontRoomsPhone.ScreenDark` is your looks A and B's switch: `RoomDark` under PHONE SCREEN AUTO (关卡设计 sets it, above), one look under LIGHT or DARK.

**设置菜单与画质预设 (your names from `research/interaction/settings/IA.md` §8.3, kept):**

- **Values.**
  - Your `FrontRoomsSettings` owns the values and `PlayerPrefs`. Push them into the phone at load and on every change with one call: `FrontRoomsPhoneSettings.Set(int textPercent, int sizePercent, bool reduceEffects, bool steadyWarning, bool holdToRaise, bool mapArrow)`. `steadyWarning` is your `PhoneSteadyWarning`. PHONE SCREEN is a call of its own, at load and on change: `FrontRoomsPhoneSettings.SetScreen(FrontRoomsPhoneScreenLook look)` (`Auto`, `Light` or `Dark`). `ResetToDefaults()` resets both.
  - The phone reads `FrontRoomsPhoneSettings.TextPercent` (100–200), `ReduceEffects`, `SteadyWarning`, `HoldToRaise`, `MapArrow` and `Screen`. `SizePercent` (80–130) is kept so a stored value does no harm, but nothing reads it: PHONE SIZE is gone (below). The defaults are 100, 100, off, off, off, off and `Auto`.
  - `reduceEffects` alone turns `EffectsOff` on (游戏视觉's glare off, the A/B swap a 0.4 s crossfade). It and the game's REDUCE FLASHING each still the docked charging bar (`MotionOff`) and steady the warning (`WarningSteady`: `steadyWarning`, `reduceEffects` or REDUCE FLASHING).
  - PHONE SCREEN resolves to `FrontRoomsPhone.ScreenDark` (DARK, or AUTO while the room is dark; LIGHT never): the dots, 游戏视觉's panel and cradle, the placeholder and the preview all follow it. 游戏视觉's body reads it already. Do not gate the row on `FrontRoomsPhoneView.LooksAB`: that is true only while a run's layer has its material, so it is false on the title screen and between runs. Look B draws from this landing on.
  - PHONE MAP ARROW draws the facing arrow first in the row of the room the player is in, in eight directions: the phone knows the room, never the spot (97). The row stands on the room's centre, or moves inside the room where it would cover a mark or a plan glyph (20_design D24).
  - 100 % text is the XAG 101 body height measured on the player's screen (`Screen.dpi` ÷ the UIKit scale on iPhone and iPad, 18 px at 1080 on desktop), as 9 dots. PHONE TEXT SIZE scales the dot, never the grid: the whole glass grows, the map with it, but the map shows the same cells, since its zoom is 5, 8 or 12 dots a cell (IA §8.2). The dot stops at the fit (§2, `ScreenRect`): on every iPhone held sideways it is there at 100 %, under XAG 101. Past the fit the letters double instead (20_design D21, answered C on 12-04; 信息设计's spec §3.4): a step above 100 % whose dot would be over 2 % larger than the fit's draws double type (T = 2) at the fit's dot, so the glass never shrinks, and 100 % never doubles. The docked screen stays single type; the settings preview follows the held phone.
- **PHONE TEXT SIZE's steps.**
  - `FrontRoomsPhoneView.TextSteps()` gives the steps of 100, 125, 150, 175 and 200 that draw differently on this screen in the current language: a step counts when its type's size, T × P, is at least 2 % larger than the last step that counted. The single-type steps run up to the fit, and `DoubleTypeStep`, where there is one, comes last. End the row at its last value and keep the stored value; the view caps the dot either way.
  - `FrontRoomsPhoneView.DoubleTypeStep` is the step from which the type doubles on this screen: the first of 125, 150, 175 and 200 whose dot would be over 2 % larger than the fit's, or 0 where there is none. Every step from it on draws the same: your LARGE, stored as 200 (your reading of 12-04 14:56: the steps below it as percents, then LARGE; two choices are STANDARD · LARGE).
  - As landed (12-04 18:54; en and zh-Hans alike on a handheld): every iPhone and an iPad mini give 100 and 125 with LARGE from 125, so STANDARD · LARGE; an iPad 10th gen, an Air 11" and a Pro 11" 100, 125 and 150, LARGE from 150; a 13" iPad (Air, Pro) all five, LARGE at 200; the iPhone Duo's outer display STANDARD · LARGE, its inner display 100, 125 and 150, LARGE from 150 (Unity reads the Duo as an unknown iPhone, 326 ppi: accepted for now, with no special case; at its panel's 460 the inner display would give STANDARD · LARGE). A landscape desktop has no LARGE: a 1080p one all five; a CJK language on a smaller desktop gets fewer, as its dot starts at 2 px wherever the glass fits at that size (§2): 100, 150, 175 and 200 at 1366 × 768 and 1024 × 768; 100, 175 and 200 at 720p. A desktop window more than 1.76 times as tall as it is wide (an upright monitor) gets LARGE at 200, by the same rule on every platform. The editor's profiles differ from the devices where Unity's dpi does: an iPad mini held in the editor gives 100 · 125 · LARGE, the Duo's inner profile STANDARD · LARGE; judge the row on a device.
  - Both are static and work on the title screen, and each call measures afresh: ask when the page opens, the screen changes or the language changes, not every frame. `TextSteps()` makes a new array a call.
  - **A78's cap** (Red 12-04 14:58: on a handheld the raised phone stands at the picture's far right and leaves at least half of it clear; the details are not decided). `FrontRoomsPhoneView.HandheldGlassCap` is a `GlassCapReading`, `None` now: no cap. Once A78 sets it, the glass on an iPad view at least 600 pt on its short side and on the Duo's two displays is held to the reading's dot, 信息设计's closed form for a glass whose right edge stands on the bleed safe area's right edge (edge − middle: the px from the picture's middle to that edge), its height floored to whole px (the glass itself still stands at the bottom centre: only its size is held): `BodyHalf`, their reading (a), (edge − middle) ÷ (W/2 + H × 0.60893), the body's left reach on the picture's middle; `GlassHalf`, their (d), (edge − middle) ÷ W, the glass's left edge there. Both calls follow by themselves, so a reading set at run time reaches your row within a second (it asks once a second): `BodyHalf` gives STANDARD · LARGE on an iPad mini, an iPad 10th gen, an Air 11", a Pro 11" and both Duo displays, and 100, 125 and LARGE from 150 on an Air 13" and a Pro 13"; under it the 100 % glass of an iPad mini and of the Duo's outer display is smaller too (576 pt from 626; 344 from 396); `GlassHalf` holds back no listed device (their fit binds first). An iPad window narrower than 600 pt (Slide Over, a narrow Split View) is not capped, as an iPhone is not. Your rows need nothing new.
- **PHONE SIZE is gone** with the grid (your IA §8.7): build no row. `LargestSizePercent` and `LargestSizePercentFor(textPercent)` stay for old bindings and return 80, the first stop, so a row still bound to them greys.
- **PHONE HINTS** (教程设计's PH12; your 08:59 and 14:56): the row reads and writes 交互设计's learned flags through `FrontRoomsPhoneHints` (static members; global namespace). Your values and `PlayerPrefs` keep nothing for it.
  - `public static bool PhoneHintsOn { get; }`: ON while a hint the input in hand can show is not learned; with touch in hand, which has none, while any keyboard or pad hint is not. A pad can show every hint but POINTER; a keyboard all eleven on a desktop, and PHONE, SCREENS, STAMP, PLACE, OPEN and BACK on iOS; a hint whose keys a rebind took away on that device (SCREENS, LEVEL, STAMP) does not count. It reads `PlayerPrefs` on every call: read it when the row is built, as `StickHintsOn`.
  - `public static void SetPhoneHintsTaught(bool learned)`: true (OFF) retires every keyboard and pad hint, false (ON) gives them all back and restarts their 60 s. It saves at once.
  - The row: `Index = FrontRoomsPhoneHints.PhoneHintsOn ? 1 : 0; DefaultIndex = 1;` and `case Key.PhoneHints: FrontRoomsPhoneHints.SetPhoneHintsTaught(index == 0); break;`, in CONTROLS after RAISE PHONE (touch: after STICK HINTS), on desktop, iPhone and iPad (your IA §8). No preview; presets never touch it; a reset sets ON.
  - Also public, for tests and the combined test: `enum Hint { Phone, Screens, Floor, Zoom, Stamp, Place, Pointer, Open, List, Back, Page }` (the bit order; append only), `Taught(Hint h, bool pad)`, `SetTaught(Hint h, bool pad, bool learned)` (one hint; giving it back restarts its 60 s; saved at the next pause, app pause or run end), `SaveIfPending()`, `KeysPref` (`FrontRooms.Touch.Taught.PhoneKeys`) and `PadPref` (`FrontRooms.Touch.Taught.PhonePad`): int masks, bit `1 << (int)hint` set = learned, so OFF writes 2047 to both and ON 0; `RetireAfter` (60 s on screen), `Count` (11), `SortingOrder` (−1).
  - `Used(Hint h, bool pad)` means a hint's key did something on the phone: the hint is learned for that device at once, and a shown line shows its press and goes. Only the phone's own key lines call it, each after its own check that the key acted (`FrontRoomsPhoneView`'s input, `FrontRoomsPhoneHost.RaiseInput`), and never for a finger. Peers do not call it; a menu uses `SetPhoneHintsTaught` or `SetTaught`.
- **Words.** Everything the phone draws goes through `FrontRoomsLanguage.T` by its English key, room words included, each call with the key as a literal, so your checker sees it. The one exception is the strip's printed `NO SVC`: 信息设计's bake takes it from the `NO SVC` row and the code never asks for it. List it in `Tools/localization/passed_keys.txt`, or the checker counts it unused.
  - The map's stamps are icons with no words. The phone no longer draws the rows `DOOR`, `KEY (door key)` or `NOTE`; they are unused now, yours to keep or drop. The plain `KEY` row stays the key map's keyboard key.
  - Every word the phone draws has its row in the nine tables. `{0} NEW` goes through `T`, then takes the count. The preview's words are the run's own plan rows, which the tables have.
  - The key hints beside the phone (20_design D25) draw `PHONE`, `SCREENS`, `LEVEL`, `ZOOM`, `STAMP`, `PLACE`, `BACK` and `PAGE`, the verb after `{0}` of `{0}  OPEN` and `{0}  CHOOSE`, and the mouse's whole lines `SCROLL  ·  ZOOM`, `SCROLL  ·  CHOOSE` and `HOLD RIGHT CLICK  ·  POINTER`, cut at the dot, each through a literal `T` call. Eight of these rows are new in every table, AI drafts for 叙事设计 to sign; keep the two spaces round each `·`.
  - The soft keys show an icon and a word on every key at equal widths when every word fits its share. Otherwise each key takes its content plus an equal share of what is left; failing that, the words alone, the same way; failing that, the icons alone. They show no key hints and no unread dot.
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
  - `rect`, in `parent`'s local space, stands for the player's whole screen. The screen is scaled into it and the phone stands at its bottom centre, so it keeps its in-game share and PHONE TEXT SIZE shows. With the whole screen as `rect`, the phone sits exactly where the game draws it.
  - Nothing opaque is drawn behind it.
  - Its glass is always lit and alive, in `ScreenDark`'s look, with 6 bars and today's date on its strip. It has its own `FrontRooms/PhoneDots` material, so the held phone's state never shows in it.
  - Do not put it under a stencil `Mask`: uGUI copies the material once, so later changes of look or strip would not show. `RectMask2D` is fine.
  - The three screens take turns every 2.6 s; with reduced motion only the Map shows.
  - A second call replaces the first. `Preview(null, default)` removes it and frees its textures and material at once.
  - `Preview(parent, rect, FrontRoomsPhonePage screen)` holds one screen: Notes for PHONE TEXT SIZE (the words grow with the glass; at LARGE they double, as on the held phone, so fewer fit: 20_design D21), the Map for the other rows.
  - **On handhelds (12-04 21:06):** 交互设计's touch sheet calls `Preview` for your phone rows and has set `FrontRoomsSettingsMenu.TouchPhonePreview = true` (in `FrontRoomsTouchControlsView.Awake`, right after `BuildCanvas()`), so the rows are Visual on handhelds: on iPad and the Duo inner the picture column shows the phone over the live game for the chosen phone row; on iPhone and the Duo outer TAP HERE opens a full-screen peek with the phone where and as big as play raises it (the whole screen passed to `Preview`, so `Measure`'s placement, D21 and A78 reach it by themselves). Peeks look, as on desktop, except that since 21:14 a narrow sheet's peek carries the ROW CARD (Red's D-TP1 a: the row's choices beside the phone, a tap sets one; your Q-b brings ← → to the desktop peek); one call site; `Preview(null, default)` when the row loses focus or the sheet closes (after the card's 0.14 s fade).  Design: `FrontRoomsInteractionWork/phone/runs/touchpreview/final/`; TOUCH_CONTROLS.md.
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
| Docked screen | the charging bar rises in 4 steps of 0.4 s |
| Raise / lower | raise 0.35 s; lowering is instant in its rules, drawn as the screen dark over 0.10 s (`ScreenOffSeconds`, while 游戏视觉's body runs it) and then the 0.15 s drop (A79) |
| Walk-away grab | 2.7 m (USE reach 2.4 m + .3) |
| Phone events | wait 20 s |
| Screen | 144 × 192 dots, 3 : 4 (288 × 384 half-dots on a CJK screen); map zoom 5, 8 or 12 dots a cell; the type single, or doubled past the fit (20_design D21) |

Drain happens only while raised, never while paused, in a close-up or with the reader open. Charging stops with the world too.

## 6. Input (交互设计's, for reference)

- **Raise and lower:**
  - **Tab** on a keyboard;
  - **RB** (and **View / Select**) on a pad;
  - the **PHONE** button on touch: Ø56 pt with an 80 pt hit area, up and inward of USE, shown only in a live run.
- **Mode:** toggle by default, hold in settings. Fixed in the first build: it is not yet on the CONTROLS map, and rebinding comes with 平面视觉's key map.
- **While raised:**
  - the slow gait only; RUN puts the phone away and runs, in one press (A79, Red 12-04 23:55 "方案3，不自动拿回"): the run key, a pad's run, the touch run line or RUN button, which stays on screen. The phone goes down as the raise input puts it down (the reader shuts with it; in HOLD it stays down while the input stays held, and the next press raises it) and stays down until the player raises it. A run held into the raise waits for its next press, and a winded RUN does nothing;
  - USE goes to the phone;
  - the look stays live.
- **Desktop:**
  - 1 / 2 / 3 pick the screen;
  - the wheel zooms the map or steps a list;
  - E opens or places;
  - E, S or a right click goes back from the reader; so does Esc while 关卡设计's reading pause holds the world;
  - holding the right mouse button gives a pointer on the phone: an arrow drawn in the dots, its tip on the dot under the mouse, kept off the strip (rows 14–191).
- **The phone's own keys yield to the player's bindings.** 1 2 3, Q, [ ] and the pad's Y, X and d-pad left and right are free on the key map. A key the player binds to the walk, END RUN, SPRINT (its press puts the phone away, A79), USE or BACK stays that binding's, and the phone's action moves to the key the binding left (USE on X: X places, A cycles the stamps). The glass shows no key names (20_design D22). With a keyboard or a pad, up to three hints beside the raised phone name the current screen's keys, a moved one included, until each is used or has shown 60 s (信息设计's N30, 教程设计's 08:52; 20_design D25). None on touch.
- **Pad:** Y for the next screen, the d-pad, A to open or place, B for back (Start too in the reader while the host holds the world), X to stamp.
- **Touch:**
  - touch the phone's glass: a finger that starts on the glass or within 8 pt of it belongs to the phone, and acts on the glass's nearest dot when it lands in the margin or slides off. On the glass itself (`FrontRoomsPhoneView.TouchesGlass`) the phone comes before the PHONE button and BACK (PHONE's hit circle reaches into the glass on an iPhone SE at 140 % CONTROLS SIZE); in the margin (`TouchesPhone`) those buttons come first. The 3D shell round the glass is not the phone's: a finger there walks, looks or presses the button under it;
  - the targets are the drawn layout's: a soft key takes the bottom rows across its width; under the map the four stamps and zoom − and + stand one to each 24-dot column of the glass, and each key takes its whole column, every row from the map's name line to the soft keys (信息设计's N14: 39.8 pt wide on an iPhone SE; in double type, which has no name line, from the blank row over the keys, so the plan keeps its last row); the floor switcher's targets run up to the glass's top (in double type its ends stop at the label's ink but keep their triangles; a row that would crowd the triangles shows the floor alone, and its ends are 20 dots again); list rows run x 0–140;
  - BACK takes USE's place when the phone offers it.
  - The resting finger of a pinch is not a tap; a tap in the look zone does not use the world while the phone locks it.
  - With a keyboard or pad in hand on an iPhone or iPad, a finger on the raised phone keeps that mode (a HOLD phone stays up). On the shell off the look side it does nothing; on the look side it looks.

Details: `20_design.md` §1.
