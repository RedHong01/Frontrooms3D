# Two keys · 10 · Research: today's key, the period, the HUD, the hand and the flow

Line 游戏视觉 (game visual) · TWO-KEYS (workflow wf_be287372-504, session local_9cd27fc4) · build stage, 2026-11-22.
This page sums up the three research files of the run (R1 today, R2 period, R3 HUD / hand / flow) for the decision. The full
files, scripts and logs stay in the work folder K = `W/structures_assets/kits/two_keys` (`research/R1_today.md`,
`research/R2_period.md`, `research/R2_SOURCES.md`, `research/R3_hud_hand_flow.md`; numbers from `K/scripts/r1_*.py`, `r3_*.py`
into `K/logs/`). Sources: `SOURCES.md` (S = web rows, P = project rows).

**Red's ask, verbatim** (plain user turns, verified in the transcripts, America/Los_Angeles, 2026-11-22):
- 关卡设计调研's chat, 14:21:33: "目前在最开始的关卡设计上，我希望能够增加一个开始的section，就是玩家最开始除了拿钥匙以外，也需要强制阅读最开始的evacuation guide，去理解游戏的基本机制。因此在最开始的接待室里，我希望能够增加强引导，让玩家一定要阅读这些基本材料来开始游戏。"
- same chat, 14:24:03: "然后目前应该有两个钥匙，一个钥匙是用来开当前守卫的门的，另一个钥匙是之前用来开逃生楼梯门"; 14:24:20: "两个钥匙的形态应该不一样，这个需要游戏视觉来定。"
- 教程设计's chat, 14:26:32: "用来开这个接待室的门的钥匙是放在security的台子上，然后用来开逃生梯的门的钥匙是像是之前那样放在挂钥匙的位置不变。"

**What was done and not done.** Main read only (no write in `Frontrooms3D`), public web pages read only (no download, no page or
image saved), no git, nothing deleted, nothing played. Reused, not redone: the station look renders (VL456-VL462), the D1.6 key
sheets (d16), the HUD build (VL298b, VL301b), held_pose, the tutorial spec (10_proposal §3a, 20_requests RG1-RG9), the map's
reception gate as landed at 16:00 (LANDINGS 16:00, NOTE 16:02).

---

## 1. Sources first

The research rests on these, in order of weight (all rows in `SOURCES.md`):
- **The game's own camera and room** (P1-P6, P11): eye 1.62 m, vertical FOV 76 deg, reach 2.4 m; the SECURITY counter's
  transaction top at y 1.070 (oak, PVC bullnose z 7.180-7.192), the register book at x 9.335-9.832, the tent card at x
  10.10-10.30; the stair key's hook on Kit_KeySwitchPlate at (10.232, 1.4215, 10.40), facing west; the counter's two lamp cells
  Dim, the TV corner Off.
- **Period key control** (S06, S07, S29): numbered hooks and tags; masters on red octagonal self-locking tags, loaners on white
  oval tags; a receipt slip on the hook while a key is out.
- **Period keys** (S21-S34): commercial originals in nickel silver, duplicates in brass (S22, S23); a round bow for operating
  and master keys, a diamond bow for control keys (S30); interchangeable cores in institutional buildings 1980s-90s (S31-S34);
  DO NOT DUPLICATE stamps about 2.5 mm (S26-S28).
- **Tags and fobs** (S08-S20): paper inserts under clear plastic (S08, S09, S12, a 1987 patent calls it the common prior art);
  oversize motel and restroom fobs "so customers will not unthinkingly pocket and walk off with the key" (S14, S15, S17).
- **Guard carry** (S01-S05): the guard's keys are told by their carrier (reel since 1948, leather belt keeper, jumbo ring).
- **Light** (S40, S42-S44): office cool-white fluorescent 4100 K; TV pictures 6500-9300 K with "a pronounced blue cast"; brass
  about 21 % brighter and much yellower than nickel.
- **Games, principle only** (S45-S58): a key's head or tag names its door (Resident Evil, Silent Hill 2); hue + form + a door
  echo + HUD slots (Doom); the boss key bigger and more ornate (Zelda); silhouettes readable with no lighting cues (TF2); never
  colour alone (accessibility guidelines, 8-10 % of men).

## 2. Today's stair key (R1)

