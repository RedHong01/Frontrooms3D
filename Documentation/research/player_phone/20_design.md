# Player phone · 20 · Design: the device (游戏视觉)

- **Line:** 游戏视觉 (ledger key `visual`), account E, session local_584ef5ce, started by 系统设计 (local_2f2d0b2b). Task: `Documentation/Takeover_2026-10-18/briefs/visual.md`, entry 2026-12-03 20:15. Spec: `Frontrooms3D/Documentation/system_design/player_phone.md` (3055bd60) sections 1, 3, 6, 13, 14.
- **Red's words** (系统设计's chat, transcript 2089a5a4, checked in the transcript; PST):
  - 19:46 "全部按推荐" (A64-A73: the phone's design).
  - 20:08 "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行" (each line researches its part, settles what is its own, then builds).
  - 21:19 "按推荐，只恢复信息设计", then 21:20 mid-turn (queued, origin human; the later word binds) "选项 1：两条都恢复，只做手机这部分。" (平面视觉 · 信息设计 and 声音设计 resumed for the phone: the screen's content graphics are 信息设计's).
- **Status:** A74 (the body) is Red's: the recommendation, body A, is built, verified in game and landed (see the end of this file); B and C are built only far enough for the comparison (`sheets/phone_body_options.jpg`) and stay in the work folder. The view around the raised phone (x0.80) is proposed with a look (`sheets/phone_view_dim.jpg`) and built at x0.80. Red's question: `40_for_red.md`. Research: `10_research.md` (R1 period hardware, R2 presenting a held device).
- **Peers read** (sha1 first 8): 交互设计 `research/interaction/phone/CONTRACT.md` 16de381d and `20_design.md` d349d046; 叙事设计 `research/narrative/97_player_phone.md` 0e3047bd; 设置菜单与画质预设 `research/interaction/settings/IA.md` 71ffd4cd §8; 关卡设计 inbox notes 21:51 and 22:07 and `FrontRoomsMapWorld.Phone.cs` 7cd10888; 教程设计 `research/tutorial/40_phone_teaching.md` f72f035e (PH7); 声音设计 `research/phone_sound/10_research.md` 2f83fcf2; `research/outlets/10_spec.md` 4d5f1988; the counter's radio charger `Kit_RadioCharger.fbx` 9b5ac862 and `FrontRoomsTitleVignettes.Waiting.cs` 762a94e3; glass `FrontRoomsGlass.shader` 702c70d8 and `FrontRoomsZoneReflection.cs` fc95d511.
- **Always:** rule 11 (nothing on the phone senses, shows or varies with the Relay: the body, the panel, the lamps and the sensors follow the core's battery state and the player's input only); era lock 1993, no real brand (the maker is 叙事设计's fictional HALVERSON); three-platform parity (one code path, one look; WebGL draws the phone with the camera, section D5).

---

## D0. The design in twelve lines

1. **Body A (REC): the HALVERSON VISITOR**, a 1990-style cellular handset, 188 x 66 x 35 mm with its pack, black ABS, a whip antenna pushed down so only its knob shows, a tall portrait yellow-green backlit STN screen (120 x 160 dots at 0.35 mm, 42 x 56 mm active), three dark soft keys, the 3 x 4 dial (D1).
2. **Two alternatives for Red:** B, a palmtop organiser (a wide 240 x 128 screen, QWERTY, no antenna); C, a building-security data terminal (a rugged brick, 160 x 128). Same LCD, same rig, same charging set (D1).
3. **The screen is split (with 交互设计):** the screen's content (ink) is their screen-space layer at the display's native resolution after upscaling, at `FrontRoomsPhone.ScreenRect`; the body, the panel, the backlight and the window are mine, in 3D, registered under that rect to the pixel (D2).
4. **The panel in 3D:** positive yellow-green STN under a clear acrylic window, edge-lit by yellow-green LEDs, a transflector behind (readable with the light off); a band-limited dot grid; the period's 200 ms response; lit, low, the warning and dead in one shader (D3).
5. **The window reflects the room through the reflection probes only**, at the full captured light like every glass in the game; no punctual light ever puts a hotspot on the text; nothing on the screen blooms (D3.3).
6. **The view around the raised phone: the world x 0.80, constant**, ramping with the raise and never varying with anything; kept under REDUCE SCREEN EFFECTS, as a legibility aid (D4).
7. **One size and place on screen at every field of view and aspect:** the phone has its own projection and a virtual eye 24 degrees above it at 0.28 m, so its perspective is the same on desktop, iPad and iPhone; bottom centre, its foot always cut by the screen's lower edge; no hand (D5).
8. **The body's plastic is its own material** (`Prop_PhonePlastic`): the black plastic's maps at six tiles a metre, half the bump, no world-space dirt (D6).
9. **The charging set:** a HALVERSON class 2 wall transformer in an outlet's top receptacle, a lead down the wall, a drop-in cradle on the floor in the style of the counter's empty radio charger; lamps steady red while it charges fast (under 75 %), steady green from the switch to slow and at full; the docked screen shows the core's docked picture (D7).
10. **The set as found** (`Kit_PhoneChargeSet`): the cradle, the transformer on its side and the lead in loose coils, one pick-up (D7).
11. **The HALVERSON ROOM MARKER** on each room's ceiling: a flat putty box, a smoked strip window, one steady green lamp; never round, never red (the alarm head's shape and the alarm colour) (D8).
12. **REDUCE SCREEN EFFECTS** turns off the window's reflection, the panel's response and its flicker, and halves the dot grid; the world dim, the backlight levels and the dead state stay (D9).

## D1. A74: the body (Red's; the REC is built)

What each option is, as the player feels it (sheet `phone_body_options.jpg`; studio renders over in-game captures at the same screen height):

| | A (REC): HALVERSON VISITOR handset | B: palmtop organiser | C: security data terminal |
|---|---|---|---|
| Reads as | a phone at a glance: antenna knob, earpiece, dial; keeps Red's word 手机 | a pocket computer; the word "phone" no longer fits | a work tool the building issued |
| The screen on screen at the same text size (desktop) | 15 % of the width (the whole body 24 %), 36 % of the height; the room stays visible on both sides | 38 % of the width: a wide slab across the middle of the view | 25 % of the width, a deep bezel and a heavy head cap above the screen |
| The map | a tall screen: ten lines, a floor plan in portrait | a wide screen suits a plan, but twice the area of the view goes | close to A, wider |
| Period truth (R1) | real 1990 handsets showed 1-2 lines; a tall backlit STN is a declared fiction in the period's form | backlit organisers were rare before 1993 | true to 1987-93 terminals, but nobody calls it a phone |
| Fiction (叙事设计 97) | VISITOR, `NO SVC` on the status line | no antenna, no `NO SVC` | needs its own story |
| Cost | built, verified, landed | LOD0 11.4 k tris (budget 9 k: needs a pass), the rig and the set fit | LOD0 6.0 k (within 7 k) |

**Why A:** it is the spec's recommendation and the research gives no reason to change it (brief: "keeping the recommendation unless the research gives a clear reason"); at the same text size a 3 : 4 portrait screen is little more than half as wide as a landscape one (15 % of the view's width, against 25 % for C's 5 : 4 and 38 % for B's 15 : 8), and the phone is raised while walking (A72), so the look must stay live; the knob instead of a whip keeps anything from rising over the middle of the view. Switching to B or C later is one constant (`FrontRoomsPhoneBody.ModelName`) and landing that kit; the rig, the panel and the set are shared.

