# Interaction cue styles: how games mark usable objects (highlights and outlines)

Web research for the cue prototypes, 2026-12-09 (交互设计). Every claim carries a source tag [Sn]; `SOURCES.md` says for each source whether it was
opened and read, seen only as a search-result summary ([search summary]), or is a forum, wiki or mod source ([community]).
Release years and platforms are general knowledge and were not separately sourced. "Aimed" = the object the centre ray (with aim
assist) picks; "nearby" = usable things in view near the player. Quotes are paraphrased.

**Outcome (Red, 2026-12-09, 交互设计's chat, plain turns, after the ten styles were filmed):** "选择H1，但是这个提亮我希望能够是渐变提亮，
而不是直接就亮", then "0.5秒即可". H1 (frob lift) with a 0.5 s rise is what was built: `20_design.md`. The other nine styles stay
prototypes outside main.

## Summary

- Two families dominate. Highlights change the object's own pixels (lift, rim, tint, glint, sparkle); outlines draw around its silhouette (hairline, two-tone line, soft halo) or its on-screen box (brackets). Hold-to-use "sense" modes (mute the world, light the usable) and timed scan pulses sit on top [S9][S38][S34].
- Almost every object cue found is depth-tested: it shows only while the object itself is visible. Through-wall marking is kept for teammates, enemies or vision powers [S9][S12].
- The common default is "on, with a toggle": Deus Ex: Human Revolution, Thief (2014) and BioShock Infinite all let players switch highlights or glints off [S21][S28][S47].
- Strong marking draws steady criticism (DX:HR's outline, Batman's detective mode, Tomb Raider's Survival Instinct, the yellow-paint debate), and players mod glows out of Prey and The Evil Within 2 [S21][S36][S34][S62][S48][S49].
- First-person horror keeps the default quiet (crosshair glyph or dot, light, placement, glints) and puts strong marking behind a choice: a consumable (RE7), a toggle, or a high-contrast accessibility mode (The Last of Us, Silent Hill 2 remake) [S68][S70][S71][S64][S40][S77].
- Accessibility: make usable things clearly distinct, never by colour alone, at 4.5:1 for small elements (7:1 in a high-contrast mode), with nothing flashing more than 3 times a second [S1][S4][S3][S6][S5].
- This palette's catch: paper #F4F1E8 and yellow #F4DF3B have almost the same luminance (1.2:1), so either one alone can drop under 4.5:1 on lit yellowish wallpaper; a paper + ink two-tone line, or a mode that mutes the world, keeps contrast everywhere (§3.3).
- Shortlist (§5): five highlights (frob lift, rim glow, glint sweep, tint fill, hold-to-sense) and five outlines (hairline, keyline + ink halo, soft halo, corner brackets, distance-staged outline), each with a recipe.

---

## 1. Taxonomy

Markedness follows the CHI 2018 cue framework (49 games): Subtle (blends into the world), Emphasized (an existing object is
outlined or highlighted, or everything else is de-emphasised), Integrated (an added element that tracks the object), Overlaid
(sits on the screen). Triggers: Player (explicit action), Context (implicit, e.g. coming close or facing), Other agent, Persistent [S9].

| Style | What it looks like (colour, width, softness, motion, timing) | When it shows | Games known for it (year) | Default / optional / accessibility | For and against | Sources |
|---|---|---|---|---|---|---|
| **Outlines** | | | | | | |
| 1. Thin solid line (hairline) | Hard line hugging the silhouette, usually just outside it; static. DX:HR's was reported as a thin yellow outline on interactive objects, enemies and NPCs; Dragon Age: Inquisition outlines a coin pouch in bright yellow; Hogwarts Legacy draws white outlines on usable objects and enemies. No shipped game found publishes its pixel width. | While the object is visible (DX:HR frames it as the hero's augmented-reality layer) | Deus Ex: Human Revolution (2011, PC/PS3/X360); Dragon Age: Inquisition (2014); Hogwarts Legacy (2023) | DX:HR: on by default on the two easier difficulties, off on the hardest, switchable on any. Hogwarts: no official toggle found (players edit config files or use mods) | For: precise, quiet, cheap to read. Against: reads as a HUD layer; DX:HR's preview backlash forced the toggle; one fixed colour fails in some scenes (Unity's yellow outline was weakest in warm, window-lit areas) | [S21][S22][S9][S53][S8] |
| 2. Two-tone line (light line + dark ring) | A light line with a dark line on its outer side (or the reverse) so one of them always contrasts. XAG 102 shows For Honor's icons ringed in black then white, a white arrow with a black edge (Immortals Fenyx Rising), and Eagle Island's optional white outlines on characters and platforms. | Any | UI cases above (2017-2020); not verified on a 3D usable object in a shipped game. This game's current outline prototype is this style | Accessibility recommendation: an outline colour should be configurable or contrast with every background by default | For: contrast holds on dark and light backgrounds. Against: heavier, more "sticker"-like | [S3] |
| 3. Thick or category-coloured line or glow | Bolder outlines or glows whose colour codes a category. Witcher Senses: lootable containers yellow (only once very close), clues red. Hitman Instinct: people outlined grey, white, orange or red; items gold or yellow (guides disagree). Starfield scanner: usable things blue, green once scanned. Eagle Vision colours vary by game (Unity: allies green, treasure and targets yellow, hiding spots white). | Inside a held, toggled or pulsed mode | The Witcher 3 (2015); Hitman (2012-2021); Starfield (2023); Assassin's Creed (2007-2024) | Core mechanic; Starfield's colours only change with mods | For: category at a glance. Against: colour alone is not enough; Starfield players report green and yellow hard to tell apart | [S32][S39][S52][S38][S4] |
| 4. Soft glow / halo | A blurred band outside the silhouette, additive. Valve's Source glow draws glowing objects in flat colour into a buffer, works at quarter resolution and composites the blur only where the object itself is not (stencil); a width setting defaults to 10. Left 4 Dead 2's items wear a faint white aura by default, with separate near and far colours. Props can glow never / on use / on look-at / always, within a maximum range (0 = no limit) and a minimum range, with a colour override. | Per prop: in range, on look-at, or always; teammates also through walls | Left 4 Dead (2008), Left 4 Dead 2 (2009, PC/X360); other Source games | On; colours changeable by console variables | For: reads as light, works on any shape. Against: multiplayer-readability look; the same system draws through-wall silhouettes when its "occluded" flag is set | [S12][S13][S14][S15][S9] |
| 5. Pulsing or animated line | Outline alpha or width oscillating; engine tutorials and asset packs offer "pulsing" or "flashing" modes. | — | No mainstream game verified with a pulsing interactable outline. Nearest verified: timed pulses (row 19); a developer imitating Gone Home's highlight used a pulsing emissive | — | For: motion catches peripheral vision. Against: the nearest thing to flashing; prolonged low-intensity flicker can fail photosensitivity tests; loud for horror | [S20][S5] |
| 6. Hand-drawn / sketch line | — | — | No verified example for interactables (Life is Strange's hand-made look is in its painted textures; its prompts were not verified) | — | — | — |
| 7. Corner brackets / frame box | Screen-space marks at the corners of the target's on-screen box, often with its name. Deus Ex: Invisible War's manual: centre an object and its name appears in the HUD with brackets around it. Players remember corner brackets from Deus Ex (2000). Lethal Company's scan shows names and values for scrap in sight. | Aimed (Deus Ex); on a scan press (Lethal Company) | Deus Ex (2000, PC; community recollection only); Deus Ex: Invisible War (2003, PC/Xbox); Lethal Company (2023, PC) | Core | For: size-independent, so tiny targets read; unambiguous. Against: the most HUD-like (an added element, not the object) | [S23][S24][S73][S9] |
| 8. Distance- or state-staged outline | One outline whose colour or strength changes with distance, facing or state. A Fragments of Him prototype: blue (usable, not faced), red (faced but too far), yellow (faced and in range). The Witcher 3 lights a door's edges as you come close; Thief (2014) highlights objects when near and facing; L4D2 has near and far item colours; Starfield turns scanned items green. | Graded by distance and facing | Fragments of Him (2016); The Witcher 3 (2015); Thief (2014); L4D2 (2009); Starfield (2023) | Core | For: discovery and confirmation in one system. Against: more things marked at once; thresholds flicker without hysteresis | [S60][S9][S14][S52] |
| 9. Through-wall silhouettes (excluded here) | Outline or fill drawn even when occluded: L4D teammates; Batman's detective mode (X-ray); Dishonored's Dark Vision (creatures and, upgraded, items); Eagle Vision tags through walls from Black Flag on; Dying Light's Survivor Sense finds loot inside containers. | Mode or always | L4D (2008); Batman: Arkham Asylum (2009); Dishonored (2012); AC IV Black Flag (2013); Dying Light (2015) | — | Excluded by this game's rule (never a radar). Engines expose the switch: Source glow's occluded / unoccluded flags, Roblox Highlight's DepthMode (Occluded vs AlwaysOnTop) | [S9][S36][S51][S38][S75][S12][S17] |
| **Highlights** | | | | | | |
| 10. Brightness lift on focus ("frob" highlight) | The targeted object itself lights up. Thief: The Dark Project: a centred object lights up and the use key acts on it. Thief: Deadly Shadows: a faint aqua glow once you are in position (some players disliked the blue and patched it). The Dark Mod (a fan engine in the Thief tradition) fades its highlight in and out over 100 ms by default and picks the object nearest the view centre with an adjustable bias. | Aimed and within reach (Dark Mod default use distance 80 units; props 40, readables 56, doors 40-100) | Thief (1998), Thief II (2000, same engine, not separately verified), Thief: Deadly Shadows (2004), Thief (2014) | On; Thief (2014) has an "Object highlight" toggle | For: no new element; reads as attention. Against: no help finding things before the crosshair lands; invisible on bright or emissive surfaces | [S25][S26][S27][S16][S28][S9] |
| 11. Fresnel / rim light | Light added at the object's grazing-angle edges. | Aimed (Alyx) or always (item glows) | Half-Life: Alyx (2020): the object you point at glows to show the selection (shading not described). Prey (2017) and The Evil Within 2 (2017) make items glow (popular mods remove it). Whether any of these is fresnel shading is not verified | On | For: looks like light catching an edge; per-object and cheap. Against: flat, camera-facing faces barely react | [S44][S48][S49] |
| 12. Whole-object tint / fill | The object's pixels shift toward a colour, often with an outline. Roblox's Highlight has a fill colour and fill transparency beside an outline colour, and a depth mode. A developer describes Gone Home's highlight as a simple colour overlay. | Aimed (Gone Home, as described) or in a mode | Gone Home (2013; community description); high-contrast modes (row 17) | Varies | For: strongest single-object signal. Against: hides the material (metal, paper); colour-on-colour contrast problems | [S17][S20] |
| 13. Pulsing emission ("breathing") | Emissive strength rising and falling. | Usually near | Not verified as a default in any mainstream game checked | — | For: catches peripheral vision. Against: periodic luminance change; reads as a shooter pickup | — |
| 14. Sheen sweep / glint | A small bright highlight that travels across or twinkles on the object and repeats. Shader write-ups drive a narrow band with a pulse wave so sweep speed, band width and the pause between sweeps are tuned separately. | Within some distance, until collected | BioShock Infinite (2013): glint on loot and important objects. Thief (2014): "Loot glint". Thief: Deadly Shadows (2004): loot glint. Uncharted 4 (2016): treasures glimmer, often only up close or under the flashlight. Resident Evil Village (2021): a glint on a wall or ceiling marks treasure to shoot down | On; toggles in BioShock Infinite (PC) and Thief (2014) | For: physically motivated on metal, works at a distance in the dark. Against: reads as "treasure"; periodic motion | [S47][S28][S27][S57][S72][S19] |
| 15. Sparkle / twinkle particles | Small particle bursts or stars on or above the item. | Within range or in a mode | The Witcher 3: highlighted containers play a particle effect. Unity's accessibility demo adds a yellow sparkle to every usable item because the outline alone was not enough in busy scenes. Elden Ring (2022): golden runes lie around as small glowing objects. Borderlands: dropped loot glows and beams in rarity colours | On | For: very noticeable; shape and motion add a non-colour channel. Against: magic or loot connotation; an extra element in the world | [S31][S8][S59][S58] |
| 16. Colour-coding of the object (paint, tape, saturation) | The object or a painted part carries a reserved colour: Mirror's Edge's red runner vision; RE4 remake's yellow paint on breakable crates, barrels and some routes; FF7 Rebirth's yellow handholds; Shadow of the Tomb Raider's white paint (discreet on Normal, none on Hard exploration); AC Valhalla's more saturated collectible plants; RE Requiem's in-world seals, labels and cable ties. | Always | Mirror's Edge (2008); Shadow of the Tomb Raider (2018); RE4 remake (2023); FF7 Rebirth (2024); Star Wars Outlaws (2024); RE Requiem (2026) | On; Outlaws' Explorer Mode turns it off; SotTR by exploration difficulty; Mirror's Edge Catalyst lets players switch Runner's Vision off | For: no UI; part of the world. Against: the "yellow paint" debate (obvious, overused, immersion-breaking) | [S45][S46][S62][S63][S35][S10][S66][S65] |
| 17. High-contrast accessibility mode | The scene is muted and categories are recoloured. TLOU Part II / Part I High Contrast Display (three settings) mutes the environment and colours allies, enemies, items and interactive objects; a touchpad swipe switches it. God of War Ragnarök: presets plus per-category colours (10 categories, Interact among them) and a swipe toggle. Hogwarts Legacy's High Contrast turns characters blue and objects yellow. Silent Hill 2 (2024): a High Contrast Mode that highlights models. A Subnautica: Below Zero player reports an accessibility option that highlights interactable objects. | Toggle, often in play by a swipe | The Last of Us Part II (2020, PS4), Part I (2022, PS5/PC); God of War Ragnarök (2022); Hogwarts Legacy (2023); Silent Hill 2 (2024); Subnautica: Below Zero (2021, community report) | Accessibility option, off by default | For: the strongest readability; players know where to find it. Against: flattens the art; a mode, not a look. XAG: a high-contrast mode should separate important from unimportant elements at 7:1 | [S40][S41][S42][S53][S77][S78][S3] |
| 18. Sense / vision mode (hold or toggle) | The world desaturates or darkens and usable things glow in reserved colours. Rise of the Tomb Raider's Survival Instinct (from Tomb Raider 2013) fades the world to black and white and lights key objects gold; Batman's detective mode is an X-ray view; Witcher Senses; Eagle Vision; Thief (2014) Focus; Baldur's Gate 3 shows name labels while Left Alt is held; Disco Elysium on Tab; Genshin's Elemental Sight mutes the background and shows interactables white; RE7's psychostimulants show items as dots for a couple of minutes. | While held, toggled or consumed | Batman: Arkham Asylum (2009); Tomb Raider (2013); Thief (2014); The Witcher 3 (2015); RE7 (2017, consumable); Disco Elysium (2019); Genshin Impact (2020); Baldur's Gate 3 (2023) | Core; Thief (2014) can disable Focus as a difficulty modifier | For: the default view stays clean; the player decides. Against: players live in it and miss the art (Rocksteady), it erodes discovery (Game Informer), it was overused (CD Projekt); a critic proposes limiting it to close range and line of sight | [S34][S35][S36][S37][S32][S38][S30][S29][S54][S55][S56][S71][S33] |
| 19. Timed scan pulse | A press sends out a wave; what it reaches stays marked for a few seconds. Horizon Forbidden West's Focus shows handholds for about 3 s (an option keeps them, in orange). AC Unity's Eagle Pulse lasts about 8 s with about 5 s to recharge. AC Valhalla's Odin's Sight marks collectibles with a gold circle plus a spatial sound. Lethal Company's scan labels scrap in sight. | On press | AC Unity (2014); AC Valhalla (2020); Horizon Forbidden West (2022); Lethal Company (2023) | Core; HFW option keeps marks on | For: player-timed and short-lived. Against: radar-like when it passes walls (several do) | [S43][S38][S4][S73] |
| **Non-object cues (brief)** | | | | | | |
| 20. Icon or dot at the object | RE4 remake: small icons that stay faint until you are close. Alien: Isolation: a small white dot plus a button icon when aiming at things in range. Silent Hill 2 (2024): pick-up icons that can be switched off. | Near or aimed | Alien: Isolation (2014); RE4 remake (2023); Silent Hill 2 (2024) | On; SH2's icons toggle | For: the object is untouched. Against: floating UI | [S62][S70][S64] |
| 21. Reticle change | The crosshair changes over something usable: Amnesia's hand icon (a plain dot is the only config alternative); Amnesia: The Bunker added a plain-dot option and a hide-crosshair option; Phasmophobia's reticle changes slightly over items; this game's dot-state glyphs. | Aimed | Amnesia (2010); Phasmophobia (2020); Amnesia: The Bunker (2023) | On; options to simplify | For: the smallest cue. Against: only confirms, never helps find; tiny | [S69][S68][S74] |
| 22. Text label | Name (and value) beside the object: Deus Ex: IW's focused name; Baldur's Gate 3's labels; Lethal Company's name and value; Thimbleweed Park's hover text. | Aimed, held or scanned | as listed | — | For: explicit. Against: reading load, localisation, clutter | [S23][S54][S73][S9] |
| 23. Diegetic marking (light, placement, character behaviour) | Silent Hill 2 (2024): no yellow paint; light and placement let players reason where items are, knocked-over bins point the way, the hero's head turns toward nearby items, and obvious items are paired with hidden ones so it never becomes shelf-searching. CHI 2018 calls these Subtle cues (BioShock's lighting contrast, Doom's off-saturated secret wall, Dragon Age's smoking tower). | Always | BioShock (2007); Silent Hill 2 (2024); RE Requiem (2026); Doom (1993) | On | For: no UI; keeps dread. Against: some players miss things; costs level-art time | [S64][S9][S66] |

