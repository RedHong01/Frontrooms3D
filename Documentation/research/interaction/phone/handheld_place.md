# A78 · The raised phone on handhelds: at the far right, never in the left half (the proposal)

交互设计 (account B), with 平面视觉 · 信息设计's caps and glass · workflow `wf_78dd1de8-001`: judge stage 2026-12-04
18:20-19:00, fixer stage 19:37-21:00 after three reviews (`../review/red.md`, `ergonomics.md`, `feasibility.md`). Every
finding, verified or refuted, is in `FIX_LOG.md` beside this file.

**For:** Red's decision (through 系统设计, who owns A78), after 信息设计 has read the size and legibility paragraphs. The plain
Chinese version for Red is `PROPOSAL_zh.md` beside this file.

**Basis.** Main read only, as of 19:37: `FrontRoomsPhoneView.cs` 513f2b54 (D21's double type and A78's cap parameter, landed
18:54), `FrontRoomsTouchControls.cs` 47a3e3b3, `FrontRoomsTouchLayout.cs` cf0b0933, `FrontRoomsTouchControlsView.cs` 17f5c681,
`FrontRoomsHandheld.cs` 078d0a30, `FrontRoomsPhoneHost.cs` 971d5b4d, `FrontRoomsPhoneHints.cs` aa586e23, `FrontRooms3DGame.cs`
7113871d. Nothing was run in Unity, built or changed.

**Inputs.**
- E's touch reader (`../understand/touch.md`, final).
- The footprint, body and context readers: `../footprint/FOOTPRINT.md` + `FOOTPRINT.csv` + `A77_C_NUMBERS.md`,
  `../understand/body.md`, `../understand/context.md`.
- Three designs: `../design/minimal`, `../design/walk`, `../design/thumbs`.
- 信息设计's 17:26 caps, legibility verdict and glass PNGs: the shared note `phone_handheld_place.md` (read only) and
  `FrontRoomsVisualWork/info_type/phone/out/handheld_cap_glass/`.
- The three reviews (`../review/`).

**Numbers.** Every figure below comes from the footprint model (`../footprint/footprint.py` 2a335a39, checked line by line
against main in FOOTPRINT.md §2) through `proposal_numbers.py` in this folder (output `proposal_numbers.out`, sections P1-P12,
about 2 s). Since the fixer stage the script reads the iPhone Duo at **326 dpi**, as Unity reads it and main ships it
(CONTRACT.md:251, 20D:269; footprint.py assumed 460), and takes **D21's 1.5 px margin** in the cap (§2.1).

**Path keys** (main = `Frontrooms3D/Assets/Scripts/`):
- **PV** `Input/Phone/FrontRoomsPhoneView.cs`, **PH** `Input/Phone/FrontRoomsPhoneHost.cs`, **HINTS** `Input/Phone/FrontRoomsPhoneHints.cs`,
  **P** `Input/Phone/FrontRoomsPhone.cs`, **MAPDOTS** `Input/Phone/FrontRoomsPhoneMapDots.cs`;
- **TL** `Input/FrontRoomsTouchLayout.cs`, **TC** `Input/FrontRoomsTouchControls.cs`, **TCV** `Input/FrontRoomsTouchControlsView.cs`,
  **TM** `Input/FrontRoomsTouchMotion.cs`;
- **HH** `Input/FrontRoomsHandheld.cs`, **NATIVE** `Frontrooms3D/Assets/Plugins/iOS/FrontRoomsHandheldNative.mm`;
- **SET** `FrontRoomsSettings.cs`, **PS** `Input/Phone/FrontRoomsPhoneSettings.cs`, **KH** `Rendering/UI/FrontRoomsKeyHud.cs`;
- **G** `FrontRooms3DGame.cs`, **GP** `FrontRooms3DGame.Phone.cs`, **PB** `Rendering/Phone/FrontRoomsPhoneBody.cs`;
- **D21** the double type, landed 18:54 (its plan `phone/runs/double/plan/BUILD_PLAN.md`, its sweep `runs/double/check/cap_sweep.txt`);
- docs (main's `Documentation/`): **SPEC** `system_design/player_phone.md`, **CONTRACT** `research/interaction/phone/CONTRACT.md`,
  **20D** `research/interaction/phone/20_design.md`, **IA** `research/interaction/settings/IA.md`, **GV**
  `research/player_phone/20_design.md`, PHONE_SCREEN_SPEC `research/info_type/PHONE_SCREEN_SPEC.md`.

**Units.** Points on a handheld, px on a desktop, origin bottom-left. "Frame" or "body" means BodyRect, the code's box round
游戏视觉's handset (PV:1061-1069).

**Size.** Glass sizes and how they read are 信息设计's. Where this proposal differs from their numbers it says so and waits
on them (§12).

---

## 0. The decision on one page

**Red's words** (14:58, checked in 设置菜单's transcript, one sentence):
- even on mobile the phone must not take too much of the picture, or the player cannot look at it and keep walking normally;
- so that it does not cover the left virtual stick, it stands at the far right of the picture;
- the player keeps seeing at least 50 % of the picture;
- as in the desktop's logic, the phone is content that never takes the full screen;
- so reading its map while walking makes sense.

**Recommended: option A, "never past the middle, in the right hand"** (handhelds), with the desktop's large text as
question 1b.

1. **What 50 % means: the phone's whole frame never enters the left half of the picture** (reading (a)).
   - Its handset box (shell, rocker and knob) keeps its inner edge at or right of the screen's middle.
   - On every handheld that line is also the safe area's middle (reading (b)), and it caps the covered area at half
     (reading (c)).
   - The middle is also the touch layout's own line between the stick's half and the look half (TL:194-207), so the
     stick's half is always wholly free.
   - It is a floor, not a target: the phone covers 44-47 % of the width on iPhones and 36-42 % on the larger iPads at
     100 %, and reaches the line only where the cap binds.
2. **Where it stands:** the glass's outer edge on the safe area's outer edge, its bottom where it is today. On the iPhone
   Duo it lifts over the outer camera (turn 4), out of the inner display's rounded corners and, left-handed in turn 3, over
   the inner FaceTime camera; never sideways.
3. **Its size:**
   - unchanged on every iPhone, on the 11- and 13-inch iPads at 100 %, and on the Duo's inner display at 100 % as main
     ships it (Unity reads the Duo at 326 dpi: 417 pt);
   - smaller at 100 % only where the half binds there: Duo outer 396 → 341.7 pt (−14 %), iPad mini 626 → 574.5 pt (−8 %);
   - at larger text the Duo inner and the larger iPads stop growing at the middle (482.7-698 pt), and PHONE TEXT SIZE's
     LARGE comes sooner: one step on the Duo inner and the 11-inch iPads, two on the 13-inch;
   - one size per display, whatever the hand or the turn;
   - lines never change.
4. **Touch while it is up:**
   - PHONE rides with the phone. Its lit key travels on the raise's own curve from its home, which the glass now covers,
     to the handset's inner flank (phones) or to its top (iPads, the Duo inner). A tap on it puts the phone away; a drag
     that starts on it turns the view. Its drawn disc takes the finger first, even where it crosses the rising glass.
   - In HOLD the lit key stays under the holding thumb, which the player slides off the glass.
   - BACK is not drawn while its spot is under the glass; its jobs stay on the glass.
   - Pause gives way off the glass: on Face ID iPhones it drops out of the rounded corner, where the code now draws it.
   - A thumb resting still on the glass does not tap when it lifts.
5. **LEFT-HANDED** mirrors the phone to the far left, at the same size; the HUD's zone name and key line are asked to give
   way.
6. **Pads and keyboards:** the phone never moves with the input in hand. N30's key hints stand far left and low on phones,
   beside the phone on iPads and the Duo inner.
7. **The raise** is unchanged: straight up from below the frame, at the phone's place. Under Reduce Motion the key
   cross-fades to its spot.
8. **The desktop** is unchanged at 100 % (13 % of the picture, the crosshair clear). At large text it breaks the two clauses
   Red holds it up for: its shell is over the crosshair from 125 %, its glass from 150 %, and at 200 % it covers 48 % of a
   16:9 picture, 53 % in a 16:10 window and 64-68 % in 4:3 and 5:4 windows (§7). **Question 1b; recommended: B's desktop
   half** (the phone slides right from 125 %).

**The other two options** (§8):
- **B:** A, plus a 16 pt "heading margin" on handhelds and the desktop slide from 125 % (walk-first).
- **C:** A's place and size, with the least touch work (least change).

**Three questions for Red** (§14): 1. A, B or C on handhelds? 1b. Does the desktop keep 50 % at large text too (B's desktop
half)? 2. Does the phone mirror to the far left with LEFT-HANDED?

**Mocks:** `mocks/` (§15). Start with `images/handheld_place/cmp_today_vs_A_iphone16pro.jpg`, `images/handheld_place/A_overview.jpg`,
`images/handheld_place/cmp_options_duo_outer_turn4.jpg` and `images/handheld_place/cmp_desktop_1080p_200.jpg`.

---

## 1. What "at least 50 %" means, and why

### 1.1 The four readings

| reading | rule | on handhelds |
|---|---|---|
| (a) body half | BodyRect's inner edge at or past the screen's middle | **chosen** |
| (b) safe half | the same, at the middle of the safe area | equals (a): the bleed safe area's side insets are equal on every handheld (FOOTPRINT §7). Only iOS's own area on a settled Duo outer differs, and Measure uses the bleed area (PV:1606-1610) |
| (c) area half | BodyRect covers at most half the picture | equals (a) at every cap, because the body is full height there. More lenient only where the body is short (iPads at 100 %) |
| (d) glass half | the glass alone in the right half; the plastic may cross | rejected: the Duo and the iPad mini keep 41-46 % of the picture, and plastic sits on the crosshair (context.md §4.1) |

On the desktop the phone stands at the bottom centre, where (a), (b) and (d) can never hold and (c) fails at the top steps
of 16:10, 4:3 and 5:4 windows (§7).

### 1.2 Why (a)

- **画幅 is the phone's whole frame.**
  - The plastic hides the picture as the glass does (context.md §1).
  - Red's "far right" and "at least 50 %" only work together. By area alone, today's centred phone already passes on every
    Face ID iPhone (it covers the middle 47 %, so 53 % shows; only the SE fails, at 57 %, FOOTPRINT T2), yet it stands on
    the crosshair. "Far right" alone says nothing of size.
- **It is the touch layout's own line.**
  - The move zone is `x < Frame.x / 2` and the look zone `x >= Frame.x / 2` (TL:194-207).
  - With the frame in the right half, the floating stick (on by default, SET:51) can land anywhere in the left half.
  - So 100 % of the left half is free on every device, against 54-76 % today.
