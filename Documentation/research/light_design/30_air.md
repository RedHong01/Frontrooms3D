# Light needs air: why FrontRooms' light reads dead, and what to add

| | |
|---|---|
| Line | Lighting · 光照优化, sub-chat of the line Lighting (ledger key `lighting`, job `air`) |
| Account, session | B, local_5150cafa-3af2-418f-95d6-5dc0c1a1a39d (started by Lighting, local_c4ae4aef) |
| Stage | research, diagnosis and rendered options; nothing landed in main |
| Date | 2026-12-04 |
| Filed as | `Frontrooms3D/Documentation/research/light_design/30_air.md` (reference set: `media_candidates.md` in this folder; sources: `SOURCES.md` here, section "Lighting · 光照优化", ids H101-H699) |
| Red's ask, verbatim (2026-12-04 about 17:30, typed by Red in Lighting's chat) | "然后从lighting的角度来说，我的同学认为我的这个环境的灯光过于“死”就像是完全没有空气流通的真空感，这种原因是因为在游戏中没有一些体积雾，并且雾/灰尘应该能够漫反射光线，打造出更加丰富的光照环境，我需要你理解我想要做的需求本身并且根据这个需求去research，然后准备足够多的研究样本和参考再来优化游戏内的光照。" and "这个需求可以开启一个单独的lighting优化的子对话来做，归属于lighting 这个对话" |
| Done | Web research by six research agents of this sub-chat plus a digest (2026-12-04; 262 sources, `SOURCES.md` section "Lighting · 光照优化"); a clone prototype in workstation `general` (proj_alarmtell, main 03557907, run seed 516574485): a lit participating medium with a per-lamp wall test (ray-marched and closed-form), lit motes, and the built `FrontRoomsDustShaft`, driven by the game's own camera; five silent Unity sessions (survey, diagnosis, options, motion clips, GPU timing on the M3 Max) |
| Not done | Nothing landed in main; no device timing (iPhone, iPad and WebGL2 costs are [EST]); no flash count of a flickering lamp in haze; the reference set (`media_candidates.md`) was downloaded on Red's OK ("可以下载", 19:4x) to `Research/light_air/` outside the repo, with `MANIFEST.md` and a labelled board `light_air_board.jpg` |
| Reused, not redone | `10_research.md` §"Shafts belong where a compact source meets dark air" and step LW6 (光影水反, decided 2026-11-06); `20_light_leaks.md` (Lighting: why light passes walls, the wall-rows fix the medium must share); `research/tech_art/13_lighting.md`, `14_post_upscale_tiers.md`; `research/zone_lamps/`; `research/office_and_film/`; Lighting's audit notes A4 §5-§6 (bloom, exposure, fog) |
| Decisions that bind | LW6 "全部按推荐" 2026-11-06 (no shafts under lit troffers; beams v2 with motes for compact sources; keep the exp² density); the corridor troffer beams removed 2026-11-04 (技术美术调研 row 9); photosensitive limits (RULES 11, at most 3 flashes in any second); darkness is never cover; three-platform parity (systems identical on desktop, iPhone, iPad); the desktop is the reference look; WebGL is its own track |
| Marks | [EST] = estimate with its method named; "measured" = taken in the clone on the M3 Max; (Hnnn) = a source in `SOURCES.md`; [Fnn] or a path = a project file |

## 0. The answer first

**FrontRooms' light reads dead because its air carries no light.** Today's fog (exp² 0.014) is already about as dense as working film haze (§2, §3), but it is unlit, one colour, the same everywhere and all but absent inside a room (2 % at 10 m). Tested in the game with one change at a time (§1): removing it changes a lamp-facing room by 0.6 of 255, doubling it by 1.1, doubling the bloom by 0.5 and adding motes alone by 0.5, while the same density lit by the lamps changes it by 12.5. Film makes air visible on purpose, at about a hundred times real office air, and lights it from the lamps (§2); physics and film agree that lensed troffers make soft glows, not beams (§4), so the rule against troffer shafts (LW6) stands; a 1990 office motivates a faint lit veil, still air and denser smoking rooms (§3).

Rendered in the clone with the same cameras (§7): **A** air lit by the lamps, computed in closed form (every platform); **B** the same air ray-marched, drifting slowly, with motes; **C** B plus a smoke stratum under the ceiling; **D** the per-lens dust shafts that are built but never used. **Recommended: B as the desktop reference, lit by the lamps at half of today's density (σ 0.003, revised after Red found today's density "有点太重", §7.1), with the same medium computed as A on iPhone and WebGL2, and motes on every tier; C later and only in smoking, break and conference rooms; D stays off.** Honest flaws: the prototype's full march costs +11.6 ms on the M3 Max in an open hall facing lamps (B_FAST, the same look at 16 steps and 0.35 resolution, +2.6 ms measured under load), so production needs a cheaper build; lit air makes light leaks more visible, so it must ship with Lighting's wall rows (D1); the exp² colour fog is replaced by a lit medium of the same density at 30 m.

## 1. What "dead" means in FrontRooms: tested on today's game

The classmate's words ("死", "真空感", no air circulating) have a precise reading in the research: in a vacuum, light is invisible between surfaces; you see lamps and lit walls, never the light on its way (§2, §4). The brief named seven candidate causes. Each was tested in the clone with the game's own camera at the same pose, exposure and film-grain seed, changing one thing at a time, and measured as the mean absolute change of the final image against TODAY (0-255 scale; about 0.5 is the floor set by dither and grain). Captures: workstation `general` (proj_alarmtell, main 03557907, run seed 516574485), session 5 at 19:04, a lamp-facing Level 0 room and a long Level 0 corridor; the lit air is tested at today's density (σ 0.006, the exp² 0.014 matched at 30 m), so the only difference is that the lamps light it. Sheet: [`images/vl531_air_diagnosis.jpg`](images/vl531_air_diagnosis.jpg).

| Candidate cause | Test | Change in the lamp-facing room | in the corridor | What the eye sees | Verdict |
|---|---|---|---|---|---|
| **No lit medium between surfaces** | the same density lit by the lamps, alone (no motes), with the wall test | **12.5** | **3.3** | air glows under and round every lens, the far rows sit in lit air, dark openings fill with a faint veil | **the cause the player feels** |
| No aerial perspective beyond the exp² fog | today's fog removed | 0.6 | 0.6 | nothing: today's fog is 2 % at 10 m, invisible inside rooms | today's fog does not exist at room scale |
| | today's fog doubled (0.028) | 1.1 | 0.7 | the far end turns a little greyer; no light appears | more unlit fog makes it greyer, not alive |
| No dust motes | 3,000 lit motes alone | 0.5 | 0.5 | a few specks near a lens | motes alone do not register in a still; physics puts them in beams (§4) |
| Lamps without halation | today's bloom doubled (0.55 to 1.1) | 0.5 | 0.5 | lenses a touch softer | today's bloom is thresholded at about 1.1 linear and changes little; the eye's wide halo is a separate question (§4) |
| One flat ambient and a shadowless fill | the directional fill switched off | 2.2 | 1.6 | one side of each corridor darkens a little | real but secondary for "air"; Lighting's D2 (room tone) |
| Light leaks that flatten contrast | the haze with its wall test off, against on (4× density to make it obvious) | 99th percentile 14 at the circled portal | 7 at a lamp 1.5 m behind a wall | lamps behind walls would light the air in front of them | air needs dark ground (§4); the medium must share Lighting's wall test (D1); [`images/vl533_air_walls.jpg`](images/vl533_air_walls.jpg) |
| Air that never moves | motion clips (§7) | - | - | stills cannot show it | plausible, no perception study found (gap) |