---

## 2. Parameters that are documented

Most shipped games publish no widths, colours or timings for their cues; these are the numbers found.

| Parameter | Value | Source |
|---|---|---|
| Highlight fade in and out (frob highlight) | 100 ms default (The Dark Mod) | [S16] |
| Use distances (frob) | default 80 units; props 40; readables 56; doors 40 to 100 (Doom 3 units) | [S16] |
| Off-centre picking | the object nearest the view centre wins; a per-object bias lets it be picked further off-centre (default 1.0) | [S16] |
| Glow render (Source) | flat colour to a buffer, quarter-resolution step, composite only outside the silhouette (stencil); width setting default 10; separate occluded / unoccluded passes | [S12] |
| Prop glow states (L4D2) | off / on use / on look-at / always; max range (0 = unlimited) and min range; colour override | [S13] |
| Item glow colours (L4D2) | separate near and far RGB console variables | [S14] |
| Lifetime of a scan pulse | Horizon Forbidden West Focus about 3 s; AC Unity Eagle Pulse about 8 s, then about 5 s recharge | [S43][S38] |
| Reveal radius | AC Odyssey's Revelation upgradable to 30 m | [S38] |
| Audio scan (not visual) | TLOU Enhanced Listen Mode: range 10 to 30 m, scan time 1 to 5 s | [S40][S41] |
| Consumable sense | RE7 psychostimulants: a couple of minutes | [S71] |
| Contrast minimums | 4.5:1 standard elements; 3:1 large (text 52 px console / 36 px PC at 1080p); 7:1 in a high-contrast mode | [S3] |
| Focus-indicator analogue (web) | area at least a 2 px perimeter; 3:1 change between focused and unfocused pixels | [S7] |
| Flash definition | opposing changes of 10% or more of maximum relative luminance with the darker state below 0.80; at most 3 per second, or the flashing area under 0.006 sr (25% of a 10-degree field, about 341 x 256 px at 1024 x 768) | [S6] |
| Flash failures (Xbox) | more than about 3 per second over about 20% of the screen; prolonged lower-intensity flashing can also fail; high-contrast stripe patterns over about 20% of the screen | [S5] |
| Flicker (GAG) | flashing sequences over 5 s; more than 3 flashes a second over 25% of the screen; any change to or from saturated red | [S2] |
| Outline cost | brute-force sampling reasonable up to about 5-6 px radius; wider outlines use jump flooding | [S18] |
| Highlight count and cost (Roblox) | up to 255 at once; the first visible one carries most of the GPU cost (up to about 1 ms on mobile); cost grows with screen coverage | [S17] |