- **The crosshair stays readable without a margin (handhelds).**
  - The drawn dot is the key HUD's vector dot: r 6 pt plus a 0.75 pt keyline on a handheld (KH:505 `ls = .75`; KH:661
    `pDot (8, 8 + KL)`).
  - The 24 pt crosshair image (G:4305) is hidden whenever the key HUD owns the dot (G:4895, KH:391).
  - BodyRect is the strict box. It counts the rocker, which stands beside the glass's lower middle.
  - At the dot's height the drawn shell starts 7-12 pt right of BodyRect's edge on the capped screens (least change
    DESIGN §1.1; thumbs-first measured the drawn outline at 0.581 H against BodyRect's 0.609 H).
  - So even at an exact cap the world right at the heading stays visible, and the HUD draws the dot over everything.
  - Walk-first's 16 pt margin (option B) buys a wider view at the heading, not the heading itself.
- **A floor, not a target.** Red's words are 最少百分之50. Under A the phone covers 44-47 % of the width on iPhones and
  36-42 % on the larger iPads at 100 %; only the Duo outer, the iPad mini and the top steps of the Duo inner and the larger
  iPads stand within 3 pt of the line.

### 1.3 Readings decided here, which Red can overrule

These are in PROPOSAL_zh.md §二 too:
- (d), the glass alone: the Duo and the iPad mini would keep 41-46 % of the picture (§8.4).
- The whole handset inside the picture, the other literal reading of 放在画面的最右侧: it costs 13-30 % of the text on the
  SE, the Duo and the iPads (context.md §4.3: 最右侧 does not decide between the two). The phone's foot already runs off
  the frame's bottom by design (GV:24, GV:129).
- "Beside the heading" instead of the far right: it breaks 最右侧 for a 1-3.5° shorter glance (walk §3.4).

---

## 2. Where the phone stands (option A)

### 2.1 The rule, in `Measure` (PV:161-188)

1. **x:** `PyRound(safe.xMax - w)`, or `PyRound(safe.xMin)` under LEFT-HANDED, in place of `PyRound(safe.center.x - w * .5)`
   (PV:180).
   - `safe` stays the bleed safe area (HandheldSafe, PV:1606-1610).
   - The desktop keeps the centre (or slides, under question 1b, §7).
2. **y:** as today, `PyRound(safe.yMin + PyRound(.026 * view.y))` (PV:166, PV:180). Then the Duo's shape rule applies (§2.3).
3. **The cap: D21 landed it as a parameter.** `HandheldGlassCap` is `None` today (PV:42-52); `Measure` already holds P_fit to
   `GlassCapDot` when a reading is set and `GlassCapApplies` (PV:171-172, PV:194-195, PV:201-208). A78's landing:
   - **sets `HandheldGlassCap = BodyHalf`**, 信息设计's closed form floored to whole px of glass height:
     `P <= floor(192 * (safe.xMax - view.x / 2 - 1.5) / (72 + 192 * BodyLeftOfHeight)) / 192`;
   - **takes D21's 1.5 px margin** in GlassCapDot's room (PV:203). Without it the floored form puts the box past the middle
     on 738 of 2,201 view widths, by up to 1.5 px, and by 0.5 px on the code's own Duo inner profile (2853 × 2007, HH:77,
     the Editor's and the Simulator's view). With 1.5 px none crosses, at the cap or any lower glass (P11, which reproduces
     D21's cap_sweep.txt and 20D:285). It costs 1-2 px of glass (at most 0.17 %); letters move by 0.001 in at most. The frame's
     edge then stands 0.5-1.0 pt right of the middle on the capped displays (the Duo outer 2.7 pt, set by its camera);
   - **widens `GlassCapApplies` from iPads and the Duo to every handheld.** It never binds on a listed iPhone, and it keeps
     the half a rule, not an accident of today's phones. It also answers D21's open question (20D:285): a narrow iPad
     window is capped too. On iOS none can occur today (landscape only and `requiresFullScreen`, `Assets/Editor/
     FrontRoomsMobileBuild.cs:285-297`); on Android multi-window, half an iPad 10th (590 pt wide) would go 507 → 299.5 pt,
     letters 0.180 → 0.106 in;
   - **one size per display.** On the Duo the cap also takes the smallest of its four placements (two hands × two turns),
     each under its own corner and camera limits. Only the Duo outer changes (§2.3). The other turn's camera and corners
     are private to FrontRoomsHandheld (`DuoOuterCamera`, `DuoOuterCorners` HH:291-297, `MapNative` HH:391-402,
     `MapCorners` HH:406-415; `Shape` gives only the current turn, HH:306-315), so HH gains a small public helper.
4. **Unchanged:** the slide (`LiftOffset` PV:1010-1016, `LiftTravel` PV:1055-1056), `BodyBox` (PV:1061-1069), `GlassAt`
   (PV:1074-1084), the touch boxes (PV:1212-1248) and `PublishRects` (PV:1641-1646). They all follow `m.screen`.
5. **游戏视觉's body needs nothing.** It frames ScreenRect wherever it is, by a lens shift: a pure 2D move with no new
   perspective (PB:546-555, PB:598-608; body.md §3.1).
6. **The cache:** `EnsureMetrics` (PV:1612-1639) also keys on LEFT-HANDED and on the display's turn.
   - On the Duo outer the bleed area is (0, 34) in both turns.
   - So today's key (PV:1623-1624) would miss the camera changing sides.

### 2.2 Per device at 100 % (`proposal_numbers.out` P1, P3)

| device | glass (pt) w x h at x, y | frame x (pt) | picture clear on the left | at the largest step | cap binds from |
|---|---|---|---|---|---|
| iPhone SE (2nd, 3rd) | 239 x 319 at 428, 10 | 353-736 | 52.9 % | the same (the glass is at its fit) | never |
| iPhone 13 mini | 238.9 x 318.7 at 523.6, 30.6 | 449-831 | 55.3 % | the same | never |
| iPhone 15 / 15 Pro | 250.7 x 334 at 542.3, 31.3 | 464-865 | 54.5 % | the same | never |
| iPhone 15 Pro Max | 274 x 365.3 at 599, 32.3 | 513-951 | 55.1 % | the same | never |
| iPhone 16e | 248.7 x 331.3 at 548.3, 31 | 471-868 | 55.8 % | the same | never |
| iPhone 16 Pro / 17 Pro | 256.3 x 341.7 at 555.7, 31.3 | 476-885 | 54.4 % | the same | never |
| iPhone 16 / 17 Pro Max | 280.7 x 374 at 613.3, 32.3 | 526-974 | 55.0 % | the same | never |
| Duo outer, turn 3 (camera top left) | 256.3 x 341.7 at 421.7, 46 | 342-751 | 50.4 % | the same | 100 % |
| Duo outer, turn 4 (camera bottom right) | 256.3 x 341.7 at 421.7, 78.3 (lifted) | 342-751 | 50.4 % | the same | 100 % |
| Duo inner (both turns) | 313.1 x 417.1 at 638, 55.2 (lifted) | 540-1041 | 56.8 % | 482.7 pt (LARGE, 125 %), 50.1 % | 125 % |
| iPad mini 6 | 431 x 574.5 at 702, 39.5 | 568-1256 | 50.1 % | the same | 100 % |
| iPad 10th / Air 11 | 380 x 507 at 800, 41.5 | 681-1289 | 57.7 % | 598.5 pt (LARGE, 125 %), 50.0 % | 125 % |
| iPad Pro 11 (M4) | 380 x 507 at 830, 41.5 | 711-1319 | 58.8 % | 614 pt (LARGE, 125 %), 50.0 % | 125 % |
| iPad Air 13 | 380 x 507 at 986, 46.5 | 867-1475 | 63.5 % | 693 pt (LARGE, 150 %), 50.0 % | 150 % |
| iPad Pro 13 (M4) | 380 x 507 at 996, 47 | 877-1485 | 63.7 % | 698 pt (LARGE, 150 %), 50.1 % | 150 % |

- On every iPhone today's glass already leaves 52.9-55.8 % at the right edge, so no cap binds (their caps are
  338.0-422.0 pt).
- The iPads at 100 % keep even more picture by area (60-73 %), because the body stops short of the top.
- **The Duo inner as main ships it.** Unity 6000.6.3f1 reads the Duo as an unknown iPhone at 326 dpi, accepted with no special
  case (CONTRACT.md:251, 20D:269), so its 100 % glass is 417 pt and the cap binds from 125 %. If Unity ever learns the
  panel's 460 dpi, the 100 % glass becomes 568.5 pt today and 482.7 pt under A, as the first draft of this proposal showed
  (P2b). The cap holds either way.
- **Android** (secondary; the code's 20:9 profile, HH:65, 914 x 411 dp): today's glass is 349.7 dp at its fit and covers the
  middle 46 %; at the right edge it leaves 58.9 % clear, its cap (431 dp) never binds, and the steps stay STANDARD · LARGE.
- **Corners.** On iOS 26 and later the game reads each display's real corner radii (NATIVE:130-147 into HH:156-168,
  HH:683-685); the Editor's profiles keep square iPhone corners (HH:63). By the figures in FOOTPRINT §4 the glass stays out
  of them: the right safe inset keeps it clear on Face ID iPhones, and its height above the bottom keeps it clear on iPads.
  Pause does not stay clear; §3.4 gives way. The device test confirms.

### 2.3 The Duo: corners, cameras, one size

The Duo is the only device whose shape the code knows in its profiles (HH:62-79, HH:287-297).
- **The gaps are the HUD's own:** 12 pt from a camera (HH:422) and 16 pt from a rounded corner (HH:465).
- **Lift, never shift sideways.** A sideways move would cost 78 pt of glass (FOOTPRINT §6.2).

| display, turn | bottom | why | top / its limit |
|---|---|---|---|
| outer, turn 3 (camera top left; 59 pt corners at the top) | 46 (Measure's) | nothing low on the right | 387.7 / 407 (the top-right corner's square) |
| outer, turn 4 (camera bottom right; 59 pt corners at the bottom) | 78.3 | the camera's top 66.3 + 12 | 420 / 466 |
| inner, both turns (55 pt corners) | 55.2 | out of the bottom-right corner's square | 472.4 at 100 %, 538 at LARGE / 614 |
| inner, LEFT-HANDED in turn 3 (FaceTime camera bottom left when it runs, (215.7, 21, 58 x 37), HH:78 turned) | 70.2 | the camera's top 58 + 12, whether or not it runs (no jump when it turns on) | 487.3 at 100 %, 552.9 at LARGE / 614 |