Handset A in numbers: bounds 67.1 x 197.9 x 38.2 mm (knob and side keys included); window 46 x 60 mm, recessed 1.4 mm; LOD0 / 1 / 2 = 5772 / 912 / 122 tris (budget 6500 / 1200 / 300), switching at 1.2, 3.5 and 14 m (the docked phone). Marks (叙事设计 97 §2): HALVERSON on the screen's top frame, VISITOR small under the screen, both blank plates until 平面视觉 prints them.

## D2. The screen: in-world panel, screen-space ink (with 交互设计)

- **Why split:** 设置菜单与画质预设 requires the phone's text at the display's native resolution after upscaling on every preset, render scale, STP / FSR / bilinear and Low Power (IA §8): text drawn inside the scaled camera fails XAG 101 below 100 % and ghosts under STP. The body, the panel's light and the glass belong in the room's light (R2.5: a 2D overlay reads as HUD). So the ink is theirs in screen space; everything under and around it is mine in 3D.
- **Registration (CONTRACT.md §2-§4):** while the core is bound, the body frames `FrontRoomsPhone.ScreenRect` exactly: the panel's active area covers the rect; the face stays square to the view (no tilt, no bob: the ink layer does not move); the raise slides the whole phone up from below the frame on the core's `Lift` curve (0.35 s up, 0.15 s down). The body sets `FrontRoomsPhoneView.DrawBezel = false` while it frames the rect.
- **Aspect fit:** the panel is 3 : 4. A rect of another shape is met by stretching the phone across by at most 12 % (`MaxStretch` 1.12); past that the whole phone grows until the panel covers the rect (the body never fattens beyond 12 %). The wide iPhone layout (19 characters at large text) is the case that uses it (`sheets/phone_platforms.jpg`).
- **The body's footprint, for PHONE SIZE** (the rect is 交互设计's; these ratios are the body's): width = 1.60 x the rect's width, centred; top = the rect's top + 0.43 x the rect's height (the antenna knob); the foot always runs off the screen's lower edge. At 100 % (交互设计's start rects): desktop 1920 x 1080 body 24 % of the width, top at 54 % of the height; iPhone 2532 x 1170 body 28 % of the width, top at 77 %; iPad 2048 x 1536 body 32 % of the width, top at 57 %. Each PHONE SIZE stop scales these with the rect. On desktop every stop (80-130 %) fits. On iPhone, against R2.3's thumb zones (the outer 35 % each side kept free), 80, 90 and 100 % fit, 115 % reaches 32 % of the width (1 % into each zone) and 130 % 36 % with its knob near the top edge: my estimate, which 设置菜单 checks against the real touch layout (theirs). Duo outer and inner screens: the same ratios on their rects.
- **What their layer should and should not draw over my panel:** only the ink. The field, the backlight, the dot grid, the glare, the dim and the dead look are the panel's (D3); their layout's own field, scan, glare, dim and dead layers should stay off while `DrawBezel` is false (ask A).
- **Pixel size (with 信息设计, ask B):** the panel is 120 x 160 dots on the REC. If their ink lands on the panel's dot grid (one ink cell per dot, nearest, the rect divided into `FrontRoomsPhoneLcd.Dots`), ink and dots line up exactly and the screen reads as one LCD; ink drawn freely at native resolution crosses the dot gaps. 160 dots give ten lines of a 7-dot face plus spacing (their D7 / D8 layout); 120 dots give 19-20 characters of a 5 x 7 face.
- **The ink's colour (ask B):** in game at full backlight the panel's ink renders sRGB (61, 91, 47) on a field of (166, 193, 126) (the in-game desktop shot, median of the darkest 2 % and of the upper half). Composited by multiply with (0.37, 0.47, 0.37) per channel it matches at every backlight level (low, the warning's dip); an opaque (61, 91, 47) matches only at full light. The dead panel renders (84, 113, 74) with no ink.

## D3. The LCD in 3D (`FrontRooms/PhoneLCD`, `FrontRoomsPhoneLcd`)

### D3.1 The panel
- Positive-mode yellow-green STN: blue-black dots (albedo 0.085 / 0.10 / 0.115, passing 3.5 % of the backlight) on a yellow-green field (0.56 / 0.60 / 0.40), a transflector behind (readable with the light off, R1 §5).
- Backlight: yellow-green LEDs (about 567 nm, linear (0.40, 0.60, 0.045), never over 1) hidden under the window's lower edge: three soft lobes along it, a slow falloff to the top, a little lost into the frame.
- The dot grid: each dot a square of 90 % of the pitch, a 2 % electrode grid; drawn as a Fourier series whose k-th harmonic fades in from 2k to 4k screen pixels per dot, so it never draws above the pixel grid's limit and never shimmers as the phone moves. The ink's shadow on the reflector one glass thickness below (the period's double image), offset by the view and the ambient light's main direction. The reflector's paper grain (plus or minus 3.9 %, 0.22 mm cells, faded in from 2 to 4 px per cell). The bezel's lip shades the window's edge.
- Response (R1: STN takes about 200 ms): the shown picture moves toward the content with 45 ms to darken and 75 ms to clear (`FrontRoomsPhoneLCDResponse`), so moving content smears a little.
- Content contract: `_ContentTex` R = ink, one texel per dot, bottom-left origin. In the game the body binds a black (no ink) texture and the ink comes from 交互设计's layer; `SetContent(null)` shows a neutral test pattern (no words: the graphics are 信息设计's).

### D3.2 States (the core's state, passed through by the body)
- **Lit.** **Low** (the last segment, 12.5 % and under): backlight 0.82, steady (a tired pack). **The low warning** (the core's `LowWarning`): one flicker, two frames down to 35 %; steady form (`SteadyWarning` or the game's reduce flashing): 0.3 s down to 60 %, held 0.6 s, 0.3 s back. **Dead:** the LEDs go out at once, the liquid crystal relaxes (0.15 s time constant): the last picture fades out of the glass in about 0.4 s. Sheet: `phone_states.jpg`.

### D3.3 The window, and why it changed after the first in-game look
- The window is clear acrylic: F0 0.04 and the clear coat's Fresnel, smoothness 0.86 (a pocket-worn window), static smudges that make it hazier in places.
- **Probes only.** The first in-game look used URP's clear coat. It added every punctual light as a round hotspot that sat on the status line (and on the dead screen, where the smudges made dark blots inside it). The window now takes what URP's clear coat takes from the reflection probes and nothing from the punctual lights: the ceiling's light fittings show in it in their own shapes (the probes hold them) and slide across it as the player turns; the lit screen's text is never covered (look4 `09_handset_turnR`, `10_handset_turnL`).
- **Full captured light.** The world's default reflection is held at or under half the captured light (`FrontRoomsZoneReflection.MaxLinear`); like every glass in the game (`FrontRooms/Glass` `_ReflectionMin` 1, the tube's glass), the window tops it up to the full captured light (divided by the steady `_FR_ZoneReflNominal`, so it still dips with the world). With the light off the dark glass shows the room faintly (`14_handset_dead_turnR`).
- **No bloom.** The final colour passes a soft shoulder from 0.8 (slope 1 at the knee) that never reaches 1; the post's Bloom threshold is 1.05.
- The polarizer's own soft sheen (smoothness 0.42) is URP's specular on the panel.

