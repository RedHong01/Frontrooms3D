# Two keys · 20 · Design: options A / B / C, built and rendered

Line 游戏视觉 (game visual) · TWO-KEYS build stage (workflow wf_be287372-504, session local_9cd27fc4), 2026-11-22.
**Options only: nothing landed.** Nothing was written in main; the REC is staged (K/overlay, gate passed) for a quick build after
Red's pick. K = `W/structures_assets/kits/two_keys`. Red's ask (verbatim) and the research: `10_research.md`. The sheet:
`sheets/two_keys_options.jpg` (status WAIT-RED; fit check `sheets/two_keys_options_fit.txt`). The choice in Chinese:
`30_for_red.md`.

What was done: three concepts (K/concepts/C-K.md, C-P.md, C-S.md) turned into options A / B / C; four new kits built in Blender
(background) through main's own kit pipeline into K/build/out; the Unity batch in the clone W/proj_unlock (batch 2, 21:45-21:52:
the station of floor 1 with its lamps and the set's light up, the game's own camera, URP, desktop Ultra 1920 x 1080 and the phone
tier, FrontRooms_URP_Handheld at the iPhone 16 Pro's 2622 x 1206; the game's own key presenter for the pickups); the sheet; the REC
staged as an overlay. The HUD rows' own batch (RunRestBatch) ran 23:16-23:18 in W/proj_unlock (FR TEST OK, 34 frames with log and numbers in K/renders/batch_rest): the REC overlay's FrontRoomsKeyHud in the game on the keys, a pad and touch, so every HUD tile on the sheet is a game frame (today's both-held tile stays drawn from the shipped parts: today has no door key). Not done: no package, no landing,
no VL row (a pending note in the sheet's meta), no sound (rule 24: the clone is silenced).

---

## 0. The pick

| | Door key (the guard's, opens the reception doors) | Stair key (opens the EXIT) | Light | Honest flaw |
|---|---|---|---|---|
| **TODAY** | none on the counter (main's placeholder hidden in the renders) | brass, Long White STAIR A 1.5x, hung on the plate | counter Dim | - |
| **A · continuity** (C-K) | the nickel-silver original (Kit_Key_Zone_Nickel, satin) on a **red Rect fob 1.5x**, flat "spread" between the book and the tent card | untouched | (3,2) Steady | the blank is the same shape as the stair key's: the keys differ by fob, metal and pose, not by the key itself; from the start door the weakest mark (13 x 2 px, 5 px change) |
| **B · guard post** (C-P) | worn brass **coin-bow** key (Kit_Key_Door) on a **red octagon** master tag 1.5x **hanging over the counter's nosing**, the guard's **black leather keeper** beside it (stays after the take) | nickel blade (satin) | (3,1) Steady | the door key is no longer "flat": its tag hangs over the edge (39 deg out, the nosing's contact), which is what makes it the one clear mark from the start door, and it blurs the pose separator (both keys show a hanging tag); 3 new kits; the keeper stays after the take |
| **C · the round key** (C-S) **REC** | brass **O-bow** key (Kit_Key_RoundBow, hole 11 mm) on a **white disc fob 2.0x**, lying flat in one line along the visitor edge west of the book | nickel blade (satin), tag square to the room | (3,2) Steady | from the start door only a faint white dash (17 x 2 px, 7 px change, max dE 22), far weaker than B's hanging red tag; it reads as a key lying on the counter from about 3 m; both fobs white (the HUD tells them by outline and words); the O bow becomes the HUD's square paper key at the KP-1 swap until 平面视觉 draws an O-bow part |

**REC: C**, confirmed by batch 2 on every axis but one. It is the only flat option where the key itself changes form (Red:
"两个钥匙的形态应该不一样"): a round O bow against the stair key's square paddle, a round disc fob against the long bar, lying against
hanging. Its white disc shows the light-colour separator best, because both fobs are white and only the light differs: at 3 m the
door fob measures about 3,970 K under the counter's troffer against the stair fob's 5,600 K in the TV's light (CCT of the brightest
third of each key's pixels, the game's grade included; K/logs/batch_numbers.txt). It costs one new kit (no new material, texture or
HUD art) and keeps the 1.5x / 1x desk-fob rule. **The render changed one claim:** the white disc is the brightest mark on the
counter's top but it is 2 px tall, so from the start door B's tag over the edge reads far more (27 px changed against the empty
counter, max dE 35, against C's 7 px, max dE 22). If the start-door read matters more than "flat", B is the pick, with 教程设计's
OK for the tag over the edge.

## 1. What every option keeps

- **Order and gate (教程设计, parent note 15:00):** read the evacuation plan -> take the door key -> the reception doors open; the
  stair key is never gated. No glow, no emissive, no highlight, no HUD marker, no camera move, no new lamp.
- **The three separators, forms on top:** pose (flat on the counter / hanging on the hook), tag / fob, the colour of the light on
  it (the counter's warm troffer / the TV's cold spill).
- **The lock:** every door key is cut on Kit_Key_Zone's blade family (section, 25 mm blade, 6 cuts at 3.8 mm, shoulder stop), so it
  fits RG7-DOORS' Kit_Lock_Plug unchanged (their LOCK proposal 15:41; our TWO-KEYS LOCK line 16:56).
- **The desk-fob rule:** the fob is bigger at rest (1.5x, C 2.0x) and its own size in the hand and in a lock, so the KP-1 hand-off
  matches the HUD glyph as today.
- **The HUD layout (ours, one for every option):** the stair key keeps today's slot; the door key takes it while it is the only key,
  else slot 2 (desktop 16 px above, phone 16 pt to the right, clear of the optional RUN button); line 2 on a locked reception door
  says KEY AT SECURITY DESK on every input (parity note 16:09), DOOR KEY with the key; the door key leaves the panel at the unlock
  (0.15 s fade). Words are 叙事's RG5 placeholders.
- **The spot frame:** DoorKeySpotLocal's (station-module metres from the station's south-west corner, yaw; the map's DoorKeySpot).

## 2. Option A · continuity (C-K)

- **Parts:** Kit_Key_Zone_Nickel (exists; Prop_Aluminium -> Prop_StainlessSatin at spawn), Kit_KeyRing, Kit_KeyTag_Rect (red) at
  1.5x. No new mesh, material, texture or HUD part.
- **Spot:** root **(9.981, 1.070, 7.346) yaw 12**, flat "spread": fob, ring and key in a line, the fob nearest the visitor, face up;
  between the register book and the tent card (86 mm to each).
- **Light:** (3,2) Dim -> Steady (fob 0.82 -> 1.54 direct, 93 % warm).
- **HUD:** Rect Red (KeyB_rect_red), shape and colour differ from Long White.
- **Read (batch 2):** from the start door a 13 x 2 px pale-red dash beside the book (5 px change, max dE 18; phone 14 x 2 px); at
  4 m 27 x 5 px; at 3 m 34 x 9 px, the red frame round the cream window resolves; at the counter 78 x 66 px. Light at 3 m about
  3,780 K (the red fob and the nickel key).
- **Flaws:** the same blank as the stair key; the face-up fob is half paper (pink-cream average from far); one shipped pose changes
  (the spread is gated to the door fob).

## 3. Option B · guard post (C-P)

### 3.1 Parts
- **Kit_Key_Door** (new): coin bow D 26 mm, 2.6 mm, field Prop_BrassWorn (tarnished, #94703C, smoothness 0.36 in the render), a
  coined rim 1.0 mm standing 0.3 mm proud in bright worn brass (#C49C58, 0.55), the ring hole D 5.2 at Kit_Key_Zone's anchor,
  bitting 4-2-5-1-3-4: **3,080 / 994 / 258 tris**. Stamps (DO NOT DUPLICATE, 014) not built (close-up texture only).
- **Kit_KeyTag_Octagon** (new, red): 37 mm across flats, round window D 25.3 with the paper insert (cell 00), back rib ring:
  **1,692 / 808 / 504**.
- **Kit_KeyKeeper** (new desk prop): black oil-tanned strap 29 x 152 mm, the D-ring end folded and riveted, the snapped belt loop
  with its chrome cap, the D-ring; basket weave as a tiling normal + mask (generated for the render): **1,800 / 878 / 324**.
- **Stair key:** Kit_Key_Zone_Nickel with a new Prop_NickelSatin (#C4BEB2, metallic 1, smoothness 0.42).

### 3.2 The build stage's finding on the hanging tag
C-P hung the 1.5x octagon from the ring's front point over the PVC nosing "tilted 4 deg out". The tag is 6.3 mm thick at 1.5x and
its hole sits 5 mm in front of a 12 mm-deep bulging nosing, so a 4 deg tag passes through the nosing. Solved for contact (the
tag's inner face 0.5 mm clear of the nosing ellipse, z 7.180-7.192, y 1.038-1.070), it rests **about 40 deg out** (logged in the
batch). That is what a real tag would do; it shows more of its solid red back to the room from above and less from the door.

### 3.3 Spot, light, HUD
- **Spot:** root **(9.936, 1.070, 7.192) yaw 180** (ring on the edge, key along it, tip east); keeper D-ring end at (9.920, 1.070,
  7.198), loop end at z 7.350.
- **Light:** (3,1) Dim -> Steady (the counter front: tag face 0.174 -> 0.350).
- **HUD:** Round Red (shipped part); the octagon becomes a circle at the KP-1 swap (needs a re-measure).
- **Read (batch 2):** from the start door the clearest mark of the three: the red tag under the counter's lip, 10 x 6 px, with the
  keeper's dark 7 x 2 px dash on the top (27 px change against the empty counter, max dE 35; phone 11 x 7 px, 30 px, max dE 35). It
  is a red notch, not a key silhouette, and it reads by hue and by standing on the fascia's face. At 4 m 20 x 13 px, at 3 m 25 x
  18 px, at the counter 75 x 81 px with the strap and the coin bow. Light at 3 m about 3,750 K.

### 3.4 How B stays distinct from C (both round bows)
B's bow is a **solid coin** (a small 5.2 mm hole near its back edge, a raised coined rim, worn brass), C's is an **open O** (an 11 mm
hole, no rim, satin brass): at the counter and in the hand one reads as a disc, the other as a ring. B also differs by its tag
(red octagon, hanging over the edge, solid back to the room), its keeper, and its light (the counter front, (3,1)).

## 4. Option C · the round key (C-S) · REC

- **Kit_Key_RoundBow** (new): O bow D 27 mm with an 11 mm concentric hole (8 mm rim), 2.2 mm, the neck and stop of Kit_Key_Zone,
  bitting 3-1-4-2-5-3, Prop_Brass -> Prop_BrassSatin at spawn: **2,760 / 1,016 / 252 tris**.
- **Fob:** Kit_KeyTag_Round_White (exists) at **2.0x** at rest (a 76 mm disc), 1x in the hand and in the lock; prints 00 (words
  later). Ring Kit_KeyRing.
- **Pose "flat line":** the disc west of the ring, the key east of it, all flat, the longest side across the start door's line of
  sight (FrontRoomsKeyAssembly.LayFlatLine in the overlay).
- **Spot:** root **(9.145, 1.070, 7.243) yaw 180**, west of the register book, 51 mm in from the oak's visitor edge (the map
  worker's provisional (9.12, 1.07, 7.30) moves 2.5 cm east and 5.7 cm toward the visitor).
- **Light:** (3,2) Dim -> Steady (the spot 0.77 -> 1.17 direct, about 90 % the warm troffer).
- **Stair key:** Kit_Key_Zone_Nickel in Prop_ChromeSatin (the building's nickel-silver original, cold in the TV's light), its tag
  square to the room (tagTwist 150 -> 0 for the desk fob only).
- **HUD:** Round White (shipped part): outline differs from Long White; colour does not.
- **Read (batch 2):** from the start door a faint white dash on the counter's west end, 17 x 2 px (7 px change against the empty
  counter, max dE 22; phone 20 x 2 px, 5 px, max dE 19), 44 px from the stair key on screen. At 4 m 35 x 6 px; at 3 m 43 x 8 px,
  a white ellipse with the brass tail, LYING; at the counter 135 x 54 px with the O bow. Light: the door fob about 3,970 K against
  the stair fob's 5,600 K (both white, so the difference is the light's).

## 5. The renders

**Batch 1** (W/proj_unlock, 18:23-18:24, `FR TEST OK`, 65 frames, kept in K/renders/batch1_invalid; preview sheet
`K/sheet/preview_dark_lamps.jpg`, status PARTIAL) **is not valid for the pick**:
- the start door D never opened (the harness stood 3.4 m short; D opens by proximity once the map round it is ready), so
  `map.StartLampsNorth` stayed 0: the station's lamps were held dark and the set's light (gated by it) was off, so the stair key
  had no TV light and the counter none of its own;
- the quality came up Medium (lodBias 0.7), not the desktop's Ultra;
- the phone row was skipped (the Handheld quality level is excluded on the Standalone target);
- the HUD was composited through the game camera and took its post (chromatic aberration on the rule), and slot 2's glyph kept
  the first option's texture (a refresh bug in the overlay, fixed).

What batch 1 did prove, every one in the game's own code path: all four new kits import and spawn through FrontRoomsKitLibrary; the
three door keys and both stair-key variants pose as designed at their spots (A between the book and the card, B on the edge with
its keeper, C in a line west of the book); **B's octagon rests 39 deg out on the nosing** (3.2); the game's own presenter picks up
every key (t 0.12 s travel, t 0.50 s held at the hand point); the C18-numbers close-ups; the overlay's two-key panel (slot 2 above
the stair key, the door words, the door key fading at the unlock) and its line 2 on a reception door (LOCKED / KEY AT SECURITY
DESK without the key, [E] UNLOCK / DOOR KEY with it, and the pad's button glyph in place of E). Live cost (LODGroups in the
batch): A door key 5,184 / 3,272 / 665; B door key 6,744 / 3,774 / 932 + keeper 1,800 / 878 / 324; C door key 5,992 / 3,567 /
752; the stair key 5,184 / 3,284 / 696.

**Why batch 1's light was wrong, found in this stage's second pass:**
- **Body doors.** Level 0's profile has bodyDoors 1 and the build defines FRONTROOMS_RELAY_V2, so the stream's terminal door D is
  a body door: it never opens by proximity (FrontRoomsRoomStream.TickNearbyDoors: BodyDoors && frozen && terminal -> no open), the
  player's body pushes it. A batch does not walk into it, so D stayed shut and the station's lamps and the set's light, held by
  map.StartLampsNorth until D swings, stayed at 0. Batch 2's harness raises StartLampsNorth to 1 at once when body doors are on,
  as the swing would (nothing else in these views reads the door).
- **Medium.** The clone's ProjectSettings/QualitySettings.asset had been left at m_CurrentQuality 2 (Medium) since 11-13 23:31
  (main: 3). Batch 2's take brings it to main's sha1, the harness forces Ultra by name and puts the editor's level back at the end,
  and the release scans every file Unity wrote during the hold (restored to main's sha1, or moved aside if new).

**Batch 2** (W/proj_unlock, held 21:45-21:52 after the course line's Windows build left Unity, `FR TEST OK`, 53 frames + logs in
K/renders/batch; numbers `K/logs/batch_numbers.txt` from `tk_numbers.py`): the take brought the clone's 3 moved files to main's
sha1 (QualitySettings.asset among them); Ultra by name (lodBias 2, MSAA 4); body doors on, so the harness raised StartLampsNorth
(the station's lamps up, the set's light 6.2 at its tools time); the phone tier at the iPhone 16 Pro's 2622 x 1206 through
FrontRooms_URP_Handheld plus the Handheld level's settings the API can set (lodBias 1, hard shadows, anisotropic Enable, no
realtime reflection probes, no soft particles; its first shader compile in this clone took about 5 min; URP turns TAA / STP off
with MSAA on, as it says in the log); the kits staged with batch 1's importer metas (the overlay's GUIDs); the editor's quality
level put back at the end; the release found Unity's two rewritten .cs metas and put them back to main's sha1; nothing deleted.
**Not in batch 2: the HUD rows (they ran in their own batch at 23:16, see section 6).** Main's FrontRooms3DGame.cs moved at 21:27 (the autopilot's sight check, far from our hunks), so
the stage refused the overlay's HUD half and the harness skipped the HUD and touch rows, as built to. The overlay is rebased on
main as of 21:27 (our two hunks re-applied, the contract's dry run on main OK, `fr gate --staging K/gate_rec`: FR GATE OK mac + iOS,
7 overrides). The HUD rows have their own entry, `FrontRoomsTwoKeysLook.RunRestBatch` (the desktop HUD composited exactly in linear
light through its own no-post camera on the keys and a pad, then the **touch rows** for the parity note: the overlay's
FrontRoomsKeyHud built a second time as the game builds it on a handheld, on an 874 x 402 pt canvas at 3x, in Touch mode, over the
phone tier's frame; the touch layer's USE button is not drawn in an editor batch). Resume: `K/scripts/go_watch_rest.sh` (waits
for our turn in the want file, then `run_slot_rest.sh`: take, sync, stage, `fr test proj_unlock FrontRoomsTwoKeysLook --method
RunRestBatch --graphics --no-quit --timeout 30`, collect into K/renders/batch_rest, release, FREE), then `K/scripts/make_sheet.sh`
(copies its PNGs into K/renders/batch, `tk_numbers.py`, `tk_sheet.py` with the REC sentence). At 22:46 it had not run: READCUE-design
held the slot from 22:34 and the course line started another Windows build on W/proj_build at 22:40.

## 6. One look (the author's, every tile of the sheet, batch 2)

- **The start door.** Every flat key is a dash a couple of pixels tall, as R1-R3 said; the render ranks them: B's red tag under the
  counter's lip is the one clear mark (27 px change against the empty counter, max dE 35), C's white disc is a faint white dash at
  the counter's west end (7 px, max dE 22), A's fob a fainter pale-red dash beside the book (5 px, max dE 18). None reads as a key
  silhouette. The phone tier gives the same order (B 30 px, A 6 px, C 5 px).
- **The light axis holds.** The stair key sits in the TV's cold light at about 5,200 K (5,600 K for C's white face turned to the
  room), every door key in the counter's warm troffer light at 3,750-3,970 K (the game's grade included in both); with C the two
  white fobs make it plain.
- **At 3 m and at the counter** the three read as three different things: A a red tile with a silver key, B a red octagon hanging
  on the edge with a black strap and a worn brass coin key, C a big white disc lying in a line with a brass O-bow key.
- **Pickups and close-ups:** the game's presenter holds each key at 0.35 m; in the hand and in the close-up the forms are the
  clearest separators: A's key is the stair key's own shape; B's coin bow and C's O bow are not. The stair key shows nickel in B and
  C, brass in TODAY and A; C's stair tag shows its face (STAIR A, the key hanging across its middle).
- **HUD (batch 23:16-23:18, in the game):** on a locked reception door without the door key, keys, pad and touch all show LOCKED
  with line 2 KEY AT SECURITY DESK (today's main: LOCKED alone); one key held: the door key home in today's slot; both held: slot 2
  above on the desktop, to the right on the phone; with the key: E · UNLOCK / A · UNLOCK over DOOR KEY on keys and pad, UNLOCK over
  DOOR KEY on touch; the unlock fades slot 2 (the frame at 0.083 s of its 0.15 s fade). The door words fit on every input.

## 7. Cost

| | LOD0 / LOD1 / LOD2 tris (door key assembly, live in batch 2) | Mesh MiB (editor runtime size) | New kits | New materials | New textures | HUD art |
|---|---|---|---|---|---|---|
| TODAY | (the stair key 5,184 / 3,284 / 696) | 0.99 | 0 | 0 | 0 | 0 |
| A | **5,184 / 3,272 / 665** (blade 2,188 + ring 1,972 + Rect 1,024 at LOD0) | 0.99 | 0 | 0 | 0 | 0 |
| B | **6,744 / 3,774 / 932** + keeper **1,800 / 878 / 324** | 1.26 + 0.33 | 3 | 3 (BrassWorn, NickelSatin, LeatherBlack) | about 1.1 MiB (the keeper's weave normal + mask, the worn brass) | 0 (octagon rim optional later) |
| C | **5,992 / 3,567 / 752** (O-bow 2,760 + ring 1,972 + Round 1,260 at LOD0) | 1.09 | 1 | 0 | 0 | 0 (O-bow key part optional later) |

The ring keeps its LOD0 at LOD1 (1,972 / 1,972 / 170, its sidecar), which is why every assembly's LOD1 is above the parts' sum in
the kit sheets.

No shadows (kits of 0.3 m or less cast none). Draws: +3 renderers per key (B: +2 for the keeper).

## 8. The proposed desk spot and the hand-over (after Red's pick)

**The spot (REC C):** DoorKeySpotLocal = **(9.145, 1.07, 7.243)**, DoorKeySpotYaw **180** (station-module metres), with
FrontRoomsKeyAssembly.LayFlatLine laying the disc west and the key east of the root. (A: (9.981, 1.070, 7.346) yaw 12; B:
(9.936, 1.070, 7.192) yaw 180 + the keeper as a module prop.)

| Who | What |
|---|---|
| **关卡设计** (held by **总控 local_e91fe10c-7c2d-4feb-a4ac-31bfb4e66663**) | the key kind field already exists (FrontRoomsKeyKind, landed 16:00): the pickup, the HUD and the autopilot read it. The contract `K/overlay/contracts/` (README + CONTRACT_map.diff, dry run applies): (1) DoorKeySpotLocal and (2) the HandsOffToHud removal, both OK'd by 总控 at 16:05; (3) SetAimReceptionDoor in ReceptionHudAim, (4) SetHeldDoorKey in UpdateHud (both held keys reach the HUD), (5) the door key's instant glyph, (6) the lamp byte in Station_FrontDesk_4x4 (MOD:236): these four need 总控's OK. StationKeyTaken stays the stair key's |
| **教程设计** (cc) | the order and the copy are theirs; this design only places words. The door key stays strictly flat in A and C; B hangs its tag over the edge (needs their OK). The doors' LOCKED · KEY AT SECURITY DESK now shows on every input (line 2) |
| **关卡设计调研** | the autopilot takes the door key by DoorKeyZone and reads PanelShown, so the new spot and the two-slot panel need no change on its side; one check run after the landing (the walk: key refused before the read, the read, the key, E1) |
| **交互设计** | touch: the gated key's USE label reads TAKE under READ THE EVACUATION PLAN today (a touch kind for the gated key, K10); line 2 is the HUD's on every input, so touch's USE label may drop its own KEY AT SECURITY DESK |
| **平面视觉** (held since 11-10) | later checks: slot 2's look and spacing in ten languages, the door words' fit, the Round White vs Long White pair on the phone, the optional O-bow HUD key part (C-S mock `K/concepts/C-S_phase2_KeyB_key_obow@6x.png`), a word band LOBBY / DOORS on the fob |
| **叙事设计** | the words: KEY AT SECURITY DESK, DOOR KEY, OPENS THE LOBBY DOORS (and their nine-table rows); their own "never LOBBY" rule for the desk front |
| **RG7-DOORS** | the lock agreed (journal 16:56 TWO-KEYS LOCK): no keyway change; one clearance check for a lever trim |

## 9. The REC overlay (staged, not a package)

`K/overlay/` (bases = main as of 16:00, FrontRooms3DGame.cs rebased on main as of 21:27; `BASES.txt`), gate `K/gate_rec/GATE.txt`
(re-run 21:5x on main as it is): **FR GATE OK, macOS + iOS, 0 errors, 7 overrides**; the contract's diff applies to main as it is
(dry run).

| File | Owner | Change |
|---|---|---|
| Rendering/Keys/FrontRoomsKeyIdentity.cs | ours | DoorFob (Round / White, DoorFobScale 2.0), KeyKit by kind (door: Kit_Key_RoundBow; stair: Kit_Key_Zone_Nickel), Stub(DoorKeyZone) |
| Office/FrontRoomsInteractableKit.Key.cs | ours | the blank by identity (falls back to Kit_Key_Zone if a kit is missing), the door fob's scale, the nickel blank to satin |
| Rendering/Keys/FrontRoomsKeyAssembly.cs | ours | LayFlatLine for the door fob, the ring hole by blank (held arrangement, lock), the desk fob's tag square to the room |
| Rendering/UI/FrontRoomsKeyHud.cs | ours | the door identity and words, slot 2, line 2 for the reception doors on every input, the door key leaving at the unlock |
| FrontRooms3DGame.Reception.cs, FrontRooms3DGame.cs, FrontRoomsMapWorld.Reception.cs, Station_FrontDesk_4x4.asset | 关卡设计 | the contract above |
| Resources/Props/Models/Kit_Key_RoundBow.fbx / .json (+ the importer's .meta from the batch) | ours | the new blank |
| Tools/Blender/frontrooms_kit/assets/interact_key_roundbow.py (+ interact_key_twokeys_common.py) | ours | its generator |

After the pick: `W/tools/mkapply.py` into W/apply (convention v2), dry run, then the parent lands it with the contract.

## 10. Files

- Sheet: `sheets/two_keys_options.jpg`, `sheets/two_keys_options_fit.txt`.
- Work: K/research (R1-R3), K/concepts (C-K, C-P, C-S), K/build/kit_src (the four option kits' generators), K/build/out (the kits),
  K/build/previews (close-ups), K/scripts (build_kits.py, kit_closeups.py, harness (RunBatch, RunRestBatch), slot_batch.py,
  run_slot.sh / run_slot_rest.sh, go_watch.sh / go_watch_rest.sh, want_watch.sh, tk_numbers.py, tk_hud.py, tk_sheet.py),
  K/renders/batch (batch 2: the frames, frames.txt, numbers.txt, log.txt), K/renders/batch1_invalid (batch 1, dark lamps),
  K/overlay (the REC), K/gate_rec (its gate), K/logs (batch_numbers.txt, take_sync.tsv, staged.tsv, release_scan.tsv).