**What the player actually feels, in order:** (1) the light is invisible in the air: today's fog is unlit, one colour and, at exp² 0.014, all but absent inside a room, so the space between lamp and floor reads as vacuum; the same density lit by the lamps changes the image six to twenty times more than removing or doubling today's fog, and five times more than the fill; (2) there is little dark ground for air to show against, because two in three lamps light through walls (Lighting, `20_light_leaks.md`); (3) nothing in the air moves. Doubling the fog, doubling the bloom or adding motes alone does not touch the feeling. This matches the research exactly: an unlit, constant-colour fog behaves like front-lit haze, a veil that lowers contrast without ever showing light (H1 f2; H3 f6, f7; H4 lessons 1-2).

## 2. Film makes air visible on purpose

**The medium.** On set, haze is a thin, even cloud meant to reveal light without being seen as a cloud; fog is a visible cloud; smoke is combustion particles (H101, H102). Hazers make droplets of about 0.5-1 µm (a "uniform 1-micron" mineral-oil unit, H104; 0.5-0.7 µm for MDG's oil hazers, H106, search summary) that hang for an hour or more, while fog-machine output settles in 10-15 minutes (H102, H108). Measured on working sets, crews breathe a mean of 0.70 mg/m³ of haze, range 0.02-4.1 (H145, search summaries), which is about a hundred times the 7.2 µg/m³ of a US office (S65). In optical terms that mean is a scattering coefficient of roughly 0.002-0.006 per metre (H1, H3 [EST]). Today's exp² density of 0.014 lies inside that measured film range: **FrontRooms already has film-level haze; it simply carries no light** (§1).

**How cinematographers set it.** Jordan Cronenweth held the smoke on Blade Runner constant and judged it by eye, because small changes visibly shifted contrast (H114). Roger Deakins sets it by eye too, since smoke in a backlight looks heavier than in a sidelight (H119). Jay Holben (ASC) puts the rule plainly: a light, even, consistent haze adds depth; too much turns the image into a grey blob; subjects near the camera are least affected (H132). Haze shows best backlit, somewhat side-lit and barely front-lit; light from behind the camera only washes the contrast out (H103, H131, H132). Hard sources make shafts, soft sources make pools (H103, H147).

**Set-ups on record.** The closest film analogue to a troffer ceiling is The Goldfinch (2019): Deakins refilled the museum set with smoke and dust under 50-60 panels recessed in the ceiling, dimmed the panels nearest the camera and brightened the far ones, so the far lights "blew out" the smoke a little and the light gained shape instead of reading flat grey (H120). Se7en used smoke only to make flashlight beams visible, 2-3 stops over an underexposed room (H118). The X-Files picked up slowly moving steam with coloured back and side light (H124). On A Ghost Story, hazers ran in ordinary daytime interiors whenever the ghost was in the house, to deepen the corners and show falloff (H330). A controlled comparison found that diffusion filters alone give halos around sources but no beams, haze alone gives depth and visible beams, and the two together give both (H116).

**Offices on film go both ways.** The American Cinematographer accounts of All the President's Men, Zodiac and Fight Club never mention haze; Gordon Willis made depth with lenses and split diopters and kept the fluorescent ceiling because it "has a look all its own" (A15, A16, A20). Severance is described as cold and sterile, with no haze on record; its offices get their expression from programmed ceiling panels, colour and black areas (H125, H432). The Post (2017, set in 1971) shows the other path: a grid of lensed 2×4 troffers where each fixture has a soft halo, the far rows bloom and the back of the room lifts slightly, with no beams at all (frames H6-A08 to A10 in `media_candidates.md`).

**What a DP would ask for in a troffer maze** (H1 §5, condensed): one light, even haze per zone, held constant; the haze lit by the lamps, not tinted, and close to black in a dead cell; a forward glow when looking toward lamps (with an asymmetry of g = 0.6 the same haze is about 9 times brighter 30° from a lamp, 14 times at 20° and 21 times at 10° than at 90°, and half as bright with the lamp behind, S70, S71); the far end brighter than the near (the Goldfinch rule; period corridors were 1:6 to 1:10 darker than the offices they served, R1 B2); pools, not shafts, from troffers, and shafts only from hard sources cut by an edge; the lamps glowing mostly through the lit haze rather than through more bloom; distance lowering contrast toward the light of the air, not toward a fixed brown; denser haze only where a period cause motivates it (a smoking room); the amount changed only as a story beat (Chernobyl varied its atmos on purpose, H144).

**Film goes beyond physics, deliberately.** Working film haze is about a hundred times real office air (H1 f1; H330). The research shows this is craft, not physics; whether the game follows it is Red's decision.

## 3. The air of a US office around 1990

**Smoking indoors was ordinary.** In 1986, 55 % of US workers had no workplace smoking restriction and 3 % a total ban (H214). In 1991, 85 % of firms had a policy, but only about a third of those banned smoking outright (H203). In 1992-93, 81.6 % of indoor workers had an official policy and only 46.0 % worked smoke-free (H201). People smoked in private offices, in break rooms and lounges, at conference tables with ashtrays, and at desks in open areas in a third of the firms with a policy (H203, H223, H228, H234). A thin haze is therefore period-true, and it belongs thickest in those rooms.

**Ventilation was stale and often throttled.** ASHRAE 62-1981 cut non-smoking offices to 2.5 L/s per person (10 L/s with smoking); 62-1989 restored 10 L/s, chosen to allow "a moderate amount of smoking" (H204, H205). In 1990 the EPA described boxes that cut airflow when little heating or cooling was needed, outdoor air reduced in hot and cold spells, and systems off at night and weekends (H220). Still air is period-true; staleness itself is invisible (H205).

**What the particle levels do optically.** Smoking public buildings averaged 262 µg/m³ of respirable particles against 36 in non-smoking ones; offices with smokers added about 18-95 µg/m³; the most exposed workers saw about 500-1,000 (H203). With smoke scattering 4.7-5.6 m²/g (H213, search summary):

| Air | Particles | Veil over 30 m | Troffer glow at eye height, if lit (cd/m²) | Air light over a 14.5 m view, as % of a 2 cd/m² dark doorway |
|---|---|---|---|---|
| clean modern office | 7.2 µg/m³ (S65) | 0.1 % | 0.004 | 0.9 % |
| ordinary office with smokers | +18-95 µg/m³ (H203) | 0.4-1.5 % | 0.01-0.06 | 2.4-14 % |
| smoking public building | 262 µg/m³ (H203) | about 4 % | 0.13 | 29 % |
| film haze, mean crew exposure | 0.70 mg/m³ (H145) | 9-17 % | 0.22 | 49 % |
| **FrontRooms today, exp² 0.014** | **smoke-equivalent 390 µg/m³ at 10 m, 1,200 at 30 m** | **16 %** | **0.4-1.3 if lit (today: unlit)** | **95-280 % if lit** |

(Arithmetic of H2 and H3, [EST].) Today's density is period-plausible only inside smoking rooms; an ordinary smoking floor of 1990 is about 4-15 times thinner at 10 m (H2 [EST]).

**How smoke sits in a room.** One cigarette mixed into one 3 m cell adds 250-350 µg/m³ yet veils a 3 m view by only about 0.6 %: inside a cell, smoke shows as structure (threads from an ashtray, swirls, a layer, beams), and as a veil only over long corridors and open plan (H2 [EST]); the period's own warning sign was "a visible haze across large open plan areas or along corridors" (H224). Exhaled smoke can stratify at a height set by the room's temperature gradient and spreads under a warmer ceiling layer (H209, H210); in still, lamp-warmed air that puts a stratum roughly between 2 m and the 2.9 m ceiling (H3 [CALC], order of magnitude only; no measured office profile exists). Ten hours after one cigarette in a sealed room about half of its particles are still airborne (H221). Fresh smoke looks bluish against dark, exhaled smoke white; the period's yellow-brown is a film on walls, tiles and lenses, not a colour of the air (H207, H208, H222).

**Beams the period really had.** The overhead projector was the standard business presentation tool from about 1984 into the mid-1990s (H227, H229, H230, search summaries); a projector beam in a smoky darkened meeting room and sun through mini-blinds are the era's motivated shafts (H2 [EST]).

**Motivated in a c.1990 office:** a faint lit veil over long sightlines on a smoking floor; denser haze in smoking, break and conference rooms and in shut private offices; a thin, slowly drifting stratum under the ceiling in still air, stirred when someone passes; beams with motes from compact sources (projector, blinds, flashlight); motes where something stirs the air (steps, a supply diffuser, a door). **Not motivated:** cones under lensed troffers at any smoke level; uniform fog inside a small room; motes floating in still air; haze whose colour ignores the light around it; fog in Level 0 by canon, whose "air" is wet carpet, a rancid smell and a buzz that rises and falls (H212); anything past 1993 (the EPA's carcinogen verdict of December 1992 to January 1993, sealed smoking rooms as the norm, smoke-free buildings by default) (H206, H203).

## 4. What physics shows, and what the eye adds by itself

Real office air is optically almost empty (10_research.md, S65-S67). What it can show depends on the ground behind the air. Thresholds for a troffer of about 3,500 lm (lens about 2,000 cd/m², S03), 2 % contrast, all H3 [CALC] unless marked:

| Effect | What makes it appear | Scattering coefficient needed (1/m) | Real c.1990 office | FrontRooms' density, if lit |
|---|---|---|---|---|
| glow over a dark doorway (1-5 cd/m²) at eye height | lamp-lit air in front of a dark background | 0.0002-0.001 | reached at the top of an ordinary smoking floor | far above: air light 95-280 % of a 2 cd/m² doorway |
| glow right under the lenses | an edgeless cushion, brightest within about 0.5 m of the lens, half-width about its depth below the lens | 0.004 against a lit wall | only the heaviest smoke | visible: 1.9-5.6 cd/m² near the ceiling |
| glow against a lit wall (95 cd/m²) at eye height | - | 0.019-0.024 (theatrical) | never | below it: 2-6 % of the wall |
| an edged cone or shaft from a troffer | a compact source, an occluder leaving dark air beside lit air, a forward view and a dark background, all at once (H129, H321, H326) | none: a lensed troffer fails the first two at any density | never | never |
| a lamp halo made by the eye | any bright source: veil = 10 (1 + (age/70)^4) E / θ² for 1-30° (CIE, H307) | none: 22 / 5.5 / 2.5 / 0.9 / 0.22 cd/m² at 1 / 2 / 3 / 5 / 10° from a troffer 7 m away | always | a screen cannot make the viewer's eye do it: it must be in the image |
| dust motes | particles of 10 µm or more under about 10⁴ lx or more, seen 10-45° toward the source against darkness | not a density question | in sunbeams and torch beams; under troffers only within about 0.5 m of a lens, looking up | n/a |
| depth falloff (a 10 % contrast step) | contrast loss that grows with distance | 0.004 between 5 and 30 m; 0.021 between 5 and 10 m | at most 3.5 % at 30 m | exp² gives 16 % at 30 m but only 1.5 % between 5 and 10 m |
| too much | - | above about 0.02 rooms turn milky (H3 [EST]); exp² 0.028 fogs 51 % at 30 m (H1 [EST]) | - | - |

Four consequences follow. **Lamp light in air reads first against dark openings and right under the lenses**, and against lit walls only at theatrical densities; today's density, if lit, already sits at that level (H3 f4, f6). **Troffers make cushions, not cones**, at any density, which supports LW6 (H3 f3). **The eye's own halo is the best-founded "air" for a 1990 office**: about 6.6-11.3 % of a lamp's light is scattered by the eye into the ring 1-30° around it, a veil 50-90 times the clean-office air light, and a display showing a 2,000 cd/m² lens at a few hundred cd/m² cannot make the viewer's eye produce it (H307, H3 f8). **Depth by haze is strong in perception and absent in physics**: lower contrast alone reads as farther, even against an opposing size cue (O'Shea et al. 1994, H141); fog lengthened judged distance by up to 12.6 % at 9 m and 25.7 % at 45 m in a VR study, and by 20-30 % by day and 55-60 % at night in fog-chamber studies (H142, H313); exp² hides depth inside rooms, where an exponential profile matched at 30 m would put 3-6 times more haze into the 5-10 m range (H3 f10).

**Moving air, physically.** Occupied-zone air speeds stay near or below 0.15-0.25 m/s (H318, H333, search summaries); visible motes drift 5-25 cm/s with eddies lasting seconds and sink 0.5-3 cm/s; 1 µm smoke would need about 13 hours to fall 2.9 m (H3 f12 [CALC/EST]). Coarse dust settles in minutes and is in the air only where something stirs it; people carry a "personal cloud" of dust (H219, H211, search summaries).

## 5. Games that have air, and games that keep it out

| Title | Where its air comes from | Numbers on record |
|---|---|---|
| INSIDE (Playdead 2016, a modified Unity) | fog "very central to our artstyle", tuned per scene and clamped so lamps punch through; a wide glow treated as atmospheric scattering plus a tight glow for emissives; a few local additive light volumes clipped to the light frustum with shadow and cookie; dust and caustics in underwater light; every pass dithered | final 3-6 blue-noise samples at half resolution with a 4-tap blur, about 0.75 ms per full-screen 1080p light on 2013 consoles; 8 bits per channel too few for its haze, about 14 needed (H401, read as OCR of the GDC 2016 slides; H403, H508) |
| Alien: Isolation (2014) | mostly the camera: the grain, dirt and distortion of the 1979 film; footage recorded through VHS onto tube TVs because digital imagery felt cold; darkness revealed by the flashlight; steam and many dynamic lights | (H406, H407, H408; G32 search summary) |
| Control (2019) | bare concrete carried by light; fog lit by GI in Remedy's lineage | volumetrics reportedly up to about 20 % of frame rate (S14, H411, H440 search summaries) |
| The Last of Us Part II (2020) | volumetric fog "a big part" of the look, mattering most in ambient-lit areas | froxel grid past 5 million cells where sharp shafts were needed (S59, H412) |
| Silent Hill 2 remake (2024) | fog as the identity to keep; the 1999 fog was a hardware limit turned signature | (H415, H416 search summary, H437) |
| Dead Space remake (2023) | volumetric fog to simulate the air and the depth of rooms; lights tied to an intensity director | (H419, H420, H421) |
| Half-Life: Alyx (2020) | fog clamped to authored volumes; a baked fog irradiance volume carries indirect light | voxels 64-512; finite-range volumetric lights for VR (S62, S96, H422 search summary) |
| Red Dead Redemption 2 (2018) | one system for sky, clouds, fog and volumetrics; fog density and height driven by weather and time | (H413, H414) |
| Firewatch (2016, Unity) | fog colour read from a gradient by distance instead of one colour | (H438, secondary) |

**Ranked lessons** (H4): (1) haze that varies by scene, zone or time, never one constant; one global density and colour, the game today, is the textbook "dead" set-up; (2) haze lit by the light that is there; (3) sources glowing into the air, a wide scattering glow plus a tight glow, and fog clamped so receding rows of lamps stay visible as points; (4) a darker ground to see the air against; (5) few, authored shafts from compact sources (as LW6); (6) motion and reaction; (7) a photographic layer (grain, aberration, VHS texture); (8) clean gradients, every haze pass dithered.

**Airless on purpose.** The Backrooms source is a 2002 compact-camera photo of an evenly lit fluorescent room, posted in 2019 (H424); the 2026 film's production designer says the room was probably beige and the yellow a white-balance fault (H426). The liminal games sell their clarity: Anemoiapolis advertises "suspiciously well-lit corridors" (P26); POOLS uses baked light and bloom and mentions no fog (H428); The Stanley Parable's office, The Exit 8 and POOLS' yellow room are bright, even and clear (H6-E11 to E13). Portal keeps clean chambers and saves dim, disused areas for contrast (H430). Much of what people read as Level 0 "air" is the image chain of a 2002 camera and of camcorder-styled renders, not haze (H424-H426, H434-H436). **Haze moves the game toward the horror set; clarity keeps it in the liminal set; that is a style decision, not a technical one** (H6 f6). The way to keep the liminal flatness while adding air (H4 §2.2): keep troffer rooms evenly lit; let air show over distance rather than inside a cell, lit by lamp state so dead zones go dark instead of grey; put a soft halo around lenses; keep visible air for contrast zones (dead or dark zones, emergency reds, pools, door and window slits, the flashlight); avoid a low-threshold glow that mists the whole frame (the failure INSIDE met early, H401) and shafts under lit troffers.

## 6. Techniques for URP 17.6, their cost per platform, and walls

Costs are H5 [EST] unless "measured" (§7 measures the prototype on the M3 Max). Render sizes: desktop 2560×1440, iPad 0.8 × 2420×1668, iPhone 0.7 × 2556×1179. "Walls" asks whether the medium stays dark behind walls for the two in three ceiling lamps that cast no shadow (20_light_leaks.md).

| Rank | Technique | Look | M3 Max | iPad (M) | iPhone (A17/A18 Pro) | WebGL2 | Flicker | Walls |
|---|---|---|---|---|---|---|---|---|
| 1 | **Lit air in the forward shaders**: per-lamp closed-form in-scattering (Sun et al. 2005; σ I / v (atan((L + b)/v) − atan(b/v)), two atans per lamp, H511-H515) clipped by each lamp's wall test, plus distance fog whose colour and density follow the live lamps | a glow in the air round every live lamp, lit air in lit rooms, black air in dead ones, distance tinted by the local light; no shafts, no shadow structure | 0.3-1.0 ms | 0.6-2.0 ms | 0.7-2.5 ms (cap the lamp walk) | yes: fragment math only | exact, same frame | exact with the wall rows; spill through wide openings approximated |
| 2 | Beam meshes v2 or Volumetric Light Beam for compact sources (LW6) | cones only where a bright compact source meets dark air | 0.1-0.3 ms | 0.1-0.3 ms | 0.1-0.4 ms | yes | exact | per beam |
| 3 | Lit motes (billboards) inside beams and near bright compact sources | sparkling dust where a beam crosses dark air; the air reads as moving | < 0.2 ms | < 0.2 ms | < 0.2 ms | yes (not VFX Graph) | exact | cell clip |
| 4 | Per-light cone march for one or two hero lights (Lords of the Fallen template, S56); the built `FrontRoomsDustShaft` is of this class | true shafts with shadow structure | 0.2-0.6 ms | 0.4-1.0 ms | 0.4-1.1 ms | in principle | safe without history | shadow map or wall rows |
| 5 | Froxel volume by compute (S50, S51) applied in the forward shaders | one medium for surfaces, glass, water and particles | 0.2-1.5 ms | 0.4-1.0 ms | 0.5-1.2 ms | **no compute** | history trails behind flicker | needs reach masks or wall rows per froxel |
| 6 | Half-resolution full-screen march over the clustered lamps (the MIT pass, S73) | shafts and glows from every lamp | 1.5-2.5 ms | 1-4 ms | 0.8-2.2 ms | froze browsers (S74) | ok without history | none as shipped |
| 7 | Products as they are (Buto, Volumetric Fog & Mist 2, Ethereal) | full volumetric fog | ≈0.7 ms (one claim) | unverified or incompatible | unverified or incompatible | mostly no | lag reported | none handles shadowless lamps (H518-H529) |
| 8 | Screen-space radial god rays (S58) | streaks from a lamp's screen point | 0.1-0.3 ms per lamp | same | same | yes | exact | ignores walls; fails for lamps overhead |

Ranks 1-3 combine: lit air everywhere, beams and motes only at compact sources (H5 f17). URP facts that bound the choice (H502, H5): the Forward+ loop is `_CLUSTER_LIGHT_LOOP`, and a medium can walk the same per-tile light list; visible additional lights are capped at 256 on macOS and **32 on iPhone, iPad and WebGL2**, so any per-light medium inherits that cap; a medium inside the forward shaders keeps Tile-Only Mode open on iPhone and iPad, a full-screen march does not; without TAA any march needs a fixed blue-noise or interleaved pattern, a depth-aware blur, a nearest-depth upsample and an 8-bit dither (H508, H552, H554); a medium with temporal history trails behind flickering lamps (S51, S52); lit air enlarges the flashing area, and WCAG 2.3.1 allows three flashes a second only while the combined flashing area stays under about 25 % of a 10° field (H555); URP 17.6 has no native volumetric fog and Unity names it only as a long-term goal (H530, H531, S72). On Apple GPUs a half-resolution march chain uses about 1.6 % (M3 Max), 3.7 % (M4 iPad) and 5.0 % (A17 Pro) of peak bandwidth at 60 fps (H5 [EST]); ALU and the depth dependency are the limits.

## 7. The options, rendered

Sheets (Shot format, VL530-VL533): [`images/vl530_air_options.jpg`](images/vl530_air_options.jpg) (TODAY and A-D in six poses, a 1:1 detail row, the phone tier and the cost row), [`images/vl531_air_diagnosis.jpg`](images/vl531_air_diagnosis.jpg) (one change at a time), [`images/vl532_air_density.jpg`](images/vl532_air_density.jpg) (B at three densities), [`images/vl533_air_walls.jpg`](images/vl533_air_walls.jpg) (the wall test). Motion: [`images/air_motion_compare.mp4`](images/air_motion_compare.mp4) (TODAY, A, B, C side by side, 8 s, no sound). Every column of a pose is rendered in one editor tick with the game's camera (URP, post, 4× MSAA, FOV 76, eye 1.62 m, fixed grain seed), so lamps cannot flicker between columns; only the air changes, and surfaces, lamps and wall leaks stay as today.

**How the prototype works** (clone only, `~/FrontRoomsVisualWork/lighting/air/proto/`, never landed): every lit lamp within 18 m is read live from its URP Light (colour, intensity, flicker, dead), with URP's own attenuation; a lensed fixture lights the medium from the nearest point of its lens rectangle, so the glow fills the lens footprint and is never brighter than the lens allows; a per-lamp distance map baked by raycasts (128 × 32 directions) is the wall test, the stand-in for Lighting's wall rows (one shader function, `AirVisibility`, switches); per-cell lamp lists cull the loop; the result is composited before post, so bloom, tone mapping and grade apply to it; the exp² fog is set to 0 in A-C, because the medium replaces it.

| Option | What the player sees | GPU, M3 Max, 1440p (measured on the prototype, worst-case pose) | iPad (M) and iPhone (A17 Pro) [EST] | WebGL2 |
|---|---|---|---|---|
| TODAY | the air reads empty: sharp lenses with no glow, the far end as crisp as the near | frame 22.3 ms at 4K (reference) | as today | as today |
| A · lit air | a soft glow under and round every lit lens, a lit veil over distance, dead cells stay dark; nothing moves | +2.8 ms (half resolution, 4 segments per lamp) | about 1.6 and 2 ms at 1/4 resolution | yes (fragment only) |
| **B · lit air that moves (REC)** | A's glow plus slow drift in the haze, motes sparkling near lenses, the haze cut by door heads and walls | +11.6 ms full march (32 steps, half resolution); **B_FAST, the same look at 16 steps and 0.35 resolution: +2.6 ms (under load: another line's Unity was running; the options both sessions shared matched within 5 %)** | about 2.5 and 3 ms at 1/4 resolution, 12 steps; dotted near bright lenses without a blur, so phones take A | no: it gets A |
| C · smoke under the ceiling | B plus a stratum from 2.0 m to the 2.9 m ceiling at about five times the base density: bright halos in a smoky band, the strongest "old office" air | +14.5 ms; a fast build about +3 [EST] | about 3 ms at 1/4 resolution | no: it gets A |
| D · built dust shafts | faint wisps under each L03 troffer, nothing between lamps; no shafts under Office pendants | +0.57 ms | about 1 ms (5 steps on handhelds) | none built |

Density (B, VL532): σ 0.003 (half of today's; a heavily smoked 1990 room, 2.5-5 × 10⁻³ per metre in H2's table, while an ordinary floor with smokers is 1-5 × 10⁻⁴) changes the lamp-facing room by 6.9 of 255 and barely shows in corridors; σ 0.006 (today's exp² matched at 30 m) by 12.6; σ 0.010 (film-heavy) by 19.0 and turns the room milky. Density does not change the cost. Device estimates scale the measured desktop cost by pixel count and FP32 throughput (M3 Max about 14.2, M4 iPad 4.3, A17 Pro about 2 TFLOPS; S89-S91) at the phone row's settings; the prototype's lamp loop is not optimised, so production should be cheaper, but it must be measured on the real frame and on the slowest handheld. CPU per pose: the visibility bake 33-38 ms and the cell lists 11-20 ms, once per pose in the prototype; production builds its wall rows when a lamp enters the ring (Lighting's D1).

Checks (sessions 3-5): no black or NaN pixels in any frame; no banding at 2× zoom, no fireflies, no halo at silhouettes (depth-aware 3 × 3 upsample, dither); the motion clips' frame-mean luminance moves by at most 0.04 of 255 (no flicker added); the wall test holds (VL533: without it, lamps behind the two wall blocks at the circled portal light the air in front of them, 99th percentile 14 of 255, and 7 at a lamp 1.5 m behind a wall; with it, those hotspots are gone).

### 7.1 Lighter, after Red's look (2026-12-04 19:2x)

Red, in this chat after seeing the sheets (plain turn): "看起来雾有点太重了". Session 6 (19:2x, workstation `general`, main as synced at 19:18, same cameras) rendered option B in five steps; sheet [`images/vl538_air_lighter.jpg`](images/vl538_air_lighter.jpg). Change of the lamp-facing room against TODAY (0-255): B as shown (σ 0.006, full veil) 12.9; 1 the even veil cut to a quarter (σ 0.006) 12.3; 2 two thirds (σ 0.004, veil 0.3) 8.8; 3 half (σ 0.003, full veil) 7.2; 4 glow only (σ 0.003, no veil) 6.7; corridor, doorway and Office scale the same way (B 3.3-4.3, step 3 2.0-2.4). **Finding: the heaviness is the lamps' own light in the haze, not the even veil**: cutting the veil to a quarter changed the room by 0.6 only, while halving the density halved the change. **Recommendation, revised: step 3, half of today's density (σ 0.003), with the glow, drift and motes of B.** At σ 0.003 the medium still matches a heavily smoked 1990 room rather than an ordinary office (§3), so it stays a stylisation, now a lighter one; the veil over 15 m drops from about 9 % to about 4 %. Cost does not change with density or veil (§7 table). Step 2 sits between B and step 3 if step 3 reads too thin in play; step 4 is the lightest that still shows air at the lamps.

## 8. Recommendation, what it reopens, honest flaws

**Recommended, in one line: the air the lamps light, at half of today's density, drifting slowly and stopped by walls.**

**Decided (Red, 2026-12-04 19:4x, this chat, plain turn, answering the density question): "第 3 档 · 一半"** — step 3 of option B's ladder, half of today's density (σ 0.003), with B's glow, drift and motes. Read with the ladder it answers, this picks option B at σ 0.003; the platform split (B on desktop, the closed form A on iPhone and WebGL2, iPad by its budget) is this document's recommendation, sent to the owners as such. Decisions 3 (C in tagged rooms later) and 4 (D stays off) need no work while unanswered; the reference download waits for Red's OK. Specs: `Documentation/Takeover_2026-10-18/briefs/visual.md` and `briefs/settings_quality.md`, entries of this date.

1. **B is the desktop reference look** (the desktop is the reference, RULES 6), built at B_FAST's cost class or cheaper: σ 0.003 (§7.1), lit by every live lamp with the lens lobe, a forward lobe (g about 0.6) so the air glows toward lamps, darker where lamps are dead, slow drift, motes near lenses.
2. **The same medium computed as A on iPhone and WebGL2**, and on iPad unless B fits its frame budget: the same density, lobe, colour and wall test, so the look family is one; motes on every tier, so every platform keeps some motion. This follows "desktop highest, mobile the highest that holds frame rate" and "WebGL never pulls desktop down"; the haze system itself is the same on all three handheld and desktop targets.
3. **Density: half of today's, now lit.** Red decided on 2026-11-06 to keep the exp² density (LW6, "全部按推荐"); σ 0.006 is that density matched at 30 m. Lit by the lamps it read "有点太重" to Red (2026-12-04 19:2x), so the recommendation halves it to σ 0.003 (§7.1); this follows Red's newer words. The profile also changes (exponential instead of exp²) and the colour comes from the lamps instead of a fixed brown.
4. **C later, and only where the era puts smoke**: smoking rooms, break rooms, conference rooms and shut private offices (§3), once 关卡设计 can tag such rooms. Not across the map.
5. **D stays off.** Troffers make glow, not beams (§4; H3 f3; H103, H147; H6 f1), and switching the shafts on would reopen Red's 2026-11-04 removal of the corridor beams.
6. **The wall test is Lighting's wall rows**, which Red chose on 2026-12-04 17:4x for phones and every setting without ray tracing (`20_light_leaks.md` D1, §5): the same test for surfaces and for air, and the leak fix gives the dark ground that air needs (§1, §4). The haze's ambient term should follow the room tone Red chose for D2 (LW2 plus a per-cell fill), so a dead district's air goes dark with its walls.

**What it reopens.** Nothing of LW6: no shafts under lit troffers (A-C make glow cushions, not cones), haze in the colour of the light that passes through it, dimming with the lamps, all of which are LW6's own rules (10_research.md line 117). The 2026-11-06 density stays in amount and changes in shape and colour (point 3). The 2026-11-04 beam removal stands. Choosing D would reopen both LW6 and 11-04.

**Honest flaws.**
- **Cost.** The prototype's full march costs +11.6 ms at 1440p in an open hall facing lamps, the worst pose found; B_FAST's +2.6 ms was measured while another line's Unity was running. Production has to be rebuilt cheaper (fewer lamps per step, cluster or froxel culling) and measured on the real frame and on the slowest handheld before it lands.
- **Phones lose the drift.** The march at 1/4 resolution shows a dotted pattern near bright lenses without a blur, so phones take A, which is static apart from the motes.
- **Leaks get more visible before they get fixed.** Lit air without a wall test glows in front of walls (14 of 255 at the circled portal), so the air must ship with or after the wall rows (D1, decided; its clone prototype and A/B come first).
- **Flashing area.** Lit air flickers with its lamp and enlarges the flashing area (WCAG 2.3.1 allows three flashes a second only while the area stays under about 0.006 sr, H555): a flickering lamp in haze needs a new count with `Tools/lookdev/flash_check.py` before landing.
- **Darkness is never cover:** dead cells stay dark (no light, no glow), and at σ 0.003 the veil over 15 m is about 4 % (1 − e^(−0.045)), so the haze hides nothing a player needs.
- **Transparents** (glass, signs, motes) take the haze of the surface behind them in the prototype; production evaluates the medium in the forward shaders (H5 rank 1) or composites it before transparents.
- **Style.** Haze moves the look toward the horror set and clarity keeps it liminal (H6 f6); halving today's density keeps the liminal clarity in each room while the air shows over distance and round the lamps.

## 9. Who builds what Red picks

Red moved the build to Lighting on 2026-12-04 23:0x (two plain turns in Lighting's chat, checked by 系统设计 in transcript 0d9a19f3: "目前我认为游戏视觉又做模型又做体积雾等，应该进行有机拆分，否则很多具体作业都会回到这一个对话里，效率不高。" and "比如说3D建模应该是一个特定的对话，体积雾，光穿模检测等应该仍然归当前这个lightning来管理"). `LINES.json` gives Lighting `Scripts/Lighting`, `Resources/Lighting` and `Editor/Lighting`; this sub-chat builds the air there (section 11). Shared files keep their owners through contracts:
- **游戏视觉** (`Scripts/Rendering`, URP renderer assets, FrontRooms/Surface, `FrontRoomsPhoneBody`): nothing of theirs changes. The air is enqueued from a script hook (no renderer asset entry) at `AfterRenderingTransparents`, before the raised phone; a one-line contract keeps that order for good (section 11.5).
- **设置菜单与画质预设** (`FrontRoomsQuality.cs`, tiers): picks each preset's method through the air's public switches once the device timings are in (section 11.4); the prototype's cost table went to it at 20:4x.
- **关卡设计** (map): nothing new. The air reads the wall rows and room tone the map already writes (contract in main since 21:58).
- **技术美术** (title preload): the air's four shader passes join the warm-up (section 11.5).
- **光影水反**: LW6's beams v2 and motes for compact sources stay as decided.

## 10. 给 Red 的决定

**已决定（Red，2026-12-04 19:4x，本对话，原话）："第 3 档 · 一半"**：方案 B 的第 3 档，浓度减半（0.003），保留 B 的光晕、飘动和飘尘。各平台怎么分（桌面 B，iPhone 和网页版用 A，iPad 看预算）按本文推荐交给负责的线。决定 3（C 以后只放在标注过的房间）和决定 4（D 保持关闭）在你回复前不需要做任何事；参考图已按你的"可以下载"下到 `Research/light_air/`（仓库外），附 `MANIFEST.md` 和参考总图 `light_air_board.jpg`。

**怎么看、怎么回：** 先看方案总表 `images/vl530_air_options.jpg`（第三行是 1:1 局部，最能看出空气）和变轻后的五档对比 `images/vl538_air_lighter.jpg`，再看对比视频 `images/air_motion_compare.mp4`（左上现状，右上 A，左下 B，右下 C，没有声音）。下面四个决定和一个下载请求，可以直接回"全部按推荐"，也可以逐条回，比如"1 选 C，2 按推荐，3 不要，4 按推荐，下载可以"。

**为什么现在问：** 你同学说灯光"死"、像真空。我们在游戏里一次只改一样东西测过：把现在的雾去掉，画面几乎不变（0.6/255）；雾加倍只是更灰（1.1）；泛光加倍、只加灰尘颗粒都几乎不变（0.5）；只有"让雾被灯照亮"，画面才一下子有了空气（12.5）。原因是现在的雾浓度其实已经和电影片场差不多，但它没有被灯照亮，颜色固定，到处一样，也不会动。电影里叫这种"从正面打光的烟"，只会让画面变灰，永远看不见光。

**决定 1 · 空气的样子（主决定）**

| 选项 | 玩家看到什么 | 成本（桌面 M3 Max 实测；手机为估算） |
|---|---|---|
| 现状 | 空气是空的，灯管锐利但周围没有光晕，远处和近处一样清楚 | 0 |
| A · 被灯照亮的空气 | 每盏亮着的灯周围和下方有柔和的光晕，远处有一层被灯照亮的薄雾，坏灯的格子保持黑暗；但空气不动 | 桌面 +2.8 ms；手机约 2 ms；网页版能跑 |
| **B · 会动的、被灯照亮的空气（推荐）** | A 的一切，再加上：雾在慢慢飘，灯附近有闪烁的灰尘，门头和墙会把雾切开 | 原型完整版 +11.6 ms；同样观感的省性能版 +2.6 ms；手机约 3 ms 但有噪点，所以手机和网页版用 A |
| C · 天花板下的烟层 | B 再加上天花板下方 2.0-2.9 米一层更浓的烟，灯管周围亮成一圈，最有"老办公室抽过烟"的感觉 | 桌面 +14.5 ms（省性能版约 3 ms，估算）；手机约 3 ms |
| D · 已经做好的灯下灰尘光柱 | 每盏格栅灯下面挂着几缕淡淡的烟，灯和灯之间什么都没有；办公室的吊灯下没有 | 桌面 +0.57 ms，最便宜 |

推荐 B：桌面用 B（桌面是参考画面），浓度按决定 2 的第 3 档，iPhone 和网页版用同一种空气的简化算法 A，所有平台都加飘尘。理由：B 最接近你同学说的"空气在流通"；A 和 B 用同一种雾，只是算法不同，所以各平台看起来是一家人。诚实的缺点：原型的完整版在开阔大厅里要 11.6 ms，省性能版 2.6 ms 是在另一条线也开着 Unity 时测的，正式做要重写得更省，并在最慢的手机上实测；手机上没有飘动，只有飘尘；在 Lighting 修好"光穿墙"之前，被照亮的雾会让漏光更明显，所以雾必须和墙体挡光一起上线（你 17:4x 已经为 D1 选了"墙行距离"，空气就用同一套墙行距离来挡，先做原型和 A/B）。这一项不重开光影水反 11-06 的 LW6（日光灯下仍然没有光柱，只有光晕），也不重开你 11-04 删光柱的决定；如果选 D，就会重开这两个决定。

**决定 2 · 雾有多浓**（看 `images/vl538_air_lighter.jpg`；19:2x 你说"看起来雾有点太重了"之后重做）

| 选项 | 玩家感受 | 房间画面变化（0-255） |
|---|---|---|
| B 原样（0.006，和现在的雾一样浓） | 你说偏重的那一版：天花板发灰，灯周光晕大 | 12.9 |
| 1 · 少灰纱（0.006，均匀灰纱砍到 1/4） | 几乎和 B 一样：说明"重"不是灰纱造成的 | 12.3 |
| 2 · 三分之二（0.004） | 明显清一些，光晕还在 | 8.8 |
| **3 · 一半（0.003，推荐）** | 天花板格子清楚，灯边仍有柔光，远处有一点亮雾，空气还会飘 | 7.2 |
| 4 · 只剩光晕（0.003，无灰纱） | 最轻，只有灯照到的地方看得出空气 | 6.7 |

推荐第 3 档：浓度减半，最能对上你说的"有点重"，光晕和飘动都还看得到；性能开销不变。诚实的缺点：0.003 依然比 1990 年真实的办公室浓（相当于烟很重的房间，普通有人抽烟的楼层还要再薄约十倍），所以它仍然是风格化的"电影空气"，只是更轻；如果实际玩起来觉得太淡，第 2 档在中间。之前浓度表里把 0.003 标成"普通吸烟楼层"是我标错了，已在文档里改正。

**决定 3 · 吸烟年代的烟层（C）用在哪里**

1990 年左右美国只有约 46% 的室内员工在完全禁烟的地方上班，人们在私人办公室、休息室、会议桌旁抽烟。推荐：以后只放在吸烟室、休息室、会议室和关着门的私人办公室里，需要关卡设计先给这些房间打标签；不铺满整张地图。另外两个选择：现在就全图都用（最有气氛，但日光灯房间会显得很"烟"，偏恐怖片），或者完全不用。

**决定 4 · 已经做好的灯下灰尘光柱（D）**

推荐保持关闭。物理、电影摄影师的做法和参考图三方面都说明，日光灯格栅只会让空气泛成柔和的光晕，不会形成光柱；打开它就等于重开你 11-04 删走廊光柱的决定。成本虽然最低（+0.57 ms），但看起来像灯边的几块脏污。

**下载请求 · 参考图集**

你要的"足够多的研究样本和参考"整理在 `media_candidates.md`：62 张图片，共约 32.6 MB，按五组排好：电影画面 19 张、照片和油画 12 张、游戏截图 14 张、Backrooms 原始来源 4 张、空气干净的反例 13 张。来源分别是：film-grab.com 25 张（3.7 MB）、Wikimedia Commons 19 张（23.0 MB）、Steam 商店截图 16 张（5.4 MB）、YouTube 缩略图 1 张、美国国会图书馆 1 张。每张的文件名、来源网址和大小（只读了 HTTP 头，没有下载）都在表里。可以下载吗？下载后放在 `Research/light_air/`（课程文件夹里，不进 git 仓库，和 `Research/bathroom_rooms/` 一样），我再拼一张参考总图给你看。其中 47 张有版权，只做私下参考；15 张是自由许可或公有领域。

## 11. The production build (Lighting, 2026-12-04/05)

### 11.1 What is in the game
The air of Red's step 3 is production code of the Lighting line (folders recorded in `LINES.json` 2026-12-04 23:4x):
- `Assets/Scripts/Lighting/FrontRoomsAir.cs`: the look's constants (sigma_s 0.003 /m, albedo 0.9, phase 0.85 HG(0.6) + 0.15 HG(-0.15), drift 0.45 at 0.3 /m, wind (0.05, 0.015, 0.03) m/s, 3000 motes of 2.5 mm, HG 0.85), the tier switches, a static hook on `beginCameraRendering` (no scene object, no renderer asset entry) that enqueues one pass on the game camera, and the exp2 fog held at density 0 while that camera renders with air (the fog keyword and its warmed-up variants stay; `FrontRoomsLook` is untouched).
- `FrontRoomsAir.Lamps.cs`: the lamps are URP's own visible lights of that camera, filtered to the map lamps FrontRooms/Surface puts through a wall row (a spot pointing straight down within 0.15 m of its cell centre, under a map fixture), so colour, intensity, flicker, the handheld light budget and death follow the surfaces exactly; each lamp's lens rectangle comes from its fixture's `Lens` renderer (troffer 0.51 x 1.12 m, Office pendant 0.27 x 2.43 m); per-cell lamp lists (24 x 24 cells round the camera, 16 lamps each, ranked by URP's falloff) are rebuilt only when the camera changes cell or a lamp enters or leaves.
- `FrontRoomsAir.Pass.cs`: two render-graph raster passes at `AfterRenderingTransparents`, before the raised phone (its dim and handset are drawn at the same event and are in no depth texture) and before depth of field, TAA, bloom, tone mapping and grade: the haze at reduced resolution (march or analytic), then the composite (depth-aware 3 x 3 upsample, dither, Blend One SrcAlpha) and the motes (soft depth test).
- `Assets/Resources/Lighting/FrontRoomsAir.shader` (`Hidden/FrontRooms/Air`): four passes, no keyword. The wall test is the map's own wall row of each lamp, read per sample (two angle bins blended, softer edges than a surface's, since the air has no surface); a lamp whose cell holds no row lights no air at all, so a missing row can never leak light through a wall. The ambient in-scatter follows room tone per cell (lerp(floor, 1, fill) x the theme's tint; the bare fill while room tone is off; nothing where the map holds no cell).

- `FrontRoomsAir.Dust.cs`: option D's dust shafts (the visual line's `FrontRoomsDustShaft`) built under every troffer of the lamp table and driven from its lamp every frame (colour; level = live intensity / 5), switched off when the lamp leaves the view, none on WebGL (section 11.6).
- Glinting motes: 35 % of the motes are flakes tumbling at about 0.9 rad/s; a flake throws a lamp's light at the eye for about a tenth of a second as it turns past (Phong power 48), a sparkle on a 1-2 px mote, never a flash of any area.

### 11.2 Where it runs, and the title
Only while the map's wall rows are on (`_FR_WallRowsOn`, the switch FrontRooms/Surface reads). So the air never glows behind a wall, and it is off where no rows exist: at the title (no map: rows 0), in WebGL players (rows off by default and compiled out of the surfaces), in the stream rooms, the stairwell and the station (no lamp there has a row). The title keeps its look until Red's D-T1: when the stream gate it may bring gives the title rooms a wall test, the air can follow it there.

### 11.3 Same look as the approved step (clone check, VL545)
Clone `general` (main @22:09 with the wall rows and room tone, plus the package), the VL538 cameras and run seed, every column rendered in one tick: TODAY, the prototype's step 3 exactly as Red saw it (PROTO_L3), the production desktop march (16 steps at 0.35 resolution), the same at the prototype's quality (32 at 0.5) and the production phone method (closed form at 0.25).

| Pose | Step 3 (prototype) room change | Desktop march: room change, air r vs step 3 | Phone method: room change, air r |
|---|---|---|---|
| Toward lamps (L0room_1) | 7.41 | 7.44, 0.996 | 7.33, 0.922 |
| Detail 1:1 | 12.7 | 12.7, 0.996 | 12.0, 0.912 |
| Corridor (L0corr_4) | 1.97 | 1.96, 0.990 | 1.97, 0.954 |
| Doorway (door5) | 2.12 | 2.10, 0.976 | 2.84, 0.907 |
| Office (OFcorr_1) | 2.42 | 2.40, 0.984 | 2.92, 0.964 |
| Phone row (handheld asset) | 7.34 | 7.36, 0.995 | 7.25, 0.917 |

Room change: mean of |X - TODAY| over RGB, 0-255. Air r: the air of the column (X - TODAY) against step 3's air, pixel by pixel. The desktop march differs from step 3 by 0.5/255 on average (99th percentile 2/255, more than 4/255 on at most 0.02 % of pixels): the same image within noise. The phone method has the same level in the lamp-facing room and is up to 1.4x brighter in the doorway and the Office; its glow spreads a little wider under the ceiling and is a little weaker right at the lens (its slow factors are taken at one point per quarter of the view segment). No light behind walls in either.

### 11.4 Cost, tiers and the switches
M3 Max, 3840 x 2160 with 4x MSAA, 15 timed renders after 3 warm-ups, the delta scaled to 2560 x 1440 by pixel count (an upper estimate), the lamp-facing hall (the worst case, 81 lamps): desktop march +4.0 ms (min-based +5.1), phone method +1.0 ms (+1.9), the prototype's step 3 +16.0 ms in the same run (the desktop march costs a quarter of it, as B_FAST did in session 5). Phones and iPads need a device build for real numbers (the combined test, or a development build).
Switches, the shape of the map's wall-row switches, for 设置菜单与画质预设: `FrontRoomsAir.AirForQuality` (-1 the game's choice, 0 off, 1 analytic, 2 march), `MarchStepsForQuality`, `ResolutionForQuality`, `MotesForQuality`, `DustForQuality`, `GlintForQuality`, `KeepFogForQuality`; tools win through the `...ForTools` twins.
**Tiers decided by Red (2026-12-05 00:1x, this chat, plain turn):** "全部用B，但是iPhone和网页默认a，但是也保留可以开启B的借口（相当于所有移动端都是可以调整到最高规格的，只不过游戏默认以特定画质预设运行如果不额外设置的话）". So B (the march) is the full spec on every platform; the game's default is the march on desktop and the analytic form (A) on iPhone, iPad and WebGL, and a preset or the player's settings can raise any platform to the march. The shader is WebGL2-capable (target 3.5; 32 lamps on GLES3); WebGL players also need the map's wall rows on there (`FrontRoomsMapWorld.WallRowsForQuality = 1`, a preset's say, main-thread rows within a 1.5 ms budget), which goes to 设置菜单与画质预设 with this decision.