---

## 3. Design arguments and accessibility guidance

### 3.1 Arguments for and against

- **Augmented-reality outline (DX:HR).** Previews drew complaints about the yellow outline. Eidos Montreal kept it as its preferred
  design, framed as the hero's augmented view, and in April 2011 made object highlighting and objective markers optional: on by
  default on the two easier difficulties, off on the hardest, switchable on any [S21].
- **Vision modes.** Rocksteady's art director said in 2010 that detective vision had been made deliberately too strong, that
  players used it so much they missed the levels, and that the next one would feel more like augmented reality [S36]. An
  A.V. Club essay (2014) calls such modes a crutch for level and AI design that replaces observation with automatic "seeing",
  and suggests limiting highlights to close range and line of sight, with sound or vibration instead of colour codes [S37].
  Game Informer (2015) found Survival Instinct too strong an assist for discovery and asked for a strength slider rather than
  all or nothing [S34]. A CD Projekt quest designer said in 2024 that Witcher Senses felt fresh in 2012 but was overused by the
  end of the game [S33].
- **Yellow paint.** RE4 remake (2023) paints every breakable crate and barrel; a Dread Central editorial calls it a shortcut and
  asks for an on/off option, noting the game's small icons stay faint until you are close [S62]. Coverage reports developers
  tracing such signposts to frustrating playtests [S67]. FF7 Rebirth's director (2024): preferences differ like camera
  settings, so the team aims to offer options [S63]. Silent Hill 2's producer (2024) ruled paint out and listed alternatives:
  light, placement, the hero's head turning toward items, toggleable icons [S64]. Star Wars Outlaws (2024) shipped an Explorer
  Mode that removes the guiding colour; Kotaku warns of aimless wandering without it [S65]. RE Requiem (2026) turned the generic
  tape into in-world seals, labels and cable ties [S66]. The Witcher 4's design lead is reported to blame overuse, not paint
  itself [S67].