- **One size per display.**
  - Under LEFT-HANDED in turn 3 the outer camera is above the left glass. That glass must keep its top under 387.7 pt,
    so it is 341.7 pt tall.
  - Taking that size for every hand and turn means the phone moves when the device turns or the setting flips, and never
    resizes.
  - It costs a right-handed player 2.3 pt (0.7 %): letters 0.106 → 0.105 in.
  - Without it (option C) the right-handed glass is 344.0 pt (信息设计's 344.3 less the 1.5 px margin), and a left-handed
    player's phone resizes by 0.7 % between the two turns.
  - This number waits on 信息设计 (§12).
- **The turn-4 lift is 32 pt:** the phone stands higher when the camera is at the bottom right. A turn re-lays the whole
  screen anyway.
- **The inner display's FaceTime camera**, right-handed (turn 4: (677.3, 611, 58 x 37)), is above the glass at every step
  (top 538 at LARGE) and clear of PHONE's top spot.
- **The handset under a lifted glass.** In turn 4, 78 pt of handset show under the glass, where the kit has its keys. The
  mocks draw plain plastic there; 游戏视觉 checks the real body (§12).

---

## 3. Touch while the phone is up (option A)

### 3.1 What breaks at the right edge, and what option A does

From touch.md §7 (B1-B10), with the current lines:

| item | at the right edge, untouched | option A |
|---|---|---|
| B1: lowering by touch in TOGGLE (the default, SET:105) | impossible. The glass covers PHONE's whole hit circle on every device at every CONTROLS SIZE, and it takes the finger first (TC:1710 before TC:1718). PHONE is the only touch input that lowers (PH:203-209) | **PHONE rides with the phone** (§3.2) |
| B2: HOLD | works: the finger keeps PHONE's role from touch-down (TC:1718-1724), and release lowers (PH:188-201). But the holding thumb sits on the glass, 1-3 mm from the map's centre on iPhones, and after a raise from code it needs a PHONE press the glass takes | the key is drawn under the holding thumb; the ridden key is the press after a raise from code (§3.2) |
| B3: BACK in USE's place (TC:208) | a dead disc over the map's lower right | **not drawn, not pressed** while its centre is on the glass. Any soft key (PV:1359-1360) or the stick's pull-back closes the reader; a second tap on the picked stamp's key disarms it (PV:1370) |
| B4/B5: the look, and one busy right thumb | the look starts only in the strip between the middle and the glass, in the side inset (Face ID) or above the glass (iPads) | the rule is unchanged; a drag that starts on PHONE becomes a look (§3.2, §3.3) |
| B6: LEFT-HANDED | an unmirrored glass sits on the stick's rest | **the phone mirrors** (§4) |
| B7: pause (tested first, TC:1705) over the glass's top-right corner | SE 44 x 10 pt; Duo outer turn 4 44 x 10-13 pt (at the caps); on iOS 26 and later every Face ID iPhone, where the corner rule draws pause in onto the glass (4.6-14.6 x 33-40 pt, §3.4); below iOS 26 the 16e 3 x 28 pt | **pause gives way off the glass + 8 pt** (§3.4) |
| B8: accidental touches | habit taps land on the map. A glass tap has no time limit (PV:1346-1356), so a resting thumb taps when it lifts | **the rest guard** (§3.5); the key's ride (or its cross-fade) shows where PHONE went |
| B9: the Duo | the outer display fails 50 % at today's size; the inner passes at 100 % as main ships it (56.8 % at the right edge) and fails from 125 % (46.0 %; LARGE 41.2 %) | capped and lifted (§2.3) |
| B10: Android's back swipe against a tall right-edge glass | as today; Android is secondary | device test |

USE stays hidden while the phone is up, as A72 decided (TCV:1213-1220, TC:1741). Doors still open by walking into them.

### 3.2 PHONE rides with the phone

**Where it waits while the phone is up** (`proposal_numbers.out` P4):
- **Phones** (short side under 600 pt: every iPhone and the Duo outer): on the handset's **inner flank, low**.
  - Its disc stands 12 pt from the glass's edge.
  - It stands 4 pt above the HUD's flash slot (G:4464, G:4478-4479: from safe bottom + 8, 52 pt tall).
  - It is never nearer the middle than its disc + 4 pt.
- **Large views** (iPads and the Duo inner, HH:578-589, controls ×1.4): on the **handset's top**.
  - Its disc stands 12 pt above the glass's outer top corner, so it moves up with the glass at larger text.
  - Its hit keeps 8 pt from pause's square.
- Mirrored under LEFT-HANDED.

**Why there.**
- **On phones the spot is low, beside MAP.** A thumb resting on the glass's lower right reaches it in one sweep left
  along the soft keys. It stays clear of the crosshair (73-109 pt away) and of the flash line.
- **The two other spots fail:**
  - At PHONE's own row (option C) the yellow disc would wait 6-21 pt from the crosshair's edge on the Duo outer and the
    SE (walk-first's spot: 18-21 pt; `images/handheld_place/cmp_A_vs_C_iphoneSE.jpg`, `images/handheld_place/cmp_options_duo_outer_turn4.jpg`).
  - At the glass's inner foot (thumbs-first) it would sit inside the flash slot on every phone: SE y 40, 15 Pro y 61,
    Duo outer y 74-92, against a slot from safe bottom + 8 to + 60.
- **On large views the inner flank is a reach across the glass**, 75-98 mm in from the right edge. The handset's top is
  9-21 mm from the right edge, but high: 12 mm from the top edge on the iPad mini, 24 mm on the Duo inner at 100 % (13 mm at
  LARGE) and 42 mm on the 11-inch iPads at 100 % (25 mm at LARGE; P12). A hand that grips the lower half, where the stick
  rests (TL:65-76), moves up to reach it; on a stand or a lap (about two thirds of tablet use, Hoober via touch.md §8) any
  finger reaches either. Which grips work is for the device test (row 10).

**The ride.**
- **The rule:** PHONE's centre is `Lerp(home, spot, FrontRoomsPhone.Lift)` in TL. Lift is the raise's eased pose,
  written once a frame (PV:1579-1597).
- **Its drawn disc takes the finger first.** During the raise the key rides down and left while the glass rises through
  that path: on every phone its disc lies on the glass + 8 pt from about 0.074 to 0.253 s into the raise, and on the glass
  itself from 0.076 to 0.210 s (P7; the iPads' key rides up, ahead of the glass). The glass is tested before PHONE today
  (TC:1710 before TC:1718), so as drawn today a tap on the key 0.1 s into the raise would be a map or soft-key tap. Option
  A's order is: pause (TC:1705), **PHONE's drawn disc** (radius 28 × the controls scale), the glass + 8 pt, then the rest of
  PHONE's hit circle. The touch canvas draws the disc above the glass (order 490 against 50, PV:41), so a finger is always
  on what it sees. At rest the disc keeps 12 pt off the glass; only at CONTROLS SIZE 140 % on the Duo outer does it reach
  7.7 pt into the glass's margin, never onto the glass, and the disc wins there too (P7).
- **The hit and the drawing read the same centre:** the hit test (TC:1718) and the drawing (TCV:935-938) both read it, the
  layout's own promise (TL:4-6). The give-way motion is not used for this: it eases only the drawing, over 0.28 s
  (TCV:343-352), while the hit jumps at once.
- **Timing:** up in 0.35 s, back in the 0.15 s drop. **Under Reduce Motion** Lift jumps (PV:1594), and Reduce Motion is on
  whenever the OS asks or CAMERA MOTION is 0 (HH:599, SET:84). There the key **cross-fades**: it fades out at its home and in
  at its spot in the view's reduced duration (at most 0.108 s, TCV:341), so it never simply vanishes from under the thumb;
  the hit moves at once. 教程设计's beat shows where it goes. A still outline at the home for a run's first raises is an
  option for the device test. See `images/handheld_place/A_raise_motion.jpg`.

**The hit, the order and the two modes.**
- **Its hit is clipped to the phone's half,** so it never takes a stick touch. PHONE is tested before the move zone
  (TC:1718 before TC:1753).
- **The glass + 8 pt comes before PHONE's undrawn hit ring.** A thumb that misses MAP to the left never puts the phone away.
- **TOGGLE: a tap puts it away, a drag turns.** Today PHONE acts at touch-down (TC:1718-1724), and the up-spot stands where
  turns start (§3.3): beside its hit only 14.5 pt of the strip is left on the SE and 2.7 pt on the Duo outer, none at
  CONTROLS SIZE 140 % (P12). So a finger that lands on PHONE while the phone is already up does nothing at touch-down; on
  release it lowers the phone (PhoneDown that frame, PH:203-209), unless it slid more than 12 pt first, in which case it has
  become a look and turns the view, as a thumb that starts on USE does (UseLookSlop, TC:146; TC:1944-1947). There is no time
  limit, as for every other touch button (TC:2127). The finger that raised the phone landed while it was down: it still
  raises at touch-down, and its own release does nothing. Lowering takes one tap; the drop itself stays instant (A72,
  SPEC:38).
- **HOLD: the key stays under the thumb.** The raising finger keeps PHONE's role wherever it slides, and its release lowers
  (TC:1718-1724, TC:2113-2114, PH:188-201). Its home is under the glass, 1-3 mm from the map's centre on iPhones, where the
  player's own room is drawn while the map follows (MAPDOTS:276-290). So while a finger holds PHONE, its lit key is drawn
  under that finger, pressed (TCV:943), wherever it slides; it rides to its spot only when no finger holds it (TOGGLE, or
  HOLD after a raise from code, PH:191-193). 教程设计's beat teaches "slide your thumb off the glass and keep holding"
  (`images/handheld_place/A_iphone16pro_hold.jpg`).

**PHONE while the phone is up** (100 %; mm at each panel's density; the full table at CONTROLS SIZE 80-140 % is P4):

| device | spot | centre (pt) | from the right edge, up (mm) | PHONE today (mm from the right edge) | disc to the crosshair (pt) |
|---|---|---|---|---|---|
| iPhone SE | flank | 388, 92 | 43, 14 | 21 | 75 |
| iPhone 13 mini | flank | 484, 113 | 51, 17 | 28 | 73 |
| iPhone 15 Pro / 16 Pro | flank | 502-516, 113 | 58-59, 19 | 32 | 78-83 |
| iPhone 15 / 16 Pro Max | flank | 559-573, 113 | 62-63, 19 | 32 | 103-109 |
| iPhone 16e | flank | 508, 113 | 56, 19 | 30 | 84 |
| Duo outer (both turns) | flank | 382, 126 | 49, 21 | 22 | 80 |
| Duo inner | top | 895, 524 (824, 589 at LARGE) | 9, 87 | 29 | 414 |
| iPad mini 6 | top | 1023, 665 | 17, 104 | 27 | 497 |
| iPad 10th / Air 11 / Pro 11 | top | 1124-1154, 600 | 11, 115 | 34 | 521-533 |
| iPad Air 13 / Pro 13 | top | 1310-1320, 605 | 11, 116 | 34 | 588-592 |

- **On phones** the key moves 22-31 mm further from the right edge than PHONE today. That is within the sweep the thumb
  already makes to MAP.
- **On large views** it comes nearer the right edge than today, and higher (above).
- **No verified millimetre reach** exists for two-thumb landscape play (touch.md §8). These are distances for the device
  test.

### 3.3 Looking and turning while reading

- **The rule is unchanged.** A look starts in the right half under the top band, off the glass + 8 pt, off PHONE's hit and
  off pause (TL:202-207, TC:1761-1765). A drag that starts on PHONE also becomes a look (§3.2).
  - The handset's plastic is look ground.
  - A look keeps looking as it sweeps over the glass (TC:1936-1940).
- **What is left of the right half** (today in brackets):
  - SE 22 % (57 %);
  - Face ID iPhones 38-39 % (67-68 %);
  - Duo outer 27 % in turn 3, 32 % in turn 4 (54 %);
  - Duo inner 48 % at 100 % (72 %), about a third at LARGE;
  - iPad mini 31 % (57 %);
  - iPad 10th to Pro 11 52-54 % (74-76 %);
  - 13-inch iPads 68 % (83 %).
- **Red's scene needs no look.** The map follows the player's room until a pan (PV:1328; touch.md §4), so walking while
  reading needs only the left thumb.
- **Turning at a junction:** drag from the strip between the middle and the handset, or from the lit key. The strip is 86 pt
  on the SE, 108-127 pt on Face ID iPhones (plus their side inset), 75 pt on the Duo outer, 105-154 pt on the Duo inner,
  127 pt on the iPad mini and 202-300 pt on the larger iPads.
- **Large views held by their edges:** a gripping thumb, 40 mm or less from the right edge, reaches only the look ground
  above the glass; on the iPad mini and the Duo inner at LARGE that is a band about 9-10 mm tall, and PHONE's hit takes a
  quarter of it (ergonomics review E7). Turning there is for the device test (row 10); the gyro helps.
- **The gyro:** "while touching" turns the view by the device whenever the walking stick is held (TC:2311-2312). It is off
  by default (SET:58); 教程设计 may mention it (§12).

### 3.4 Pause

- **What the code does today.** Pause stands 28 pt from the right edge, 34 pt under the top safe inset (TL:181-185), and is
  drawn in along a rounded corner's diagonal until its hit keeps the HUD's 16 pt from the curve (TL:188; HH:425-439,
  HH:465). On iOS 26 and later the game reads the real radii (NATIVE:16-34, NATIVE:130-147; HH:156-168), so on every Face
  ID iPhone pause stands 10-16 pt in and 7-13 pt down from its square-corner place, and at the right edge its square lies
  on the glass (P6). The radii are the published ones (13 mini 44 pt, 16e 47.33, 15 / 15 Pro / 15 Pro Max 55, 16 Pro /
  16 Pro Max 62, or 55 by some tables); a device log confirms them (FRLogNativeLayout, NATIVE:36-40).
- **The rule:** while the phone is up, pause keeps its 44 pt square off the glass + 8 pt.
  - On a display with a rounded top corner it drops along the right edge just out of the corner's zone (its centre at or
    below the screen's height less the radius), where the corner rule leaves it.
  - It moves outward where the side inset allows, at most 6 pt of its hit off the screen.
  - With neither (the SE's square corners; the Duo outer in turn 4, whose top corners are 8 pt) it moves up, and its keycap
    meets the top edge.
  - Moving it up is impossible on Face ID iPhones (the glass's top is 26-34 pt under the screen's top), and moving it out
    alone is undone by the corner rule; hence the drop.
- **Where it moves** (P6):

| device | today, iOS 26+: its square on the glass | option A (iOS 26+) | below iOS 26 (square corners) |
|---|---|---|---|
| iPhone SE | 44 x 10 pt | up 18 pt, to (639, 359) | the same |
| iPhone 13 mini | 10.9 x 37.1 | down 10 pt and out 8.5 pt, to (792.5, 331); 2 pt of the hit off the screen | out 8.5 pt |
| iPhone 15 / 15 Pro | 4.6 x 38.9 | down 21 pt, to (824, 338); 1 pt clear of the glass + 8 | clear |
| iPhone 15 Pro Max | 4.6 x 34.2 | down 21 pt, to (904, 375) | clear |
| iPhone 16e | 14.6 x 36.4 | down 13 pt and out 11 pt, to (827, 342.7); 5 pt of the hit off the screen | out 11 pt |
| iPhone 16 Pro / 17 Pro | 1.6-3.5 x 37.6-39.7 | down 21-28 pt, to (846, 340-347) | clear |
| iPhone 16 / 17 Pro Max | 1.6-3.5 x 32.9-35.1 | down 21-28 pt, to (928, 378-385) | clear |
| Duo outer, turn 4 | 44 x 10 | up 18 pt, to (650, 450) | (the Duo's corners are in the code) |
| Duo outer turn 3, Duo inner, every iPad | clear | clear without moving | clear |

  Every new place is clear of a right-side island's or notch's 12 pt (the island spans about y 138-264 pt on a 16 Pro).
- **Its drawing follows its hit.** Today pause's give-way is drawn through GiveWay, whose 0.28 s ease restarts whenever its
  target moves (TCV:897-901, TM:86-95), while the hit reads PauseCenter at once (TC:1705): the split this proposal rejects for
  option C's PHONE. The raised-phone give-way is therefore drawn at its live centre on Lift, as PHONE is (2-4 lines in TCV);
  the camera and corner give-way keep their ease.
- **It fixes B7:** a tap meant for the floor switcher's right end no longer pauses the game.

### 3.5 The rest guard

- **The rule:** a finger on the glass that has not moved past the slop (PV:1270) for 0.5 s is a rest. Its lift is not a
  tap. This is touch only; the desktop pointer is unchanged. 0.5 s is the start value (the platforms' own long-press time;
  more than twice the look tap's 0.22 s, TC:138); the device test sets it.
- **Why:**
  - At the far right the walking player's right thumb rests on the glass's lower right: the soft keys, zoom + and the
    palette.
  - A glass tap has no time limit today (PV:1346-1356; `Finger.startTime` is written at PV:1275 and read nowhere).
  - So a parked thumb taps when it lifts (B8b).
- **Cost:** no glass control needs a long press. But a deliberate press held past the threshold does nothing, and the glass
  shows no pressed state (the touch buttons do, TCV:903-904), so a slow press while walking can fail silently. Test row 6b
  times 0.3-0.8 s presses while walking.
- **Scope:** it stops a still thumb's lift. A grip that creeps past the slop (8.8 pt on a 16 Pro) pans the map and turns
  following off (PV:1306-1307, PV:1328); only a tap on the floor label brings following back (PV:1365-1366). On the SE, the
  Duo and the iPads the glass's last column lies on the physical edge, so row 6b also tests a grip creeping there. Levers if
  either fails: the guard only while the stick walks, a longer threshold, or following again after a few seconds without a
  pan.
- **Optional, for the device test:** thumbs-first also stops a rest from pairing into a pinch (PV:1285-1297). That may
  catch a slow two-finger pinch, so it waits on the test.

---

## 4. LEFT-HANDED

- **Today** LEFT-HANDED (SET:48) mirrors the stick's rest, USE, PHONE, the close-up's BACK and both zones (TL:70, TL:96,
  TL:112, TL:130, TL:199, TL:206).
  - The glass reads no handedness (PV:161-188).
  - Left at the right edge, the phone would sit on a left-handed player's stick and leave 10-69 % of the move zone
    (FOOTPRINT T7b). That is exactly what Red's reason forbids.
- **Option A mirrors the phone with the setting** (`images/handheld_place/A_iphone16pro_lefthanded.jpg`):
  - the glass's left edge goes on the left safe edge, at the same size;
  - PHONE rides to the handset's right flank (phones) or its top left (large views);
  - pause stays at the top right, unmirrored as today (TL:181-185), so it never meets a left glass.
- **What it leaves** (P5):
  - picture on the right: 53.9 % on the SE, 55.2-56.5 % on Face ID iPhones, 51.4 % on the Duo outer, 57.6 % on the Duo inner
    at 100 %, 51.1 % on the iPad mini, 58.6-64.5 % on the larger iPads;
  - the frame stays 9-199 pt short of the middle;
  - the stick's half (now the right) is 100 % free.
- **The HUD's top-left blocks.** The HUD's zone name and key line hang from the top left of the bleed safe area (G:4474,
  G:4476) and are not mirrored; the zone shows whenever play runs (G:4886). The phone layer draws over the HUD (order 50
  against the HUD canvas's 0; PV:41, G:4241), and the touch canvas over both. Under LEFT-HANDED (P8):
  - on every iPhone the left glass covers the key line wholly (150 x 22 pt) and the zone block's lower 10-30 pt of 40;
  - on the Duo outer it covers the key line (16 pt in turn 3, all of it in turn 4);
  - on the iPad mini, and at LARGE on the Duo inner, the mirrored top spot's disc sits on the key line (22 pt) and the
    zone's lower 15-16 pt; at LARGE on the 11-inch iPads it touches the key line (4-6 pt);
  - on real Face ID iPhones the zone block is also dropped by the rounded corner (G:4578-4579), so the overlap is if anything
    larger.
  - **The ask** (to the HUD's owner, §8.1): under LEFT-HANDED with the phone up, the zone name and key line stand right of
    the raised glass, or right of PHONE's disc on large views. Until then they show through between the dots. The
    right-handed phone meets only the flash line and the threat readout (off by default), §8.1 risk 6.
- **The Duo inner in turn 3:** the FaceTime camera, when it runs, sits at the bottom left (215.7, 21, 58 x 37 pt; HH:78
  turned), 2.8 pt into a left glass at Measure's 55.2 pt and inside the HUD's 12 pt camera gap (HH:422). The left glass in
  turn 3 stands at 70.2 pt whether or not the camera runs (§2.3): no size cost (its top 552.9 pt at LARGE, under 614).
- **The handset is not mirrored.**
  - A 1990 handset was never made mirrored, and a mirrored mesh would mirror its word mark and keypad (body.md §3.6).
  - At the left, its knob faces the middle.
- **Keyed on the setting** (`FrontRoomsSettings.TouchLeftHanded`), never on the input in hand, so a pad connecting never
  moves the phone.
  - `Measure` reads the setting, and `EnsureMetrics` keys on it.
  - The setting's change raises `Changed` (SET:150), not `FrontRoomsPhoneSettings.Version`, which is the cache's key today
    (PS:41).
- **Red's words name the left stick and the far right; his reason says mirror.** That is question 2 (§14).

---

## 5. Pads and keyboards on a handheld; N30's hints

- **The phone never moves with the input in hand:** one place per device and hand.
- **What hides:** a pad or keyboard hides the stick, USE, RUN and pause (TCV:881-884) and PHONE (TC:206). The phone's keys
  work as on a desktop (touch.md §2.11).
- **N30 (landed 17:18) puts its column right of the body:** x0 = max(BodyRect.xMax, flash.xMax) + 12, limit
  safe.xMax − 16 (HINTS:637-650).
  - At the far right there is no room there on any handheld: −96 to −162 pt (FOOTPRINT T9).
  - The ladder never drops a hint (HINTS:643), so the hints would run off the screen.
- **Option A's rule: the column on the phone's inner side, by view** (P9):
  - **Phones** (short side under 600 pt): the landed rule mirrored, kept off the flash slot (walk-first's). Each line ends
    12 pt left of the body and of the HUD's flash slot, whichever is further left; the far limit is the bleed safe area's
    left edge + 16. The rows are as landed: the foot is the glass's bottom or the safe bottom + 16, whichever is higher
    (HINTS:638), and the ladder is the same (HINTS:643-663). So the hints stand low at the bottom left of the visible half,
    in the periphery (`~/FrontRoomsInteractionWork/phone/runs/handplace/final/mocks/A_iphone16pro_pad.png`). They stand 220-266 pt (37-44 mm) from the phone they describe: a
    column beside the body would put its top row 20-28 pt under the crosshair on phones.
  - **Large views** (iPads, the Duo inner): beside the body, its foot over the flash slot (the slot's top + 12, safe bottom
    + 72). Each line ends 12 pt left of the body; the top row stands 137-333 pt under the crosshair, so the hints stand next
    to the phone they describe (`images/handheld_place/A_ipad11_pad.jpg`).
  - **The flash slot is G's own:** frame-centred, min(410, safe width − 32) wide, from safe bottom + 8, 52 pt tall (G:4465,
    G:4478-4479).
  - **The bleed area, not iOS's.** N30 lays its column in iOS's own safe area (HINTS:621, HINTS:629) and centres its copy of
    the flash slot there (HINTS:633-634). On the settled Duo outer in turn 3 iOS insets the left edge by 84 pt (HH:75): the
    inner-side room would be 64 pt, and English hints (at most 83 pt; the ladder's scale floor 0.9, HINTS:153, gives 74.7)
    would wrap. A's rule uses the bleed safe area, as the glass and the touch layout do, and G's frame-centred slot: 106 pt.
- **Room** (P9): SE 100.5 pt, Face ID iPhones 123-183, Duo outer 106, Duo inner 512, iPad mini 540, larger iPads 653-849.
  - English pad hints are at most 83 pt wide, so they fit everywhere at scale 1.
  - The longest language (about 143 pt) takes the ladder's scale or wrap step on the smallest screens, as the landed code
    already does.
- **Under LEFT-HANDED** the landed right-hand rule works unchanged (the SE's room is 100.5 pt, symmetric). **The desktop**
  keeps the landed rule; under question 1b's slide, the inner side as on phones.
- **iOS's own safe area at launch:** on the Duo outer at launch, in turn 4, its 82 pt bottom band lifts the foot to 98 pt.

---

## 6. The raise, the lower and the body (with 游戏视觉)

- **Unchanged:** the phone rises straight up from below the frame at its own place.
  - The layer and 游戏视觉's body both move by (1 − Lift) × the knob's travel (PV:1010-1016, PV:1055-1056; PB:601-602).
  - 0.35 s up, readable from Lift 0.72, a 0.15 s drawn drop, control free at once, instant under Reduce Motion (P:23-27;
    PV:1579-1597).
  - At the far right it comes up out of the bottom-right corner, as if lifted in the right hand.
- **The only new motion is PHONE's ride** on the same Lift (a cross-fade under Reduce Motion), and pause's raised give-way
  drawn at its live centre (§3.2, §3.4).
- **No diagonal or sideways entry:** it would need an x term in both the layer and the body (body.md §8.4) for little gain.
- **From the dock:** a grab raises the phone at its place, now the edge (P:196, P:267-275).
- **For 游戏视觉, nothing is required.** Quality items that move with the place (body.md §3.3):
  - the vignette compensation at the glass's outer corner rises from ×1.33-1.43 to ×1.71-2.04 (PB:1087-1095); the 8-bit
    case clips sooner;
  - the lens pre-warp's leftover rises from 0.16-0.50 px to 0.60-1.64 px (PB:1142-1157);
  - the handset's face under the Duo's lifted glass (§2.3);
  - the ×0.80 world dim (A76) is unchanged;
  - under question 1b's desktop slide, the WebGL body's inner side wall (134 px wide at 1080p, body.md §3.5).

---

## 7. The desktop (question 1b)

- **Red holds the desktop up as the reference:** "就像是电脑端的逻辑一样，手机是作为一个不会独占全屏的内容存在的". SPEC:41 keeps
  it at the bottom centre.
- **At its default (100 %) it meets his clauses.** At 1080p the body takes 24 % of the width and 13 % of the picture, and the
  crosshair is clear (P10; FOOTPRINT T2; the desktop tile of `images/handheld_place/A_overview.jpg`, the game's own capture).
- **At large text it does not** (P10; FOOTPRINT T8, T8b):
  - the shell stands over the crosshair from 125 % on every Latin desktop (at 1080p and 125 % its top is at 632 px, the
    crosshair at 540), and the glass from 150 %;
  - at 200 % the body box covers 48 % of a 16:9 picture and 53 % of a 16:10 one (a MacBook);
  - in 4:3 and 5:4 windows it covers more than half from 175 % (64 % and 68 % at 200 %);
  - reading (a) can never hold at the bottom centre.
  - So at its top steps the desktop keeps neither 最少百分之50 nor 一边看地图一边前进 (`images/handheld_place/ref_thumbs_desktop_1080p_200.jpg`,
    `images/handheld_place/cmp_desktop_1080p_200.jpg`).
- **Keep it (options A and C):** the desktop stays exactly as Red knows it; at large text the phone covers the heading.
- **Or take B's desktop half (question 1b):** from the step where the shell's top would reach the crosshair (125 % on every
  Latin desktop), the phone slides right just far enough that its frame stays 20 u past the middle (walk DESIGN §9).
  - That leaves 51 % clear, at a glance of 10.7-13.6° (3-9° today).
  - CJK at 720p, at 1366 x 768 and in a 5:4 window slides from 100 % (P ≥ 2, PV:177).
  - The MacBook at 200 % runs the body 113 px off the right edge; the glass stays whole.
  - 4:3 and 5:4 windows at 200 % still cannot keep the crosshair clear.
  - Cost: the phone jumps between 100 % and 125 % (the settings preview shows it); one rule and one constant in `Measure`
    (the shell's top, 0.259 × the glass's height, 游戏视觉's kit); N30's inner side on the slid desktop; 游戏视觉's WebGL
    check; SPEC:41's desktop line.
- **Recommended: take it** (with A on handhelds). The players who choose large text are the ones who most need to see where
  they walk; with it, the promise "the phone never covers the heading and leaves at least half the picture" holds on
  every platform at every text size but the 4:3 and 5:4 windows' 200 %; and 100 % stays exactly as Red knows it. It is
  independent of the handheld choice.
- **Moving the desktop to the far right always** would cost a 16-26° glance from the crosshair on large monitors (body.md
  §5.2). Not proposed.

---

## 8. The options (recommended first)

### 8.1 Option A (recommended): never past the middle, held in the right hand

**What the player feels.**
- **iPhone.**
  - I tap PHONE. In a third of a second the handset comes up out of the bottom-right corner and stands against the right
    edge.
  - The yellow PHONE key rides with it to the handset's flank, low, beside the soft keys.
  - The left half stays the corridor: the crosshair I steer by, the floor ahead, my stick.
  - I keep walking with my left thumb, slowly, as the raised phone always makes me. The map follows me, and I glance
    right about 6-7°.
  - My right thumb rests on the map's keys; lifting it does nothing. To turn, I drag from the strip beside the handset,
    even if the drag starts on the yellow key.
  - To put the phone away, I tap the yellow key: one sweep left along the soft keys.
  - In HOLD, the yellow key stays under my thumb; I slide it off the map and keep holding.
- **iPad.**
  - The same. The key waits on the handset's top: 17 mm from the right edge and 12 mm from the top on an iPad mini, 11 mm
    and 42 mm on an iPad 11 at 100 %. Holding the lower half, I move my thumb up to it; on a stand any finger reaches.
  - At bigger text the phone stops growing where it would reach the middle, and the big letters come one step sooner on
    the 11-inch iPads, two on the 13-inch.
- **iPhone Duo.** On the outer display the phone is 14 % smaller than today, but its letters are no smaller than an iPhone
  16 Pro's. Turned camera-down, it stands a little higher, so the camera never sits on its keys. On the inner display it
  is today's size at 100 %; at bigger text it stops at the middle and the big letters come one step sooner.
- **LEFT-HANDED:** everything mirrors; the HUD's room name and key line are asked to step aside.
- **Pad in hand:** the phone stays put; small key hints sit low on the left (phones) or beside the phone (iPads).
- **Reduce Motion:** the key fades from under my thumb to its spot.
- **Desktop:** nothing changes at 100 %; at large text, question 1b.

**Cost.**

| file or doc (owner) | change | about |
|---|---|---|
| PV (ours) | `Measure` (PV:161-188): the handheld x (PV:180); the cap on (`HandheldGlassCap = BodyHalf`, PV:52), D21's −1.5 px in GlassCapDot's room (PV:203), `GlassCapApplies` widened to every handheld (PV:194-195); the Duo's lift, top limits and one-size minimum; LEFT-HANDED. The `EnsureMetrics` keys (PV:1623-1624). The rest guard in `Up` (PV:1346-1356). The comments that say "bottom centre" (PV:8-22, PV:148-160, PV:439-445, PV:2092-2095) | 75-95 lines |
| HH (ours) | a public helper giving the Duo outer's camera and corner radii for either turn, for the one-size term (from HH:291-297, HH:391-415) | 10-15 |
| TL (ours) | `PhoneButtonCenter` (TL:116): the live ride, the up-spot (flank or top), and under the holding finger in HOLD. Pause's give-way to the raised glass, with the corner-zone drop (TL:181-188) | 40-50 |
| TC (ours) | the order: pause, PHONE's drawn disc, the glass + 8, PHONE's hit ring (TC:1705-1734); PHONE while up acts on release and slides into a look (TC:1718-1724, TC:1925-1947, TC:2113-2114); PHONE's hit clipped to its half; `PhoneBackShown` false at the side (TC:208) | 25-35 |
| TCV (ours) | PHONE drawn at the live centre (TCV:935-938), under the holding finger in HOLD, cross-fading under Reduce Motion (TCV:341); pause's raised give-way drawn live (TCV:897-901) | 15-25 |
| HINTS (ours, N30) | the inner-side column by view (far left on phones, beside the body on large views), the bleed safe area and G's frame-centred slot (HINTS:621-650); one Editor test per side and view (its test `Editor/Input/FrontRoomsPhoneHintsTests.cs` pins no placement today) | 25-35, plus tests |
| D21 (ours, landed 18:54) | nothing apart: A78's landing sets its parameter and takes its margin (the PV row) | 0 |
| touch preview (ours, `runs/touchpreview`) | nothing for the place: `Preview` draws the whole screen through `EnsureMetrics` and `Measure` (PV:446-449, PV:2076-2103, PV:1612-1639), so A's cache keys must sit in `EnsureMetrics`. Its "bottom centre" wording and its title-collision figures change; its mock 10 shows D21's 344.3 pt, not A's one size (cosmetic). Its placeholder handset is a third narrower than play's body (body.md §2.4); giving it play's proportions is optional | text |
| 信息设计 | confirmed 12-04 20:3x: the caps with D21's margin (Duo inner 482.7, iPad mini 574.5, iPad 11 598.5, Pro 11 614, Air 13 693, Pro 13 698 pt: their 17:26 caps less 0.3-1 pt) and the Duo outer's one size (341.7 against their 344.3); they re-render the cap PNGs and VL526 to this rule. Spec §3.3 (PHONE_SCREEN_SPEC.md:207-209) after Red | small |
| 游戏视觉 | nothing required; the quality items of §6. GV item 7 (GV:24) after Red. Under 1b, the WebGL side wall | 0 |
| 设置菜单 | IA §8.6 (IA.md:244-259) and its two §8.5 item 3 rows (IA.md:242) no longer describe the glass; IA §8.7's LARGE table (IA.md:274-282: the iPad 11" 0.50 in, the Pro 13" 0.62 in, and the Duo's rows) changes. All rewritten after Red. No settings row changes | text |
| 教程设计 | the first raise's teaching (`40_phone_teaching.md`): one beat showing where PHONE goes while the phone is up, and in HOLD "slide your thumb off the glass and keep holding"; optionally the gyro's "while touching" | one beat |
| 系统设计 | SPEC §3 already says far right, the left stick and 50 % (SPEC:41). Add: LEFT-HANDED mirrors; one size per display; the desktop unchanged or sliding from 125 % (1b). A72 (one input raises and lowers, SPEC:38) stands | text |
| 关卡设计 (owner of G and GP, RULES §3) | optional asks, to the mobile HUD block (`ApplyMobileSafeAreaLayout` G:4414-4517, `UpdateMobileGiveWay` G:4563-4589; a handheld block, whose owner 总控 rules on): the flash slot and the threat readout give way to the raised glass and to PHONE's top spot; under LEFT-HANDED the zone name and key line give way right of the raised glass. The caption lift tests the glass + margin instead of BodyRect (GP:311-321) | 15-25 / 3 |

In all, about 190-255 lines of C# in six of our files (PV, HH, TL, TC, TCV, HINTS), plus N30's tests. Rule 25's gate applies.

**Risks.**
1. **Reach to the key on the largest phones**: 62-63 mm from the edge on a Pro Max; on large views the key is high (12 mm
   from the top on an iPad mini). Device test. The fallback lever is thumbs-first's pull-down on the soft keys, which needs
   A72 amended (SPEC:38: "One input raises and lowers the phone").
2. **Habit taps at PHONE's old home**, now the map's middle. A quick tap with no stamp picked can take a stamp off. The ride
   (or the cross-fade) shows where PHONE went, and the rest guard stops long rests. Device test: count them in a first
   session.
3. **Narrow turning ground** on the SE (86 pt) and the Duo outer (75 pt). Turns start there and cross the glass; a drag from
   the lit key turns too. The gyro is the relief.
4. **The physical edge** on the SE, the Duo and the iPads: the glass's last column (zoom +, DOCS, the scroll bar) meets it.
   The rest guard stops a still thumb's lift; a grip that creeps pans the map and turns following off (§3.5, row 6b).
5. **The Duo:** the glass jumps 32 pt on a turn. Unity reads the Duo at 326 dpi (CONTRACT.md:251); if an update learns its
   460, the inner display's 100 % glass grows to 568.5 pt and the cap holds it at 482.7 (P2b).
6. **The HUD over the glass:** right-handed, the flash line overlaps the glass's lower left on phones (70-163 x 50 pt), and
   the threat readout (an assist, off by default; G:4890-4892) the glass's top and PHONE's top spot on the iPad mini (16 pt)
   and on the Duo inner at LARGE (15 pt). Under LEFT-HANDED, the zone name and key line, which are on by default, sit under
   the left glass (§4). All show through between the dots, or under PHONE's disc, until G gives way (body.md §2.8, §4.5).
7. **Captions** fly to the top whenever they meet BodyRect, even where they meet only plastic (GP:318).
8. **The post at the edge** (§6): 游戏视觉's quality items.
9. **Pause's places rest on published corner radii** (§3.4). A device log confirms them before the build's test.
10. **Computed, not played.** The mocks are composites (§15).

### 8.2 Option B: half plus a heading margin (walk-first's rules on top of A)

**What changes from A.**
- **Handhelds:** the frame keeps 16 pt past the middle: half the HUD's 24 pt crosshair rect plus 4 (G:4305). So 16 pt of
  world stays between the crosshair and the phone, even on the capped screens.
  - The cap: `P <= floor(192 * (safe.xMax - view.x / 2 - 16 * PointScale - 1.5) / (72 + 192 * L)) / 192`.
  - It binds where (a) binds: Duo outer 327.7 pt, iPad mini 558.5 at 100 %; at larger text Duo inner 466.3, iPad 10th / Air 11
    582.5 and Pro 11 597.5 (from 125 %), Air 13 677 and Pro 13 682 (from 150 %).
  - One size per display holds by itself: the Duo outer's left glass in turn 3 tops out at 374 pt, under the camera's
    387.7.
- **Desktop:** B's desktop half, as question 1b describes (§7).
- **Touch, LEFT-HANDED, pads, motion:** as A.

**What the player feels.**
- On the Duo outer and the iPad mini the phone stands a finger's width further from the crosshair. Its letters are 3-4 %
  smaller than A's: Duo outer 0.105 → 0.101 in, iPad mini 0.165 → 0.161. At LARGE the Duo inner and the larger iPads lose
  2-4 % too (Duo inner 0.296 → 0.286 in).
- On every iPhone, on the Duo inner at 100 % and on the larger iPads at 100 %, nothing differs from A.
- On a desktop at large text the phone steps aside to the right, so the crosshair is never under it (but 4:3 and 5:4
  windows at 200 %).

**Cost:** A, plus the margin term in `GlassCapDot` (one parameter) and B's desktop half (§7).

**Risks:** A's, plus 3-4 % less text on two screens at 100 % (and at LARGE on the larger ones) for a margin the drawn crosshair
does not need on handhelds (§1.2), and the desktop's jump between 100 % and 125 %.

The two halves of B (the handheld margin and the desktop slide) can be taken apart: question 1b is the desktop half alone.

### 8.3 Option C: least change (A's place and size, the least touch work)

**What changes from A** (least change DESIGN §3):
- **PHONE** waits beside the glass at its own row (USE's height + 78k, 197-280 pt up), not low on the flank or on the
  handset's top. It glides there with the existing give-way, so for 0.28 s its drawing lags its hit. It keeps today's
  touch-down action: a turn that starts on it puts the phone away.
- **Pause, the glass's tap rule and the touch order stay as today.**
  - Pause keeps 44 x 10 pt (SE) and 44 x 12 pt (Duo outer turn 4) of the glass's corner, and on iOS 26 and later
    4.6-14.6 x 33-40 pt on every Face ID iPhone.
  - A resting thumb still taps when it lifts.
- **No one-size rule:** the Duo outer is 344.0 pt right-handed (letters 0.106 in), and a left-handed player's phone resizes
  0.7 % between the turns.
- **N30, LEFT-HANDED (with its HUD ask), BACK, the raise and the desktop:** as A.

**What the player feels.**
- On the SE and the Duo outer the bright PHONE key waits 6-21 pt from the crosshair the player steers by
  (`images/handheld_place/cmp_A_vs_C_iphoneSE.jpg`).
- On an iPad held by its edges, PHONE is 76-84 mm in from the edge: a reach across.
- A thumb parked on the glass can change a page or a stamp when it lifts; a tap on the floor switcher's right end can
  pause the game.

**Cost:** about 80-110 lines (least change DESIGN §9): no live ride, no pause give-way, no rest guard, no one-size term.

**Risks:** A's, plus least change's own R1 (iPad reach), R7 (pause over the glass) and R8 (PHONE beside the crosshair), the
glass's untimed tap and the touch-down PHONE in the turning strip.

### 8.4 Considered and not proposed

- **Reading (d), glass only:** it fails the literal 50 % on four Duo and iPad mini rows (41-46 % shown), and puts plastic on
  the crosshair.
- **The whole handset inside the frame:** it costs 13-30 % of the text on the SE, the Duo and the iPads (context.md §4.3).
  The frame already crops the phone's foot by design (GV:24, GV:129).
- **A 16 pt margin from the display's physical edge** (P2/P5): it costs 3-5 % of the text where the cap binds, and on the
  SE it puts plastic over the crosshair (thumbs DESIGN §2.1).
- **"Beside the heading" instead of the far right:** it breaks the literal 最右侧 for a 1-3.5° shorter glance (walk §3.4).
- **Tap the world to lower, or the stick steers while the phone is up:** the first goes against A72, the second against
  three-platform parity (walk §5.6).
- **The pull-down on the soft keys** (thumbs-first): a second lowering input, against A72 as written. It is kept as the
  device test's fallback.
- **Routing PHONE's ride around the rising glass** instead of testing its disc first: it works only per device and size;
  the test order holds everywhere.

---

## 9. The footprint table (all options)

The full table is `../footprint/FOOTPRINT.csv` (1,201 rows, LF): every device, turn, step, desktop language, reading and Duo
anchor (the Duo at 460 dpi, and without the margin). Its key tables are FOOTPRINT.md T1-T10. The caps each option builds, at
326 dpi and with D21's margin, are in `proposal_numbers.out` P1:

| device | today 100 % (top step) | A: cap, frame's edge past the middle | B: cap, edge | C: cap | binds from |
|---|---|---|---|---|---|
| iPhone SE | 319 (319) | 338.0, +0.5 | 321.5, +17.0 | 338.0 | never |
| iPhone 13 mini | 318.7 (318.7) | 361.5, +0.3 | 345.1, +16.3 | 361.5 | never |
| iPhone 15 / 15 Pro | 334 (334) | 372.3, +0.3 | 356.0, +16.7 | 372.3 | never |
| iPhone 15 Pro Max | 365.3 (365.3) | 413.0, +0.7 | 396.7, +16.7 | 413.0 | never |
| iPhone 16e | 331.3 (331.3) | 380.3, +0.7 | 364.3, +16.3 | 380.3 | never |
| iPhone 16 Pro / 17 Pro | 341.7 (341.7) | 380.3, +0.7 | 364.3, +16.3 | 380.3 | never |
| iPhone 16 / 17 Pro Max | 374 (374) | 422.0, +0.3 | 406.0, +16.0 | 422.0 | never |
| Duo outer (both turns) | 396 (396) | 341.7, +2.7 | 327.7, +16.7 | 344.0 | 100 % |
| Duo inner (both turns) | 417.1 (568.5) | 482.7, +0.7 | 466.3, +16.4 | 482.7 | 125 % |
| iPad mini 6 | 626 (632.5) | 574.5, +1.0 | 558.5, +16.5 | 574.5 | 100 % |
| iPad 10th / Air 11 | 507 (697) | 598.5, +0.5 | 582.5, +16.5 | 598.5 | 125 % |
| iPad Pro 11 (M4) | 507 (709) | 614.0, +0.5 | 597.5, +17.0 | 614.0 | 125 % |
| iPad Air 13 | 507 (870.5) | 693.0, +0.5 | 677.0, +16.5 | 693.0 | 150 % |
| iPad Pro 13 (M4) | 507 (877) | 698.0, +1.0 | 682.0, +16.5 | 698.0 | 150 % |

- Glass heights are in pt.
- The A and C caps are 信息设计's 17:26 caps less D21's 1.5 px margin (0.3-1 pt), except the Duo outer's one-size rule.
- The B caps are walk-first's less the same margin, within 1 pt.

---

## 10. A77 / C's numbers for each option (系统设计's ask)

The letter is the 9-dot body (cap 7 + descender 2), in inches at each panel's real density. Double type (A77's C, LARGE)
draws it 18 dots tall.

**Lines never change, on every device and in every option:**
- single type: 11 lines of 22 columns (10 under a document's heading);
- double type: 5 lines of 11 columns (4 under a heading).

These come from the reader's fit loop (`ScreenReader`, FrontRoomsPhoneScreens.cs:786-812, the fit at :811) on the line pitch
of 14t and the soft keys of 15 or 2 + 13t rows (FrontRoomsPhoneCanvas.cs:31, :57, :59). Steps follow D21 as landed: a step
doubles when it asks more than 1.02 × the fit (`DoubleTypeStep`, PV:2177). Values agree with `../footprint/A77_C_NUMBERS.md`
to 0.001 in except where D21's margin moves a third decimal (the iPads under A and B) and the Duo inner (326 dpi).

**iPhones and the Duo** (default = STANDARD, 100 %; the Duo at 326 dpi, as main ships):

| device | default letter, in: today / A / B / C | lines | largest step, its letter (double type), in: today / A / B / C | lines | steps offered: today → A, B and C |
|---|---|---|---|---|---|
| iPhone SE (2nd, 3rd) | 0.092 / 0.092 / 0.092 / 0.092 | 11 x 22 | LARGE 125 %: 0.183 in every option | 5 x 11 | STANDARD · LARGE (125 %), unchanged |
| iPhone 13 mini | 0.090 in every option | 11 x 22 | LARGE 125 %: 0.181 | 5 x 11 | the same |
| iPhone 15 / 15 Pro | 0.102 | 11 x 22 | LARGE 125 %: 0.204 | 5 x 11 | the same |
| iPhone 15 Pro Max | 0.112 | 11 x 22 | LARGE 125 %: 0.223 | 5 x 11 | the same |
| iPhone 16e | 0.101 | 11 x 22 | LARGE 125 %: 0.203 | 5 x 11 | the same |
| iPhone 16 Pro / 17 Pro | 0.104 | 11 x 22 | LARGE 125 %: 0.209 | 5 x 11 | the same |
| iPhone 16 / 17 Pro Max | 0.114 | 11 x 22 | LARGE 125 %: 0.229 | 5 x 11 | the same |
| iPhone Duo outer | 0.122 / 0.105 / 0.101 / 0.106 | 11 x 22 | LARGE 125 %: 0.244 / 0.210 / 0.202 / 0.212 | 5 x 11 | the same |
| iPhone Duo inner | 0.128 / 0.128 / 0.128 / 0.128 | 11 x 22 | today LARGE 150 %, A / B / C LARGE 125 %: 0.348 / 0.296 / 0.286 / 0.296 | 5 x 11 | STANDARD · 125 % · LARGE (150 %) → STANDARD · LARGE (125 %) |

- If Unity learns the Duo's 460 dpi (P2b): the inner display's default letter becomes 0.174 / 0.148 / 0.143 / 0.148 in, LARGE
  the same as above, and its steps STANDARD · LARGE (125 %) in every column.
- The Duo inner's largest single-type step is 125 % (0.160 in) today and 100 % (0.128 in) under A, B and C.

**iPads** (default = STANDARD, 100 %, single type; C equals A):

| device | default letter, in: today / A / B | lines | largest step: today / A / B | its letter (double type), in: today / A / B | lines | steps offered: today → A → B |
|---|---|---|---|---|---|---|
| iPad mini 6 | 0.180 / 0.165 / 0.161 | 11 x 22 | 125 % / 125 % / 125 % | 0.364 / 0.330 / 0.321 | 5 x 11 | STANDARD · LARGE (125 %), unchanged |
| iPad 10th / Air 11 | 0.180 / 0.180 / 0.180 | 11 x 22 | 150 % / 125 % / 125 % | 0.495 / 0.425 / 0.414 | 5 x 11 | STANDARD · 125 % · LARGE (150 %) → STANDARD · LARGE (125 %) → the same |
| iPad Pro 11 (M4) | 0.180 / 0.180 / 0.180 | 11 x 22 | 150 % / 125 % / 125 % | 0.503 / 0.436 / 0.424 | 5 x 11 | as the iPad 10th |
| iPad Air 13 | 0.180 / 0.180 / 0.180 | 11 x 22 | 200 % / 150 % / 150 % | 0.618 / 0.492 / 0.481 | 5 x 11 | STANDARD · 125 % · 150 % · 175 % · LARGE (200 %) → STANDARD · 125 % · LARGE (150 %) → the same |
| iPad Pro 13 (M4) | 0.180 / 0.180 / 0.180 | 11 x 22 | 200 % / 150 % / 150 % | 0.623 / 0.496 / 0.484 | 5 x 11 | as the iPad Air 13 |

**What A77's C becomes:**
- **Desktops:** no option changes a desktop's sizes or steps; question 1b's slide moves the phone only.
- **iPhones:** nothing changes in any option.
  - About 0.10 in and 11 lines by default (0.090-0.114 in).
  - About 0.20 in and 5 lines at LARGE (0.181-0.229 in).
  - These are the figures Red decided A77's C on.
- **The Duo outer and the iPad mini:** 8-14 % smaller under A and C, 11-17 % under B, at the default and at LARGE alike.
  - The Duo outer at A's 341.7 pt draws 5.34 px a dot, the same as an iPhone 16 Pro today. 信息设计 found that the grid
    reads at every cap: "No device goes below the iPhones' own figures".
  - XAG 101 asks for 0.18 in at 100 %. The iPad mini falls to 0.165 in under A (0.161 under B). No iPhone or Duo display
    meets it at 100 % in any option, as today; all of them pass it at LARGE.
- **The Duo inner (as main ships):** 0.128 in by default in every option, as today. LARGE comes one step sooner (150 % →
  125 %) and is 15 % smaller under A and C (0.348 → 0.296 in), 18 % under B.
- **The larger iPads:** 0.180 in by default in every option.
  - LARGE comes sooner, one step on the 11-inch (150 % → 125 %) and two on the 13-inch (200 % → 150 %), and is 13-20 % smaller
    under A (16-22 % under B): under A, 0.495 → 0.425 in on the 11-inch and 0.623 → 0.496 in on the 13-inch.
  - The 11-inch iPads go from three choices to two (STANDARD · LARGE), as on the iPhones; the 13-inch ones go from five to
    three.
  - The largest single-type step on the 11-inch is 125 % (0.225 in) today, and 100 % under A and B.
  - On the 13-inch it is 175 % (0.309-0.312 in) today, and 125 % (0.225 in) under A and B.

---

## 11. The three designs, scored

Scores are 1-5. Each group's rows are averaged (Red's words: five rows; comfort: three), then weighted: Red's words ×2,
the player's comfort ×2 and each of the last four rows ×1, because Red asked for both without thrift. Rescored at the fixer
stage: the desktop now counts in "at least 50 %" and "reading the map while walking" (it had been left out); "like the
desktop" no longer penalises a slide that keeps the desktop's logic; and the reviews found pause drawn at the square-corner
place in every design's iPhone mocks and the raise sheets' key crossing the glass unremarked, and that thumbs-first's pause
rule (up, else out) fails on iOS 26's corners.

| criterion | least change (minimal) | walk-first (walk) | thumbs-first (thumbs) |
|---|---|---|---|
| Red's words: far right | 5 | 5 | 5 |
| the left stick clear | 5 | 5 | 5 |
| at least 50 % | 4.5: handhelds yes; the desktop over half at its top steps | 5: handhelds with 16 pt to spare; the desktop slides (but 4:3 / 5:4 at 200 %) | 4.5: as minimal |
| like the desktop | 5: unchanged | 4: the desktop's logic kept, its place changing from 125 % | 5: unchanged |
| reading the map while walking | 2.5: the lit PHONE 6-21 pt from the crosshair on the Duo outer and the SE; the desktop's glass over the crosshair from 150 % | 4.5: a heading margin and the desktop's heading clear, but PHONE at its row (18-21 pt from the crosshair) | 4: the handhelds' heading free of controls; the desktop as minimal |
| comfort: reach | 3: iPads 76-84 mm | 3: iPads 85-98 mm | 4.5: large views 9-21 mm from the right edge (high); phones 43-63 mm |
| comfort: accidental touches | 2.5: pause keeps the glass's corner; untimed glass taps; the give-way's drawing lags its hit | 3.5: rest guard; pause unchanged | 4: rest guard, the glass + 8 first; its pause rule fails on iOS 26's corners |
| turning while reading | 3 (22-68 % of the right half) | 3 (22-68 %) | 3 (22-68 %) |
| honesty of the mocks | 4: real stills and body, the 50 % line and BodyRect drawn, caveats stated; pause at the square-corner place | 4: real stills, N30's own hints, Shot frames; pause as minimal; the raise strip's key crosses the glass unremarked | 3.5: real stills and 信息设计's glass, but the flash slot drawn only in the pad mock, the pad hints a schematic box, pause as minimal, the raise sheet as walk |
| parity | 5 | 4: the desktop's place changes with text size | 5 |
| cost | 5: 80-110 lines | 3.5: plus the desktop slide | 3: about 175 lines, plus N30 and D21 |
| risk | 3 | 3 | 3.5: the pull-down conflicts with A72; PHONE inside the flash slot |
| **weighted mean** | **3.9** | **3.8** | **4.0** |

**What option A takes from each design:**
- **thumbs-first:** where PHONE waits on large views, pause's give-way (with the corner-zone drop added here), the rest
  guard, the touch order (with PHONE's drawn disc first, added here), one size per display;
- **walk-first:** PHONE's ride on the raise's own Lift (one value for the hit and the drawing), N30's rule off the flash
  slot on phones, the heading margin as option B, and the desktop slide as question 1b;
- **least change:** the desktop unchanged at 100 %, the cap applied on every handheld, and the cost discipline as option C.

**Corrections found while judging** (each checked against main):
1. **Least change's "the press is always where the disc is" holds only after the glide.** The give-way eases the drawing
   over 0.28 s (TCV:343-352, TCV:935-938), while the hit reads `PhoneButtonCenter` at once (TC:1718). Option A drives the
   centre from `FrontRoomsPhone.Lift` in TL instead. The same holds for pause's give-way (§3.4).
2. **Thumbs-first's inner-foot PHONE sits inside the HUD's flash slot on every phone** (G:4478-4479; HINTS:633-634 copies
   the box). Option A puts it 4 pt above the slot.
3. **Thumbs-first's pull-down is a second lowering input.** SPEC:38 (A72): "One input raises and lowers the phone on every
   platform." Not proposed; kept as a fallback.
4. **Walk-first's 16 pt margin rests on the 24 pt crosshair rect** (G:4305). The drawn dot is the key HUD's, r 6 + 0.75 pt
   (KH:505, KH:661), and the image is hidden when the key HUD owns the dot (G:4895). The margin is a choice (option B),
   not a need.
5. **D21's floored `GlassCapDot` needs its 1.5 px margin.** (The judge's draft said it held at 0 to +1 px; it does on the
   footprint's native views, not on the code's own Duo inner profile or on 738 of 2,201 view widths. Fixer stage, P11.)
6. **The Duo outer's one size is 341.7 pt, not 342.** The camera's keep-out over the left glass in turn 3 floors to
   1163 px, and 1163 − 138 = 1025 px.
7. **Lines are 11 x 22 in single type** (10 under a heading), not 10 x 22; 5 x 11 in double type (the reader's fit loop).
8. **Thumbs-first's and least change's N30 column** (foot over the flash slot) puts its top row just under the crosshair
   on phones. Option A takes walk-first's rule there, and the beside-the-body column on large views, where it stands
   137-333 pt under the crosshair.

The fixer stage's corrections (the Duo's 326 dpi, PHONE's drawn disc first, the tap-and-drag rule, HOLD, pause on iOS 26's
corners, LEFT-HANDED and the HUD, Reduce Motion, the rest guard's cost, N30 by view and its safe area, the desktop at large
text, the margin, the new file HH and the docs) are listed with their evidence in `FIX_LOG.md`.

---

## 12. Open points, per line

- **Red:** A, B or C; the desktop at large text (1b); LEFT-HANDED's mirror (§14).
- **信息设计:**
  - confirmed (20:3x): the caps with D21's margin (§9; 0.3-1 pt under their 17:26 caps; letters move by 0.001 in at most);
  - confirmed: the Duo outer's one size, 341.7 pt against their 344.3; they re-render `duo_outer*`, and the iPad mini's and the
    Duo inner's cap PNGs at 574.5 and 482.7 pt. Their reading verdict holds: 5.34 px a dot equals an iPhone 16 Pro's;
  - the Duo inner as main ships it (326 dpi: 0.128 in at 100 %, a 417 pt glass) against their 460-dpi row;
  - under B, the B caps and letters (§10);
  - spec §3.3 after Red.
- **游戏视觉:** nothing required. The vignette compensation and the pre-warp at the glass's outer corner; the handset's face
  under the Duo's lifted glass; GV item 7 after Red; the WebGL side wall under 1b.
- **设置菜单:** IA §8.6, its two §8.5 rows and §8.7's LARGE table after Red; the touch preview's wording.
- **系统设计:** SPEC §3: LEFT-HANDED mirrors, one size per display, and the desktop unchanged (A, C) or sliding (B, 1b). A72
  stands.
- **教程设计:** one beat in the first raise's teaching on where PHONE goes while the phone is up, and HOLD's slide-off;
  optionally the gyro.
- **关卡设计 (G, GP; 总控 on the handheld-block exception):** the optional give-way of the flash slot and the threat readout
  (to the glass and PHONE's top spot), the LEFT-HANDED give-way of the zone name and key line, and the caption lift's test.
- **Ours:** the build (§13); the device tests (§14, rows 3, 4, 6, 6b, 7 and 10-12): reach and grips, the rest guard's
  threshold, the corner radii, the Duo's camera and turn, habit taps.

---

## 13. Build sequence, against N30, D21 and the touch preview

0. **Red decides** (A, B or C; 1b; LEFT-HANDED).
1. **D21 landed** (18:54, PV 513f2b54). Its `HandheldGlassCap` is `None` (PV:52), so it changes no size until A78's landing
   sets it.
2. **A78 in one landing (ours):**
   - `Measure`: the place, `HandheldGlassCap = BodyHalf` with the 1.5 px margin, `GlassCapApplies` widened, the Duo's rule,
     one size (with HH's helper), LEFT-HANDED, the cache keys;
   - TL, TC and TCV: PHONE's ride and drawn-disc-first order, the tap-and-drag rule, HOLD's key under the finger, the
     Reduce Motion cross-fade, BACK, pause's give-way and its live drawing;
   - PV: the rest guard;
   - N30's inner-side rule by view, in the same landing: without it the hints run off a handheld's screen the moment the
     phone moves;
   - under B, also the margin term; under 1b (or B), the desktop slide.
3. **The touch preview:** nothing to build for the place, since it draws through `EnsureMetrics` and `Measure`. Its designers
   update the wording and the title-collision figures, and may give the placeholder play's proportions.
4. **Docs after Red:**
   - ours: 20D D1 (:14), D6 (:41), D7, D12 (:110), D21's notes (:269, :273, :285), D22 decision 2 (:301), D25's handheld
     placement (:467); CONTRACT.md:65,
     :200, :251, :253, :276; TL:103-106; the PV comments;
   - 信息设计's §3.3, 游戏视觉's item 7, 设置菜单's IA §8.5-8.7, 系统设计's §3.
5. **Gate (rule 25):** Roslyn mac and iOS at 0 errors and an apply dry run; land at once; one combined test at the stopping
   point (§14 rows).

**What each option changes in the work in flight:**

| | N30 (landed) | D21 (landed) | the touch preview (in design) |
|---|---|---|---|
| A | the inner-side rule by view, on the bleed safe area (§5) | `HandheldGlassCap = BodyHalf` at A78's landing; the 1.5 px margin; `GlassCapApplies` widened to every handheld; the Duo's one-size term; CONTRACT.md:251, :253 and 20D:269, :273, :285 rewritten | follows `Measure` through `EnsureMetrics`; its wording changes; if it draws touch keys, PHONE at TL's live spot |
| B | as A, plus the inner side on the slid desktop | as A, plus a 16 pt margin in `GlassCapDot` | as A; the desktop preview shows the slide from 125 % |
| C | as A | `BodyHalf`, the margin and `GlassCapApplies` only | as A, with PHONE beside the glass |
| 1b (with A or C) | the inner side on the slid desktop | none | the desktop preview shows the slide |

---

## 14. Questions for Red, and combined test rows

**Questions** (each also in PROPOSAL_zh.md, in plain words):
1. **A, B or C on handhelds?** Recommended: A.
   - B trades 3-4 % of the text on the Duo outer and the iPad mini (and 2-4 % at LARGE on the larger screens) for a 16 pt gap
     at the crosshair, which the drawn crosshair does not need on handhelds.
   - C costs less to build, but leaves PHONE beside the crosshair on small screens, pause on the glass's corner, taps from
     a resting thumb, and turns that put the phone away.
1b. **At large text on the desktop, should the phone also leave the heading and half the picture clear?** Recommended: yes,
   B's desktop half (it slides right from 125 %; 100 % unchanged). Without it, from 125-150 % the desktop phone covers the
   crosshair and at 200 % half the picture or more.
2. **With LEFT-HANDED on, does the phone go to the far left?** Recommended: yes. Your words name the left stick, and
   LEFT-HANDED puts the stick on the right. Left at the right edge, the phone would cover it.

**Combined test rows (new):**
1. Every handheld at 100 % and at its largest step: BodyRect's inner edge at or past the middle (log
   `FrontRoomsPhone.BodyRect`). Devices: SE, a Face ID iPhone, a Pro Max, the Duo outer in both turns, the Duo inner, iPad
   mini, iPad 11, iPad Pro 13, an Android 20:9 phone; and the Editor's Duo inner profile (2853 x 2007), where the margin
   matters.
2. The Duo outer in turn 4: the camera clear (the glass lifted to 78 pt). In turn 3: the top under the corner. A turn moves
   the phone and never resizes it. The Duo inner with its FaceTime camera on, right-handed, and LEFT-HANDED in turn 3 (the
   glass at 70 pt).
3. TOGGLE: a tap on the lit key at its up-spot lowers the phone on every device at CONTROLS SIZE 80, 100, 120 and 140. A tap
   on the key's disc 0.1 s into the raise lowers it (the disc is tested before the glass). A drag that starts on the lit key
   turns the view and the phone stays up (the SE and the Duo outer at 100 and 140). A tap at the old home does nothing
   worse than a map tap.
4. HOLD: the key stays under the holding thumb; slide off the glass, read the current room, release: the phone goes down.
   A raise from code (PH3), then PHONE, lowers.
5. With the reader open or a stamp picked: no BACK disc. A soft key and the stick's pull-back close the reader; a second
   tap disarms the stamp.
6. The rest guard: a thumb parked 2 s on DOCS, zoom + or a stamp key, then lifted, does nothing. A quick tap still acts.
6b. The rest guard's threshold: presses of 0.3, 0.5 and 0.8 s while walking, on the glass's keys; a grip creeping on the
   map's edge column of the SE, the Duo and an iPad (does following turn off?).
7. Pause on every Face ID iPhone on iOS 26 or later (log the corner radii), the SE, and the Duo outer in turn 4: off the
   glass + 8 pt; a tap on the floor switcher's right end steps the floor; pause drawn where it is hit during the raise.
8. LEFT-HANDED flipped with the phone up: the phone moves to the left edge at the same size; the stick's half (now the
   right) is free; pause stays top right; the HUD's zone name and key line (until G gives way).
9. A pad connecting with the phone up on an iPhone SE, the Duo outer (turn 3 settled, with iOS's 84 pt left band; turn 4
   at launch, with its 82 pt bottom band) and an iPad: no jump; N30's hints far left and low on the phones, beside the body
   on the iPad; English never wraps; nothing off screen. An iPad with a keyboard (and its trackpad) takes the keyboard's
   hints.
10. The iPad mini, an iPad 11 and the Duo inner held by both edges at the lower half, at mid-height, and on a stand:
    lowering by the key on the handset's top; turning from the strip and above the glass.
11. A first session's habit taps: count stamp changes near PHONE's old home.
12. Walking while reading: the map follows the player. Turning at a junction from the strip and from the lit key, on the SE
    and the Duo outer.
13. The HUD over the glass: the flash line; the threat readout when on, over the glass and under PHONE's top spot (iPad mini;
    Duo inner at LARGE); under LEFT-HANDED the zone name and key line; until G's give-way. The caption lift (GP:318).
14. The post at the glass's outer corner: vignette compensation and registration (游戏视觉's rows).
15. The desktop at 100-200 %, as Red answers 1b (unchanged, or sliding from 125 %). The settings preview on a handheld shows
    the phone at the right edge, and at the left under LEFT-HANDED.
16. Drop the two IA §8.5 item 3 rows about PHONE over the centred glass.
17. Reduce Motion (OS setting, and CAMERA MOTION 0): the phone appears at once; PHONE cross-fades to its spot; pause's
    give-way snaps.
18. The Duo inner as main ships it: 100 % draws a 417 pt glass; PHONE TEXT SIZE offers STANDARD · LARGE (125 %) under A.

---

## 15. Mocks

All mocks are in `mocks/`, at each device's native resolution unless a sheet.

**Layers:**
- world: 游戏视觉's App Store still `l0low_0_a` (Level 0, the game's own render), dimmed by A76's measured ×0.80;
- body: 游戏视觉's handset, cut from the game's captures and moved;
- glass: 信息设计's cap PNGs wherever their dot is the option's, else brief_ref8's `lcd_render` at the option's dot (since the
  margin, the iPad mini's 574.5 pt and the Duo's glass are `lcd_render`);
- touch: the touch view's sizes and colours; pause where the code draws it on iOS 26 and later for the mask's corner (55 pt
  on the 16 Pro and Pro Max), given way by §3.4's rule.

**Marks:** magenta is the 50 % line and the frame's edge (and, in the LEFT-HANDED mock, the HUD's zone name and key line);
cyan is touch; grey dashes are the HUD's flash slot.

**Caveats:**
- The iPad still was rendered with the desktop's field, a little narrower than an iPad in play.
- The iPhones' corners and island are approximate (the 16 Pro's real radius may be 62 pt; pause then stands 7 pt lower).
- The HUD's text (zone, flash, captions) is not drawn; its boxes are, where they matter.
- The desktop sheet's two panels come from two design stages, on different stills.
- These are mocks, not captures.

| file | shows |
|---|---|
| `cmp_today_vs_A_iphone16pro.jpg` | **start here:** today's bottom centre against option A, iPhone 16 Pro |
| `A_overview.jpg` | option A on twelve screens (Shot format) |
| `cmp_options_duo_outer_turn4.jpg` | today, A, B and C on the Duo outer, turn 4: 396 / 341.7 / 327.7 / 344.0 pt |
| `cmp_A_vs_C_iphoneSE.jpg` | why A rides PHONE low and lets pause give way (SE) |
| `cmp_A_vs_B_ipadmini6.jpg` | never past the middle against the 16 pt heading margin (iPad mini) |
| `cmp_desktop_1080p_200.jpg` | question 1b: the desktop at 200 % as it is (A, C) and with B's desktop half |
| `A_raise_motion.jpg` | the raise in five frames, PHONE riding on Lift, its disc crossing the rising glass at 0.12 s |
| `A_iphone16pro.png`, `A_iphoneSE.png`, `A_iphone16promax.png` | option A on phones (信息设计's glass); pause dropped out of the corner (16 Pro, Pro Max) or up (SE) |
| `A_duo_outer_turn4.png`, `A_duo_outer_turn3.png`, `A_duo_inner.png` | the Duo: lifted over the camera; under the corner; the inner display at 100 % as main ships it (417 pt), PHONE on the top |
| `A_ipadmini6.png`, `A_ipad11.png`, `A_ipadpro13.png` | iPads: capped (mini) and at 100 % (11, Pro 13), PHONE on the handset's top |
| `A_iphone16pro_lefthanded.png` | LEFT-HANDED: mirrored, same size; the HUD's zone name and key line under the left glass |
| `A_iphone16pro_hold.png` | HOLD: the lit key under the holding thumb, slid off the glass |
| `A_iphone16pro_pad.png`, `A_ipad11_pad.png` | a pad in hand: controls hidden; N30's own hints far left and low (phone), beside the body (iPad) |
| `today_iphone16pro.png`, `today_duo_outer_turn4.png` | main today, for contrast |
| `B_duo_outer_turn4.png`, `B_ipadmini6.png` | option B |
| `C_duo_outer_turn4.png`, `C_iphoneSE.png` | option C (PHONE glides to its row, today's give-way) |
| `ref_walk_desktop1080_200_slid.png` | B's desktop half at 200 % (walk-first's mock, another still) |
| `ref_thumbs_desktop_1080p_100.png`, `ref_thumbs_desktop_1080p_200.png` | the desktop at 100 % and 200 % as it is (the game's own captures, thumbs-first's stage) |
| `mocks_final.json` | each mock's numbers |

## 16. Files (this folder)

- `PROPOSAL.md` (this file) and `PROPOSAL_zh.md` (for Red).
- `FIX_LOG.md`: the three reviews' findings, each verified, and what was fixed, refuted or added.
- `proposal_numbers.py`: every number above. Rerun: `/usr/bin/python3 -B proposal_numbers.py > proposal_numbers.out`.
- `mocks_final.py`: the mocks. Rerun: `nice -n 15 /usr/bin/python3 -B mocks_final.py` (about 2.5 min).
  - It imports the thumbs-first stage's helpers (`../design/thumbs/mocks.py`) and the hints stage's `n30f.py`, read only.
- `mocks/`: §15.