### 11.5 Option 1 and option 2 (Red, 2026-12-05 00:1x)
Red, same turn: "然后我希望雾保持正常，加上飘尘和反光。也就是类似于D的那种感觉". Asked which of two readings he meant, he answered "都做，然后给我视频去对比". Both are built from the same code with the switches above and filmed side by side in the clone (`films3`, the map running, every column from the same game frames, the camera walking 3 m):
- **Option 1:** the lit air of step 3 + today's exp2 fog kept (no longer held at density 0) + option D's dust shafts under the troffers + glinting motes. Lamp-facing hall: room change 8.9 against TODAY (step 3 as built: 7.4).
- **Option 2:** the lit air off; today's fog + D's dust + glinting motes. Room change 2.3.
Films: `images/air_options_room.mp4`, `images/air_options_corridor.mp4` (2 x 2: TODAY, step 3 as built, option 1, option 2) and their 1:1 crops `images/air_options_room_detail.mp4`, `images/air_options_corridor_detail.mp4`; step 3 as built against the approved prototype in motion: `images/air_production_walk.mp4`. D's dust reopens 光影水反's LW6 rule "no shafts under lit troffers" (11-06) by Red's newer words.
**Red picked option 1 (2026-12-05 00:2x, this chat, plain turn): "方案1".** The switches' defaults are option 1 (haze per the tiers, fog kept, dust and glints on), and the code landed in main at 00:30 (LANDINGS: shader e0374870, FrontRoomsAir.cs 8b2cdfb8, .Lamps 4f428dab, .Pass fbb68cb0, .Dust 60541fe5, with their metas and the folder meta). Briefs the same hour: 设置菜单与画质预设 (the tiers on its presets, WebGL rows), 游戏视觉 (the phone pass at AfterRenderingTransparents + 1; its dust shafts used), 技术美术 (the warm-up).