- **Mods as votes.** Players remove item glow in Prey (2017) and The Evil Within 2, yellow paint in the RE4 remake, and white
  outlines in Hogwarts Legacy [S48][S49][S67][S53].
- **Signifiers versus affordances.** A Game Developer blog post (2025) argues objects should explain themselves (handles, stairs,
  contrast) and that explicit signifiers can make players feel they are following instructions; use them when nothing else
  works [S10]. A 2025 HCI paper on VR reports that highlighting reduced immersion and so showed it only briefly [S11].
- **Cue strength by input device.** The System Shock 2 remaster is reported to highlight items only when a controller is in use
  [S50]: a precedent for giving pad and touch players (who aim less precisely) a stronger cue than mouse players.
- **Colour meaning.** Mirror's Edge's level designer noted that red usually means danger or stop (she once halted at a red door)
  but kept red for the runner's route [S45]. Here yellow is both the brand accent and the classic hazard colour: it reads as UI.
- **Readability evidence.** Unity's accessibility course found the outline alone was not enough in busy scenes and added
  sparkles; its single yellow failed in warm-lit areas, so it suggests letting players choose the colour [S8]. CHI 2018: emphasised
  cues are normally shown only while the target is visible; L4D2 teammates are the rare exception [S9].

### 3.2 Accessibility guidance

