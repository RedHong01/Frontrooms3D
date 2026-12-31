# Threat marks: the wall fails where the Relay waits

- **Line:** 游戏视觉 (visual)
- **Side session:** local_56577af2 (research only; ledger row `visual_threat_marks`). Started by the 游戏视觉 session local_e781f716 at Red's request.
- **Date:** 2026-12-19
- **Red's request** (2026-12-19, about 08:1x, in the 游戏视觉 chat; verbatim):
  > 「第二点是需要从动效设计的角度去调研，我希望指引的逻辑和告诉你怪物在哪的墙纸上的视觉变化应该不同一些。同时思考在office level比是否可以做墙面剥脱那种感觉来indicate怪物的迫近，我需要你也开始给我做相应的调研然后思考怎么处理，我需要你给我录制不同的方案让我选择。在调研上我需要你research，在恐怖游戏中，比如说墙面解离，涂血，或者涂鸦，以及任何形式的美术表现变化用来表达区域的破坏」
- **How the evidence was gathered:**
  - Six web researchers (r1-r6) and one writer. Nothing was downloaded.
  - No video was watched frame by frame, so no timestamp is given anywhere.
  - Their notes (about 390 KB, every source tagged) stay outside the repo, in the 游戏视觉 session's notes folder: `~/Library/Application Support/Claude/side-session-notes/local_e781f716-7aaa-41c3-80af-2398edf64a15/research_notes/恐怖游戏 墙面威胁标记 调研/`.
  - Project facts were read in main, read-only, on 12-19.
- **Status:** the research of 12-19, kept as it was written. The wall damage that came out of it has been in main since 2026-12-20: read "What was built", after the films, before using Parts 4 and 5 as a plan.
- **Settled since:** three choices the Conclusion leaves open. Walls may show the Relay within 12 m and in sight, the rooms it has walked through stay bare, and the dark circuits are retired (RULES rule 11; A110, A113, A115).
- **Where it lives:** `Frontrooms3D/Documentation/research/wallpaper_motion/`, beside `32_pattern_native_hints.md`. Project paths below start at the `Frontrooms3D/` root, except the chase-signals doc, which is in the course folder's own `Documentation/Course/`.
- **Companion:** the chase-signals doc decides what each signal says: W1-W3, R1-R3 and the ladder. This doc supplies the wall's art for it.

## Summary

**Make the threat a failure of the wall's material, never a sign on it.** The arrows already own the ink: quantized turns, in the wall plane, on a beat, with a click. The threat should own the substrate: seams and taped joints letting go, slow ragged fronts, relief that comes out of the wall toward the player, timing off the beat, and a sound heard before the change is seen. Among the references that mark walls, every threat mark changes the material or adds a substance (flesh, mould, ink, holes, soot, ice, rust), and every guidance mark is a symbol or a line laid by a person. The rest work through light. Colour is the weakest separator: in dim light hue fails first, and red darkens first.

**Yes, office walls can peel, and they are the best place for it.** Offices carry no wallpaper and no arrows, so a peel there competes with nothing. Real drywall gives a natural layer stack: taped joints split, tape lifts in long strips, paint flakes to primer, the face paper tears to brown plies. The Backrooms canon already ties peeling to danger: Wikidot's "Red Rooms" show the next colour under peeling paper.

**Film two directions first, side by side.** They share one set of assets and differ only in what triggers them, so the pair is also the picture Red needs to decide A106.
- **D1 "Where it waited"** is the chase-signals doc's W2. Walls peel where the Relay has lingered 3 s or more, in 12 m blocks. The fresh look holds 45-90 s, then ages into wear. It is legal under rule 11 as written. Under "always lit" it can also take over the dark circuit's job.
- **D2 "The skin follows it"** is W1 with a W2 trail. Within 12 m and in line of sight, a halo of lifting seams follows the Relay with a 0.5-1 s lag. It needs rule 11 changed (A106). It best matches Red's 12-19 line that the wall sign should say where the monster is.
- **D3 "The walls break at the chase"** (W3) is the third film, only if Red wants a one-off image on the chase body sound.

**It is cheap in the shader and slow to iterate.** The wall shader already ships the right technique: the door break's `_FR_DAMAGE` onset mask. A wall version fits inside the existing `_FR_DETAIL` and `_FR_PRINT` paths behind a uniform: no new keyword, no `discard`, about 2 more texture reads and 25-35 ALU per wall pixel (estimate, not profiled). The real cost is about 25 minutes of cold compile per clone for any edit to `FrontRooms/Surface`.

**What is still unknown.** No source gives a spread speed for any game's wall damage, so every speed here is an estimate. No source measured readability on a phone, so every readability call is the researchers' judgement. Nothing was profiled on a device.

## How to read the labels

