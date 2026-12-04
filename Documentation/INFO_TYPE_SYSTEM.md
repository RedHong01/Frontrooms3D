# Info type system (平面视觉 · 信息设计)

Owner: 平面视觉 · 信息设计, since the split of 2026-10-15 (`GRAPHIC_VISUAL_SPLIT.md`).

Red's principle: the P1 deck styles are the base, and each medium derives its own system from them. A derived system is improved for its purpose but stays in one design language. Prints / Presentations owns the base. This file is the Info derivative: HUD, game UI, terminal, signage, and on-screen tables and forms.

Figma: file `0tCbAiVUlrPId3RWd9LRif`, page `2099:76`, section **FRONTROOMS · INFO TYPE SYSTEM** `3189:8187` (x 11009, y 31660).
- IT00 `3195:7137`: the style specimen.
- IT01 `3190:7117`: SD04 re-set in the Info styles, the reference sheet.
- Component set **Info / Status tag** `3189:8204`.

## 1. Sheets and tables (Letter landscape review sheets, on-screen tables, forms)

Derived from the playtest form (`2946:7087`), which derived it from the deck. Units are pt; 1 pt = 1 px in Figma.

### 1.1 Styles (local text styles in the file)

| Style | Setting | Use · colour |
|---|---|---|
| Info / Sheet / Running head | IBM Plex Mono 8/10, caps | Header meta only. Ink |
| Info / Sheet / Label | Bayon 11/12, +3 %, caps | Group label over the title. Ink |
| Info / Sheet / Title | Bayon 32/32, −1 % | One line per sheet. Ink |
| Info / Sheet / Ghost numeral | Bayon 120/104, −1 % | The group number, under the logo. #F0F0F0 |
| Info / Sheet / Intro | Source Serif 4 10/14, −1 % | Two lines at most, measure 432 (x 36–468). #4A4A4A |
| Info / Sheet / Footer | IBM Plex Mono 7.5/10 | Key definitions, sentence case. #4A4A4A |
| Info / Table / Column head | IBM Plex Mono 7/9, caps | Over a 0.75 pt ink head rule. Ink |
| Info / Table / ID | IBM Plex Mono 8/14 | Row IDs and figures. #4A4A4A |
| Info / Table / Row head | Source Serif 4 SemiBold 11/14, −1 % | The name column. Ink |
| Info / Table / Cell | Source Serif 4 11/14, −1 % | Cells. A closed decision (Decided, None, Later) is #8A8A8A |
| Info / Table / Cell small | Source Serif 4 9.5/14, −1 % | Secondary cells (Owner · Needs). #4A4A4A |
| Info / Table / Tag | IBM Plex Mono 7/8, caps | Status tags, 56 × 12, text inset 5 pt |
| Info / Wall / Title | Bayon 120/104, −1 % | A0 wall sheets only (§1.4). Ink |

Colours: ink #0A0A0A, grey #4A4A4A, closed #8A8A8A, zebra #F4F4F3, soft rule #C4C4C4, ghost #F0F0F0, decision yellow #F4DF3B.