- **Make usable things distinct (GAG, Intermediate, Cognitive and Vision):** consistent differences in style or contrast, or added
  signifiers such as a mouse-over effect, glow or icon [S1].
- **Contrast (XAG 102):** 4.5:1 for standard elements, 3:1 for large ones, 7:1 in a high-contrast mode; outline colours should be
  configurable or contrast with all backgrounds; a high-contrast mode is meant to separate important from unimportant elements,
  not just light from dark [S3].
- **Not colour alone (XAG 103):** colour must never be the only carrier; if colour is primary, let players choose it; pair visual
  cues with audio (Valhalla's Odin's Sight: gold circle plus spatial sound) [S4]. This game's crosshair-state glyph already gives a
  shape channel; a cue colour must not be the only difference.
- **Indicator size (web analogue, WCAG 2.4.13):** at least the area of a 2 px perimeter with a 3:1 change between states [S7].
- **Photosensitivity:** WCAG's flash definition and the 3-per-second rule [S6]; Xbox adds that long, low-intensity flicker and
  high-contrast stripe patterns can fail [S5]; GAG asks to avoid flicker and regular patterns, to test with a Harding-type
  service, and never to label a setting "epilepsy safe" [S2]. A slow (0.5 Hz or less), small-area, eased cue stays far from
  these limits; a fast on/off across many targets, or a large fill switched quickly, does not.
- **Colour blindness:** red/green pairs are the usual failure [S3][S4]; Starfield players also confuse its green and yellow [S52].
- **Choice:** where colour carries meaning, offer presets or free choice (XAG 103, Unity) [S4][S8]; God of War Ragnarök's
  per-category colours plus presets are a working model [S42].

### 3.3 Contrast check for this palette (computed, WCAG relative luminance)

- Paper #F4F1E8 L ≈ 0.880; yellow #F4DF3B L ≈ 0.723; ink #0A0A0A L ≈ 0.003 (ink value from the project palette notes).
- Paper : ink 17.5 : 1; yellow : ink 14.6 : 1; paper : yellow 1.20 : 1.
- Against an assumed lit-wallpaper pixel (L = 0.20): paper 3.7 : 1, yellow 3.1 : 1, ink 4.7 : 1. Against an assumed shadow pixel
  (L = 0.02): paper 13.3 : 1, yellow 11.0 : 1, ink 1.3 : 1. (Background values are assumptions; measure them from captures.)