- **Evidence tags:** [page] = the page was read. [search] = a search snippet only. [memory] = a researcher's knowledge, not checked against a source.
- **"(unverified)"** = could not be confirmed. **"(estimate)"** = a number of ours, not a source's.
- **Readability calls** ("in the dark and on a phone") are the researchers' judgement throughout. No source measured them.
- **W1, W2 and W3** always mean the wall options in the chase-signals doc. The lamp sag in the game today is called **"the lamp warning"**, never W1.
- **R1, R2 and R3** are the chase-signals doc's dark-arrow options.
- **C1-C28** are this doc's references. **D1-D4** are its candidate directions.
- **Project documents cited** (cite and extend, do not redo):
  - `Documentation/Course/CHASE_SIGNALS_RESEARCH.md`, in the course folder, not under `Frontrooms3D/` (the chase-signals doc: W1-W3, R1-R3, the ladder, the art requirements);
  - `Documentation/RELAY_PURSUIT_REDESIGN.md` §9.6 (walls never mark the Relay's position) and §9.7 (its ground: dark circuits, A97). The ground is built as `Assets/Scripts/FrontRoomsMap/FrontRoomsTerritoryLamps.cs` (landed 12-16) and is on in Level 0's profile (`territoryShed: 1`);
  - `Documentation/research/relay_pursuit/50_lamp_territory.md` §2.7 (not a radar), §3 (the lamp warning) and §7 (the fair catch);
  - `Documentation/research/lamp_warn/10_lamp_look_check.md` P8 and P8.1 (the v2 lamps, the arrows' phosphor, the Relay's lens fill: the film Red's screenshot comes from);
  - `Documentation/research/cue_driver/CUE_DRIVER_INTERFACE.md` (the arrows' states, timing and events);
  - `Documentation/research/level_space/75_living_wall.md` (what reads alive: ragged fronts, springs, breath, rests);
  - `Documentation/research/level_space/74_corridor_distortion.md` (M1-M100; photosafety numbers; P.T., The Evil Within, Max Payne, Mouthwashing, MADiSON);
  - `Documentation/research/lamp_warn/30_always_lit.md` (lamps steady by default, flicker only when the Relay comes);
  - `Documentation/research/wallpaper_motion/10_synthesis.md` §3 (layer order; no DBuffer decals on walls);
  - `Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.WallRows.cs` (the Lighting line's room tone: the per-cell ambient);
  - `Documentation/research/wallpaper_motion/32_pattern_native_hints.md` §9.6 (the cue's reserved vocabulary);
  - `Documentation/research/wallpaper_motion/20_level_design_phosphor.md` (the record of A24, 2026-10-22);
  - `Documentation/research/wallpaper_motion/30_narrative_phosphor.md` (EGRESS; the retired glow underprint; tritium and pigment facts already gathered);
  - `Documentation/research/level_transitions/01_ip_research.md` (Backrooms canon; pattern P5, "decay or gradient band");
  - `Assets/Resources/Rendering/FrontRoomsSurface.shader` (the `_FR_DAMAGE` block).
  - In the body these are cited by file name.

## Part 1 · Reference catalogue: 28 works, and what their walls say

**The pattern across all 28.** Wall changes in horror almost never say where a monster is. They say what state an area is in: crossed over, infected, held, unsafe. The few that say "it is right here" (the Stranger Things wall push, Death Stranding's live handprints, Bendy's ink) are set pieces or live trails, and those are exactly the forms rule 11 forbids as routine cues. Readability splits by what is revealed. A darker reveal (rust, blood, mould) reads by area in a lit film frame but sinks into a dark phone scene. A lighter reveal (ice, bare backing) or a change of silhouette (holes, protrusions, receding walls) survives the dark.

**Video timestamps.** None could be confirmed, so every source below is an article, a wiki or a guide. A frame-by-frame pass over long-play videos would add the missing timings (onset to full spread for C1, C3 and C11 especially).

### Otherworld shifts, peeling and material swaps

**C1 · Silent Hill (film, dir. Christophe Gans), 2006 · cinema and home video.** The Darkness falls on the town and the church exterior.
- **Changes:** fog-world walls turn skin-like, buckle and fall, with spurts of blood; a rusted industrial layer shows through [page].
- **Animates:** onset on the siren [search; outlet not confirmed]. It spreads through the town like a disease, with speed and shape tuned shot by shot; BUF rebuilt both versions of each set in 3D and tracked them over each other, with cloth dynamics [page]. Duration: no source. Flakes rising, and the process reversing at the end: [memory] (unverified). The film's falling ash is a different vendor's particle work [page].
- **Tells:** area state. The town has crossed into its lethal version, and monsters follow.
- **Dark / phone:** the reveal is darker and redder than the surface, so it loses contrast in a dark scene; it reads by area, not by detail.
- **Source:** [BUF entry, Prix Ars Electronica archive](https://webarchive.ars.electronica.art/en/archives/prix_archive/prix_projekt.asp%3FiProjectID=14227.html) [page]; [ACM SIGGRAPH History Archive](https://history.siggraph.org/?p=48387) [page]; [CGW, "Living a Nightmare"](https://www.cgw.com/Publications/CGW/2006/Volume-29-Issue-6-June-2006-/Living-a-Nightmare.aspx) [page].

**C2 · Silent Hill: Homecoming (Double Helix / Konami), 2008 · PS3, Xbox 360; Windows 2009 [memory].** Dr. Fitch's clinic in Shepherd's Glen: Alex touches the doll in a small box.
- **Changes:** floors and walls peel away to a rusted, bloody metal world [page]; paint falls and the ceiling light drops [search].
- **Animates:** onset is a player act. It happens in real time on camera, where earlier entries cut away [search]. An enemy attacks within about 5 s [search]. Direction and speed: no source. A return to normal is implied, not described.
- **Tells:** "danger now" for this area. It carries no distance.
- **Dark / phone:** dark-on-dark reveal, as C1.
- **Source:** [Silent Hill Memories, Homecoming plot](https://www.silenthillmemories.net/sh5/plot_en.htm) [page]; [GameSpot hands-on](https://www.gamespot.com/articles/silent-hill-homecoming-hands-on/1100-6197334) [search]; [GamesRadar impressions](https://gamesradar.com/silent-hill-homecoming-updated-impressions/3) [search].

**C3 · Silent Hill: Shattered Memories (Climax / Konami), 2009 · Wii; PS2 and PSP 2010 [memory].** Each Nightmare, after a story revelation.
- **Changes:** storefronts, parked cars and walls glaze over with translucent ice; ice bursts from the ground; static fills the screen [search].
- **Animates:** in real time, all around the player. Darkness falls suddenly and the chase begins [search]. The Nightmare ends at an exit door, and ice sealing an exit shatters when a puzzle is solved [page]. An on-screen thaw was not found. The original pitch ("Cold Heart") had ice creeping like a swarm, with heat reversing it: a boiler melts a room, the flashlight melts thin ice to show writing [page].
- **Tells:** a chase has begun and the whole area is hostile.
- **Dark / phone:** pale ice raises luminance, so it reads in the dark. It risks reading as glow (A24).
- **Source:** [Game Revolution review](https://www.gamerevolution.com/review/45160-silent-hill-shattered-memories-review) [search]; [HonestGamers review](https://www.honestgamers.com/8676/psp/silent-hill-shattered-memories/review.html) [search]; [Destructoid](https://destructoid.com/?p=423026) [search]; [Silent Hill Memories, Nightmare 2 walkthrough](https://silenthillmemories.net/sh_shattered_memories/walkthrough_04_nightmare_2_out_of_the_woods_en.htm) [page]; [Silent Hill Memories, Cold Heart pitch](https://www.silenthillmemories.net/unreleased/sh_cold_heart_en.htm) [page].

**C4 · Silent Hill (Konami, Team Silent), 1999 · PlayStation.** The opening back alley off Finney Street.
- **Changes:** grey fog gives way to pitch black, then a metallic, rusty world [search].
- **Animates:** siren first, then darkness, then the rusted world. On PS1 the walls do not morph on screen (judgement from the descriptions). The siren-to-dark lead is several seconds (estimate).
- **Tells:** the area's state has changed, and danger follows.
- **Dark / phone:** the darkness itself is the message, so it reads at once.
- **Lesson:** sound, then light, then material. FrontRooms already has the first two (footsteps, the lamp warning), so a material change belongs last, as the confirming beat.
- **Source:** [GamesRadar on the opening](https://gamesradar.com/silent-hill-opening) [search]; [Silent Hill Wiki, Otherworld](https://silenthill.fandom.com/wiki/Otherworld) [search].

**C5 · Silent Hill f (NeoBards / Konami), 25 Sept 2025 · PS5, Windows, Xbox Series X|S; reveal trailer by Shirogumi, 2022.** Ebisugaoka overrun by red spider lilies and a red vine.
- **Changes:** crimson flowers spread through the streets like tendrils; the vine leaves holes where it touches [page]; [search].
- **Animates:** in the trailer, a Houdini erosion modelled on slime mould, with controls for amount, speed and origin point, paced per cut [page]. In-game speed: no source. Which chapters spread in real time: (unverified).
- **Tells:** corruption advancing; the town's state.
- **Dark / phone:** red on grey fog reads by day; red on dark is the weakest case, and the project bans saturated-red flashing.
- **Lesson:** origin, amount and speed is exactly the parameter set a per-cell damage field needs.
- **Source:** [CGWORLD, Feb 2023](https://cgworld.jp/article/202302-cgw294-shf.html) [page]; [Fangoria](https://www.fangoria.com/silent-hill-f-release-date-details/) [page]; [Epic Games Store feature](https://store.epicgames.com/news/inside-silent-hill-f-s-daring-fusion-of-new-and-old-beauty-and-horror) [search].

**C6 · Silent Hill 2 (remake, Bloober Team / Konami), 2024 · PS5, Windows [memory].** The hotel, which edges toward the Otherworld several times; the hospital shift is a cutscene.
- **Changes:** gradual, partial shifts toward a rusty-grate Otherworld [page]; the Otherworld hospital's walls audibly breathe [search].
- **Animates:** several partial shifts before the full one, where the 2001 original warped all at once [page]. Subtle enough to go unnoticed [search]. No timings.
- **Tells:** area state, staged.
- **Dark / phone:** subtle partial shifts would be lost on a phone.
- **Lesson:** staged approach: partial changes before the full one.
- **Source:** [Damien Marren, Substack](https://damienmarren.substack.com/p/the-silent-hill-2-remake-misses-the) [page]; [Twinfinite review](https://twinfinite.net/reviews/silent-hill-2-review) [search]; [Bloody Disgusting editorial](https://bloody-disgusting.com/editorials/3846828/the-silent-hill-2-remake-reminds-why-adapting-this-revered-video-game-will-be-tough/) [search].

**C7 · Control (Remedy), 2019 · PS4, Xbox One, Windows; PS5 and Xbox Series 2021 [memory].** Hiss-held sectors and their Control Points.
- **Changes:** red Hiss light; walls that fold or recede [page]. Its concept artist describes corruption as red light plus a visible sonic distortion [search].
- **Animates:** corruption persists until the point is cleansed; cleansing lifts the lockdown and the walls recede [search]. No durations.
- **Tells:** area state: held by the enemy, or reclaimed.
- **Dark / phone:** a red area light reads but must not flash; walls receding read anywhere.
- **Lesson:** the cleanest reversal by an act. FrontRooms has its own act: the circuit relighting 45-90 s after the Relay leaves.
- **Source:** [Game Informer](https://www.gameinformer.com/index.php/2019/03/15/uncovering-the-mysteries-of-controls-the-oldest-house) [page]; [GamesRadar walkthrough](https://www.gamesradar.com/uk/control-walkthrough-guide/5) [search]; [alanwake.info, Remedy concept artist](https://alanwake.info/2019/04/10th-april-2019-remedys-senior-concept.html) [search].

**C8 · Layers of Fear (Bloober Team), 2016 · Windows, PS4, Xbox One; UE5 remake 2023 [memory].** The painter's house, throughout.
- **Changes:** a door now opens on a longer hall, stairs or a brick wall; paintings shift; words appear on walls [page]; [search].
- **Animates:** triggers fire on the player's position or view direction. The change happens while the player's back is turned, and light and sound lure the turn. No timings [page].
- **Tells:** the house itself is unstable and hostile.
- **Dark / phone:** a whole-view change reads anywhere, but it is binary and carries no distance.
- **Lesson:** an off-screen swap is a near-free "it was here" mark, lagged by nature.
- **Source:** [Game Developer, Bloober's Rafał Basaj](https://gamedeveloper.com/audio/terrifying-players-with-unstable-level-design-in-i-layers-of-fear-i-) [page]; [Bloody Disgusting](https://bloody-disgusting.com/editorials/3504318/play-layers-fear/) [search].

**C9 · Alan Wake 2 (Remedy), 2023 · PS5, Xbox Series X|S, Windows [memory].** Rewrites in the Writer's Room, such as the Oceanview Hotel ballroom.
- **Changes:** a room's layout and props swap: an empty ballroom gains a stage; a derailed train becomes a train of burned victims [page].
- **Animates:** practically instant, with objects popping in, as the consequence of a player act [page].
- **Tells:** story and area state.
- **Dark / phone:** a whole-scene change reads anywhere.
- **Lesson:** an instant swap reads as a jump cut, not an approach. On WP03 it would also look like the print's own block-swap fault. Avoid it for the threat.
- **Source:** [Xbox Wire, Dark Place preview](https://news.xbox.com/en-us/2023/10/26/alan-wake-2-dark-place-preview/) [page]; [TheSixthAxis](https://www.thesixthaxis.com/2023/08/27/how-alan-wake-2-rewrites-the-world-to-escape-the-dark-place/) [page].

### Cracks, blood, and walls that push or breathe

**C10 · Silent Hill 4: The Room (Konami), 2004 · PS2, Xbox, Windows.** Room 302 from mid-game, after the ceiling fan falls.
- **Changes:** 14 hauntings, each switching on in a fixed spot: web-like wall cracks that pulse as Henry approaches, torsos pushing out of walls, blood from the peephole and the tap, dolls from a wall [page].
- **Animates:** each is a local loop. Lingering beside one flashes the screen red and hurts; the radio buzzes while any is present. Each persists until a Holy Candle burns about 10 s beside it, or it vanishes by itself [page].
- **Tells:** the safe room is no longer safe; a local hazard; story progress. Not a roaming monster's position.
- **Dark / phone:** the cracks read at 2-4 m; the torsos read anywhere, as silhouettes. Its red screen flash breaks the project's photosafety rules.
- **Lesson:** placed, persistent and clearable marks: rule 11's shape.
- **Source:** [Silent Hill Memories, Hauntings](https://silenthillmemories.net/sh4/hauntings_en.htm) [page].

**C11 · Silent Hill 3 (Konami), 2003 · PS2, Windows; HD Collection 2012 [memory].** The mirror room in Brookhaven Hospital (a 3F storeroom; some accounts say a bathroom).
- **Changes:** blood spreads over the room, first in the mirror, then in the real room; Heather's reflection bloodies and freezes; the door locks [search].
- **Animates:** gradual; one account says staying drains health. Speed and duration: no source. No reversal.
- **Tells:** a clock: leave before the room fills.
- **Dark / phone:** dark red on dark reads only by the area filled.
- **Lesson:** a preview surface that leads the room. An office CRT or a framed print could show a change a beat before the wall does.
- **Source:** [WhatCulture](https://whatculture.com/gaming/10-video-game-rooms-you-should-never-enter?page=4) [search]; [GamingBolt](https://gamingbolt.com/15-most-terrifying-rooms-in-video-games/14) [search].

**C12 · Stranger Things, season 1 (Netflix), 2016 · TV.** Joyce's house: the creature presses through the wall (episode [memory], unverified).
- **Changes:** the wall stretches with a hand and a face imprint.
- **Animates:** a practical latex wall, finished in CG once the latex could no longer hold the push [page]. It lasts a few seconds (estimate), then breaks through or withdraws.
- **Tells:** it is right here, behind this wall: a live position.
- **Dark / phone:** a bulge reads only by shading; it needs raking light and vanishes in flat light.
- **Lesson:** the "wall pushes out" family. Only a weak, lagged version would pass rule 11.
- **Source:** [Motion Picture Association, VFX supervisor Marc Kolbe](https://www.motionpictures.org/2017/06/stranger-things-vfx-supervisor-making-monster-mayhem/) [page].

### Rot, mould, growth and stains

**C13 · Amnesia: The Dark Descent (Frictional Games), 2010 · Windows, Mac, Linux; PS4 2016; Xbox One 2018; Switch 2019; no mobile release.** Across Brennenburg castle as the story advances: the Nave, the well and stairs, and the Inner Sanctum, which fills after its puzzle.
- **Changes:** red, fleshy, acid-like growth over walls and floors [page].
- **Animates:** placed on scripted story beats. No speed source; a room filling probably takes tens of seconds (estimate). The one timing found: a 6-7 minute wait for the secret ending [page]. No reversal found.
- **Tells:** the Shadow is gaining (a campaign-long clock), plus a local hazard that steers the route.
- **Dark / phone:** reads by hue and lumpy silhouette in lantern light. On a phone it would lean on its red aura, which is glow (A24).
- **Lesson:** a persistent record of how near the threat has come, never of where it is now.
- **Source:** [Wikipedia](https://en.wikipedia.org/wiki/Amnesia:_The_Dark_Descent) [page]; [Frictional forum walkthrough](https://forum.frictionalgames.com/printthread.php?tid=4269) [page].

**C14 · Resident Evil 7 biohazard (Capcom), 2017 · PS4, Windows, Xbox One; iOS, iPadOS and macOS 2 July 2024.** The Molded emerge from a Monitoring Room wall, several ceilings, a vent and an incinerator.
- **Changes:** rooms packed with pulsing black mould [search].
- **Animates:** spawns follow room entry, events and pickups [page]. Emergence takes a few seconds (estimate). The mould itself is mostly static (unverified). Nothing reverses.
- **Tells:** mostly area state. The mould is only loosely tied to spawns: most spawn entries never mention it [page].
- **Dark / phone:** black on dark wood fails; it reads only across pale paper or a lit doorway. This one ships on iPhone.
- **Lesson:** a caution. A stain that is everywhere and only loosely tied to the threat teaches players to ignore it. A FrontRooms threat mark must appear only for the Relay.
- **Source:** [Evil Resource, Molded](https://www.evilresource.com/resident-evil-7/enemies/molded) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Resident_Evil_7:_Biohazard) [page]; [PC Gamer](https://www.pcgamer.com/uk/how-a-dirty-house-turns-resident-evil-7s-jack-baker-in-a-true-monster/) [search].

**C15 · Dead Space (EA Redwood Shores), 2008 · Windows, PS3, Xbox 360; remake (Motive), 2023 · Windows, PS5, Xbox Series [memory].** Chapter 1's workshop; Corruption biomass; the remake's Intensity Director.
- **Changes:** a blood-written instruction to dismember enemies, above the bench where the Plasma Cutter is assembled [page]; wet, fleshy biomass said to spread through the vents [search]; the Director shifts lights, fog, steam, sound and spawns, drawing on over 1,200 events [page].
- **Animates:** the text is static. Whether the biomass spreads between visits: (unverified). The Director builds tension, then gives a break after each event [page].
- **Tells:** the blood text is guidance (an imperative sentence in a human hand, where the tool is handed over). The biomass is area state. The Director is mood and never a position, and it includes fake encounters.
- **Dark / phone:** the text is large red on pale metal under work lights, so it reads at a few metres; the biomass is dark on dark and reads only by its wet sheen.
- **Lesson:** blood guides only as words with intent. Rests and fake events keep a sign from turning into a radar.
- **Source:** [TheGamer, remake walkthrough](https://www.thegamer.com/dead-space-walkthrough-new-arrivals/) [page]; [80.lv on the Intensity Director](https://80.lv/articles/dead-space-remake-developers-shared-how-they-keep-atmosphere-intense) [page]; [EA, "Inside Dead Space #4"](https://www.ea.com/ea-play/news/inside-dead-space-4-the-intensity-director) [search]; [NME review](https://www.nme.com/reviews/game-reviews/dead-space-remake-review-3387361) [search].

**C16 · Hollow Knight (Team Cherry), 2017 · Windows, Mac, Linux; Switch, PS4, Xbox One 2018 [memory].** The Forgotten Crossroads become the Infected Crossroads after the first Dreamer falls or the Monarch Wings are found.
- **Changes:** orange Infection blobs block paths; creatures swell and drip; a friendly miner turns hostile over repeated visits [page]; the region turns orange [search].
- **Animates:** an off-screen story event, found on return; one character changes across visits. No reversal is mentioned.
- **Tells:** area state, story and route.
- **Dark / phone:** a whole-palette shift reads at any size (a loose comparison: it is 2D).
- **Lesson:** story-scale change is read against memory, so it must be big: palette, silhouette or route, not fine texture.
- **Source:** [Rogueranker](https://rogueranker.com/hollow-knight-infection/) [page]; [Hollow Knight Wiki](https://hollowknight.wiki/w/Infected_Crossroads) [search].

**C17 · Pathologic 2 (Ice-Pick Lodge), 2019 · Windows; PS4, Xbox One 2020 [memory].** The plague starts on Day 3 in three districts and spreads district by district to Day 11.
- **Changes:** black, soot-like flakes drift in infected districts; plague clouds sit at gates and stairs; a house's outer walls carry reddened boils. In the 2005 original: red lichen on house walls, and townsfolk's warning signs of rags and dead rats at district entrances [page].
- **Animates:** day by day on a fixed schedule. No recovery: districts go on to burn [page].
- **Tells:** where the plague is today (a coarse district), how far the story has gone, and route risk.
- **Dark / phone:** drifting flakes read as motion even on a phone; lichen on walls would be weak at night.
- **Lesson:** two authors of warning in one world: the disease's own marks, and people's warnings at the threshold.
- **Source:** [Pathologic Wiki, Sand Pest](https://pathologic.wiki.gg/wiki/Sand_Pest) [page]; [Pathologic Wiki, Town](https://pathologic.wiki.gg/wiki/Town) [page].

**C18 · Minecraft, The Wild Update (Mojang), 2022 · Java; Bedrock, including iOS and Android [memory].** The Deep Dark: the Warden, its Darkness, and sculk.
- **Changes:** the screen darkens in pulses near a Warden; sculk grows outward from where mobs die near a catalyst [page].
- **Animates:** Darkness lasts 13 s and is re-applied every 6 s within 20 blocks of the Warden (40 from a shrieker); brightness cycles every few seconds. Three shrieker warnings escalate, and the fourth summons a Warden 4.5 s later. Sculk grows over time from the death point, not at once [page]. Sculk stays until broken.
- **Tells:** Darkness = a Warden within 20 blocks, with no bearing. Sculk = territory where deaths happened.
- **Dark / phone:** a full-screen pulse reads at any size. Bedrock has a Darkness strength slider: at 0 % the fog still limits sight, so the information survives without the pulse [page].
- **Lesson:** the photosafe pulse is slow and multi-second; and Reduce Flashing should keep the information while removing the pulse.
- **Source:** [Minecraft Wiki, Darkness](https://minecraft.wiki/w/Darkness) [page]; [Minecraft Wiki, Warden](https://minecraft.wiki/w/Warden) [page]; [Minecraft Wiki, Sculk Catalyst](https://minecraft.wiki/w/Sculk_Catalyst) [page].

### Holes, ports and seepage

**C19 · Amnesia: The Bunker (Frictional Games), 2023 · Windows, PS4, Xbox One, Xbox Series; Switch announced January 2025, date (unverified).** The whole bunker: the Beast moves inside the walls and uses holes as entry points.
- **Changes:** fixed wall holes; a box dragged over a hole breaks after the Beast tries it several times; a growl and local lamp flicker warn [search]. When the generator runs dry the base goes dark and the Beast hunts [page].
- **Animates:** onset is the player's noise. Refuelling restores the lights.
- **Tells:** a hole says where it can come from, not where it is. Growl plus flicker says near now. Lit means safer.
- **Dark / phone:** a hole is a hard black void: very readable on a lit wall, gone in the dark.
- **Lesson:** walls as a set of monster doors known in advance. In the office: punched drywall, a lifted ceiling tile, a broken door frame.
- **Source:** [Wikipedia](https://en.wikipedia.org/wiki/Amnesia:_The_Bunker) [page]; [PC Gamer](https://www.pcgamer.com/one-of-the-best-parts-of-amnesia-the-bunker-doesnt-even-involve-its-gruesome-new-monster) [search]; [Pro Game Guides](https://progameguides.com/amnesia/amnesia-the-bunker-monster-explained/) [search].

**C20 · Alien: Isolation (Creative Assembly), 2014 · PS3, PS4, Windows, Xbox 360, Xbox One; Switch 2019; iOS and Android 16 Dec 2021.** The air vents across Sevastopol station.
- **Changes:** almost nothing visible. When the director's menace gauge stays at its peak too long, the alien withdraws into the vents, heading for vents ahead of the player [page]. Players hear it moving in the ducts and dropping out [search]. The tracker cannot tell duct from floor [page]. Drool appears in one scripted kill only [search].
- **Tells:** above or behind you, close; never an exact spot.
- **Dark / phone:** carried by audio. Phone speakers lose the low end, so a small visual leak (dust, a drip) would help on mobile.
- **Lesson:** a surface as the monster's backstage, and a retreat rule that lets the signals rest.
- **Source:** [Game Developer, Tommy Thompson on the AI](https://www.gamedeveloper.com/design/the-perfect-organism-the-ai-of-alien-isolation) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Alien:_Isolation) [page]; [Attack of the Fanboy guide](https://attackofthefanboy.com/guides/tips-avoid-alienxenomorph-alien-isolation/) [search].

**C21 · Song of Horror (Protocol Games), 2019 · Windows; PS4, Xbox One 2021 [memory].** Each episode's location; a dark figure tries to force a door the character holds shut.
- **Changes:** the Presence oozes black slime into the rooms the player uses most and seeps through walls [search]; it forces doors [page].
- **Animates:** event onset. Whether the ooze builds up or recedes: (unverified).
- **Tells:** the ooze says it has been where you have been (lagged); door sounds say it is right there.
- **Dark / phone:** black ooze needs light beside it; at a door it reads as a dark wedge spreading from the gap.
- **Lesson:** a door frame is a natural stage for seepage, which suits the Relay's door breaking.
- **Source:** [That Video Game Blog review](https://thatvideogameblog.com/review-song-of-horror-xbox/) [page]; [PC Invasion](https://www.pcinvasion.com/?p=201021) [search].

**C22 · Bendy and the Ink Machine, 2017-18 (episodic; mobile ports exist, year [memory]) and Bendy and the Dark Revival, 2022 (no mobile release).** Chapter 3, when the Ink Demon spawns; random encounters in Dark Revival.
- **Changes:** shadowy ink patterns form on the walls and darken the area; ink coats the floor round him; ink portals open where he nears a wall. On the mobile ports, ink creeps in from the screen border and thickens as he nears. In Dark Revival the image turns black and white and the player has 10 s to hide [page].
- **Animates:** onset at the spawn; spread speed (unverified); it lasts until the player hides. Whether the wall ink fades is undocumented. Dark Revival's filter lifts when the timer ends [page]. Players report darker ink meaning closer (unverified) [search].
- **Tells:** the walls change as the monster nears. This is the nearest precedent to Red's ask.
- **Dark / phone:** black ink on sepia is very high contrast when lit. The screen-border ink is the strongest mobile cue in the whole set, but it is a HUD element.
- **Lesson:** copy the wall, not the border. The border ink is a distance gauge on the HUD, which rule 11 forbids.
- **Source:** [Bendy Wiki, Ink Demon](https://bendy.wiki.gg/wiki/Ink_Demon) [page]; [Wikipedia, Bendy franchise](https://en.wikipedia.org/wiki/Bendy_(franchise)) [page]; [Steam discussion](https://steamcommunity.com/app/622650/discussions/0/1489987634018070156) [search].

### Decals that appear, trails and writing

**C23 · Death Stranding (Kojima Productions), 2019 · PS4; Windows 2020; Director's Cut 2021-22; iOS, iPadOS and macOS 30 Jan 2024.** BT zones under timefall.
- **Changes:** handprints appear on the ground where invisible BTs touch it [page]; black tar prints reveal Hunters [search]. Kojima's own tip: orange handprints stay along your trail where BTs found you [page].
- **Animates:** live prints appear one after another toward a sound or the player; their speed is (unverified), about walking pace (estimate). The orange prints persist on the trail.
- **Tells:** the bearing and closeness of an unseen threat (live), and where it caught your scent (persistent).
- **Dark / phone:** black prints on wet grey read well. On a phone they read because they appear in sequence, not because of their size.
- **Lesson:** both rule-11 forms in one game: live moving prints (a radar) and prints left behind (lagged, persistent, allowed). FrontRooms may use only the second kind.
- **Source:** [ComicBook.com, Kojima's tip](https://comicbook.com/gaming/news/hideo-kojima-death-stranding-tip) [page]; [PowerPyx, BTs explained](https://www.powerpyx.com/death-stranding-bt-explained/) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Death_Stranding) [page].

**C24 · Dead by Daylight (Behaviour Interactive), 2016 · PC, then consoles [memory]; the NetEase mobile version ended service 20 Mar 2025 [search].** Every trial.
- **Changes:** the killer's Red Stain lights the ground ahead of them; scratch marks appear on floors, walls, rocks and trees where survivors sprint [page].
- **Animates:** a scratch mark lives 10 s: a 1 s rise, an 8 s hold, a 1 s fade. Marks spawn in irregular chunks and fade up to about 4 s sooner on pale ground. They are red by default; since patch 9.3.0 each player can pick one of 10 colours [page]. The terror radius (32 m or 24 m) is split into three equal bands, and chase music replaces the closest band [page].
- **Tells:** the Red Stain gives the killer's position and facing, near and in sight only. Scratch marks are the prey's trail, shown only to the hunter.
- **Dark / phone:** saturated red on the ground, appearing in motion, reads even small.
- **Lesson:** a trail is lossy on purpose and never given to the prey. The Red Stain is the precedent for the Relay's lens fill.
- **Source:** [DbD Wiki, Scratch Marks](https://deadbydaylight.wiki.gg/wiki/Scratch_Marks) [page]; [DbD Wiki, Red Stain](https://deadbydaylight.wiki.gg/wiki/Red_Stain) [page]; [DbD Wiki, Terror Radius](https://deadbydaylight.wiki.gg/wiki/Terror_Radius) [page]; [PCGamesN, mobile shutdown](https://www.pcgamesn.com/dead-by-daylight/mobile-shutting-down) [search].

**C25 · Outlast (Red Barrels), 2013 · Windows; PS4 and Xbox One 2014 [memory].** A blood trail left by Father Martin round a ruined stairway; the Male Ward.
- **Changes:** pre-placed blood trails and wall writing [search]; [page].
- **Animates:** none.
- **Tells:** a trail is a line with a direction, so it guides; the Male Ward also guides with light, while a wall list of a madman's "surgery" order foreshadows him [page].
- **Dark / phone:** in the green night-vision view a trail reads as one continuous dark streak: continuity carries it, not colour.
- **Lesson:** blood guides when it forms a continuous line laid by an ally. FrontRooms' danger marks must never form lines.
- **Source:** [Source Gaming, "Level With Me: Male Ward"](https://sourcegaming.info/2024/03/18/level-with-me-male-ward-outlast) [page]; [Outlast Wiki](https://outlast.fandom.com/wiki/Outlast) [search]; [Giant Bomb, blood trails](https://giantbomb.com/wiki/Concepts/Blood_Trails) [search].

**C26 · Half-Life 2 (Valve), 2004 · Windows, later consoles [memory]; with Left 4 Dead (Valve), 2008.** City 17 and the routes out; L4D's safe rooms.
- **Changes:** nothing over time. The Resistance sprays the lambda near supply caches and safehouses; some caches are unmarked on purpose [page]. L4D's survivor graffiti was handwritten by people passing Valve's office, on butcher paper [page].
- **Tells:** a friend was here; help is this way.
- **Dark / phone:** a one-colour, hard-edged glyph reads at distance and on a small screen.
- **Lesson:** FrontRooms' cue ink is already its lambda. Guidance can afford gaps; a threat sign cannot (see C14).
- **Source:** [Combine OverWiki, Lambda logo](https://combineoverwiki.net/wiki/Lambda_logo) [page]; [Aftermath, L4D graffiti](https://aftermath.site/left-4-dead-graffiti-valve-interview/) [page].

### Light and colour tied to the threat

**C27 · DOORS (LSPLASH, Roblox), 2022 · every Roblox platform, phones included [memory].** Seek's build-up before a Hotel chase; Rush's pass.
- **Changes:** before Seek, the lights flicker and eyes multiply on the walls over 2-5 rooms, while paintings change [page]. Rush: the lights flicker as a warning, then it breaks the lights of every room it passes [page]. Halt's hallway is dark blue; Ambush glows green [search]. During the chase, a guiding light marks the right door [search].
- **Animates:** eye density rises room by room (no counts or seconds found). Rush: flicker, a rumble rising to a screech, then the pass. Whether broken lights persist: one guide says they stay broken [search], another source is silent (unverified).
- **Tells:** Seek's eyes say a chase is 2-5 rooms away: a ladder counted in rooms. Colour says which entity and so which rule, not how far.
- **Dark / phone:** whole-room flicker and full colour washes are the strongest phone-scale signals found. The eyes read because they repeat over whole walls.
- **Lesson:** guidance (a light on the right door) and threat (eyes in the walls, flicker) live in separate channels. That is the split Red asked for.
- **Source:** [rblxguide, Seek](https://rblxguide.com/games/doors/entities/seek) [page]; [rblxguide, Rush](https://rblxguide.com/games/doors/entities/rush) [page]; [speedrun.com entity guide](https://www.speedrun.com/roblox_doors/guide/l76ng) [search]; [Pro Game Guides walkthrough](https://progameguides.com/roblox/roblox-doors-walkthrough-all-monsters-and-how-to-survive-them/) [search].

**C28 · The Exit 8 (Kotake Create), 2023 · Windows; Switch, PS4, PS5 2024; iOS 28 Mar 2025; Android 31 Mar 2025.** Anomalies in the looping underground corridor.
- **Changes:** power outages; red water floods the corridor; the 2025 update adds ceiling lights going out ahead of the player, and a variant where they go out behind [page].
- **Animates:** the lights flicker before the corridor goes dark; a loud liquid sound comes before the water, which follows round the corner [search]. No speeds or timings found.
- **Tells:** "this loop is wrong, turn back". The side the dark comes from says which way is unsafe.
- **Dark / phone:** corridor-wide changes fill most of the screen, so they are the most phone-legible anomalies; small spot-the-difference anomalies suffer at phone size.
- **Lesson:** a travelling front of darkness, already shipped on iPhone. Its rule (see it, go back) matches the placard's line 3.
- **Source:** [Wikipedia](https://en.wikipedia.org/wiki/The_Exit_8) [page]; [GameSpew walkthrough](https://www.gamespew.com/2025/08/the-exit-8-walkthrough/) [page]; [GamesFuze anomaly guide](https://gamesfuze.com/guides/the-exit-8-all-anomalies-guide/) [search].

### Also seen, in brief

- **P.T. (2014):** per-loop swaps, red light, cries through the walls. Already analysed in `74_corridor_distortion.md`. New lesson: sound from behind a wall is a proximity layer that costs no pixels ([Game Developer](https://gamedeveloper.com/design/p-t-silent-hills-teaser-game-analysis) [page]; [A.V. Club](https://www.avclub.com/pt-10-year-anniversary-look-behind-you-explained) [page]).
- **Pressure (Roblox, 2024):** a different flicker code per monster; Blitz flickers twice about 1 s apart, then roars about 4 s later. That would break the project's one-flash-per-3-s rule ([Pro Game Guides](https://progameguides.com/roblox/all-pressure-monsters-and-how-to-avoid-them-roblox/) [search]).
- **Phasmophobia (2020):** lights within 10 m of a hunting ghost flicker together; a binary radius with no bearing ([Phasmophobia Wiki, Light](https://phasmophobia.fandom.com/wiki/Light) [search]).
- **Visage (2020):** spirits switch off or smash lights, so a dead bulb means "it was here" ([TV Tropes](https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/Visage) [search]).
- **Resident Evil Village (2021; iPhone and iPad 2023):** House Beneviento's blackout used as a gate between states ([MacRumors](https://www.macrumors.com/2023/10/30/resident-evil-village-available-iphone-15-pro-ipad/) [search]; [Prima Games](https://primagames.com/gaming/resident-evil-village-beneviento-house) [search]).
- **Identity V (NetEase, 2018, mobile-first):** cues at about 36 m and 17 m, close to FrontRooms' 30 m and 18 m, but carried on the HUD and in audio ([BWIKI 第五人格 机制说明](https://wiki.biligame.com/dwrg/%E6%9C%BA%E5%88%B6%E8%AF%B4%E6%98%8E) [page]).
- **SOMA (2015):** screens glitch as a creature nears ([Kill Screen](https://www.killscreen.com/soma-finds-horror-inherent-glitch-art) [page]).
- **Batman: Arkham Asylum (2009):** the Scarecrow sequences repeat the same morgue with additions ([Kotaku](https://kotaku.com/the-brilliant-use-of-fear-and-scale-in-batman-arkham-a-1827295096) [page]).
- **Set pieces, search only:** The Evil Within's blood wave down a corridor ([Gamereactor](https://msn.gamereactor.eu/the-evil-within-review/) [search]); Signalis's rooms sealed by meat walls ([PC Gamer](https://www.pcgamer.com/the-horror-of-signalis-trying-to-make-sense-of-a-reality-thats-ever-so-slightly-off/) [search]); The Shining's blood elevator ([Mental Floss](https://www.mentalfloss.com/article/562198/how-stanley-kubrick-created-the-shining-elevator-scene) [search]); The Walking Dead's spray-painted warning on chained doors, a human warning at a threshold ([TV Tropes recap](https://tvtropes.org/pmwiki/pmwiki.php/Recap/TheWalkingDeadS01E01DaysGoneBye) [search]).
- **Backrooms canon** (already in project research, not re-researched): Wikidot's Level 0 "Red Rooms" announce themselves as the paper peels to show crimson underneath and the carpet turns coarse; `01_ip_research.md` judged this "decay or gradient band" (P5) a high fit for a story of Level 0 stripped to office drywall ([Backrooms Wiki, Level 0](https://backrooms-wiki.wikidot.com/level-0)). No source shows Kane Pixels' films using a wall change as a danger signal [search].

### What the 28 add up to: four messages a wall can carry

| Message | References | Rule 11 |
|---|---|---|
| **This area is now hostile** (area state) | C1-C7, C13, C16, C17, C18's sculk, C28 | Legal: coarse, no position |
| **It can come from here** (ports) | C14 walls and ceilings, C19 holes, C20 vents | Legal: static, known in advance |
| **It was here** (a lagged trace) | C8 swaps, C10 placed marks, C21 ooze, C23's orange prints, Visage's dead bulbs | Legal if coarse, lagged 3 s or more, and persistent |
| **It is here now** (live) | C12 wall push, C22 wall ink, C23's live prints, C24 Red Stain | A radar unless only in line of sight and near: A106 |

No reference uses peeling wallpaper as a live proximity cue. The peel precedents (C1, C2, the Red Rooms) are state changes. A FrontRooms peel that tracks the Relay would be new.

## Part 2 · Motion design: the guidance clicks, the threat creeps

### Shipped games separate the two on several channels at once, never by hue alone

**Hue is the weakest separator.** Mirror's Edge paints its route red, the conventional danger colour, and it works: nothing else in the game is red, and threats arrive as people and gunfire. Its level designer said a red door first stopped her as a "danger" sign, and that a sequel should lean more on layout ([Engadget, GDC 2010](https://www.engadget.com/2010-08-17-overheard-gdc-mirrors-edges-odd-go-here-color.html) [page]). Across ten games, guidance is a thing on the world, static or summoned and readable at rest. Threat is something happening to the world or coming through it: transient, escalating, and tied to sound.

| Game | Guidance | Threat | Strongest separator |
|---|---|---|---|
| Mirror's Edge (2008) | red paint on route objects; static | armed people and helicopters | agents vs a painted surface |
| Dead Space (2008) | a projected line, summoned for a few seconds | flesh and blood coming through vents and walls | a light-made line vs matter coming through |
| Half-Life 2 (2004) | the sprayed lambda; permanent | machines and patrols | who made the mark: a hand vs an institution |
| Ghost of Tsushima (2020) | a wind field through the grass, one smooth direction ([Game Developer, GDC 2021](https://www.gamedeveloper.com/design/using-vorticles-to-simulate-wind-in-i-ghost-of-tsushima-i-) [page]) | a glint on the attacker's weapon, sub-second | a field vs a point |
| Left 4 Dead (2008) | survivors' handwriting on walls | hordes, each special with its own music ([Booth, Valve 2009](https://cdn.fastly.steamstatic.com/apps/valve/2009/ai_systems_of_l4d_mike_booth.pdf) [search]) | sight vs sound |
| Death Stranding (2019) | a scan pulse with a shape-and-colour key, on demand ([Push Square](https://www.pushsquare.com/guides/death-stranding-how-to-use-the-scanner) [page]) | the scanner flickers faster as BTs near ([Sportskeeda, DS2 guide](https://www.sportskeeda.com/esports/how-use-odradek-death-stranding-2) [search]) | summoned vs automatic |
| Alan Wake 2 (2023) | lit lamps and break rooms ([Epic guide](https://store.epicgames.com/news/alan-wake-2-guide-to-surviving-the-horrors-within) [search]) | darkness and shadow figures | light vs dark |
| Control (2019) | institutional signs and type | red light filling a room, plus the Hiss chant ([Boing Boing](https://boingboing.net/2019/10/27/review-control.html?noamp=mobile) [search]) | print vs a light volume with sound |
| DOORS (2022) | a guiding light on the right door, chase only | eyes multiplying in the walls, flicker | particles in the air vs a face cue in the wall |

**One difference matters for FrontRooms.** In Dead Space, Death Stranding and Ghost of Tsushima the player summons the guidance, so it is never mistaken for the threat. FrontRooms' arrows are automatic, like the threat, so motion grammar and timing must carry the difference instead.

### What perception research adds

- **Onsets catch the eye; ongoing motion does not** ([Abrams and Christ 2003](https://pubmed.ncbi.nlm.nih.gov/12930472/) [search]; disputed in part, [Springer exchange](https://link.springer.com/article/10.3758/BF03193623) [search]). The arrows' 70 ms clicks are textbook onsets. A slow peel is ongoing and will not draw attention by itself. It needs its own route to the eye: looming, sound, or being found already changed after a lamp dip.
- **Looming draws attention, more from the periphery** ([Lin, Franconeri and Enns 2008](https://www.psychologicalscience.org/journals/psychological-science/j.1467-9280.2008.02143.x/) [search]; [Franconeri and Simons 2003](https://link.springer.com/article/10.3758/BF03206486) [search]). Keep the arrows in the wall plane. Give depth (curl, blister, lift toward the room) only to the threat.
- **Animacy belongs to the threat.** A single shape reads as alive when its speed and direction change together ([Tremoulet and Feldman 2000](https://journals.sagepub.com/doi/10.1068/p3101) [search]); shapes that keep facing a moving target read as stalking ([Gao, McCarthy and Scholl 2010](https://perception.yale.edu/Brian/demos/Animacy-Wolfpack.html) [search]). The arrows must never hesitate, accelerate or face the player. The threat may: a front that stalls, then lunges; curls that lift toward the player (toward the player, never toward the Relay).
- **Small screens shrink the periphery (computed).** A 6.1-inch iPhone in landscape spans about 26 degrees at 30 cm; an 11-inch iPad about 32 degrees at 40 cm. So "the periphery will catch it" mostly fails on handhelds: threat marks need area and contrast. WCAG's 10-degree field is about 5.2 cm at 30 cm, about 37 % of the phone's width, so the flash rules bite harder there.
- **Hue fails first in the dark.** In mesopic light reds darken and colours wash out ([Purkinje effect](https://en.wikipedia.org/wiki/Purkinje_effect) [page]), and up to about 8 % of men have a red-green deficiency ([Eye, Nature](https://www.nature.com/articles/eye2009251?free=2) [search]). Code the threat in value, relief and shadow.
- **A synchronous sound makes a visual change pop** ([Van der Burg et al. 2008](https://research.vu.nl/en/publications/pip-and-pop-non-spatial-auditory-signals-improve-spatial-visual-s/) [search]). Viewers notice sound more than about 45 ms early or 125 ms late ([TV Technology on ITU-R BT.1359-1](https://tvtechnology.com/opinions/av-synchronization-how-bad-is-bad) [page]). So the arrows keep a tight click. The threat's sound should lead the picture by well beyond that window, so it reads "heard, then found".
- **Changes behind a blank go unseen** ([Rensink, O'Regan and Clark 1997](https://www.cs.ubc.ca/~rensink/flicker/abs.97.3a.html) [search]). A lamp sag is a natural blank. A threat mark that appears inside one is found, not watched, which is both scarier and cheaper.

### The six channels, applied to FrontRooms

| Channel | Guidance: the cue ink (as built) | Threat: the wall's failure (proposal) |
|---|---|---|
| **Shape** | hard-edged chevrons from the print itself; one shape, one direction | no glyph; ragged, rounded, asymmetric; never a line, never a chevron |
| **Motion** | 30-degree clicks of 70 ms; an 8 m/s wave; 4 steps a second; in the plane only | continuous, decelerating, ragged fronts no faster than the Relay walks; out of the plane toward the room |
| **Colour and material** | the print's own ink hues; matte; no emission (A24) | value, relief and material: a lighter matte backing, a darker damp stain, a lip shadow; never saturated red; never emissive |
| **Timing** | on the beat: 0.20, 0.50 and 0.80 s after stage 1 | off the beat: inside a lamp sag or after a linger of 3 s or more; at least 100 ms from any arrow click (estimate) |
| **Anchoring** | registered to the motif grid; one point-sampled value per 3 m cell | starts at seams (0.75 m), taped joints (1.22 m), inside corners, door frames, outlets and the cove base; ignores the motif grid; a smooth, filtered field |
| **Sound** | one dry print click in the same frame | diffuse tearing, creaking or rumble that leads by 0.3-1.0 s and rises by stage; never a click |

**What the threat must never borrow from the print.**
- **The reserved vocabulary** in `32_pattern_native_hints.md` §9.6: a straight-match alignment, a 90- or 180-degree turn, a flattened chevron, or any change confined to one row. These mean "the building is speaking", and only the cue may say them.
- **The ambient print's faults:** plate shift, missing plate and block swap (keyframes K02, K03 and K07). Ink bleed and misregistration are print grammar too. Every print fault belongs to the print, not the threat.
- **Curled corners that make triangles.** A lifted corner can read as a chevron. Keep curls rounded and torn, never let a front advance in steps, and never let it run along the route.
- **Lines and trails.** A continuous mark with a direction reads as a trail, and trails guide (C25). Danger spreads outward from a source and fills areas.
- **Forgery in reverse.** The forged arrows from floor 3 work because they stay inside the guidance grammar. The threat vocabulary must never be used to fake a route.

**What the two may share.** The same walls and the same honesty (physical changes, never an overlay or HUD element); the same data path (a second 64 x 64 cell field beside `_FR_WayCells`); the same warning stages, at a different phase; the same line-of-sight rule; and the same photosafety switches. On Level 0, damage may run over the print, but it must never change an arrow's orientation or timing.

**A coupling to watch (for Part 3).** In the v2 prototype the arrows' phosphor rises as their cell's lamps fail, and the lamps fail by distance to the Relay. The guidance then becomes a per-cell proximity display, and the two channels merge.

### Motion specs a prototype can copy

The guidance column is the arrows as built (`00_project_context.md`). The threat column is the proposal. Numbers marked (estimate) are ours; "75" is `75_living_wall.md`.

| Parameter | Guidance arrows | Threat marks |
|---|---|---|
| **Onset** | on a fixed beat, in plain view | inside a lamp sag, or after the Relay lingers 3 s or more; at least 100 ms from any arrow click (estimate); a watched change opens with a 0.1-0.2 s shiver (75 §3) |
| **First read** | 70 ms per click; 0.8 s for the stage-1 sequence | the first visible change within 1-2 s of its trigger. Each 12 m stage step takes 4.6-6.7 s at the Relay's walk and about 2.9 s at its chase (computed), so a stage must read before the next arrives |
| **Full spread** | not applicable | a local tear 0.8-2.5 s; a room's spread 4-12 s (estimates) |
| **Easing** | a step, or a linear opacity cross-fade; no overshoot | ease-out: front distance grows with the square root of time, as wicking does ([Washburn's equation](https://en.wikipedia.org/wiki/Washburn%27s_equation) [search]). A stand-in curve is cubic-bezier(0.0, 0.0, 0.2, 1) ([Material Design 1](https://m1.material.io/motion/duration-easing.html) [page]). Clamp the first ~0.2 s (estimate) |
| **Out-of-plane parts** | none | springs with damping 0.55-0.7, about 12.6-4.6 % overshoot (computed); 5-10 % reads "fleshy" (75 §4); ringing frequency under 3 Hz (75 §5) |
| **Speed on one wall** | the chase wave runs at 8 m/s | 0.1-0.5 m/s and slowing (estimate; three researchers' ranges agree; honeybee shimmering waves run 0.32-0.51 m/s, 75 §4) |
| **Speed cell to cell** | 8 m/s, then rows step at 4 a second | 1.0-1.8 m/s, below the Relay's slowest walk, so the damage always trails it and never chases (estimate). Never near 8 m/s |
| **Front shape** | straight; every unit on time | ragged: arrival time = distance / speed + noise of about 0.3-0.6 s (scaled from 75's 0.15 s at 8 m/s; estimate); 10-15 % early seed points (75 §4); fingers that run along seams and joints |
| **Rhythm** | metronomic: 0.30 s at stage 1, 0.25 s in a chase | aperiodic: jitter every interval by 25-40 % (75 §4); nothing on the 0.25-0.30 s grid. No luminance pulse in the wall: tempo belongs to the lamps and sound |
| **Rate limits** | not applicable | the stage target rises at most 0.25 a second, so a 0.3 step takes at least 1.2 s; the transient layer relaxes at most 0.05 a second (estimates) |
| **Hysteresis** | not applicable | enter and exit bands 3-6 m apart (one or two cells); dwell 0.5 s to go up, 3 s to go down (estimates); smooth with t = 1 − exp(−rate × dt), which is frame-rate independent ([Lembcke, Game Developer](https://gamedeveloper.com/programming/improved-lerp-smoothing-) [search]) |
| **Hold and age** | arrows hold until the stage ends | animate only the onset: the decelerating spread lands mostly in its first ~3 s, and all motion stops by about 12 s; then hold a still "fresh" look for 45-90 s; then age to the "old" look over 5 s or more, only while unseen. Two looks, no gradient between them |
| **Flakes** | none | opaque 5- to 7-sided chips, 1-4 cm; 10-40 alive per room at stage 2, a burst of 50-150 at the break; emitted only from the active front on a stage step; falling slowly with drag, like the film's ash (C1); tumbling under 2 turns a second; none within 1.5 m of the camera (estimates) |
| **Sound** | one dry click per turn, same frame | diffuse paper tearing, plaster creak or low rumble, leading the visible change by 0.3-1.0 s; level rising by stage (estimates) |
| **Reduce Motion** | keep the 70 ms cross-fade; drop the travelling wave (estimate) | no fronts, curls, flaps, flakes or shiver. The damaged state dissolves in over 1-2 s as a texture change ([Apple, Reduced Motion criteria](https://developer.apple.com/help/app-store-connect/manage-app-accessibility/reduced-motion-evaluation-criteria) [page]). Required by the chase-signals doc |
| **Reduce Flashing** | keep mean luminance constant through each click | no flakes; every stage change a cross-fade of at least 0.5 s; no texel reverses within 3 s |

**One conflict resolved.** r6 proposed the lock-on break as one beat at 8-12 m/s, the front speed `75_living_wall.md` found readable. r4 bans any threat front near 8 m/s. At chase start the arrows' own 8 m/s wave fires, at the very moment W3 would. So the break must not travel at all: it fires **at once** from fixed seams and joints, on the chase body sound, at least 100 ms from the first arrow click (estimate). That also matches the chase-signals doc's wording for W3: the walls "break open at once".

## Part 3 · Signs that stay readable in the dark

### What the project already has (not redone)

- **The chase-signals doc's R1-R3.** R1: the arrows' phosphor follows only the light the wall receives, low-passed over 1 s or more, never the Relay's distance (an A24 exception), with a target of at least 3:1 arrow-to-paper at 6 m on the darkest backlit wall, on desktop and iPhone. R2: a light outline printed round the dark arrows. R3: a contrast floor that lifts the paper round the arrows.
- **A24's own record** (`20_level_design_phosphor.md`, 2026-10-22): in a blackout only the placard and the EXIT sign glow, and wall cues read only where there is light.
- **EGRESS** (`30_narrative_phosphor.md`): the retired ZnS:Cu glow underprint, tritium EXIT signs, and one pigment's afterglow figures. These are not repeated here.

Everything below is new to the project, as far as a keyword check of the `wallpaper_motion` docs shows.

### How games keep marks readable in the dark

In no example found does a wall glow by itself as a navigation system, which supports the instinct behind A24. Games keep dark-readable marks diegetic in two ways: the mark gets a material reason (reflective or fluorescent paint, a hologram), and the reveal is tied to something the player controls.

| Reveal trigger | Examples | Private to the player? |
|---|---|---|
| **The player's own light** | Alan Wake (2010): yellow arrows painted on wood, visible only in light, leading to a supply crate ([Gamepressure walkthrough](https://www.gamepressure.com/alanwake/episode-1-nightmare-p2/z9251a) [page]). Alan Wake 2 (2023): arrows and numbers in yellow reflective paint that show only under the flashlight ([PC Gamer](https://www.pcgamer.com/alan-wake-2-streamside-stash-key-location/) [search]; [Dot Esports](https://dotesports.com/alan-wake/news/alan-wake-2-how-to-solve-the-rock-rock-tree-stash-combination-lock) [search]) | yes |
| **A UV light that "charges" a mark** | Phasmophobia: about 5 s of hovering with a narrow light, about 1.5 s with a wide one; the mark stays visible a few seconds after; salt prints fade over 10-15 s ([Sirus Gaming](https://sirusgaming.com/phasmophobia-uv-light/) [search]; [Gamepur](https://www.gamepur.com/guides/how-fingerprints-work-in-phasmophobia) [search]). Condemned (2005): a UV light shows hidden blood ([GamesRadar](https://www.gamesradar.com/au/condemned-criminal-origins-review/) [search]) | yes |
| **A vision mode** | Arkham's Detective Mode, Assassin's Creed II's Eagle Vision, Hunt: Showdown's Dark Sight ([StrategyWiki](https://strategywiki.org/wiki/Batman:_Arkham_Asylum/Riddler%27s_Challenge) [search]; [Ubisoft](https://www.ubisoft.com/en-us/game/assassins-creed/news/QY8tzBhcLR3IxPf59F5rr/the-evolution-of-assassins-creeds-eagle-vision) [search]; [Ludo guide](https://www.ludo.guide/guide/hunt-showdown/phase-1-clue-gathering/locating-clues-with-dark-sight) [search]) | yes, but a mode laid over the screen |
| **Objects that light themselves** | Dying Light's UV lamps round safe zones ([Dying Light Wiki](https://dyinglight.wiki.gg/wiki/UV_Flashlight_(Dying_Light)) [search]); Alien: Isolation's emergency lighting and signage ([PC Gamer, making of](https://www.pcgamer.com/uk/the-making-of-horror-masterpiece-alien-isolation-it-was-a-giddy-exhausting-intense-time/) [search]) | no |

**The counter-example.** Hunt's loading tips say clues glow red when enemy hunters are near ([Hunt Wiki, tips](https://huntshowdown.fandom.com/wiki/Tips) [search]). That builds a proximity warning into the mark itself, which is exactly what rule 11 forbids.

### New finding 1: in Red's screenshot the lamps are at x0.06, so the backlit face sits at the room-tone floor

*Corrected by the coordinator against main (code read, not run, 12-19). The writer's draft said the game has no bounce light. That rested on `10_synthesis.md` §3 (2026-10-02), which predates the Lighting line's room tone.*

**What the frame is.**
- The screenshot is the v2 lens-fill film (`ladder_v2_lensfill.mp4`, `10_lamp_look_check.md` P8.1) at 28.1 s, 0.4 s before the catch.
- Its data strip reads "room lamps x0.06", the Relay 2.1 m away, in a chase.
- The lit pillar face is lit by the Relay's own lens fill. The circled face is turned away from it, so it gets only the ambient.

**What that ambient is.**
- The map has a per-cell stand-in for bounce light: the Lighting line's room tone (`FrontRoomsMapWorld.WallRows.cs`). It is on for desktop, iPhone and iPad, and off on WebGL.
- Room tone is a 128 x 128 table of world cells. A cell's fill counts every lit lamp within 2 cells, weighted by that lamp's share of its base intensity.
- The shader scales the ambient by `lerp(_FR_RoomToneFloor, 1, fill)`.
- With every lamp near x0.06 the fill falls close to 0, and the face sits at the floor. The project's lamp docs give that floor as 0.3 of the ambient.

**So the case is v2's darkness by design.** It is not the ink, and it is not missing bounce.
- Under "always lit" (`30_always_lit.md`) the lamps stay up and the fill stays high, so most of the case goes away.
- Under v2, the question is whether the route must read within about 6 m of the Relay. In a chase it must, because the arrows then point away from it (the chase-signals doc §2.3).

**A real office is never this dark on a wall.** EN 12464-1 asks for at least 75 lx maintained on walls, with a minimum-to-average uniformity of at least 0.10 ([Trilux](https://trilux.com/en/lighting-practice/indoor-lighting/specific-lighting-requirements/lighting-of-design-and-cad-offices/photometric-requirements-according-to-en-12464-1) [search]); one maker advocates 250-300 lx on walls ([Fagerhult](https://www.fagerhult.com/knowledge/light-planning/en-12464-1/lighting-of-indoor-workplaces/standard-en-12464-1-in-brief/) [search]). Red's screenshot shows how dark v2 gets at the catch, more than an ink problem.

- **Fix the light, not the ink (r5's A1, revised).** Let the room tone's fill on walls stop falling before the lamps do. For example, take the wall fill from the lamps' base level x 0.5 instead of their current level (estimate). The shadow side of a pillar then stays at about 0.15-0.3 of the lit side (estimate), not near black, while the lamps themselves still visibly fail.
- **Why it suits the project.** A24 stays untouched. It helps "darkness is never cover". Every surface benefits, the threat marks included. It is one term in an existing system, not a new one.
- **Its cost to Red's v2.** It gives back some of the darkness Red asked for around the Relay. How much is Lighting's call and Red's, measured on a film. Under "always lit" nothing is needed.
- **What it means for R1.** A face that never receives lamp light is the screenshot's case, and a physically honest phosphor never charges there. Whether R1 helps on that face depends on how its "received light" is defined. A wall floor in room tone fixes the case directly.

### New finding 2: a 3:1 frame is about 2:1 on a real phone

Phones crush near-black steps: OLED panels lose shadow detail at low brightness ([TFTCentral](https://tftcentral.co.uk/articles/does-oled-have-a-black-crush-problem-understanding-and-testing-oled-shadow-detail) [search]). And the screen reflects about 4-5 % of the room back over the picture (iPhone XS Max 4.7 %; an anti-reflective 9.7-inch iPad Pro 1.7 %) ([MacRumors on DisplayMate](https://www.macrumors.com/2018/09/24/iphone-xs-max-displaymate/) [search]). Worked estimates from r5 (sRGB curve, 4.7 % reflectance, estimated room and sky veils):

| Case | In the rendered frame | Indoors, 400-nit screen | Outdoors, 3000-nit screen |
|---|---|---|---|
| Dark arrow on darker paper (ink 48, paper 24) | 3.2:1 | about 2.2:1 | about 1.2:1 (invisible) |
| Light arrow on dark paper (ink 128, paper 32) | about 15:1 | about 10:1 | about 2.5:1 |

- **Measure R1's 3:1 against the real phone, not the frame.** Aim for about 4.5:1 in the rendered frame so that about 3:1 survives indoors (estimate). WCAG's 3:1 for graphics is a floor, not a target ([W3C, SC 1.4.11](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast) [search]).
- **Never carry a cue below about sRGB 20-30** (estimate): crush and reflections hide those steps first.
- **Test on the iPhone first.** The iPad's coating makes it the easier device.

### New finding 3: value and size beat hue in the dark

As light falls into the mesopic range (about 0.01-3 cd/m²), vision moves from cones to rods, which peak near 507 nm: reds go dark first, colour washes out, and blue-greens hold ([Purkinje effect](https://en.wikipedia.org/wiki/Purkinje_effect) [page]). Below about 0.2 cd/m² the eye works as a low-pass filter, so fine detail goes before coarse shapes ([Cambridge CSF study](https://www.cl.cam.ac.uk/~rkm38/pdfs/kim2020_csf_hdr_lim.pdf) [search]). This is not academic on a phone: a dark pixel at sRGB 32 on a screen at its 1-nit minimum is about 0.014 cd/m² (computed; the iPhone 17 Pro's minimum is 1 nit, [Apple specs](https://apple.com/iphone-17-pro/specs) [search]). A player in a dark bedroom really is seeing with mesopic eyes.

- **R2's outline should be a thick knock-out halo of paper colour, not a hairline.** Thin lines are the first thing both the dark-adapted eye and OLED crush lose.
- **The big field-chevron stacks outlast everything else.** The small motif-band arrows and the fine stripes go first.
- **Lightness, not hue.** On ColdPrint the paper already sits near the rods' peak, so the cue ink must differ in lightness. On LobbyPrint, a yellow cue ink holds better than an orange or red one.
- **If any glow is ever allowed, its colour is yellow-green to blue-green** (about 500-535 nm). That is the band of real afterglow markings: ASTM E2072 covers only 515-535 nm emitters ([ASTM E2072-24](https://store.astm.org/e2072-24.html) [search]). v2's pale yellow-green is the physically right choice.

### New finding 4: options beyond R1-R3, ranked

In order of preference; the labels are r5's.

| Option | What it is | For | Against |
|---|---|---|---|
| **A1. A wall floor in room tone** | Finding 1: the walls' room-tone fill stops falling before the lamps do | fully diegetic; A24 intact; helps every surface, threat marks included | under v2 it gives back some of the darkness Red asked for; Lighting's term, so Lighting and Red decide |
| **A5. Catch the lamp** | (a) the cue repeats on the pillar's lamp-facing face, or wraps round the corner; (b) satin ink on matte vinyl that picks up the lit ceiling | no glow; keeps the print grammar | (a) needs level-aware placement, a cue-line task; (b) needs reflection probes (whether the project uses them is unverified) and the sheen comes and goes with the view angle |
| **A4. Retroreflective response to the player's light** | the cue ink returns light along the beam, as Alan Wake's painted arrows do | reflection, not glow, so A24 holds; private to the light-holder; shows the route, never the Relay | needs a player light: the player has a phone, but a torch is not stated (unverified); retroreflective print is not a 1985-93 office material |
| **B2. A glowing low-level strip** | glow on the cove base, door frames and stair nosings, never on the paper | matches real egress practice: ship signs sit in the lowest 300 mm ([IMO A.752(18)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/AssemblyDocuments/A.752(18).pdf) [search]); New York's markings outline the path rather than light it ([NYC code](https://codelibrary.amlegal.com/codes/newyorkcity/latest/NYCadmin/0-0-0-54579) [search]) | still glow; low on a phone screen, easily missed; at best a 1993 retrofit |
| **B3. UV ink under violet light** | ink that fluoresces when the lamps turn v2's pink-violet | ties into v2's tint | fluorescence follows its light at once, so it flickers with the lamps and adds flashes; driven by the Relay's lens it becomes a radar. Reject |

**Period and physics facts that EGRESS does not already hold.**
- Real afterglow is tiny. New York's code minimum is 30 mcd/m² at 10 min and 7 at 60 min ([NYC code](https://codelibrary.amlegal.com/codes/newyorkcity/latest/NYCadmin/0-0-0-54579) [search]). A lamp-lit office wall is about 12-48 cd/m², so a real glow is 400-1,600 times dimmer: about sRGB code 2-8 on a phone (estimate). Any glow a player can see is stylised a hundredfold or more, which pushes it toward the overlay look Red rejected (跳戏).
- The bright modern pigment dates from 1993 ([Wikipedia, strontium aluminate](https://en.wikipedia.org/wiki/Strontium_aluminate) [page]). Glow paint went into the World Trade Center stairwells only after the February 1993 bombing ([OH&S](https://ohsonline.com/articles/2004/06/photoluminescence-shines-through.aspx) [page]). So glow-printed wallpaper arrows have no 1985-93 precedent.
- Retroreflection is strongest when the light sits close to the eye ([Wikipedia, retroreflector](https://en.wikipedia.org/wiki/Retroreflector) [search]). A torch held 0.3 m from the eye at a mark 5 m away sits about 3.4 degrees off the eye (computed), far wider than the 0.2-degree road test angle, so a faithful return would be weak. A game would exaggerate it.

**One caution on R1 under v2.** R1 ties the phosphor to the light the wall receives. Under v2 each lamp's level is set by its straight-line distance to the Relay, so the received light still encodes that distance. A 1 s low-pass adds lag, but less than rule 11's 3 s, and the glow would still draw a gradient through walls toward the Relay. R1 is radar-free only under "always lit".

### The same rules applied to the threat marks

The chase-signals doc requires the wall change to stay readable where v2's lamps are darkest.
- **Reveal lighter, not darker.** Off-white vinyl backing, primer and bare gypsum gain contrast in the dark. Rust, blood and mould lose it (C1, C2, C14).
- **Silhouette and shadow survive; flat stains do not.** Curls, hanging strips, holes and lifted edges read in low light (C10, C19, C27). Darkening-only stains are the weakest marks in the dark (C14, C21).
- **Module scale reads; hairlines do not.** Features 0.6-1.22 m across read on a phone; cracks are garnish.
- **The marks never emit.** Light is taken away by the lamps, never added by the damage (A24).
- **Let W2 be found when the light returns.** Under v2 the lamps near a lingering Relay are at their darkest while the marks form, and recover after it leaves. The player finds the marks as the light comes back. Under "always lit" the marks are simply lit, which is the biggest readability gain of all.
- **Where light stays low, use the amber pools.** If the dark circuit survives, put the strongest damage inside the emergency twin-heads' pools.

## Part 4 · Office wall peeling: what to reveal, how it ramps, what it costs

### Peel the real layers, in their real order

A peel never opens a hole into a void: it exposes the next layer. That is good news on both counts. It is honest material, and it can be drawn opaque.

- **Office drywall** (painted gypsum, joints taped every 1.22 m): hairline cracks along the taped joints and inside corners; then the paper tape lifting in long vertical strips; then paint flaking to an older colour or primer; then the face paper tearing to brown inner plies; then the chalky gypsum core. When a glued covering is pulled off unprimed drywall, the paste holds the face paper harder than the paper holds the gypsum ([EngineerFix](https://engineerfix.com/what-to-do-when-drywall-paper-comes-off-with-wallpaper/) [search]; [Pro Tool Reviews](https://www.protoolreviews.com/how-to-repair-torn-drywall-paper) [search]). Corner cracks from door frames and nail pops add garnish.
- **Level 0 vinyl** (0.75 m rolls): the roll seams lift; the vinyl face pulls away and leaves its off-white backing, as "peelable" coverings do ([Brewster](https://www.brewsterwallcovering.com/wallpaper-properties) [search]); the backing tears to a tan adhesive film and ivory drywall face paper; then brown plies and gypsum. Commercial vinyl of the period hangs on a woven backing with heavy-duty adhesive ([Koroseal](https://koroseal.com/getmedia/ac363056-da0a-4148-abc4-fcbfc08d1ecf/wc-backings) [search]; [Momentum installation guide](https://momentumtextilesandwalls-res.cloudinary.com/image/upload/v1/pdf/momentum_installation_guide_ves.pdf) [search]).
- **The order in which paint fails and the layer colours** are estimates: no source covers them.
- **One story, two materials.** Level 0's peel reveals the office's own drywall. That is the "Level 0 stripped to office drywall" story `01_ip_research.md` judged a high fit (pattern P5), and it keeps the zone borders coherent.
- **Do not reveal WP03 under office paint** (inference). It would print chevrons where no route logic runs.
- **Protect the arrows on Level 0.** Author the onset map so the cue chevrons are the last texels to fail, and cap Level 0's damage below that value. Never grow damage in a cell whose arrows are mid-turn: the shader already reads that cell's cross-fade in `_FR_WayCells`. Keep any value drop over a cue motif to about 50 % at most (estimate). Offices carry no arrows, so they can go all the way to brown plies.

### Techniques, judged for iPhone and iPad

Apple GPUs remove hidden surfaces in hardware and sort fragments into three classes: opaque, "feedback" (any fragment function containing `discard`) and translucent. Alpha testing and blending both reduce that efficiency, and Apple recommends drawing opaque first, then feedback, then translucent ([WWDC20 session 10632](https://developer.apple.com/videos/play/wwdc2020/10632/) [page]). Unity's mobile guide says to use opaque materials whenever possible ([Unity mobile tips, part 2](https://unity.com/how-to/mobile-game-optimization-tips-part-2) [page]). Costs below are estimates.

| Technique | What it gives | Handheld cost | Verdict |
|---|---|---|---|
| **Opaque onset-map dissolve, in `FrontRooms/Surface`** | a spreading reveal of the next layer, with a ragged edge and lip and fibre bands | about +2 reads and 25-35 ALU per wall pixel; no new pass | **the base of every direction** |
| The same with `discard` or alpha clip | real holes | the whole material drops to Apple's feedback class, even where nothing peels; and a wall has no void behind it | reject |
| Curl faked with normals | a lifted lip that catches light and casts a soft shadow line | about +8 ALU, or one more read | yes |
| Curl faked with one-step parallax | the exposed layer sits "under" the face | about +6 ALU; the height channel is already fetched | yes, at the relief level |
| Parallax occlusion mapping | true self-shadowing depth | cost grows with its step count ([Shader Graph POM node](https://docs.unity3d.com/Packages/com.unity.shadergraph@17.0/manual/Parallax-Occlusion-Mapping-Node.html) [search]); 8-16 steps would cost several times the rest | reject |
| **Vertex displacement** of the wall | real relief | walls would need re-meshing to about 5-10 cm, with thousands of vertices each | reject |
| **Mesh flaps** curled in a vertex shader | real silhouettes: strips that curl and hang | 6-12 per room, about 1,000 vertices; opaque, so they hide the wall behind them | yes, at the strongest stage and near the player only |
| **URP decals, DBuffer** | accurate blending | needs a depth-normal prepass that Unity calls less efficient on tile-based GPUs ([Unity 6.3 decal reference](https://docs.unity.com/en-us/engine/6000.3/manual/visual-effects/decals/renderer-feature-decal/reference) [page]); already rejected for walls in `10_synthesis.md` §3 | reject |
| URP decals, Screen Space | stamps with no wall authoring | Unity's pick for tile-based mobile, but drawn over opaques, needs the depth texture, and stays outside the SRP Batcher ([Unity 6.3 decals](https://docs.unity.com/en-us/engine/6000.3/manual/visual-effects/decals/renderer-feature-decal/decal) [page]) | static hero spots at most |
| Opaque mesh-decal patches | hand-placed torn patches | one small opaque draw each, offset from the wall | fine for hero tears |
| **Falling flakes, built-in Particle System** | chips and strips falling | CPU simulation; tiny opaque mesh particles keep hidden-surface removal intact | yes, sparse |
| Flakes in VFX Graph | huge counts | needs compute; Unity steers most mobile apps to the built-in system ([Unity roadmap](https://activation.unity3d.com/roadmap/119-urp-support-compute-capable-devices-only-high-end-mobile-support-preview) [search]); an Apple Arcade studio could not use it for lack of compute on low-end targets ([Unity, HardLight case study](https://unity.com/resources/hardlight-sonic-dream-team) [search]) | reject for iOS |

### The shader recipe (the "painted peel")

The coordinator confirmed in the shader code that the door break's `_FR_DAMAGE` path is already this technique. Its comment prices it at "two fetches (onset + normal, one sampler) and a few ALU".

1. Read the cell's damage `d` (0 to 1) from a new 64 x 64 field.
2. Read a tiling onset map per wall family: R = when this texel fails; G = lip height; B = which layer it exposes; A = the torn-fibre mask.
3. Use the door break's own formula with `d` in place of the stage: `m = saturate((d − onset) × 12 + 1 + (noise − 0.5) × 0.6)`. Run it twice, with a later onset for the deeper layer.
4. Lerp albedo, smoothness and normal toward the exposed layer.
5. Where `m` is between 0 and 1, add a thin light band on the torn side (paper fibres) and a thin dark band on the other (the lip's shadow). This fakes the lift with no geometry.
6. Put it all inside `if (_FR_PeelOn > 0.5)`, a global uniform, within the existing `_FR_DETAIL` (office) and `_FR_PRINT` (Level 0) blocks. That adds no keyword, no pass, no `discard` and no blending. A branch on a uniform adds no variant ([memory]; not checked against an Apple document). Unity warns that dynamic branching can hurt older mobile GPUs, so test on the target ([Unity URP fog stripping](https://docs.unity3d.com/Manual/urp/shader-stripping-fog.html) [search]).

- **Layer order** (`10_synthesis.md` §3). The peel is a substrate swap: in peeled texels the underlayer replaces both the paper term and the print, and supplies its own normal, smoothness and cavity. The damp and grime of the "old" look sit over the ink, as all stains must.
- **The field.** A new `_FR_DamageCells`, R8, 64 x 64 (4,096 bytes, computed). Either sample it bilinear with Repeat wrap (smooth across cells, toroidal for free, but it needs a sampler, which is tight on WebGL) or point-sample it with four `LOAD`s and blend by hand (no sampler, WebGL-friendly). Do not pack it into `_FR_WayCells`: that would tie threat data to the guidance driver, the very coupling Red wants apart.
- **Uploads.** Only on change, at 10 Hz or less, with `SetPixelData` rather than `SetPixels` ([Unity blog, accessing texture data](https://unity.com/blog/engine-platform/accessing-texture-data-efficiently) [search]).
- **Flaps get their own small shader**, so the curl can be iterated without the `Surface` cold compile.

### How it ramps with the monster's distance

Drive two separate quantities. Never map damage straight to distance: a stateless `damage = f(distance)` rises and falls with the Relay's every step, which is a live gauge, and it jitters at each threshold.

- **(1) A room-level approach level** for the player's own room. Stages come from **path distance**, with hysteresis, a dwell, smoothing and a rate limit. It may change only non-destructive, reversible things: seams lift, hairlines, a shiver. It is uniform across the room, with no gradient toward the Relay.
- **(2) A destructive damage field.** Tears are written only where the Relay has **lingered 3 s or more**, in 4 x 4-cell (12 m) blocks: the same rule as its ground (`RELAY_PURSUIT_REDESIGN.md` §9.7). That rule is already built in `FrontRoomsTerritoryLamps.cs` (code read):
  - presence p gains 1.0 a second while the Relay stands, and 0.6 a second at slow work;
  - a circuit sheds when p reaches 3.0;
  - it holds until the later of its last presence plus U(45, 90) s and the drop plus 20 s.

The shader reads the larger of the two quantities.

| Stage | Enter (path distance) | Exit | Dwell up | Dwell down | Approach level |
|---|---|---|---|---|---|
| 1 | 30 m or less | beyond 33-36 m | 0.5 s | 3 s | 0.25: seams lift, hairlines |
| 2 | 18 m or less | beyond 21-24 m | 0.5 s | 3 s | 0.55: blisters, corners lift, first flakes |
| 3 | lock-on (about 6 m) | chase end, or beyond 9-12 m | 0 s (an event) | 3 s | 0.85: strips tear and hang, one burst of flakes |

All values are estimates (r6). The bands are one or two cells wide, because the field is quantized to 3 m cells and a narrower band would toggle at every cell crossing. The field updates on the CPU every 0.1-0.25 s; inside a block, damage spreads as `spread[c] = max(spread[c], max(neighbours) − k)`, gated by a per-cell weak-point flag.

### Permanent or healing, and the radar risk

- **The transient lifts may settle back,** slowly (at most 0.05 a second, estimate) and preferably out of view. Vinyl and paint edges can lie back down.
- **Tears do not heal in view.** Real paper does not heal; none of the peel precedents reverse on screen (C1, C2; Dead Space's remake peels necromorph layers as a lasting damage state, [GamesRadar](https://www.gamesradar.com/dead-space-peeling-tech-makes-dismemberment-even-grosser-in-a-good-way) [search]); and a heal in view reads as a rewind and makes an opposing luminance pair. Hold the fresh look 45-90 s, matching the lamp circuit's relight, then age it to wear while unseen. Control's cleanse (C7) and Cold Heart's heat (C3) show that a reversal reads well only when an act causes it.
- **Stop the floor saturating.** Give the damage field the circuit's 45-90 s life, or keep only the two or three most recent blocks (estimate). Otherwise the whole floor ends up peeled and the signal says nothing.

**How a peel leaks the Relay's position, and the fixes (r6).**

| Leak | Fix |
|---|---|
| Damage written on cells it walks through draws its path | deposit only where it lingers 3 s or more |
| Fresh marks that still move (flakes falling, edges lifting) give its heading | animate only the onset (mostly its first ~3 s; all motion over by about 12 s); then the fresh look is still |
| An age gradient across blocks gives its heading | two looks only, fresh and old, with no steps between |
| A straight-line distance gradient points through walls at it | room-uniform changes that start from the fixed seam and joint grid |

**A worked example.** A trail that fades like Dead by Daylight's 10 s scratch marks, behind a Relay walking 2.2 m/s, would be about 22 m long (computed). That is twice the median sight line of 10.8 m: the player would see an arrow to the monster.

**Fresh and old, reconciled.** The chase-signals doc wants a fresh look held 45-90 s; r6 wants fresh and old identical after about 3 s. Both hold if the fresh look stops moving after its first few seconds. Then "fresh" and "old" are two still states, and no gradient between them shows a heading.

### Cost on iPhone and iPad in Unity URP

All figures are estimates; nothing was profiled. Assumptions: A14-A18 iPhones and M-series iPads, URP 17 Forward+, walls covering 30-60 % of a frame, operations counted in half precision.

| Level | Extra texture reads per wall pixel | Extra ALU per wall pixel | Other cost | What it shows |
|---|---|---|---|---|
| **1 · Painted peel** | +2 | about 25-35 | none | lifted seams by shading, hairlines, flaking paint, torn face paper; no silhouette |
| **2 · Relief** | +3 to 5 | about 45-70 | a few small opaque patches; a CPU particle system with tens of flakes | the lip catches light; the underlayer sits below the face |
| **3 · Flaps and flakes** | as Level 2 | as Level 2 | 6-12 flaps per room (about 1,000 vertices; 20-30 ALU per vertex); flaps should not cast shadows unless a lamp needs them; up to 50-150 flakes near the player during a burst | real hanging strips and falling chips |

- **Against the current wall path** (five or more reads plus a Forward+ loop over about 22 realtime lights), Level 1 should be a small fraction, plausibly single-digit percent (unmeasured).
- **No new keyword** if the code sits inside `_FR_DETAIL` and `_FR_PRINT` behind a uniform. Turning `_FR_DAMAGE` on for wall materials would create new keyword combinations instead.
- **The real cost is iteration.** Any edit to `FrontRooms/Surface` costs about 25 minutes of cold compile per clone before the first film frame, and again for each new map area (project memory, 12-19). Batch the shader edit once; tune everything else through uniforms and the field.
- **Batching is unchanged.** Map walls already carry a MaterialPropertyBlock and are not SRP-batched today (`10_synthesis.md` §3).

### Photosafety

The rules: a flash is a luminance change of 10 % or more with the darker state below 0.8; it fails at roughly more than 3 a second over roughly 20 % of the screen; a saturated-red flash has its own stricter test; and alternating high-contrast bands over about 20 % of the screen fail as a pattern ([Xbox Accessibility Guideline 118](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/118) [page]). A flashing sequence longer than 5 s can be a risk even when it complies ([ITU-R BT.1702-3](https://www.itu.int/dms_pubrec/itu-r/rec/bt/R-REC-BT.1702-3-202311-I!!PDF-E.pdf) [search]). The project's own numbers and tools are in `74_corridor_distortion.md` §5.2 and §5.5. **A one-way change is not a flash,** because a flash needs an opposing pair. That makes a peel safe by construction if each texel only ever moves one way within a visit.

| Risk | What goes wrong | Fix |
|---|---|---|
| **Large-area luminance** | a close wall flips from print to backing and back within a second (a hysteresis bug, or a heal then a re-peel) | one-way texels; stage changes cross-faded over 0.5 s or more; hysteresis of at least one cell plus the dwell. If one-way cannot be guaranteed, hold large reveals within about ±10 % of the face's mean luminance (estimate), and let the edge bands carry the contrast |
| **Revealed stripes** | a corridor's side wall shows about 14 strips between 1.4 m and 12 m ahead (computed); peeling every other one gives about 7 high-contrast pairs, past the Game Accessibility Guidelines' limit of 5 moving stripes (`74_corridor_distortion.md`) and over 20 % of the screen | irregular tears and partial strips; never an alternating strip-by-strip reveal; no parallel edge bands. Peeling the print reduces the pattern area, which is the safe direction |
| **Flakes** | a tumbling flake flashes its two faces | tumble under 2 turns a second; front and back faces close in luminance; a capped count; none within 1.5 m of the camera |
| **Stacking with the lamps** | a stage change lands inside a lamp burst | keep the two about 1 s or more apart (estimate) |
| **Red** | a rust or blood reveal pulses | anything that changes stays below the saturated-red threshold; steady red is fine |

| Setting | What changes |
|---|---|
| Full | as designed |
| Reduce Flashing | no flakes; stage changes as cross-fades of at least 0.5 s; no texel reverses within 3 s; edge-band contrast halved (estimate) |
| Reduce Motion (the OS switch, already read on handhelds), or Environment motion "Reduced" (`75_living_wall.md` §5) | no flaps, flakes, shiver or fronts; the peel appears as a still texture state, cross-faded in |
| Environment motion "Off" | as Reduced, with the room-level approach layer off; only the lingering damage remains, which changes rarely and one way |

**Test.** Run the project's `flash_check.py` over every film. EA's IRIS checker is open source, but installing it is a download and needs Red's OK (as `74_corridor_distortion.md` notes).

## Part 5 · Four directions to film, ranked

### One kit, four triggers

All four directions share one kit, so filming them side by side costs little more than filming one. They differ only in what writes into the damage field.
- **Office onset map:** taped joints split, tape lifts in strips, paint flakes to primer, face paper tears to brown plies.
- **Level 0 onset map:** seams lift, the face pulls away to the off-white backing, then the tan adhesive and ivory face paper. Cue chevrons fail last, and Level 0's damage is capped below them.
- **The fresh look:** crisp torn edges, lifted lips, strips hanging (Level 3 only), chips on the carpet below.
- **The old look:** lips settled flat, edges greyed with grime, a faint damp tide line. It should be hard to tell from ordinary wear (the chase-signals doc's requirement).
- **The sound:** paper tearing or plaster creaking, leading the visible change by 0.3-1.0 s.
- **The motion specs** are Part 2's table; the shader recipe, ramp and photosafety rules are Part 4's.

The three distances follow the chase-signals doc's ladder. At about 30 m the flicker and far footsteps speak first. The arrows turn after the first flicker. The wall change belongs within 12 m, in sight. The bell sounds at lock-on; the body sound and the arrows' wave come at chase start. At 30 m the Relay is usually out of sight (the median farthest visible cell is 10.8 m), so any wall change seen then is old news by design.

### D1 · "Where it waited" (W2)

**The rule.** When the Relay lingers 3 s or more in a room or a 12 m block, fresh marks form there. The fresh look holds 45-90 s, then ages into wear while unseen.

| Distance | What the player sees |
|---|---|
| **~30 m** | Usually nothing new from the walls: the flicker and footsteps carry this stage. Down a long sight line, a block it left within the last 45-90 s shows fresh marks: "it was there, lately", never "it is there now". Older blocks read as wear. |
| **~18 m** | The Relay is searching, so it lingers. In a block in view, a long tear or creak is heard first; then over 4-12 s the seams and joints split and strips lift, slowing as they go; a few chips fall; then all is still. A player looking elsewhere finds it on turning back, or as the light recovers. |
| **~6 m** | Nothing new, by design: the sign is lagged. Marks sit where it stood before lock-on. The Relay itself, with its lens fill, the lamps, the bell and the body sound, carries this range. |

- **Unlike the arrows:** material, not ink; slow, ragged and out of the plane; written only after 3 s of lingering, so never on a stage beat; anchored at seams and joints; never a line; the sound leads.
- **Animation:** onset after the linger, with a sound lead of 0.3-1.0 s; first read within 1-2 s; spread over 4-12 s, decelerating, at 0.1-0.5 m/s on a wall and 1.0-1.8 m/s between cells in the block; still after that (estimates, Part 2).
- **Cost:** Level 1 or 2 inside `Surface` (one batched shader edit); the 4 KB field and its writer; optional sparse flakes. The lingering computation already runs in main: `FrontRoomsTerritoryLamps.cs` (landed 12-16; on in Level 0's profile) raises CircuitShed and CircuitRelit.
  - D1 writes its fresh marks over the shed cells on CircuitShed, and turns them old on CircuitRelit.
  - If "always lit" removes the lamps' shed, keep the presence and its events and let only the walls answer them (the chase-signals doc's "W2 takes over the ground").
  - The chase-signals doc (§3.2) calls this computation not built. Main has had it since 12-16.

  The cheapest real option.
- **W1/W2/W3:** this is W2.
- **Rule 11:** fits as written: coarse (12 m), lagged (3 s or more), persistent (45-90 s), line of sight only, never on the HUD, map or phone.
- **A106:** not needed. It does need RELAY §9.6 changed, since walls currently never react to where the Relay has been.
- **Bonus:** under "always lit" it can take over the dark circuit's job. The lamps stay lit, the walls carry its ground, and the marks are lit. That conflict is for Red and 系统设计 to settle.
- **Risk:** it never says "here, now", so players must learn that marks mean the Relay. Teach it once where it cannot hurt: S3, with the Relay behind the reception glass (the chase-signals doc, TR24).

### D2 · "The skin follows it" (W1, leaving a W2 trail)

**The rule.** When the Relay and the player share an open space within 12 m, in line of sight, the walls within about one cell of the Relay stir: lips lift, blisters rise, a shiver runs. The halo follows it with a 0.5-1 s lag and grows stronger as it nears the player. It is relief only, with a luminance change under 10 % (estimate), and it settles back on a spring within 1-2 s once the Relay has passed, so it leaves no trail longer than a cell. Where the Relay stops for 3 s or more, D1's tears form.

| Distance | What the player sees |
|---|---|
| **~30 m** | Nothing from the halo (out of range). D1's marks, if any. |
| **~18 m** | Still nothing live: the halo starts inside 12 m. As D1. |
| **~6 m** (from 12 m in, in sight) | At 12 m, the walls round the Relay begin to stir: seams darken, lips lift a few millimetres. At 6 m the halo is strong and close: strips lift toward the player around its position, blisters rise, chips fall. If it stands by the player's own wall, that wall moves. |

- **Unlike the arrows:** as D1, plus it moves with the monster: it surrounds a point and follows it, never forming a line or running along the route.
- **Animation:** the halo's level rises at most 0.25 a second toward a target set by the Relay's distance to the player (about 0.2 at 12 m and 0.6 at 6 m, estimates); it lags by 0.5-1 s; it settles behind the Relay in 1-2 s; a linger of 3 s or more writes tears.
- **Cost:** as D1, plus field uploads every 0.1-0.25 s while active (4 KB at 10 Hz or less) and a line-of-sight test. The game already computes `PlayerSeesRelay` (in `FrontRooms3DGame.cs`; the fair-catch measure in `50_lamp_territory.md` §7 uses it), so reuse it.
- **W1/W2/W3:** this is W1, leaving a W2 trail.
- **Rule 11:** needs changing, because it shows the live position.
- **A106:** needs a yes. The leak is small: it runs only within 12 m and in line of sight, where the Relay can usually be seen; the trail is at most one cell; and tears come only from lingering. It also serves the fair catch and "darkness is never cover".
- **Risks:**
  - **The most radar-like of the four.** The halo must never reach walls outside the shared open space, or it shows the Relay through walls.
  - **It acts where v2's lamps are darkest.** Its relief needs light; the Relay's own lens fill lights its nearest walls, so the film must check the halo reads in that light.

### D3 · "The walls break at the chase" (W3)

**The rule.** At chase start, the walls round the Relay (its room or 12 m block) break open at once: strips tear from seams and joints and hang, a burst of chips and plaster dust falls, on the chase body sound. The marks then live as D1's.

| Distance | What the player sees |
|---|---|
| **~30 m** | Nothing. |
| **~18 m** | Nothing. |
| **~6 m** (chase start) | One beat: the walls round the Relay tear open together, then go still. The marks stay. |

- **Unlike the arrows:** a single burst at the Relay, not a wave along the route; every tear starts at once from fixed seams; locked to the body sound, not to a print click.
- **Animation:** all tears start together, with 0-150 ms of jitter; each tear completes in 0.3-0.8 s; one burst of 50-150 chips (estimates). This is the only fast move in the threat vocabulary, and it is an event, not a front.
- **Cost:** the highest: Level 3 flaps (with their own small shader) plus the burst, on top of D1's kit. It fires once per chase.
- **W1/W2/W3:** this is W3.
- **Rule 11:** needs an exception for that one moment. At lock-on the Relay is close and usually in sight, so it shows little the player cannot already see.
- **A106:** a narrow yes, for one moment.
- **Risks:**
  - **It lands with the arrows' chase wave,** at the very moment the player must read the route. Keep its onset at least 100 ms from the first arrow click (estimate), and never on the same frame.
  - **It must never cover a turning arrow cell,** and at chase start Level 0's nearby cells are turning. So on Level 0 it shrinks to seams and corners; it is mostly an office image.
  - **Photosafety:** keep it at least 1 s from any lamp burst. Under Reduce Flashing it becomes a 0.5 s cross-fade with no chips.

### D4 · "The room tightens" (the player's room tracks the stage)

**The rule.** The player's own room answers the warning stage (by path distance, with hysteresis): hairlines at stage 1, corners lifting at stage 2, strips peeling at lock-on. The change is uniform across the room, with no bearing. This is the literal reading of Red's "indicate the monster's approach".

| Distance | What the player sees |
|---|---|
| **~30 m** | Found after a lamp sag: hairline shadows along the seams and joints across the whole room. Nothing moves in view. |
| **~18 m** | Corners lift a few centimetres, blisters rise, the first chips fall; the change spreads over 4-12 s. |
| **~6 m** | Strips curl toward the player, 0.8-2.5 s each; chips fall. |

- **Unlike the arrows:** material and slow, but it shares the arrows' triggers (the stages), only at a different phase (inside the lamp sags).
- **Animation:** Part 4's stage table, at its approach levels of 0.25, 0.55 and 0.85.
- **Cost:** the cheapest: Level 1 shading only, with no lingering computation.
- **W1/W2/W3:** maps to none. It answers "how close", which the ladder gives to the flicker.
- **Rule 11:** legal: room-uniform, with no bearing, like today's lamp warning.
- **A106:** not needed.
- **Risks:**
  - **It breaks the ladder's "one channel, one message":** it repeats the flicker.
  - **It wears the walls out:** every room the player stands in peels at every approach, so the marks stop meaning anything (C14's lesson).
  - **It says "near", never "where"**, so it does not do the job Red gave the wall sign on 12-19.
  - **On Level 0** it hits the very cells whose arrows are turning, so it is office-only in practice.

### Ranking

| Rank | Direction | What it says | Legal under rule 11 today? | Readable in the dark | Cost | Verdict |
|---|---|---|---|---|---|---|
| 1 | **D1 · Where it waited** (W2) | where it has been | yes | good: found as the light returns; lit outright under "always lit" | low | **film first** |
| 2 | **D2 · The skin follows it** (W1 + W2) | where it is, near and in sight | no: A106 | fair under v2, which is darkest exactly where it acts (the Relay's lens fill helps); good under "always lit" | low to medium | **film first, beside D1** |
| 3 | **D3 · The walls break** (W3) | the chase has begun, here | for one moment, no | good: silhouettes | highest | **film third**, if Red wants the image |
| 4 | **D4 · The room tightens** | how close | yes | good up close | lowest | a comparison film only, for Red's literal ask |

**Recommendation: film D1 and D2 first, as one build.** D2 is D1 plus a live halo, so the second film costs little. Seen side by side, the pair is the A106 decision: the same marks, one lagged and one live. Add D3 third if Red wants an image on the chase body sound, which matches the chase-signals doc's own advice (W2 if rule 11 stays; W1 with a W2 trail if it changes; W3 only for that image).

**Film plan, kept short (one pass each).** For each direction: one office room and one Level 0 junction; the Relay scripted to about 30 m, 18 m and 6 m; desktop and iPhone; one pass under Reduce Motion; `flash_check.py` over every clip.

### Support layers, not directions

- **Sound behind the wall:** P.T.'s cries through the wall cost no pixels and let the visual stay slow.
- **A preview surface:** an office CRT or framed print can show a stain a beat before the wall does (C11). Any CRT glitch must respect the flash rules.
- **Ports:** door frames the Relay broke keep torn paint and paper round the frame for the floor (C19, C21). It extends the existing door-break path to the frame (estimate).
- **People's warnings:** static, pre-authored tape crosses or a short marker line by past occupants, echoing the placard (C17's rag signs; The Walking Dead's door). A third voice, never dynamic.

### Asked about, and not recommended as threat carriers

- **Blood smears and trails:** a line reads as guidance (C25); a live trail is a radar (C23); red must not flash; dark on dark fails.
- **Graffiti and written messages:** a human hand reads as guidance (C26); text is hard to read on a phone; static writing cannot say where the Relay is. It can still serve as the people's-warning layer above.
- **Glowing growth or mould:** A24 (C13's red aura).
- **Ink bleed, misregistration, block swaps:** print grammar (Part 2).
- **Screen-border ink:** a HUD radar (C22).
- **A falling ceiling** (tiles cocking open, dust): it implies the Relay moves above, which is Red's call (r2).
- **A bulging wall:** needs re-meshed walls and raking light (C12; Part 4).

## Conclusion

The research turns Red's question from a style choice into a layer choice. Once the threat lives in the wall's substrate and the guidance in its ink, nearly every separation rule follows on its own: the substrate fails slowly, raggedly, out of the plane, from seams and joints, off the beat and after a sound, while the print keeps its clicks, its plane and its grid. Office walls are the natural home for it, because no arrow competes there.

The strongest single finding is that W2 does two jobs. It is the wall's "where it waited" sign, and under "always lit" it can replace the dark circuit, which moves the threat marks into the light and removes most of their readability problem. The open choices are Red's: A106 (does D2's live halo pass?), RELAY §9.6 (may walls react to where the Relay has been?), whether W2 replaces the dark circuit, whether the player has a light (for the reflective-ink option), whether D3's chase image is wanted, and whether the project uses reflection probes (for the satin-ink option).

## Found on the way (for other lines; code read, not run)

- **The lingering computation exists.** The chase-signals doc (§3.2) says the §9.7 lingering computation is not built. Main has it:
  - `Assets/Scripts/FrontRoomsMap/FrontRoomsTerritoryLamps.cs` landed on 12-16.
  - `Assets/Levels/FrontRoomsLevel0.asset` has `territoryShed: 1`.

  So W2 (D1 here) needs no new trigger, only a writer for the damage field. This is for the course line (`course_chase`).
- **The "no GI" record is out of date.** `10_synthesis.md` §3 (2026-10-02) records no GI and only a fixed trilight SH. That predates room tone (`FrontRoomsMapWorld.WallRows.cs`), the per-cell ambient that follows the lamps' levels. Any doc that reasons about dark wall faces should start from room tone.

## Films (2026-12-19, clone prototype)

**Why these films.**
- Red asked for them in this side session: 「先拍 D1 和 D2 给我看」, then 「Yes, you film them」.
- Elsewhere the same morning Red chose W1: rule 11 changed, and 「暗电路交给 W1 的痕迹」 (relayed by the course line).
- So the films double as the W1 / W2 comparison Red asked for in the course chat (09:28).

**How they were made.**
- A clone-only component drives 游戏视觉's v3 FRPeel (`proto_v3_patch.py`) through its globals.
- A patched copy of the film harness adds a "compare" film.
- D1 and D2 use the same seed and the same Relay path.
- The Relay's dark circuits are off, because their job goes to the marks.
- The films carry the game's sound.
- proj_unlock was restored after each batch.
- Scripts: `W/structures_assets/threat_marks/` (FrontRoomsThreatMarksProto.cs, threat_films_patch.py, run_threat_films.zsh).

**Films** (in `~/FrontRooms_Internal/visual/films/`, since 12-19 a link to the Mac2026 drive):
- Side by side, D1 = W2 left, D2 = W1 right: `threat_compare_{today,v2}_{l0,office}_d1_left_d2_right.mp4`.
- A still sheet: `threat_compare_today_sheet.jpg`.
- Single films with data strips: `filmsThreat{today,v2}{l0,office}{d1,d2}/`.
- An earlier, darker v2 cut: `filmsThreat{l0,office}{d1,d2}/`.

**What they show.**
- **Under today's lamps the split reads.** D1's off-white patches with dark rims stay where it stood. D2's patches follow it within 12 m and settle behind it.
- **Under v2 the walls round the Relay are near black.** W1's live change barely shows; the pixel differences appear only in brightened frames. Part 3's warning holds: W1 needs light where it acts. That light could come from the lens fill, from a room-tone floor, or from a reveal that reads in very low light.
- **The FRPeel shapes are noise blobs**, not tears anchored on seams or joints. Part 4's onset map is not in v3.
- **Each film is short (7.4 s).** Put 10 m off and in sight, the Relay locked on at 3.7 s and caught the player at 6.4 s. A longer cut needs the clone again: it waits out of sight, walks away, and the player walks up to the marks.
- **Flash check** (`flash_check.py`, tiles): at most 2 flashes a second at 0.10 (v2) and 1 a second (today's lamps), at the catch.
- **Sound check** (声音设计, local_526c4166, 12-19; files read only, nothing played aloud):
  - The side-by-side films measure −20.9 to −24.7 LUFS.
  - The v2 Level 0 pair clips (0.0 dBFS) after the catch. The Relay's hum restarts at the ear 30 ms after the ringing, in all twelve runs. This is a bug in main, fixed in 声音设计's B3, which waits on Red's approval.
  - The lock-on bell fires on time but is masked: −0.2 to +1.0 dB over the 2 s before it. B3 raises it.
  - D1 and D2 sound the same, because no wall-damage sound is in main yet. 声音设计 has W1's wall sound ready for when the W1 event lands.
  - No re-record is needed for sound. After B3 lands, re-record with the same seed.

**Not in this prototype.**
- Traces along where it merely walked. FRPeel has one source, so this needs Part 4's per-cell field.
- The fresh and old looks.
- Protection of turning arrow cells.
- Reduce Motion and Reduce Flashing.

**Notes passed on for W1's build** (from 游戏视觉, 12-19):
- **教程设计 (`20_requests` CS2, §3c).**
  - In S3, W1 must read through the reception glass while the lamps flicker. Its position comes from `SetPieceWarnFrom(relay.Position)`.
  - Fresh traces stay where it stood at the glass for 45-90 s.
  - The traces never flicker, and they are static under Reduce Motion.
- **交互设计 · 手机地图.** W1 changes only lamp brightness or overrides, never the lamp mode (Off or Dead). The phone's dark style follows the mode, so a mode change would put a radar on the phone.

## What was built (12-19 to 12-20)

Red saw the films above and asked for more than ink and shading: 「…去做真实的墙面剥脱，或者墙纸脱落的那种效果。就像是我们在run房间做的那种砖块重组一样，更佳organic也更昂贵的做法…」. So Part 4's painted peel was dropped. What is in main is real geometry, made from the walls' own material.

**Red's words that shaped it** (12-19 and 12-20, in this line's chats)

| on | words |
|---|---|
| the office's cracks | 「…裂开的太小太细，以至于看起来像是蜂窝…纹路应该横跨更大的区域，间隔更大一些。…」, then 「目前的这个纹路不能太像是玻璃碎裂的纹路，要考虑基于墙面材料的曲折」 |
| the paper | 「…首先让它的物理权重看上去更加合理一些…」 |
| the office's wall and size | drywall behind the paint (「选这个」), the large loss (「用 B 大的」) |
| the backs of what peels | 「这边墙皮背面的纹理还有质感记得也要做，不要只有正面」 |
| approval | the wallpaper: 「可以，这个墙纸没问题了。直接进入主项目」; the office: 「进主工程」 |
| what it means | rooms the Relay has walked through lose their paper, in the end all of it, and show no arrows; nothing is taken away there: 「只用墙纸提示」 |

**What is in main** (landed 2026-12-20: wallpaper 02:17, rooms 03:21, office paint 03:36, a review's fixes 04:52; compared again on 12-24: unchanged)

- **Where:** `Assets/Scripts/Rendering/WallDamage/` (9 scripts) and `Assets/Resources/WallDamage/` (three recordings of the wallpaper, one of the office, their maps and materials). One switch: `FrontRoomsWallDamage.On`.
- **Recorded, not simulated.** The prototype moves the paper as a simulated sheet (26 ms a frame on average, 110 ms at worst) and needs 1 to 2.3 s to build one office wall. So the filmed result is recorded and played back, at about 0.06 ms a frame on average and 1 ms at worst (in the Editor, on an M-series Mac).
- **In view:** where the Relay lingers 3 s or more, one wall comes down in about 19 s. What has fallen is gone once the player has seen it and left. The stripped wall stays.
- **Out of view:** a room it has walked in for 1.5 s loses its wallpaper by the roll, in the Office its paint in ragged patches, only while the player is away and sees none of it. About 55, 75, 90 and 100 % is bare, by the player's visits (paint: 55, 75, 92 and 100 %), until the floor changes.
- **Never stripped,** so that a bare wall never lies: the start area, the stairwell, the EXIT's surroundings, the station, a Run! room, the Office room with the terminal, and any room with an untaken zone key or the player's phone in it. Zones other than Level 0 and the Office keep their walls.
- **Not checked:** a real phone, a player build, a long run with many stripped rooms, the title's warm pass. Phones show the bare board alone. On WebGL it is off.
- **The rule:** RULES rule 11 (Walls, Arrows) and A115 in `Documentation/system_design/systems.json`.
- **To change it:** the end of `W/structures_assets/threat_marks/prod/CONTRACT.txt` lists the numbers to turn, the film and check scripts and the packaging.

**The game's four wall materials.** Red asked for more photos, centred on these: 「给我多寻找和下载一些例图，并且这个research应该主要围绕在我游戏中的这几种墙壁材料中」.

| material | stands in | how it really fails | in the game |
|---|---|---|---|
| **A. Vinyl wallpaper** on primed drywall (`L0_Wallpaper`, `Exit_Wallpaper`) | Level 0, the EXIT | Lifts first at seams, corners and the ceiling line. Whole widths let go as one heavy sheet and stand 4-12 cm off the wall in cones and bells. Free ends are torn, only seams stay straight. It lands curled, never flat. | built, for Level 0 |
| **B. Latex paint** on textured gypsum board (`Office_Wall`, `Station_Wall`) | the Office, the station | One long crack with branches; only the board joints run straight. Paint rarely falls as plates between cracks: it tears out as one lobed loss of 0.5-1 m, and the film hangs for 1-3 s before it drops. Older coat, primer, compound and torn board show in steps. | built, for the Office |
| **C. Painted concrete block** (`Stair_Block`, `RunB_Block*`) | the stairwell, Run! B | The crack climbs the joints like stairs, one 0.2 m course per half block, never through a block. Paint lets go along the joints. Salt blisters the lowest 0.3-0.6 m. | not built |
| **D. Painted hospital wall** (`Run_Wall`) | Run! rooms | Water comes first. Then the built lines crack: the rail, the ceiling line, the corners over the doors. Above the rail plates of 20-50 cm cup, below it shards of 5-30 cm curl. | not built |

**C and D stay whole, by the rule of 12-20.** A bare wall says: it has been here, and nothing is left here for you. The stairwell is the safe zone, where the Relay never comes, and a Run! room counts as holding something for the player. Damage there would make the sign lie. If Red ever wants it as set dressing that cannot be taken for the sign, `DAMAGE_BY_MATERIAL.md` C3 and D3 rank the steps. The photos for D are European and Namibian masonry hospitals, so only part of them fits a US corridor of 1990.

**The wall under the finish, around 1990,** was paper-faced gypsum board with taped joints and compound, not cement (high confidence; the primer and the paste's colour are less sure). Bare block belongs to stairs, service corridors and low buildings. That is why the bare walls in the game show board with joints every 1.2 m.

**Evidence** (W = `/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsVisualWork`; internal reference only, never in the repo)

- **Photos:** `W/structures_assets/threat_marks/refs/wall_cracks/` (15, general) and `refs/materials/` (46 in four folders, 8 of them Poly Haven scans). The `SOURCES` files beside them give each photo's source and licence.
- **Videos:** `refs/videos/` (10 clips: paper stripped by hand, hanging, falling and peeling by itself, and torn board; for frame analysis only; `SOURCES.md`).
- **Analysis:** `refs/analysis/DAMAGE_BY_MATERIAL.md`, `ANALYSIS.md` (cracks), `WALLPAPER_FROM_VIDEO.md` and `paper_physics.md`.
- **The 1990 report:** `~/Library/Application Support/Claude/side-session-notes/local_e781f716-7aaa-41c3-80af-2398edf64a15/reports/1990年墙体基层质感.md`.

## SOURCES

Every outside link used above, grouped by part. Tags are as in the body. No video timestamps were confirmed, so none is given.

### Part 1 · Reference catalogue

- **C1 Silent Hill (film):** [BUF entry, Prix Ars Electronica archive](https://webarchive.ars.electronica.art/en/archives/prix_archive/prix_projekt.asp%3FiProjectID=14227.html) [page]; [ACM SIGGRAPH History Archive, BUF making-of](https://history.siggraph.org/?p=48387) [page]; [CGW, "Living a Nightmare"](https://www.cgw.com/Publications/CGW/2006/Volume-29-Issue-6-June-2006-/Living-a-Nightmare.aspx) [page]
- **C2 Silent Hill: Homecoming:** [Silent Hill Memories, plot](https://www.silenthillmemories.net/sh5/plot_en.htm) [page]; [GameSpot hands-on](https://www.gamespot.com/articles/silent-hill-homecoming-hands-on/1100-6197334) [search]; [GamesRadar impressions](https://gamesradar.com/silent-hill-homecoming-updated-impressions/3) [search]
- **C3 Silent Hill: Shattered Memories:** [Game Revolution review](https://www.gamerevolution.com/review/45160-silent-hill-shattered-memories-review) [search]; [HonestGamers review](https://www.honestgamers.com/8676/psp/silent-hill-shattered-memories/review.html) [search]; [Destructoid](https://destructoid.com/?p=423026) [search]; [Silent Hill Memories, Nightmare 2 walkthrough](https://silenthillmemories.net/sh_shattered_memories/walkthrough_04_nightmare_2_out_of_the_woods_en.htm) [page]; [Silent Hill Memories, Cold Heart pitch](https://www.silenthillmemories.net/unreleased/sh_cold_heart_en.htm) [page]
- **C4 Silent Hill (1999):** [GamesRadar on the opening](https://gamesradar.com/silent-hill-opening) [search]; [Silent Hill Wiki, Otherworld](https://silenthill.fandom.com/wiki/Otherworld) [search]
- **C5 Silent Hill f:** [CGWORLD, Feb 2023](https://cgworld.jp/article/202302-cgw294-shf.html) [page]; [Fangoria](https://www.fangoria.com/silent-hill-f-release-date-details/) [page]; [Epic Games Store feature](https://store.epicgames.com/news/inside-silent-hill-f-s-daring-fusion-of-new-and-old-beauty-and-horror) [search]
- **C6 Silent Hill 2 (remake):** [Damien Marren, Substack](https://damienmarren.substack.com/p/the-silent-hill-2-remake-misses-the) [page]; [Twinfinite review](https://twinfinite.net/reviews/silent-hill-2-review) [search]; [Bloody Disgusting editorial](https://bloody-disgusting.com/editorials/3846828/the-silent-hill-2-remake-reminds-why-adapting-this-revered-video-game-will-be-tough/) [search]
- **C7 Control:** [Game Informer](https://www.gameinformer.com/index.php/2019/03/15/uncovering-the-mysteries-of-controls-the-oldest-house) [page]; [GamesRadar walkthrough](https://www.gamesradar.com/uk/control-walkthrough-guide/5) [search]; [alanwake.info, Remedy concept artist](https://alanwake.info/2019/04/10th-april-2019-remedys-senior-concept.html) [search]
- **C8 Layers of Fear:** [Game Developer, Rafał Basaj](https://gamedeveloper.com/audio/terrifying-players-with-unstable-level-design-in-i-layers-of-fear-i-) [page]; [Bloody Disgusting](https://bloody-disgusting.com/editorials/3504318/play-layers-fear/) [search]
- **C9 Alan Wake 2:** [Xbox Wire, Dark Place preview](https://news.xbox.com/en-us/2023/10/26/alan-wake-2-dark-place-preview/) [page]; [TheSixthAxis](https://www.thesixthaxis.com/2023/08/27/how-alan-wake-2-rewrites-the-world-to-escape-the-dark-place/) [page]
- **C10 Silent Hill 4:** [Silent Hill Memories, Hauntings](https://silenthillmemories.net/sh4/hauntings_en.htm) [page]
- **C11 Silent Hill 3:** [WhatCulture](https://whatculture.com/gaming/10-video-game-rooms-you-should-never-enter?page=4) [search]; [GamingBolt](https://gamingbolt.com/15-most-terrifying-rooms-in-video-games/14) [search]
- **C12 Stranger Things:** [Motion Picture Association, Marc Kolbe](https://www.motionpictures.org/2017/06/stranger-things-vfx-supervisor-making-monster-mayhem/) [page]
- **C13 Amnesia: The Dark Descent:** [Wikipedia](https://en.wikipedia.org/wiki/Amnesia:_The_Dark_Descent) [page]; [Frictional forum walkthrough](https://forum.frictionalgames.com/printthread.php?tid=4269) [page]
- **C14 Resident Evil 7:** [Evil Resource, Molded](https://www.evilresource.com/resident-evil-7/enemies/molded) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Resident_Evil_7:_Biohazard) [page]; [PC Gamer](https://www.pcgamer.com/uk/how-a-dirty-house-turns-resident-evil-7s-jack-baker-in-a-true-monster/) [search]
- **C15 Dead Space:** [TheGamer, remake walkthrough](https://www.thegamer.com/dead-space-walkthrough-new-arrivals/) [page]; [80.lv, Intensity Director](https://80.lv/articles/dead-space-remake-developers-shared-how-they-keep-atmosphere-intense) [page]; [EA, "Inside Dead Space #4"](https://www.ea.com/ea-play/news/inside-dead-space-4-the-intensity-director) [search]; [NME review](https://www.nme.com/reviews/game-reviews/dead-space-remake-review-3387361) [search]
- **C16 Hollow Knight:** [Rogueranker](https://rogueranker.com/hollow-knight-infection/) [page]; [Hollow Knight Wiki](https://hollowknight.wiki/w/Infected_Crossroads) [search]
- **C17 Pathologic 2:** [Pathologic Wiki, Sand Pest](https://pathologic.wiki.gg/wiki/Sand_Pest) [page]; [Pathologic Wiki, Town](https://pathologic.wiki.gg/wiki/Town) [page]
- **C18 Minecraft:** [Minecraft Wiki, Darkness](https://minecraft.wiki/w/Darkness) [page]; [Minecraft Wiki, Warden](https://minecraft.wiki/w/Warden) [page]; [Minecraft Wiki, Sculk Catalyst](https://minecraft.wiki/w/Sculk_Catalyst) [page]
- **C19 Amnesia: The Bunker:** [Wikipedia](https://en.wikipedia.org/wiki/Amnesia:_The_Bunker) [page]; [PC Gamer](https://www.pcgamer.com/one-of-the-best-parts-of-amnesia-the-bunker-doesnt-even-involve-its-gruesome-new-monster) [search]; [Pro Game Guides](https://progameguides.com/amnesia/amnesia-the-bunker-monster-explained/) [search]
- **C20 Alien: Isolation:** [Game Developer, Tommy Thompson](https://www.gamedeveloper.com/design/the-perfect-organism-the-ai-of-alien-isolation) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Alien:_Isolation) [page]; [Attack of the Fanboy guide](https://attackofthefanboy.com/guides/tips-avoid-alienxenomorph-alien-isolation/) [search]
- **C21 Song of Horror:** [That Video Game Blog review](https://thatvideogameblog.com/review-song-of-horror-xbox/) [page]; [PC Invasion](https://www.pcinvasion.com/?p=201021) [search]
- **C22 Bendy:** [Bendy Wiki, Ink Demon](https://bendy.wiki.gg/wiki/Ink_Demon) [page]; [Wikipedia, Bendy franchise](https://en.wikipedia.org/wiki/Bendy_(franchise)) [page]; [Steam discussion](https://steamcommunity.com/app/622650/discussions/0/1489987634018070156) [search]
- **C23 Death Stranding:** [ComicBook.com, Kojima's tip](https://comicbook.com/gaming/news/hideo-kojima-death-stranding-tip) [page]; [PowerPyx, BTs explained](https://www.powerpyx.com/death-stranding-bt-explained/) [page]; [Wikipedia](https://en.wikipedia.org/wiki/Death_Stranding) [page]
- **C24 Dead by Daylight:** [DbD Wiki, Scratch Marks](https://deadbydaylight.wiki.gg/wiki/Scratch_Marks) [page]; [DbD Wiki, Red Stain](https://deadbydaylight.wiki.gg/wiki/Red_Stain) [page]; [DbD Wiki, Terror Radius](https://deadbydaylight.wiki.gg/wiki/Terror_Radius) [page]; [PCGamesN, mobile shutdown](https://www.pcgamesn.com/dead-by-daylight/mobile-shutting-down) [search]
- **C25 Outlast:** [Source Gaming, "Level With Me: Male Ward"](https://sourcegaming.info/2024/03/18/level-with-me-male-ward-outlast) [page]; [Outlast Wiki](https://outlast.fandom.com/wiki/Outlast) [search]; [Giant Bomb, blood trails](https://giantbomb.com/wiki/Concepts/Blood_Trails) [search]
- **C26 Half-Life 2 and Left 4 Dead:** [Combine OverWiki, Lambda logo](https://combineoverwiki.net/wiki/Lambda_logo) [page]; [Aftermath, L4D graffiti](https://aftermath.site/left-4-dead-graffiti-valve-interview/) [page]
- **C27 DOORS:** [rblxguide, Seek](https://rblxguide.com/games/doors/entities/seek) [page]; [rblxguide, Rush](https://rblxguide.com/games/doors/entities/rush) [page]; [speedrun.com entity guide](https://www.speedrun.com/roblox_doors/guide/l76ng) [search]; [Pro Game Guides, DOORS walkthrough](https://progameguides.com/roblox/roblox-doors-walkthrough-all-monsters-and-how-to-survive-them/) [search]
- **C28 The Exit 8:** [Wikipedia](https://en.wikipedia.org/wiki/The_Exit_8) [page]; [GameSpew walkthrough](https://www.gamespew.com/2025/08/the-exit-8-walkthrough/) [page]; [GamesFuze anomaly guide](https://gamesfuze.com/guides/the-exit-8-all-anomalies-guide/) [search]
- **Also seen:** P.T.: [Game Developer analysis](https://gamedeveloper.com/design/p-t-silent-hills-teaser-game-analysis) [page], [A.V. Club](https://www.avclub.com/pt-10-year-anniversary-look-behind-you-explained) [page]; Pressure: [Pro Game Guides](https://progameguides.com/roblox/all-pressure-monsters-and-how-to-avoid-them-roblox/) [search]; Phasmophobia: [Phasmophobia Wiki, Light](https://phasmophobia.fandom.com/wiki/Light) [search]; Visage: [TV Tropes](https://tvtropes.org/pmwiki/pmwiki.php/VideoGame/Visage) [search]; Resident Evil Village: [MacRumors](https://www.macrumors.com/2023/10/30/resident-evil-village-available-iphone-15-pro-ipad/) [search], [Prima Games](https://primagames.com/gaming/resident-evil-village-beneviento-house) [search]; Identity V: [BWIKI 第五人格 机制说明](https://wiki.biligame.com/dwrg/%E6%9C%BA%E5%88%B6%E8%AF%B4%E6%98%8E) [page]; SOMA: [Kill Screen](https://www.killscreen.com/soma-finds-horror-inherent-glitch-art) [page]; Batman: Arkham Asylum: [Kotaku](https://kotaku.com/the-brilliant-use-of-fear-and-scale-in-batman-arkham-a-1827295096) [page]; The Evil Within: [Gamereactor](https://msn.gamereactor.eu/the-evil-within-review/) [search]; Signalis: [PC Gamer](https://www.pcgamer.com/the-horror-of-signalis-trying-to-make-sense-of-a-reality-thats-ever-so-slightly-off/) [search]; The Shining: [Mental Floss](https://www.mentalfloss.com/article/562198/how-stanley-kubrick-created-the-shining-elevator-scene) [search]; The Walking Dead: [TV Tropes recap](https://tvtropes.org/pmwiki/pmwiki.php/Recap/TheWalkingDeadS01E01DaysGoneBye) [search]; Backrooms canon: [Backrooms Wiki, Level 0](https://backrooms-wiki.wikidot.com/level-0) (via `01_ip_research.md`)

### Part 2 · Motion design

- **Games:** [Engadget, Mirror's Edge at GDC 2010](https://www.engadget.com/2010-08-17-overheard-gdc-mirrors-edges-odd-go-here-color.html) [page]; [Game Developer, Ghost of Tsushima's wind (GDC 2021)](https://www.gamedeveloper.com/design/using-vorticles-to-simulate-wind-in-i-ghost-of-tsushima-i-) [page]; [Booth, "The AI Systems of Left 4 Dead" (PDF, linked only)](https://cdn.fastly.steamstatic.com/apps/valve/2009/ai_systems_of_l4d_mike_booth.pdf) [search]; [Push Square, Death Stranding scanner](https://www.pushsquare.com/guides/death-stranding-how-to-use-the-scanner) [page]; [Sportskeeda, Death Stranding 2 Odradek](https://www.sportskeeda.com/esports/how-use-odradek-death-stranding-2) [search]; [Epic, Alan Wake 2 guide](https://store.epicgames.com/news/alan-wake-2-guide-to-surviving-the-horrors-within) [search]; [Boing Boing, Control review](https://boingboing.net/2019/10/27/review-control.html?noamp=mobile) [search]
- **Perception:** [Abrams and Christ 2003 (PubMed)](https://pubmed.ncbi.nlm.nih.gov/12930472/) [search]; [Springer, the onset debate](https://link.springer.com/article/10.3758/BF03193623) [search]; [Lin, Franconeri and Enns 2008](https://www.psychologicalscience.org/journals/psychological-science/j.1467-9280.2008.02143.x/) [search]; [Franconeri and Simons 2003](https://link.springer.com/article/10.3758/BF03206486) [search]; [Tremoulet and Feldman 2000](https://journals.sagepub.com/doi/10.1068/p3101) [search]; [Gao, McCarthy and Scholl, wolfpack demo](https://perception.yale.edu/Brian/demos/Animacy-Wolfpack.html) [search]; [Purkinje effect](https://en.wikipedia.org/wiki/Purkinje_effect) [page]; [Eye (Nature), colour-vision deficiency](https://www.nature.com/articles/eye2009251?free=2) [search]; [Van der Burg et al. 2008, "pip and pop"](https://research.vu.nl/en/publications/pip-and-pop-non-spatial-auditory-signals-improve-spatial-visual-s/) [search]; [TV Technology on ITU-R BT.1359-1](https://tvtechnology.com/opinions/av-synchronization-how-bad-is-bad) [page]; [Rensink, O'Regan and Clark 1997](https://www.cs.ubc.ca/~rensink/flicker/abs.97.3a.html) [search]
- **Motion specs:** [Washburn's equation](https://en.wikipedia.org/wiki/Washburn%27s_equation) [search]; [Material Design 1, duration and easing](https://m1.material.io/motion/duration-easing.html) [page]; [Lembcke, "Improved Lerp Smoothing"](https://gamedeveloper.com/programming/improved-lerp-smoothing-) [search]; [Apple, Reduced Motion evaluation criteria](https://developer.apple.com/help/app-store-connect/manage-app-accessibility/reduced-motion-evaluation-criteria) [page]

### Part 3 · Signs that stay readable in the dark

- **Games:** [Gamepressure, Alan Wake episode 1](https://www.gamepressure.com/alanwake/episode-1-nightmare-p2/z9251a) [page]; [PC Gamer, Alan Wake 2 stash](https://www.pcgamer.com/alan-wake-2-streamside-stash-key-location/) [search]; [Dot Esports, Alan Wake 2 stash](https://dotesports.com/alan-wake/news/alan-wake-2-how-to-solve-the-rock-rock-tree-stash-combination-lock) [search]; [Sirus Gaming, Phasmophobia UV](https://sirusgaming.com/phasmophobia-uv-light/) [search]; [Gamepur, Phasmophobia fingerprints](https://www.gamepur.com/guides/how-fingerprints-work-in-phasmophobia) [search]; [GamesRadar, Condemned review](https://www.gamesradar.com/au/condemned-criminal-origins-review/) [search]; [StrategyWiki, Riddler's Challenge](https://strategywiki.org/wiki/Batman:_Arkham_Asylum/Riddler%27s_Challenge) [search]; [Ubisoft, Eagle Vision](https://www.ubisoft.com/en-us/game/assassins-creed/news/QY8tzBhcLR3IxPf59F5rr/the-evolution-of-assassins-creeds-eagle-vision) [search]; [Ludo guide, Hunt Dark Sight](https://www.ludo.guide/guide/hunt-showdown/phase-1-clue-gathering/locating-clues-with-dark-sight) [search]; [Hunt Wiki, tips](https://huntshowdown.fandom.com/wiki/Tips) [search]; [Dying Light Wiki, UV Flashlight](https://dyinglight.wiki.gg/wiki/UV_Flashlight_(Dying_Light)) [search]; [PC Gamer, making of Alien: Isolation](https://www.pcgamer.com/uk/the-making-of-horror-masterpiece-alien-isolation-it-was-a-giddy-exhausting-intense-time/) [search]
- **Office light, vision and phone screens:** [Trilux, EN 12464-1](https://trilux.com/en/lighting-practice/indoor-lighting/specific-lighting-requirements/lighting-of-design-and-cad-offices/photometric-requirements-according-to-en-12464-1) [search]; [Fagerhult, EN 12464-1 in brief](https://www.fagerhult.com/knowledge/light-planning/en-12464-1/lighting-of-indoor-workplaces/standard-en-12464-1-in-brief/) [search]; [TFTCentral, OLED black crush](https://tftcentral.co.uk/articles/does-oled-have-a-black-crush-problem-understanding-and-testing-oled-shadow-detail) [search]; [MacRumors on DisplayMate](https://www.macrumors.com/2018/09/24/iphone-xs-max-displaymate/) [search]; [W3C, SC 1.4.11 Non-text Contrast](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast) [search]; [Purkinje effect](https://en.wikipedia.org/wiki/Purkinje_effect) [page]; [Kim et al. 2020, CSF (PDF, linked only)](https://www.cl.cam.ac.uk/~rkm38/pdfs/kim2020_csf_hdr_lim.pdf) [search]; [Apple, iPhone 17 Pro specs](https://apple.com/iphone-17-pro/specs) [search]
- **Afterglow, egress and reflection:** [ASTM E2072-24](https://store.astm.org/e2072-24.html) [search]; [IMO Resolution A.752(18) (PDF, linked only)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/AssemblyDocuments/A.752(18).pdf) [search]; [NYC Administrative Code, RS 6-1](https://codelibrary.amlegal.com/codes/newyorkcity/latest/NYCadmin/0-0-0-54579) [search]; [Wikipedia, strontium aluminate](https://en.wikipedia.org/wiki/Strontium_aluminate) [page]; [OH&S, "Photoluminescence Shines Through"](https://ohsonline.com/articles/2004/06/photoluminescence-shines-through.aspx) [page]; [Wikipedia, retroreflector](https://en.wikipedia.org/wiki/Retroreflector) [search]

### Part 4 · Office wall peeling

- **Materials:** [EngineerFix, drywall paper](https://engineerfix.com/what-to-do-when-drywall-paper-comes-off-with-wallpaper/) [search]; [Pro Tool Reviews, torn drywall paper](https://www.protoolreviews.com/how-to-repair-torn-drywall-paper) [search]; [Brewster, wallpaper properties](https://www.brewsterwallcovering.com/wallpaper-properties) [search]; [Koroseal, wallcovering backings](https://koroseal.com/getmedia/ac363056-da0a-4148-abc4-fcbfc08d1ecf/wc-backings) [search]; [Momentum installation guide (PDF, linked only)](https://momentumtextilesandwalls-res.cloudinary.com/image/upload/v1/pdf/momentum_installation_guide_ves.pdf) [search]
- **GPU and Unity:** [Apple WWDC20 session 10632](https://developer.apple.com/videos/play/wwdc2020/10632/) [page]; [Unity, mobile optimization tips part 2](https://unity.com/how-to/mobile-game-optimization-tips-part-2) [page]; [Shader Graph 17, POM node](https://docs.unity3d.com/Packages/com.unity.shadergraph@17.0/manual/Parallax-Occlusion-Mapping-Node.html) [search]; [Unity 6.3, decal renderer feature reference](https://docs.unity.com/en-us/engine/6000.3/manual/visual-effects/decals/renderer-feature-decal/reference) [page]; [Unity 6.3, decals introduction](https://docs.unity.com/en-us/engine/6000.3/manual/visual-effects/decals/renderer-feature-decal/decal) [page]; [Unity roadmap, VFX Graph on mobile](https://activation.unity3d.com/roadmap/119-urp-support-compute-capable-devices-only-high-end-mobile-support-preview) [search]; [Unity, HardLight case study](https://unity.com/resources/hardlight-sonic-dream-team) [search]; [Unity, URP fog stripping](https://docs.unity3d.com/Manual/urp/shader-stripping-fog.html) [search]; [Unity blog, accessing texture data](https://unity.com/blog/engine-platform/accessing-texture-data-efficiently) [search]
- **Precedent:** [GamesRadar, Dead Space remake peeling tech](https://www.gamesradar.com/dead-space-peeling-tech-makes-dismemberment-even-grosser-in-a-good-way) [search]
- **Photosafety:** [Xbox Accessibility Guideline 118](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/118) [page]; [ITU-R BT.1702-3 (PDF, linked only)](https://www.itu.int/dms_pubrec/itu-r/rec/bt/R-REC-BT.1702-3-202311-I!!PDF-E.pdf) [search]

### Part 5 · Candidate directions

No outside sources beyond those of Parts 1-4. Part 5 draws on the project documents below.

### Project documents (paths from the `Frontrooms3D/` root unless noted; read-only)

- `Documentation/Course/CHASE_SIGNALS_RESEARCH.md`, in the course folder, not under `Frontrooms3D/` (chase-signals research, side session local_b658e16e, ledger row `course_chase`)
- `Documentation/RELAY_PURSUIT_REDESIGN.md` §9.6, §9.7
- `Documentation/research/relay_pursuit/50_lamp_territory.md` §2.7, §3, §7
- `Documentation/research/lamp_warn/10_lamp_look_check.md` P8, P8.1
- `Documentation/research/cue_driver/CUE_DRIVER_INTERFACE.md`
- `Assets/Scripts/FrontRoomsMap/FrontRoomsTerritoryLamps.cs` (the ground: presence, shed, hold, CircuitShed and CircuitRelit)
- `Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.WallRows.cs` (room tone)
- `Assets/Levels/FrontRoomsLevel0.asset` (`territoryShed: 1`)
- `Documentation/research/level_space/74_corridor_distortion.md`
- `Documentation/research/level_space/75_living_wall.md`
- `Documentation/research/lamp_warn/30_always_lit.md`
- `Documentation/research/wallpaper_motion/10_synthesis.md` §3
- `Documentation/research/wallpaper_motion/20_level_design_phosphor.md`
- `Documentation/research/wallpaper_motion/30_narrative_phosphor.md`
- `Documentation/research/wallpaper_motion/32_pattern_native_hints.md` §9.6
- `Documentation/research/level_transitions/01_ip_research.md`
- `Assets/Resources/Rendering/FrontRoomsSurface.shader` (`_FR_DAMAGE`)
- Research notes synthesized here are kept outside the repo, in `~/Library/Application Support/Claude/side-session-notes/local_e781f716-7aaa-41c3-80af-2398edf64a15/research_notes/恐怖游戏 墙面威胁标记 调研/`:
  - `00_project_context.md`, `00b_coordinator_addendum.md`;
  - `r1_transformations.md`, `r2_spreading_damage.md`, `r3_proximity_signals.md`;
  - `r4_guidance_vs_threat.md`, `r5_dark_readable.md`, `r6_peel_tech_mobile.md`.