- **The parts.** Every key in the game is three kits: the Kit_Key_Zone blade (58 x 26 x 2.2 mm, six cuts 2-4-1-5-3-2, brass swapped
  to Prop_BrassSatin #B08A4A, smoothness 0.45), the 25 mm Kit_KeyRing (satin chrome), and one of 9 tags. The station's key wears
  the white Long tag at 1.5x (114 x 48 mm) printing STAIR A, 5,184 / 2,016 / 665 tris (LOD0 / LOD1 / LOD2).
- **Where.** Hung on Kit_KeySwitchPlate's hook at y 1.4215 on the riser's west face, the tag twisted 150 deg (KA:174); 99 % of its
  direct light is the TV's (about 1.43).
- **Unused part.** Kit_Key_Zone_Nickel exists (a material variant of the same mesh) but nothing spawns it; its Prop_Aluminium is a
  mirror (smoothness 1) and needs a satin swap.
- **One of everything.** One KeySpot per station, one key panel, one key-blade HUD sprite (KeyB_key) beside the 9 tag sprites;
  the stair key's take (StationKeyTaken) kills the set, sends the hunter and flips the arrows, so the door key must never raise it.

## 3. The door key's spot and what the start door can see (R1, R2, R3)

| From | Distance | What a key lying flat on the 1.07 top is on screen (1080p) |
|---|---|---|
| Start door D (7.5, 0.30) | 7.2-7.6 m, 4.2-4.4 deg below the eye | a dash: real-size key 5 x 0.4 px; flat fob 100 x 45 mm 9 x 0.7 px; motel-size fob 11 x 0.9 px. The whole ledge top is a 170 x 1.9 px strip, the register book 45 x 4.7 px, the tent card 18 x 7.9 px |
| 4 m (D shuts) | 3.6-4.1 m | 18-27 x 2-3 px |
| 3 m | | the fob's outline resolves (27-30 px wide) |
| 2.4 m (take reach) | | the key's own outline (16-37 px) |
| 0.7-1.0 m (at the counter) | | the whole outline, type 7-8 px caps on a 1.5x fob |

- **No flat silhouette at 7.5 m.** At a 4.2 deg grazing angle a flat object shows 7.3 % of its depth; R1, R2 and R3 agree no key
  lying flat reads as a key from the start door. What can read there: the colour and value of a large matte fob (a coloured dash),
  something hanging over the visitor edge (5-11 px tall), and the counter's own composition.
- **Mirror.** A smooth top reflects about 66 % at 4.2 deg (R2 §2.8): the contrast has to come from a matte fob, not from metal.
- **The 0.74 m staff surface is out.** It is hidden from D by the ledge and sits inside the counter's solid collider, so the key
  query (KeyOnRay) would never reach a key there; the 1.07 ledge works.
- **Free ledge spans:** 42.5 cm west of the book, 26.8 cm between the book and the tent card, 54 cm east of the card.
- **The two keys from D** land within about 45-70 px of each other on screen (the stair key's fob edge-on, about 2 px wide).

## 4. Light (R1, R2)

- On the ledge about 85 % of the direct light is the counter's own Dim troffers (about 0.8); the stair key gets 99 % TV light
  (about 1.43). So the light-colour axis exists today: warm room light on the counter, the TV's cold light on the hook.
- The station rule: no new small lamp (small lamps stay dark). The room's own fixture can change: (3,2) Dim -> Steady raises the
  ledge to 1.2-1.6; (3,1) Dim -> Steady lights the counter's front (fascia and anything hanging over the edge).

## 5. HUD, hand and flow (R3)

- **HUD (direction B, Red 10-14).** The glyph box is 72 x 48 units: 72 x 48 px at 1080p, 61.2 x 40.8 pt (10.1 x 6.8 mm) on an
  iPhone 16 Pro. The floor token prints 00 on both keys, so only tag shape, tag tint and the words tell them apart. In a station
  run only Long / White is on screen, so 8 B identities are free; Rect Red and Round Blue differ from Long White in both shape
  and colour, Round Red and Round White in shape (and Round Red in colour).
- **Today a second key would not show.** The game feeds the panel the floor key only (FrontRooms3DGame.cs:4930-4937); the words
  are constants (STAIR KEY / OPENS THE STAIR DOOR / NEEDS STAIR KEY); since 16:00 the door key is kept out of the panel
  (FrontRoomsDoorShot.HandsOffToHud) and a locked reception door shows LOCKED alone (KEY AT SECURITY DESK only on touch's USE
  label: the three-platform parity gap the parent note of 16:09 names).
- **Hand.** The desk fob rests at 1.5x and is 1x in the hand and in a lock, so the KP-1 hand-off to the HUD glyph matches
  (held_pose; DECISIONS #46: re-measure past 10 % on an axis or a 2 px centroid jump). The first-key close-up (C18) is not wired in
  main (OpenHeld has no game caller).
- **Flow (教程设计, parent note 15:00).** Read the evacuation plan -> take the door key -> the reception doors open; the stair key is
  never gated. No highlight, no glow, no HUD marker, no camera move, no new lamp. The keys differ by pose (flat vs hung), by tag /
  fob, and by the colour of the light on them, the forms on top. Before the read the door key's line is READ THE EVACUATION PLAN.

## 6. Period pairings the concepts drew on (R2)

| Pairing | Door key | Stair key | Strongest where |
|---|---|---|---|
| post fob | a big matte fob, lettered | today's paper tag | the read from the door |
| guard's belt | the guard's keeper or reel left on the counter | today's | the story; weak at 7.5 m |
| cabinet code | red octagon master tag, round bow | white tag, square bow | close-up and HUD |

The three concepts (K/concepts/C-K.md, C-P.md, C-S.md) took these as continuity, period and silhouette: `20_design.md`.