- So a one-colour light cue can fall below 4.5 : 1 on lit wallpaper and a dark cue vanishes in shadow; a paper line with an ink
  ring keeps at least 4.5 : 1 on one side everywhere. Yellow works best where the world is muted (sense mode) or as a small
  accent, not as a fill next to yellow walls.

---

## 4. First-person horror and exploration practice

- **Quiet defaults.** Amnesia uses no outline: the crosshair becomes a hand over usable objects (a plain dot is the only config
  alternative) [S69]; Amnesia: The Bunker's 2024 patch added a plain-dot option for interactions and a hide-crosshair option
  [S68]. Alien: Isolation shows a small white dot when you aim at things in interaction range, plus a button icon (as described
  by a mod that removes them) [S70]. Phasmophobia's reticle changes slightly over a pickable item [S74]. Silent Hill 2 (2024)
  guides with light, placement and the hero's head turn, keeps icons optional and puts a High Contrast Mode in the options
  [S64][S77]. RE Village marks hidden treasure with glints [S72]; RE4 remake keeps icons faint until close (and paints
  breakables) [S62]; RE Requiem moves the marking into in-world tags [S66]. Metro Exodus's Ranger Hardcore can remove the HUD
  entirely [S76].
- **Strong marking behind a choice or a cost.** RE7's psychostimulants are a consumable that shows items as dots for a couple of
  minutes, and X-ray glasses are a post-game reward [S71]. Dying Light's Survivor Sense finds loot, but on the hardest settings
  only senses danger [S75]. DX:HR's highlight is off by default on its hardest difficulty [S21]; Thief (2014) can switch off
  object highlight and loot glint and disable Focus [S28][S29]. The Last of Us adds High Contrast Display, audio cues for
  interacts and pick-ups, and an audio scan (10 to 30 m) rather than brighter visuals by default [S40][S41].
- **Glows players remove.** Prey (2017), The Evil Within 2 [S48][S49].
- **Not found.** No item-cue details were found for SOMA, Outlast or Dead Space (2008/2023) (Dead Space's accessibility list shows
  no item highlight), and no highlight option for Alan Wake 2 [S79][S80].