### 11.6 Checks and contracts
- Flash check (`Tools/lookdev/flash_check.py`, the screen rule): a lamp in view forced Failing, 6 s at 30 fps, TODAY and the air rendered from the same game frames: both PASS, 0 flashes in the worst second; the share of the frame changing together is 3.9 % today and 3.7 % with air (an event needs 25 %).
- Walk: TODAY, step 3 and both production methods walked 2.4 m through the lamp-facing hall with the map running (`air_production_walk.mp4`).
- Contract asked of 游戏视觉: the phone pass at `AfterRenderingTransparents + 1` (the same slot), so the air's order before the phone no longer rests on the hooks' subscription order.
- 技术美术 (title preload): the four passes of `Hidden/FrontRooms/Air` join the warm-up, so the first frame with air does not compile pipelines mid-play.
- Combined test: a held key with air (it is in the camera depth, so it should take almost no air), the raised phone (no air on the handset), the first map frame (air from the first frame the rows are on), device timings on iPhone and iPad.

### 11.7 The title's rooms (Red, 2026-12-05 08:13)
Red, in Lighting's chat (plain turn, relayed by Lighting): "目前体积雾灰尘颗粒等好像还是没有做奥无限流房间的title scene里哎". The air ran only where the map's wall rows are on, so the title (no map) had none. Since D-T1 = A landed (00:51, `Assets/Resources/Lighting/FrontRoomsLightVis.hlsl`, the stream gate: the title's rooms are axis-aligned 12 m boxes along +z joined by door openings, an analytic test), the title has its own wall test, and the air follows it:
- the air runs while the rows OR the stream gate are on;
- the lamp table also takes the kept stream rooms' own Lights (a read-only accessor, `FrontRoomsRoomStream.LightGateLampsForAir`, in Lighting's LightGate partial), marked as stream lamps; their troffers' lenses ("fluorescent diffuser N", the same L03 kit) give the lens rectangle and the dust's place; a stream room that moves along z rebuilds the cells;
- the shader tests a stream lamp with the stream gate (FrontRoomsLightVis.hlsl's FRStreamRoomOf, FRStreamDoorPass, FRStreamBetween and FRStreamLeave, mirrored exactly), and while the gate is on every lamp's ray passes the stream's walls too, as FrontRooms/Surface multiplies the two tests; the ambient in-scatter takes the stream room's own tone (`_FR_StreamTone`) before the map's;
- dust shafts under the stream rooms' troffers and the motes, as in the maze. Same look as the maze: sigma 0.003, the same lobe, the same tiers.
WebGL: the gate is compiled out of the surfaces there; turning it on for the air alone is 设置菜单与画质预设's tier call (`FrontRoomsStreamLight.StreamGateForQuality`).
Clone check (VL548, `images/vl548_air_title.jpg`; Lighting's title beat with a third variant, as shipped against as shipped + the air, every pair in one frozen tick, 52 views): Level 0 rooms +4.7-5.4/255 mean (the maze's lamp-facing hall +7.4), the other families +0.2-3.2; at each reveal the room behind the door stays as dark as without the air (the gate holds the air too); no shader error. LANDED 2026-12-05 08:32 (LANDINGS): FrontRoomsAir.shader 1cd1ca92, FrontRoomsAir.cs 5af07a7b, .Lamps 7fbecff6, .Dust c5435dcf, FrontRoomsRoomStream.LightGate.cs 546a23c0 (the accessor).