## D4. The view around the raised phone (proposed: x 0.80)

- **What it is:** a full-screen multiply of the world (not the phone) by `WorldDim`, ramped on the raise curve and constant while raised; it never varies with the room, the light, the Relay or anything else (spec §3, §14). The phone is drawn after it.
- **Why 0.80:** SCP - Containment Breach halves its world for a 2D picture; the spec asks for "slightly"; x0.80 (about -0.3 EV) puts the screen first and keeps the room readable on every platform (`phone_view_dim.jpg`: x1.00, x0.80, x0.50 at the same moment). No depth of field (it needs the depth texture, varies with the scene and breaks on-tile rendering on iPhone and iPad, R2.8).
- **REDUCE SCREEN EFFECTS keeps it:** it is a legibility aid, not an effect.

## D5. Presentation in hand (`FrontRoomsPhoneBody`)

- **Its own projection.** The phone's renderers sit on layer 29, which no game camera draws. While the phone shows, one pass is injected into the view camera's URP renderer (after the transparents) with its own culling, a virtual eye turned 24 degrees below the view at 0.28 m from the phone, and a narrow lens-shifted projection: the screen keeps one size and place at every field of view and aspect, and the phone one natural perspective on every platform. Depth stays the camera's; the phone's pixels go to the far plane first (the held item's depth punch), so no wall cuts it; SSAO is zeroed for it.
- **Light:** the phone stands in the world where the virtual view puts it, so the room's lights, probes and Forward+ clusters light it like everything else (its cluster lookups use the camera's tiles at a point 0.3 m from the eye, where a light that reaches the phone also reaches the eye).
- **Motion:** with the core bound the face is square and still (the ink layer does not move). Without a core (tools, captures, the fallback): a 9 degree face tilt and 1.2 degree roll, a lag of up to 1.5 degrees on fast turns, a walk bob of 0.25 % of the view, a slow breath; the game's camera-motion setting and reduce motion still all of it.
- **No hand** (R2.6): the game shows no body anywhere; holding is sold by the bottom crop, the raise from below the frame and the lag.
- **WebGL:** the injected pass is compiled out (as the held item's); the camera draws the phone on the Default layer, posed at the distance that gives the same screen height.

## D6. The body's plastic (`Resources/Surfaces/Prop_PhonePlastic.mat`)

- The first in-game look showed the black plastic's grain as coarse blobs: `FrontRooms/Surface` maps by mesh UV in metres, and `Prop_PlasticBlack`'s sheet (1024 px a metre) is made for furniture, so in the hand its 2-4 mm features filled 8-16 px.
- `Prop_PhonePlastic` is `Prop_PlasticBlack` (11d120a7) with `_BaseMap` tiling 6 (one 1024 px sheet over 0.167 m: about one texel per screen pixel at the phone's raised size), `_BumpScale` 0.5 (the grain reads as a fine matte texture, R1: "fine matte spark-erosion texture"), `_MacroDirt` 0 (the macro wear is world space: a held phone must not change shade as the player walks). The handset and the two alternatives use it; the cradle, the transformer and the lead keep `Prop_PlasticBlack` (seen at room distance).

## D7. The charging set (`FrontRoomsPhoneCharger`; kits `Kit_PhoneCradle`, `Kit_PhoneTransformer`, `Kit_PhoneChargeSet`)

- **The pieces** (R1: the MicroTAC II desk charger and its plug-in transformer; the counter's `Kit_RadioCharger` for the family look): a drop-in cradle 96 x 81 x 124 mm, a flat foot and a pod tilted back 15 degrees so the docked screen faces a standing player, a grey well, two lamps on the foot (red left, green right); a class 2 plug-in transformer 58 x 44 x 70 mm with two brass blades (US 1-15P, polarised), ribs on the front, a blank off-white rating label on the side (叙事设计 97 §2: HALVERSON · CLASS 2 TRANSFORMER · 120V AC 60Hz, printed by 平面视觉); the lead from the transformer's foot down the wall and along the floor to the cradle's back, drawn at run time.
- **Docked:** while the core says `Docked`, the set stands at the core's `DockPoint` / `DockNormal` (关卡设计: the receptacle's face centre and the normal out of the wall): the transformer in the top receptacle, the cradle 0.24 m out from the wall and 0.13 m to the side, the phone in its well. Lamps follow the charge only, steady, never blinking (rule 11): red while the pack charges fast (under 75 %), green from the switch to slow and at full (97 §1.6, 40 PH7). The docked phone's screen shows the core's `FrontRoomsPhoneView.DockedScreen` (48 x 80, one upright battery, eight segments, no words; 信息设计's graphics) at the largest whole scale on its 120 x 160 dots, or the same layout drawn here until the core lands.
- **The set as found** (`Kit_PhoneChargeSet`, tag desk_top): the empty cradle, the transformer on its side, the lead in two and a half loose coils; 4302 tris at LOD0. 关卡设计 places it (A75) and swaps `FrontRoomsMapWorld.PhoneSetKit` to `Kit_PhoneChargeSet` (ask C).
- **The hand-off close-up** (关卡设计 22:07, `PhoneSetPresenter = BeginSet`) and the card's transcript `paper_charger_card` are the next build (D11).

## D8. The room marker on the ceiling (`Kit_CeilingSensor`)

- 叙事设计's HALVERSON ROOM MARKER (97 §1.3): sends its room's name and outline down by infrared, one way; hears nothing.
- The look: a flat putty box 110 x 62 x 24 mm on a plate, a smoked half-round strip window set into its underside, one small steady green lamp (power only; it never blinks or changes), vent slots. **Never round, never red:** the alarm detector (`Kit_AlarmDetector`) is a round ivory head on a red base and red is the ALARM ZONE colour, so a round red-windowed unit would read as a threat (97 §2 records this). 956 tris at LOD0, LODs at 3, 8 and 25 m. In game its underside is lit by the room's bounce only (the lamps are in the ceiling plane): a dark grey box with a visible lamp (`phone_ceiling_sensor.jpg`).
- Placement (one per room, `Scripts/Office`) is the next build (D11).

## D9. REDUCE SCREEN EFFECTS (for 设置菜单与画质预设 and 信息设计)

| Effect (mine, in 3D) | With effects on (within XAG 118) | REDUCE |
|---|---|---|
| The window's reflection (glare) | probes only, F0 0.04: low contrast, no punctual hotspot | off |
| The dot grid | dots 90 % of the pitch, the electrode grid 2 %: no stripe pattern over 10 % contrast | half amplitude |
| The panel's response (ghosting) | 45 / 75 ms | off (the content as it comes) |
| The low warning | one flicker, two frames (one flash per warning, far under 3 a second) | one steady dim (0.3 s down to 60 %, 0.6 s, 0.3 s back) |
| Scanlines | none (an LCD has none) | - |
| Kept: the world dim x0.80, the backlight levels (low), the dead state, the docked lamps (steady) | | |

The switch reads the core's `FrontRoomsPhoneSettings.ReduceEffects` / `SteadyWarning` or the game's own `FrontRoomsSettings.ReduceFlashing`.

## D10. Asks to peers

- **A, 交互设计 (local_8cbd5f41):** while `DrawBezel` is false, draw only the ink: skip the layout's field, scan, glare, dim, dead and dead-glare layers (the panel draws them). Keep `DockedScreen` RGBA32 and readable (the cradle's screen reads its pixels).
- **B, 信息设计 (local_d530433e), with 交互设计:** settle the pixel size: the ink on the panel's dot grid (`FrontRoomsPhoneLcd.Dots`, 120 x 160 on the REC), one cell per dot; the ink's colour as D2 (multiply (0.37, 0.47, 0.37), or sRGB (61, 91, 47)); the REDUCE list D9.
- **C, 关卡设计 (local_ce9ae5a4):** swap `FrontRoomsMapWorld.PhoneSetKit` to `Kit_PhoneChargeSet`. Stairwell receptacles registered as docks work with the set as they are.
- **设置菜单与画质预设 (local_5af75d6e):** PHONE SIZE: D2's footprint ratios; REDUCE: D9.
- **叙事设计 (local_aa190ca0):** the marks are modelled as blank plates where 97 §2 puts them; the marker is as 97 §2 records.

## D11. Next (this line)

1. The set's hand-off close-up: `map.PhoneSetPresenter = BeginSet`, a reading close-up through the game's Inspect phase, and `paper_charger_card` in `FrontRoomsInspectCatalog` (关卡设计 22:07, 97 §5).
2. The room markers in the world: one per room in `Scripts/Office`, centred on the room's ceiling clear of lamps and grilles.
3. The office terminal's memo filing (97 §4.3, M1-M8: `Records.FileDocument`), once 交互设计's core is in main.
4. If Red picks B: bring the organiser's LOD0 under its 9 k budget before it lands.

## D12. Built and landed

Landed on 2026-12-03 with `fr land player_phone_device` (LANDINGS.md, line "游戏视觉 (account E, local_584ef5ce)": CLAIM and LANDED rows) after the gate (Roslyn over main for macOS and iOS with the three scripts as overrides). Checked in game before landing, in the clone at main db9d89d0 (seed 516574485, 1920 x 1080 and the iPad and iPhone layouts): the sheets' in-game shots, no console errors. Every file is new to main; no file of main changed. sha1 first 8:

- Scripts, `Assets/Scripts/Rendering/Phone/`: `FrontRoomsPhoneBody.cs` 29438a00 (the rig, the raise, the dim, the registration, the core link), `FrontRoomsPhoneLcd.cs` 1c0dd39c (the panel's material, states and response), `FrontRoomsPhoneCharger.cs` e57d0cc6 (the docked set and its lamps).
- Shaders, `Assets/Resources/Rendering/`: `FrontRoomsPhoneLCD.shader` 0a4c9e08, `FrontRoomsPhoneLCDResponse.shader` 0be9536c, `FrontRoomsPhoneDim.shader` 45d6c097.
- Materials, `Assets/Resources/Surfaces/`: `Prop_PhoneLCD.mat` b3c646c8, `Prop_PhonePlastic.mat` 8b5cb6b7.
- Kits, `Assets/Resources/Props/Models/` (fbx / json): `Kit_Phone_Handset` 87111014 / 9b260838, `Kit_PhoneCradle` 34eeb49d / dca04d90, `Kit_PhoneTransformer` 731d5f15 / 729213fa, `Kit_PhoneChargeSet` 8bb924b6 / 152467c1, `Kit_CeilingSensor` bedfee36 / f18486f3.
- The kits' sources, `Tools/Blender/frontrooms_kit/assets/`: `_phone_common.py` 3f56256a (shared parts; `register()` adds the `Prop_PhonePlastic` slot), `phone_handset.py` b2713aeb, `phone_cradle.py` 3c7976b1, `phone_transformer.py` 2fc5d107, `phone_charge_set.py` 20b8293d, `ceiling_sensor.py` 486ab1f5.
- Sheets, `sheets/`: `phone_body_options.jpg` 7dcda968, `phone_view_dim.jpg` 212a2546, `phone_platforms.jpg` 81d4a892, `phone_states.jpg` a29d3b9b, `phone_charging_set.jpg` 9a866ea4, `phone_ceiling_sensor.jpg` f05a7b7c.

**What changes in play now: nothing yet.** At each map run the body binds to 交互设计's core by name (`CoreLink`: `FrontRoomsPhone`, `FrontRoomsPhoneSettings`, `FrontRoomsPhoneView`) and builds the handset hidden on layer 29; only the core raises it, docks it and reads its battery, so until the core lands no phone shows and no set docks (the two lines land in either order). The found set shows once 关卡设计 swaps `FrontRoomsMapWorld.PhoneSetKit` (now `Kit_RadioCharger`) to `Kit_PhoneChargeSet` (ask C); the room markers once this line places them (D11).

**Not landed** (work folder `W/structures_assets/kits/player_phone`): B and C (`Kit_Phone_Organiser`, `Kit_Phone_Terminal` and their sources), the look harness and the renders. If Red picks B or C, that kit lands and `ModelName` changes.

The combined test after this landing (RULES 25) is recorded in `Documentation/Takeover_2026-10-18/handoff/visual.md`.