- **What this suggests here (our reading, not a source's).** (a) A quiet default tied to aim (lift, rim or a thin line) beside the
  existing glyph and prompt. (b) A faint nearby cue only within line of sight and a short distance, for a few objects at once.
  (c) Strong cues (tint, sense mode) as a setting or accessibility option. (d) Diegetic help in level art (a lamp over the key
  cabinet, a tag on the hook) in the Silent Hill 2 / RE Requiem manner. (e) A hold-to-sense could carry a sound the hunting
  monster hears, turning the assist into a risk; no game was verified doing this.

---

## 5. Shortlist: ten styles to prototype and film

Five highlights (H1-H5) and five outlines (O1-O5). None shows through walls, none flashes, none marks glass.

### 5.0 Rules shared by all ten

- **Mask:** usable objects only; window glass never gets a cue and never enters the cue mask. Screens (TV, terminal): cue the
  casing or bezel, not the screen glass (a lift is invisible on an emissive screen anyway).
- **Depth:** test against opaque scene depth, so a cue shows only where the object is visible. Glass does not occlude: an object
  seen through glass may be cued, the glass itself never.
- **Scope:** aimed = what the aim ray and aim assist select within the 2.4 m reach. Nearby faint = usable, in view, unoccluded,
  within 3.5 m (the current prototype's values, which keep the door key unmarked from the start door), at most 4 objects, nearest first.
  On touch, where tapping replaces aiming, the nearby tier does more of the work.
- **Timing:** fade in 120 ms (ease-out cubic), fade out 180 ms (ease-in) unless stated; never an instant switch. Any repeating
  motion at 0.5 Hz or slower (period 2 s or more), sine or smoothstep curves, small areas only, at most 3 animated cues on screen.
- **Large targets:** when the cued area covers more than 10% of the screen (doors), halve lift, tint and glow strength and use
  fades of 250 ms or more, so a quick crosshair sweep cannot switch a large area on and off (§3.2).
- **Widths:** pixel values are at 1080p; scale by screen height / 1080 (e.g. a 1536 px-high iPad screen ≈ 1.42x, a 1179 px-high
  iPhone screen ≈ 1.09x), round to 0.5 px, minimum 1 px.
- **Palette:** paper #F4F1E8, yellow #F4DF3B, ink #0A0A0A. Hidden in pause, close-ups and caught frames, as the prototype does.
- **Filming:** one look path across the cabinet keys, TV, evacuation plan, terminal and a door, in a dim corner and on lit
  wallpaper, desktop 1080p and iPhone, assist off, as in the existing comparison film.

### Highlights

**H1. Frob lift**
- From: Thief: The Dark Project (1998), where a centred object lights up; Thief: Deadly Shadows (2004) faint glow; Thief (2014)
  object highlight; fade time from The Dark Mod [S25][S26][S28][S16].
- Recipe: aimed object only. In the object's shader, with cue weight k from 0 to 1:
  `colour = lit × (1 + 0.30 k) + albedo × #F4F1E8 × 0.06 k` (the second term makes unlit objects still react). No line, no motion.
  Fade k in 100 ms (ease-out cubic), out 150 ms. Nearby: none.
- Fit: the quietest option, reads as "my attention landed here". Clash: no help finding a key before the crosshair is on it; weak
  on dark keys in shadow and on screens.

**H2. Rim glow**
- From: Half-Life: Alyx (2020) selection glow; the item glows of Prey (2017) and The Evil Within 2 (2017) (rim shading assumed,
  not verified) [S44][S48][S49].
- Recipe: `emission += #F4F1E8 × k × (0.9 × (1 − saturate(N·V))^3 + 0.04)`; aimed k = 1, nearby k = 0.3. The rim reads 2 to 6 px
  wide at 1080p on curved parts; the 0.04 base makes flat faces react a little. No blur pass. Fade 150 ms in, 200 ms out; no pulse.
- Fit: looks like light catching an edge; a per-object shader, so cheap on iPhone; strongest on keys and handles. Clash: flat,
  camera-facing items (evacuation plan, TV front, door leaf) show almost no rim, only the base lift.

**H3. Glint sweep**
- From: Thief (2014) loot glint; BioShock Infinite (2013) glint; Uncharted 4 (2016) treasure glimmer; RE Village (2021) treasure
  glints [S28][S47][S57][S72].
- Recipe: nearby objects that are not aimed: a 45-degree band across the object's on-screen bounds, band width 14% of the
  bounds' diagonal, soft edges over 40% of the band; additive #F4F1E8 at 0.40 peak (0.20 on non-metal). Travel 0.6 s (sine
  in-out), rest 3.4 s: period 4.0 s (0.25 Hz), random phase per object, at most 3 sweeping at once. When aimed, the sweep stops
  and a steady H1 lift at k = 0.5 takes over.
- Fit: metal keys glinting in a dim cabinet is plausible and catches the eye while scanning a room. Clash: a treasure convention;
  a glint on paper (evacuation plan) looks wrong, so weaken or skip it on non-metal.

**H4. Tint fill**
- From: TLOU Part II (2020) / Part I (2022) High Contrast Display; God of War Ragnarök (2022) Interact colour; Gone Home (2013)
  overlay (community description); Roblox Highlight fill [S40][S42][S20][S17].
- Recipe: aimed `colour = lerp(lit, #F4DF3B, 0.30 k)`; nearby `lerp(lit, #F4F1E8, 0.10 k)`. As a High Contrast setting: aimed 0.65,
  nearby 0.35, world saturation × 0.3. Fades 120 / 180 ms; large targets as in §5.0.
- Fit: the most legible on a small iPhone screen and for low vision; the accessibility mode players already know. Clash: a yellow
  object beside yellowish wallpaper loses figure-ground; the tint hides the key's metal; the most "gamey" highlight.

**H5. Hold to sense (line of sight only)**
- From: Tomb Raider (2013) / Rise (2015) Survival Instinct; The Witcher 3 (2015) senses; Thief (2014) Focus; Assassin's Creed
  Eagle Vision; Baldur's Gate 3 (2023) hold Left Alt [S34][S35][S32][S30][S38][S54].
- Recipe: hold SENSE (a key, a pad button, an on-screen button on touch). Ramp in 300 ms (ease-in-out), out 400 ms, no re-entry for
  250 ms after release (so rapid tapping cannot flash the whole screen). World: saturation × 0.15, exposure −0.4 EV, corners
  darkened 30%. Usable things in view, unoccluded, within 6 m: `lerp(lit, #F4DF3B, 0.55)` plus a 2 px #F4F1E8 line; the aimed
  one 0.75 plus the O2 keyline. Nothing behind walls, nothing on glass, 6 m cap. Optional cost (our suggestion): walk speed × 0.5
  while held, or a faint breath the monster can hear.
- Fit: the default view stays clean and dreadful; the player chooses when to check; yellow pops on a greyed world, so the brand
  colour works here. Clash: players may live in the mode (the Batman, Tomb Raider and Witcher lessons); a whole-screen change is
  the most UI-like moment in the set.

### Outlines

**O1. Hairline**
- From: Deus Ex: Human Revolution (2011) thin yellow outline; Dragon Age: Inquisition (2014) loot outline; Hogwarts Legacy (2023)
  white outline [S21][S9][S53].
- Recipe: aimed only. Dilate the depth-tested object mask by 2 px and subtract the mask: a 2.0 px #F4F1E8 line at 90% opacity,
  hard edge with 1 px anti-aliasing, outside the silhouette. Fade 100 / 150 ms. Optional nearby: 1 px at 30%.
- Fit: crisp and quiet, matches the paper UI. Clash: on lit wallpaper paper reaches only about 3-4 : 1 (§3.3); thin lines shimmer
  on keys beyond 2 m, so keep 1.5 px minimum and temporal anti-aliasing.

**O2. Keyline + ink halo (two-tone)**
- From: XAG 102's double-outline guidance (For Honor's black-then-white icon rings) and Eagle Island's outline option, applied to 3D
  objects; this is the current prototype's outline (no shipped 3D game verified) [S3].
- Recipe: aimed: 2 px #F4F1E8 at 100% directly outside the silhouette, then 2 px #0A0A0A at 55% outside that (4 px total), hard
  edges. Nearby: 1 px paper at 35% + 1 px ink at 25%. Fade 100 / 150 ms. Below 24 px object height, drop to 1.5 + 1.5 px.
- Fit: contrast holds everywhere (paper : ink 17.5 : 1; the ink ring carries lit walls, the paper line carries shadow). Clash: the
  most sticker-like line; 4 px looks heavy on small keys at distance.