**Black (Red, 2026-10-15, all chats):** Figma and screen work use plain RGB black only (ink #0A0A0A). No rich-black or CMYK swatches, and no converting frames. Rich black (C60 M40 Y40 K100) exists only in the InDesign CMYK print files. See `research/print_reference/PRINT_FORM_SYSTEM.md` §10.

### 1.2 Layout rules

- **Page:** 792 × 612, side margins 36, text measure 720. The header band, the logo badge and the ghost numeral stay as the playtest form has them (the base belongs to Prints).
- **Columns (SD tables):** starts at x 36 / 64 / 188 / 256 / 474 / 592. Every gutter is 12 pt: text widths are ID 20, System 112, Status 56, What it does 206, Owner · Needs 100, Your decision 164.
- **Rows:** one 14 pt grid. Every column's first baseline sits at row top + 16:
  - text top = row + 5 for Cell and Row head;
  - row + 5.5 for Cell small;
  - row + 6 for ID;
  - the tag box sits at row + 6, centred on the cap band.
  - Row height is 38 for up to two lines and 10 + 14 × lines above that, so three lines are always 52.
- **Zebra:** every second row #F4F4F3. The bands, the head rule and the end rule hang 6 pt outside the text (x 30, w 732); the text stays on the 36 margin.
- **Status tags: three classes, one look each.** The word gives the exact state.

| Class | States | Look |
|---|---|---|
| In the game | LIVE, PART | ink fill, paper text |
| Built, not in play | BUILD, CLONE, OFF | white, 1 pt ink outline, ink text |
| Not built | DESIGN, OPTION, NONE | no fill, 0.75 pt dashed #4A4A4A outline (2/2), grey text |

- **Your decision:** the decision cell is filled with the yellow (x 586–762, from the text top − 1 to the text bottom + 1), with ink text. It is the same yellow as the "N DECISIONS FOR YOU" tags. A closed decision has no fill and grey text. There is no thin yellow bar.
- **Footer key:** drawn, never written out. A 0.75 pt ink rule at y 566, then two rows at y 573 and 589: the real tags, each followed by its definition in Info / Sheet / Footer; then the yellow swatch "your decision" and a grey "Decided" sample, "closed decision".
- **Numbering and voice:** one ID per sheet. The header reads `SD04 · Sheet 5 of 9 · <date>`, right-aligned to x 640; the ghost numeral shows the same group. A sheet addressed to Red says "you" ("5 decisions for you", "Your decision").

### 1.3 Tools

- `~/FrontRoomsVisualWork/info_type/sd_restyle.js` applies §1.2 to the SD01–SD08 table sheets in one `use_figma` call. It re-flows rows on the 14 pt grid, is re-runnable, and skips any frame that already holds Info tags. It was tested on copies of SD01, SD03 and SD06 on 2026-10-15. It does not handle SD00 (the map).

### 1.4 Large format: the A0 wall sheet (added 2026-10-15)

Red rejected the Letter sheets as still "像ppt" and asked for "真的大画幅的细密网格的信息设计". 系统设计 rebuilt the system design table as one A0 sheet (frame `3234:7322`).

The large-format profile keeps every Info style at its **absolute** size; nothing is scaled up. A0 adds navigation levels above the Letter ones, and a wider seam between zones.

**Page and grid**
- **Size:** A0 landscape, 3370 × 2384 pt (1189 × 841 mm). 1 pt = 1 px, read at 100 % or printed 1:1.
- **Margin:** 48 pt (17 mm).
- **Columns:** 24, with 12 pt gutters (column about 124.9 pt). Baseline 14 pt. Both are set as layout grids on the frame.
- **Spine:** the left block (cols 1–13) and the right block are separated by one empty column.
  - The right block runs cols 15–24.
  - A 0.5 pt ink hairline runs down the spine's centre, from the header rule to the footer rule.
  - Zones never meet across a single 12 pt gutter.
- **Zone spacing:** 2 baseline units (28 pt) of white above every zone head; zone tops sit on the baseline grid.

**Size ladder**

| Level | Style | Use |
|---|---|---|
| Sheet | **Info / Wall / Title**, Bayon 120/104, −1 % | The sheet title, once, top left. Ink |
| Zone | Info / Sheet / Title, Bayon 32/32 | Zone letter + name (`A  System map`). The letters A–H are safe in Bayon |
| Zone question | Info / Table / Cell, 11/14, #4A4A4A | The one question the zone answers, on the zone head's baseline row, measure ≤ 6 columns |
| Group | Info / Sheet / Label, Bayon 11/12, caps | The group name only. Group numbers go in Info / Table / ID (Plex Mono), because Bayon draws 0 and 1 as O and I |
| Cells, IDs, tags, meta | Letter Info styles at their own sizes | Unchanged |

**Rules and arrows**
- Hairlines: 0.5 pt for table-internal rules and the spine; 0.75 pt ink for head rules and zone rules.
- Arrows: 0.75 pt ink across groups and 0.5 pt #8A8A8A inside a group, ARROW_LINES heads.
- Arrows are routed orthogonally in gutters and never cross a card. If a network is too dense for that, it becomes a matrix (DSM): a grid of 10 pt cells, with dots where a row needs a column.

**Labels on diagrams** (state machines, lanes):
- Use Info / Table / Tag (Plex Mono 7/8 caps), on one line, on a paper knockout that interrupts the line.
- Widen the gap rather than wrap the label.
- On fills: ink text on fills lighter than #B0B0B0, paper text on fills of #4A4A4A or darker. **No text on mid greys.**
- A lane ramp therefore uses #EEEEEE / #C4C4C4 (ink text) and #4A4A4A / #0A0A0A (paper text).
- An axis always names its unit.

**Key:** drawn once, in the header band next to the title (top right), with real tags and swatches. Never repeated as a sentence.

**Numbers:** any numeral in a display role (step numbers, group numbers) is set in Plex Mono or Courier Prime, never Bayon.

### 1.5 Screen profile: the System Atlas (added 2026-10-15)

Red, 2026-10-15, on the A0 sheet: "比之前好很多但是目前的readability不是特别好", and the system visualization moved to 信息设计. 系统设计 keeps the data (`system_design/systems.json`, `views.json`); every visual of it is built here, from the files, never typed by hand.

**What it is:** an interactive page, **System Atlas**, https://claude.ai/artifact/FEPpCB6X8syv17wWXE1P3y (private to Red until shared). The A0 sheet (rev 2, `3239:126`) is no longer the live view; it stays as it is unless Red asks for a print version.

**Why a page and not a bigger poster** (checked in VL289 / VL290):
- At zoom-to-fit on a 1440 × 1080 screen the A0 sheet renders its 11 pt cells at 4.4 px and its tags at 2.8 px. At 100 % the same screen shows 19 % of the sheet. Overview and detail never meet at one zoom.
- One sheet answered nine questions with no reading path; the same 52 systems appeared three times, matched by eye.
- The page answers one question per view, links the views (pick a system once, it lights up everywhere), and puts Red's decisions first.

**Build and update**
- Source: `~/FrontRoomsVisualWork/info_type/atlas/atlas_template.html` (form) + `build.py` (inlines the JSON, lints it, writes `out/system_atlas.html` and a preview `out/index.html`).
- Preview: launch config `system-atlas` (port 8796, course-folder `.claude/launch.json`). Shots: `shoot.sh <name> <w> <h> [dark] [hash]` (headless Chrome, 2×, own profile); phone shots go through `out/phone.html` (a 406 px iframe: headless Chrome will not open a window that narrow).
- Publish: copy `out/system_atlas.html` to the session scratchpad as `system_atlas.html` and publish that path; after a reboot (the scratchpad is wiped), publish with the artifact URL instead.
- Protocol: 系统设计 edits the JSON, bumps `updated` and tells 信息设计; 信息设计 runs `build.py`, reads the lint, checks 1440 light / dark and 406, republishes, and logs a VL row only when the form changes.

**Views, in reading order** (each answers one question)

| Section | Question | Form |
|---|---|---|
| Your decisions | What do I decide, in what order? | 7-step strip (status bar + counts per step), then one card per open decision under its landing step: C-tag, question, suggested answer, the system, how many systems depend on it (transitive); then the decided list, newest first (A-tags) |
| The eight groups | How far along is each group, and what is in it? | 8 cards on the position hints (4 × 2 → 2 → 1 column); stacked status bar; system rows with decision tags; relation tags on demand; group × group link counts |
| Who needs whom | Every dependency at once | 52 × 52 matrix, row needs column, 15 px cells, group blocks, hover ruler, selected row and column ringed |
| Ledger | Every system in one list | sortable, searchable table; filters by status class, group, with an open decision |
| Mechanics | How the Relay and the player meet | encounter lanes on one time axis, with one line per lane on what its tone counts; Relay states (escalation down the left, the way back up the right); who knows what (layers + flows); what each action costs (noise ladder) |
| Terms | What do the words mean? | the glossary, one card per term |

**Type at screen sizes** (Info faces; nothing below 11 px)

| Role | Setting |
|---|---|
| Page title | Bayon 52–88 px (clamp), line 0.9 |
| Section | Bayon 36 / 36 |
| Card, panel, group heads | Bayon 23–27 |
| Running text | Source Serif 4 16 / 24; lede 20 / 28; section questions 18 / 25 |
| Decision question | Source Serif 4 SemiBold 18 / 23 |
| IDs, counts, labels, axes | IBM Plex Mono 11–13, caps labels +6–8 % |
| Tags (decisions, relations) | IBM Plex Mono Medium 11 |

**Colour** (tokens; the dark theme redefines every one)
- Light: page #F4F4F3, panels #FFFFFF, ink #0A0A0A, grey #4A4A4A, quiet #6E6E6E, rule #C4C4C4, hairline #E4E4E2. The print "closed" grey #8A8A8A is 3.45:1 on white, too weak for small screen text, so the screen's quiet grey is #6E6E6E (5.1:1).
- Dark: page #0A0A0A, panels #151514, ink #F4F4F3, grey #BDBDBA, quiet #8E8E8B (5.6:1), rule #3A3A38.
- Yellow #F4DF3B means an open decision for Red and nothing else; an answered one takes an outlined grey tag. Selection is an ink ring; hover is a tint.

**Encoding**
- Status: one mark per class everywhere, marks and bars alike: ink fill = in the game, ink ring = built, dashed = not built. The exact state is a word in the ledger and the detail, never the only signal.
- Relations: on demand, as tags on the rows themselves: `→ B2` (B2 needs it), `B2 →` (it needs B2), `⇄ B2` (both). **No lines across cards:** in the first build, lines with a paper casing erased letters under them, and short hops became hooks.
- Lanes: tone = intensity 0–3 on #EEEEEE / #C4C4C4 (ink text) and #4A4A4A / #0A0A0A (paper text), mirrored in dark. A label that does not fit drops below the lane on a leader; on a narrow screen the timeline keeps its 1100 px width, scrolls inside its panel, opens where the first non-calm segment starts, and labels slide to the visible edge (a label that cannot fit hides; no fragments).
- Noise ladder: bar = metres of walking path on one 0–60 m scale; ink = also raises Attention, grey = only the Relay hears it, arrow = calls the Relay outright. The cell text stays beside the bar.
- Digits never go in Bayon: the page sets any digit on a display line in Plex Mono.
- **Words:** "call" is the game's term (the director sending the Relay, as the glossary defines it). Red's open items are **decisions** on the page; their C ids stay. The idiom "your call" is never marked as the term.
- **Terms in place:** a glossary term's first use in each view is a button with a dotted underline; hover or focus shows the definition (360 px card, kept inside the screen), a click or tap pins it, Esc or an outside click closes it. The Terms section lists them all.
- **A suggestion is the answer, not the argument:** the card shows `recommendation`; reasoning goes in `rationale` and folds under a "Why" toggle (the drawer shows it in full). A recommendation over 120 characters without a rationale is split at its first sentence, and the lint notes it (C10, data 2026-10-15d).
- **Noise cells are data** (since 2026-10-15c): bar = `noise_m`; ink = `attention` > 0, grey = `relay_only` or 0, arrow at the bar's end = `calls_relay`; `noise_m_by_tier` draws an outline to the highest tier; `note` sits under the cell text.

**Layout:** content max 1360, gutters 24 (16 on phones), a sticky bar with the sections and the key. The page body never scrolls sideways; only the matrix, the ledger (≥ 1040), the Relay states (564) and the timeline (≥ 1100) scroll, each inside its own panel.

**Fields from 系统设计:** all four delivered in data 2026-10-15c (segment intensity + per-lane `intensity_note`; structured noise cells; a 10-term `glossary`; decisions with `status` open | answered, `answer`, `date`). Checked in VL291. C10 was reworded by 系统设计 (data 22z9).

**Shots (pitfalls):** headless Chrome paints nothing below ~16k device px (a 1440 × 13300 window at 2× came out blank under the ledger) and nothing after a scroll before capture. Shoot regions through demo copies (`out/demo_*.html`, never published) that pull the content up with a negative top margin and, if needed, pin a definition.

## 2. HUD (current values; owner of motion and keys: see `research/ui_key_icon/lock_motion/README.md`)

| Element | Desktop (1080p px) | Phone (touch ramp, pt) |
|---|---|---|
| Prompt line 1 | Bayon 20, paper, baseline 591 | Bayon 17, baseline 239 |
| Prompt line 2 | IBM Plex Mono 13, paper, baseline 614 | IBM Plex Mono 11, baseline 259 |
| HUD numbers (key tag) | Courier Prime Bold 25 | Courier Prime Bold 21 (Touch / Phone / Key numeral) |
| Room name | Source Serif (game: Source Serif 4, opsz 20) | Touch / Phone / Zone, Source Serif 4 26/26 |

Rules:
- **No dark cards.** Legibility comes from a 1 px ink keyline, #141414 at 85 %: Unity `Outline` on text (distance 1, × the touch scale on phone), and an ink copy 1 px larger behind every paper part of a sprite, in one 85 % group.
- **Motion comes out of an element already on screen** (the crosshair dot) and goes back into it. It is never an overlay.
- **No translucent ink or surfaces in in-game UI.** Unity blends UI alpha in linear light. Figma equivalents measured over game scenes: 90 % → 77 %, 75 % → 58 %, 97 % → 85 %.
- Unity legacy Text needs whole-number sizes.
- Bayon has no `·`; set it in IBM Plex Mono. Bayon draws 1 and 0 as I and O, so numbers go in Courier Prime or Plex Mono.

## 3. Terminal (decided 2026-10-30; built, switched off)

- **Interaction (C19, Red 10-30 in 游戏视觉's chat):** the era's own: a DOS text-mode in-house program with IBM CUA keys and a lightbar menu, VGA text 80 × 25. Spec `research/computer_ui/41_c19_period_interaction.md`.
- **Face (C20):** our own 8 × 16 bitmap face, 109 glyphs, drawn by 平面视觉 (`TerminalFace.png`, `Tools/terminal_face/face_c20.py`).
- **Active area 0.276 × 0.207 m** (Red's CRT-border pick, 10-22 21:23, VL429 `3640:7746`; was 0.253 × 0.19). 系统设计's `20_design.md` §2.3/§8.3 has the glance-reach maths: reach grows about ×1.09 far out and ×1.11 at phone range.
- **Time and dates:** the header clock is live (`h:MM AM`). Every date follows 叙事's live-calendar rule (`research/station/01_research.md` §5): past dates roll back into 1989; future dates print no year.
- **Superseded:** this line's G0 mocks (640 × 480, 40 × 15 cells of 16 × 32, a pager; Figma `3218:7277`, `W/info_type/terminal/`) are history and won't be re-rendered.
- Not the glow-ink yellow-green: one colour keeps one meaning.

## 4. Signage

- **EXIT:** geometry lettering, not a font; colour approved 2026-10-15 on exit_sign_fix1 (`GRAPHIC_VISUAL_TASKS.md` §3f).
- **Stairwell (C22) and first room:** stencil floor tokens and two-ply engraved plates in Heros Bold, from `W/info_type/stair_signs/stair_signs.swift` (SPEC v1.2, VL371). The first room's BUSINESS HOURS plate is 18 × 6 in (Red 10-22 15:33); its desk front carries SECURITY in brushed-aluminium letters (`out/first_room/`, README).
- **Placard legends:** constants in `placard.swift`.
- **Alarm family** (fire red #B01E18, legend #EEE9DE; red means ALARM and nothing else): the ALARM ZONE card (10 × 6 in, lit, Heros Bold 42.9 mm, two lines) and the C16 alarm door placard (15 × 3 in screen-printed aluminium, not lit, `ALARM WILL SOUND` in Heros Bold Condensed 27.45 mm +0.04 em, a printed keyline 1/16 in at 1/8 in). Both from `stair_signs.swift`; hand-offs in `research/info_type/ALARM_ZONE_CARD_README.md`. Reading distances use one model for every sign: 691 px per metre at 1 m at the screen's centre (1080p, vFOV 76), 18.6′ reads, phone × 0.45 (`W/info_type/stair_signs/placard_read.py`).
- **Waiting station print** (BS4 hero kits, 2026-11-04; `research/info_type/WAITING_STATION_PRINT_README.md`):
  - The NO SMOKING plate, 10 x 3 in engraved two-ply. It takes the station key plate's colourway (#E2DDCF letters in a #2B2925 cap) and is set in Heros Bold Condensed, 1 in, +0.02 em, 12 mm clear of its screws. Long Latin phrases go to two rows (VL501).
  - The rack's four 1989 magazine covers: FLOORPLATE, TRI-COUNTY BUSINESS, WEEKENDS, KEYSTROKE. They use the period type kit, with Playfair Display Black where a Didone must survive 2.4 px/mm. The mastheads stay English; the lines follow the language (VL502).
- **World text** (Red 11-03, research/narrative/95: the signs follow the language, the building stays a US office of 1990). One sign face per script:
  - zh-Hans: Noto Sans SC Bold (the HUD's own, OFL), agreed with 平面视觉 (`research/localization/WORLD_TYPE.md` §2). zh-Hant, ja and ko take their Noto Sans Bold, from the full localization sources. Latin languages keep Heros, with Heros Bold Condensed as the narrower step.
  - ru takes Roboto Condensed Bold, then 85 %, until PT Sans Bold / Narrow Bold is downloaded (Red's OK, asked by 平面视觉).
  - The shared CJK rules (平面视觉 `research/localization/WORLD_TYPE.md` §3): the body is the English cap / 0.70 (the ideograph stands about 1.29 x the cap), with no tracking and 1.3 em line pitch. A row that does not fit is set at 85 % width (长体); a smaller size is the last resort.
  - Glyphs come from the cmap. Tokens (0, B1, A) stay.
  - Details: `research/info_type/STAIR_SIGNS_SPEC.md` §10, VL494.

## 5. Phone screen (decided 2026-12-03; reference renderer only, not in Unity yet)

Full spec: `research/info_type/PHONE_SCREEN_SPEC.md`. It covers the grid, layers, type, every screen in dots, the map language, states and timings, settings and assets. Checks: VL513 (looks), VL514 (every state in A and B), VL515 (views, 100 % and 200 %, zh-Hans), VL516 (type sheet), VL517 (ten languages), VL518 (double type, ten languages), VL519 (the faces hold every character the phone can show), VL520 (the map keys on touch), VL521 (the docked bars; long Latin runs in CJK text), VL522 (the strip as the held phone's shader samples it), VL523 (a cell's mark under a room's row; the Notes toast), VL524 (the reference in the game's order: window ends, a room's stamps; VL523 counted again).

- **Medium.** The handset's own backlit dot-matrix LCD, under a 1990 annunciator strip. The strip holds 8 battery bars, a 7-segment MM-DD-YY date and the NO SVC legend.
- **Two looks (Red 12-03).** A, dark dots `#0B2428` on the blue-green EL field `#7ECEBE` (8.83 : 1), in a lit room. B, lit dots `#70E2CA` on `#06100F` (12.3 : 1; 11.1 : 1 against its off-dots, 6 % toward the dots), when the room's lamps are off (`FrontRoomsPhone.RoomDark`).
  - B follows the lamps' modes (Dead/Off), never their levels, so it cannot show the Relay (rule 11).
  - The colours mean only the phone.
- **Face.** VISITOR, this line's dot face from the terminal's C20 hand: 234 glyphs, Latin and Cyrillic, every character the phone can show in the six Latin and Cyrillic languages (spec §5.5).
  - Cell 6 × 12; body 9 dots (cap 7 + descender 2); line pitch 14 (1.56 × the body).
  - One grid on every platform: 144 × 192 dots (0.2917 mm a dot on 游戏视觉's 42 × 56 mm panel).
  - One dot = PHONE TEXT SIZE × 18 px at 1080p / 9 (P 2 at 100 %, P 4 at 200 %); on handhelds 0.18 in / 9, capped by the height the panel may take (about 0.10 in on an iPhone in landscape).
  - Double type (交互设计's option C, not decided; spec §3.4, §9): past that cap the letters double, 12 × 24 cells, 0.20 in on an iPhone, 11 columns and 5 lines. Checked in ten languages; long words break at soft hyphens.
- **CJK.** Double-density half-dots with each language's own period 16-dot bitmap face: Unifont 17 (zh-Hans, zh-Hant), Shinonome 16 (ja), Neodgm (ko).
- **Character set (12-04).** Each face is baked from everything the phone can show: the language tables, the terminals' OFFICE MEMO sets it files as documents, and the drill's day and month names. A changed source needs a rebake, or its new characters draw as `?`.
- **Map keys on touch (12-04).** The four stamps and zoom − + take one 24-dot column each, so a key is about 40 pt wide on an iPhone; desktop and pad keep the 13-dot pitch (spec §6.2, VL520).
- **The strip on the held phone (12-04).** It is composed at 12 px a dot and drawn at 1.3 to 5.3, so the shader takes each pixel as a 4 × 4 box of taps: one tex2D leaves the date soft at 720p and 1080p (spec §10.2, VL522).
- **A room's row gives way (12-04).** A tried lock or the plan's stair stays on its cell and shows whole: where a room's row would cover it, the row moves by half cells inside its room (spec §7.4, VL523).
- **The toast covers what USE acted on (12-04).** In Notes as in Documents, STAND STILL TO READ covers the item acted on and grows over whole lines and whole items, so none is left cut (spec §6.6, VL523).
- **Long words in double type (12-04).** Red picked C for an iPhone past the fit. A word longer than its line breaks at the marks of 叙事设计's phone-only list (`Assets/Resources/Phone/PhoneHyphens.txt`, 97 §3.5), never at marks in the tables: the TEXT panel and the terminal would draw them. Checked against every string the phone shows: no forced break in ten languages (spec §3.4).
- **The reference draws in the game's order (12-04).** Where a window meets another edge the ink wins, so a wall closes the window's end. A room's stamps stand in the palette's order, door, key, note, ?, and the rooms with stamps line up south to north, then west to east (spec §7.2, §7.4, VL524).
- **Ten languages.** The phone's words come from the game's language tables (叙事设计's signed phone words, 97 §3). Soft keys fall back to words alone; the NO SVC legend is narrowed or stacked per market.
- **Assets.** Packaged for 交互设计 to land in `Assets/Resources/Phone/` (`W/apply/phone_screen_assets.sh`): the face, the four CJK faces, the icons, the strip's parts and legends, and `Phone.json` with the numbers. 游戏视觉's `FrontRooms/PhoneDots` shades the dot mask (spec §10).
- **Rules shared with the rest of the Info system.** Labels in caps; running text in sentence case. A `·` separator never starts a line. Header fields hang their values. One colour, one meaning.

## 6. Log

- 2026-12-04 14:44: §5 Red's C for A77 recorded; the soft hyphens live in 叙事设计's phone-only list (`PhoneHyphens.txt`, 交互设计's 14:35 choice, agreed here), which the reference applies before `split_long`; checked against every string the phone shows, and VL518 unchanged pixel for pixel (spec §0, §3.4).
- 2026-12-04 13:17: §5 the rooms with stamps in the game's order too, south to north, then west to east (spec §7.4, §0; 交互设计's 13:13).
- 2026-12-04 11:42: §5 交互设计's port of VL523 taken: the reference now draws window ends and a room's stamps in the game's order, and VL523's counts equal the port's (VL524, spec §0).
- 2026-12-04 09:30: §5 交互设计's two choices answered: a room's row gives way to what stands on a cell, and the toast covers the item USE acted on, over whole lines and whole items (VL523, spec §0).
- 2026-12-04 06:31: §5 the strip on the held phone: a 4 × 4 box asked of 游戏视觉 for PhoneDots instead of one tex2D (VL522), on their 05:48 correction; the reference's strip layout no longer moves with P (spec §0, §10).
- 2026-12-04 06:11: §5 交互设计's review answered: the map keys on touch at a 24-dot pitch (VL520), the docked bars clear of the outline and long Latin runs in CJK text (VL521), a CJK dot floor on desktop, key hints off the glass (spec §0).
- 2026-12-04 04:42: §5 the faces rebaked with every character the phone can show (VL519, spec §5.5), on 交互设计's 04:20 ask; the package is regenerated.
- 2026-12-04 00:5x: §5 double type for PHONE TEXT SIZE past the fit (VL518); the decision is 系统设计's (spec §9).
- 2026-12-03 23:4x: §5 assets packaged for 交互设计 (`phone_screen_assets`), B's off-dots toward the dots, the face complete over the tables, ja really in Shinonome (a reader fix).
- 2026-12-03 23:1x: §5 one fixed grid (144 × 192), each CJK language its own face, ten languages (VL516, VL517).
- 2026-12-03: §5 phone screen added (`research/info_type/PHONE_SCREEN_SPEC.md`, VL513–VL515); Log renumbered to §6.
- 2026-11-04: §4 waiting station print: the NO SMOKING plate and the four magazine covers, ten languages each (VL501, VL502).
- 2026-11-03: §4 world text (zh-Hans signs, VL494).
- 2026-11-03: §4 alarm family: the C16 alarm door placard (VL485, VL486); the ALARM ZONE card's reading distances corrected to the screen-centre scale.
- 2026-10-31: §3 rewritten for the decided terminal (C19 DOS text mode with a CUA lightbar, C20 own 8 × 16 face); the G0 mocks are superseded.
- 2026-10-22 21:26: §3 terminal active area 0.276 × 0.207 m (Red 21:23, VL429).
- 2026-10-22: one word for Red's open items, "decision", everywhere in §1 (the swatch is now "decision yellow", same #F4DF3B), and in IT00/IT01 in Figma (3190:7123, 3190:7133, 3190:7267, 3190:7269, 3195:7202; the footer key row moved 18 pt right). "Call" is kept only for the director sending the Relay.
- 2026-10-22: §3 terminal (G0 done; live clock and computed dates; C19/C20 open) and §4 signage (EXIT colour approved 10-15; stair and first-room signs).
- 2026-10-15: §1.5 updated for data 2026-10-15c: decisions (not calls), terms in place, decided list, noise cells as data; VL291.
- 2026-10-15: §1.5 screen profile: the System Atlas (interactive page from 系统设计's JSON), after Red's readability note on the A0 sheet; checks VL289–290.
- 2026-10-15: §1.4 large format (A0) added from the audit of 系统设计's A0 sheet `3234:7322`; new style Info / Wall / Title.
- 2026-10-15: §1 created from the audit of 系统设计's SD00–SD08 sheets (`3171:7042`): 12 local styles, the Info / Status tag set, the IT00 and IT01 sheets, and the restyle script.