**O3. Soft halo**
- From: Left 4 Dead (2008) / Left 4 Dead 2 (2009) item glow and the Source glow method; Thief: Deadly Shadows (2004) faint glow;
  Witcher Senses glows [S12][S15][S26][S32].
- Recipe: draw usable objects' visible pixels in flat colour into a quarter-resolution buffer; separable Gaussian blur, radius 4
  texels at quarter resolution (about 16 px at 1080p, sigma about 5 px); composite additively only outside the full-resolution
  silhouette. Colour #F4F1E8; peak alpha 0.55 aimed, 0.18 nearby. Fade 150 ms in, 250 ms out. Optional separate take "breathing":
  aimed alpha 0.40 to 0.55, sine, period 2.4 s (0.42 Hz), small area.
- Fit: soft light suits dim rooms and reads as glow rather than a drawn line. Clash: the halo spills onto the wall around keys
  (reads as lit wallpaper); L4D's multiplayer look; one extra blur pass on iPhone.

**O4. Corner brackets**
- From: Deus Ex: Invisible War (2003) focus brackets and name; Deus Ex (2000) corner brackets (players' recollection); Lethal
  Company (2023) scan labels [S23][S24][S73].
- Recipe: aimed only, screen space. Project the object's collider bounds, pad 6 px; four L-shaped corners; arm length 25% of the
  shorter side, clamped 8 to 20 px; stroke 2 px #F4F1E8 with a 1 px #0A0A0A outer edge at 60%. In: 120 ms, scale 1.15 to 1.00 with
  alpha 0 to 1 (ease-out cubic); out: 100 ms alpha. No idle motion. Doors: no brackets (bounds too big), prompt only. Variant (an
  adaptation, not from a game): arms drawn as 2 x 2 px dots at 3 px pitch, echoing the phone's dot-matrix screen.
- Fit: size-independent, so a 40 px key reads; matches the crosshair-state UI and can carry the phone's look. Clash: the most
  HUD-like style; box corners sit oddly on long or thin objects.

**O5. Distance-staged outline**
- From: The Witcher 3 (2015) door edges lit as you come close; Thief (2014) highlight when near and facing; Fragments of Him (2016)
  state colours; L4D2 near and far item colours [S9][S60][S14].
- Recipe: stage A (in view, unoccluded, 3.5 m or less): 1 px #F4F1E8 at 20%. Stage B (within 2.4 m reach and within 35 degrees of
  the view centre, not aimed): 1.5 px at 45%. Stage C (aimed): the O2 keyline. Cross-fade 200 ms between stages; ±0.2 m distance
  hysteresis; stages A and B limited to the 4 nearest objects.
- Fit: one system for discovery (faint) and confirmation (strong), the prototype's aimed / nearby split with a middle step.
  Clash: busiest at the key cabinet (many keys staged at once); a larger stage-A radius would mark the door key too early.

Not shortlisted but usable alongside any of them: diegetic help in the level (a lamp over the key cabinet, yellow tags on the
hooks, RE Requiem style) and an audio or haptic confirm when a usable thing is aimed (XAG 103) [S66][S4].

Relative HUD-ness, quietest first (our judgement): H1 lift, H2 rim, H3 glint, O3 halo, O1 hairline, O5 staged, O2 keyline, H4 tint,
O4 brackets, H5 sense mode (strongest, but only while held).

---

## 6. Not verified, gaps

- No shipped game was found publishing outline widths, glow radii or pulse periods; the recipes' numbers are proposals built from
  the documented values in §2 and the guidelines.
- Not verified at all: SOMA, Outlast, Firewatch, What Remains of Edith Finch, Life is Strange, Control, Fortnite, Destiny 2, Zelda
  (Breath of the Wild, Tears of the Kingdom), Luigi's Mansion 3, Payday 2, God of War (2018), Uncharted 4's accessibility modes,
  Deus Ex: Mankind Divided's option, System Shock (2023), Divinity: Original Sin 2, Cyberpunk 2077's scanner colours, Fallout 4,
  RE2 / RE3 remake item glints, Dead Space (2008) item cues, Batman's detective-mode colours.
- Community or search-summary only (treat as likely, not proven): Deus Ex (2000) corner brackets; L4D2's default white item aura;
  Thief: Deadly Shadows' aqua glow; Hitman's item colours; Gone Home's overlay; Alien: Isolation's dot; Hogwarts Legacy's outlines
  and high-contrast colours; Silent Hill 2's High Contrast Mode; Starfield's colours; BioShock Infinite's glint toggle; Prey's and
  The Evil Within 2's glows; Skyrim has no built-in highlight (inferred from mods that add one) [S61].
- A search summary claimed a Resident Evil "sweeping shine"; the forum thread it came from does not say that, so it is not used.
  An itch.io comment first attributed to System Shock turned out to be about a Fallout 2 remake; only its Deus Ex recollection is used.
- The Valve Developer Community, PC Gamer, GamesRadar, Medium, ModDB and some Nexus pages refused or truncated the fetch; their
  facts here rest on search summaries as marked.
- Local context read (not web): 交互设计's working notes for the prototype (reach and nearby distances) and its earlier
  interactable notes; the ink value #0A0A0A from the palette line in
  `../settings_motion/understand/code.md`.

---

## 7. Sources

In `SOURCES.md` (same folder), numbered as cited here.
