# Localization: which languages, what translates, how, and the Settings language row

Line 设置菜单与画质预设, 2026-10-30. Research and proposal only: nothing is built. Sources by number are in `SOURCES.md`. Working tools and the raw string list are outside the repo, in `~/FrontRoomsInteractionWork/settings/localization/` (`font_coverage.py`, `string_inventory.py`, `strings_raw.tsv`).

Red, in 总控 B, 2026-10-30: "目前本地化上，我需要你research正常独立游戏应该有什么语言（除了目前有的这些语言以外），然后把所有语言都放在游戏的设设置里，然后你可以参考were car这边做的国旗多语言图标，但是我需要取其精华，具体的平面设计图形语言应该符合我们这个项目".

## 0. Answer in short

- **Today's state is §10 (audit of 2026-12-09, line localization):** what each language sees, the mixed places worst first, the exceptions kept on purpose, the plan and who fixes what. The bullets below are the 10-30 research.
- **FrontRooms has no localization today.** No language setting, no string table, no Unity Localization package. Every string is hard-coded English. The "existing languages" are We're Car's six (English, Simplified Chinese, Japanese, Korean, Spanish, French), not ours. A language row does nothing until strings and fonts exist.
- **A normal indie game ships about 10 languages.** The median of 12 comparable horror titles on Steam is 10. Ten of the 12 are localized; two big hits (Lethal Company, Iron Lung) are English only.
- **Recommended target: 9 languages,** which cover 91.5 % of Steam's language share: English, 简体中文, Русский, Español, Português (Brasil), Deutsch, Français, 日本語, 한국어. Five more can follow on evidence: Polski, 繁體中文, Türkçe, Українська, Italiano (96.6 %).
- **The game has very little text:** about 1,500 words of interface and rules, about 2,400 with the office terminals. One language costs €146–340 at a game-translation vendor's list rates. Text is the cheap part.
- **The real work is fonts and code.** Bayon has no accented letters at all, so even French and Spanish labels cannot be set in it. Some 15 string sources across six owners must go through one table.
- **The world follows the language (Red 2026-11-03, replaces "the world stays English").** It is still an American office in 1990, like a dubbed film: only the words change (frame A, `research/narrative/95_world_text_localization.md`). Everything printed, lettered, lit or broadcast inside the building is shown in the language the player picked, as well as the HUD, menus, captions and the TEXT panel. Proper names, tokens, US conventions and hardware markings stay.
- **System:** a small in-house table (English string as key, one file per language) with a font map per language, not the Unity Localization package.
- **The row is ready to specify, not to ship.** It should wait for Red's picks in §9.

## 1. What a normal indie game ships

### 1.1 Who is on Steam (September 2026 survey [1])

| Language | Share | Cumulative in the order below |
|---|---|---|
| English | 34.20 % | 34.20 % |
| Simplified Chinese | 31.39 % | 65.59 % |
| Russian | 9.05 % | 74.64 % |
| Spanish (Spain 4.08 + Latin America 0.75) | 4.83 % | 79.47 % |
| Portuguese-Brazil | 3.70 % | 83.17 % |
| German | 2.48 % | 85.65 % |
| Japanese | 2.41 % | 88.06 % |
| French | 2.08 % | 90.14 % |
| Korean | 1.37 % | 91.51 % |
| Polish | 1.49 % | 93.00 % |
| Traditional Chinese | 1.27 % | 94.27 % |
| Turkish | 1.09 % | 95.36 % |
| Ukrainian | 0.66 % | 96.02 % |
| Italian | 0.56 % | 96.58 % |
| Thai | 0.82 % | not recommended, §2 |
| Czech 0.50, Hungarian 0.32, Portuguese-Portugal 0.31, Vietnamese 0.25, Dutch 0.23, Swedish 0.23, others ≤ 0.19 | | |

Read this with care. The Simplified Chinese figure moved +7.42 points in one month, so the Chinese sample swings. Share of players is not share of revenue; I found no public per-language revenue data. Valve's own guidance is only that "Steam favors products that are localized" and that the store page and the game can be localized independently [2].

### 1.2 What comparable games actually list (Steam store data, read 2026-10-30 [5–16])

| Game | Languages | Which |
|---|---|---|
| Phasmophobia | 28 | nearly everything |
| R.E.P.O. | 21+ | broad, incl. Arabic and Thai |
| Escape the Backrooms | 12 | EN FR DE ES RU 简 JA KO TR PL PT-BR 繁 |
| Inscryption | 12 | EN FR DE ES JA KO RU 简 IT PT-BR 繁 TR |
| DREDGE | 12 | EN FR IT DE ES JA KO RU 简 繁 PT-BR PL |
| The Exit 8 | 10 | EN JA FR IT DE ES PT-BR 简 繁 KO |
| The Mortuary Assistant | 10 | EN FR PT-BR IT DE JA KO 简 TR ES-LatAm |
| Poppy Playtime | 9 | EN FR IT DE PT-BR RU ES-LatAm JA KO |
| SIGNALIS | 8 | EN DE JA KO RU 简 ES-LatAm FR |
| Amnesia: The Bunker | 8 | EN FR IT DE ES PT-BR RU 简 |
| Lethal Company | 1 | EN |
| Iron Lung | 1 | EN |

Median 10. Among the 10 localized titles, how many ship each language: French 10, German 10, Spanish 10 (Spain 7, Latin America 5), Simplified Chinese 9, Japanese 9, Korean 9, Portuguese-Brazil 9, Russian 8, Italian 8, Traditional Chinese 6, Turkish 5, Polish 4, Ukrainian 2. These are today's lists; many were added after launch.

Beyond We're Car's six, the ones a normal indie adds are **Russian, German, Portuguese-Brazil**, then Italian, Traditional Chinese, Turkish, Polish.

### 1.3 Small languages do not always pay

One published case, Academia: School Simulator, tracked revenue six months after adding languages, against a −17 % baseline: Thai +331 %, Turkish +8 %, Polish +8 %, Brazilian Portuguese −6 %, Latin American Spanish −13 %, Russian −20 %, Italian −25 %, Indonesian −34 %. Only Thai clearly paid back within six months [4]. It is one game with stated caveats (see the source), but it argues for adding the long tail on evidence, not in advance.

### 1.4 Platforms

- **Steam:** 31 languages with full client support and about 70 more that a game may list. Each language has three separate checkboxes: Interface, Full Audio, Subtitles [2][3]. FrontRooms has no voiced dialogue, so Interface + Subtitles.
- **App Store:** 50 metadata languages and locales [17]. The list shown on a product page, and iOS's per-app language setting, need localizations declared in the app bundle; check this in the first iOS build (not verified yet).
- **Simplified Chinese does not mean the China App Store.** Apple has required a government approval number for games in mainland China since 2020; about 8,000 games were pulled that year [18]. I found no newer rule, so check before relying on this. Steam's global store reaches Chinese players without it. Simplified Chinese on iOS serves Chinese readers on other storefronts.

## 2. Recommended languages, in tiers

Cost uses one vendor's published list rates from English, in EUR per word, repetitions free [19], times 2,430 words (§3). Treat them as list prices for a real quote. Another published estimate for about 2,500 words is far lower, $80–150 per language plus 15–20 % for LQA [20]. Allcorrect's LQA is €27–46 per hour [19]. The Steam store text adds 356 words per language.

| Tier | Languages | Steam share added | New fonts | Text cost (one vendor's list) |
|---|---|---|---|---|
| Source | English | 34.20 % | none | none |
| 1 | 简体中文 | 31.39 % → 65.59 % | Chinese display + text | €219–292 |
| 2 | Русский, Español, Português (Brasil), Deutsch, Français, 日本語, 한국어 | 25.92 % → 91.51 % | Latin-Cyrillic display face; Japanese and Korean display + text | €1,554–2,260 |
| 3 | Polski, 繁體中文, Türkçe, Українська, Italiano | 5.07 % → 96.58 % | Traditional Chinese set | about €1,069–1,530 (Ukrainian has no list rate; Russian's used) |

**Not recommended:** Thai and Arabic. Unity's legacy `Text` does not shape these scripts, so they need a text engine change. Arabic is 0.00 % on Steam and right-to-left. Latin-script extras (Czech, Hungarian, Dutch, Swedish…) are possible later with no new fonts.

**One Spanish.** Short interface text can be written in neutral Spanish and listed once as Español; on Steam it can then tick both Spain and Latin America. Review that claim with whoever checks the Spanish. English needs no regional split.

## 3. What translates and what stays English

The principle (changed 2026-11-03): **the world follows the language, like a dubbed film.** The building stays American, 1990 (era lock, COMMON rule 11, frame A); only the words on its signs, plans, forms, screens and ads change, in the period type of each script. The rule, the inventory of every world text (W1 to W20, owners, pipelines) and the nine-language glossary are `research/narrative/95_world_text_localization.md`; the glossary rows are in the tables (`passed_keys.txt` lists them, the print, atlas and screen pipelines read them). The TEXT panel stays and now shows the same words the object shows. Until a world text is re-baked in a language, the object keeps its English print and the TEXT panel has the language's words.

Words measured 2026-10-30 from main (unique strings per source, sorted by hand from `strings_raw.tsv`).

| Surface | Where | Owner | Words | Proposal |
|---|---|---|---|---|
| Settings rows + explanations | `FrontRoomsSettingsMenu.cs` | this line | 679 | translate |
| Desktop key map page | `Input/FrontRoomsKeyMapView.cs` | 交互设计 | 294 | translate; key caps stay |
| HUD, prompts, pause, caught, title | `FrontRooms3DGame.cs` (关卡设计); `.Mobile.cs`, `Input/FrontRoomsTouchControls*.cs` (交互设计); `Rendering/UI/FrontRoomsKeyHud.cs` (游戏视觉); `FrontRoomsDesktopSettingsView.cs` (this line) | four owners | about 300 | translate |
| Captions | `Audio/*`, `FrontRoomsCaptions.cs` | 声音设计 | about 33 | translate |
| Close-up prompts + evacuation plan transcript | `Rendering/Inspect/FrontRoomsInspectCatalog.cs` | 游戏视觉, strings 叙事设计 | 200 | translate (in the TEXT panel) |
| **Subtotal: interface and rules** | | | **about 1,500** | |
| Office terminals (3 sets + OFFICE MEMO) | `Resources/Terminal/Content/*.json` | 叙事设计 | 921 | translated later, in per-language 1990 bitmap faces (95 §4, §6 Q4); until then English on the CRT, the language in the TEXT panel |
| **Subtotal with terminals** | | | **about 2,430** | |
| Printed sheets, placard art, door signs, EXIT, stair lettering | baked textures and glyph atlases | 平面视觉, 游戏视觉 | n/a | follow the language (95 §3 W1 to W17); the wallpaper has no words |
| TV ad | video + audio | 广告 | n/a | English voice; supers, cards and the `[TV]` captions translate (95 §5.4) |
| The FRONTROOMSSS logo | | 广告 | n/a | never translated |
| Store pages | `Steam_Publishing/STORE_PAGE_DRAFT.md`; App Store metadata | App Store · 构建 | 356 + App Store text | translate per language; can go first |

**Why the terminals stay English on the CRT:** the C20 8 × 16 face and the terminal JSON are ASCII by design, and each cell is a fixed glyph. A CJK or Cyrillic terminal would be a new face and a new layout.

**Terminals on phones (游戏视觉, 2026-10-30):** the translation path is `FrontRoomsTerminal.PanelTranscript` → `FrontRoomsInspectCatalog.SetTranscript(TerminalTranscript, lines)`, with the terminal JSON strings as table keys, all four `terminal_<key>.json` sets. That reaches the TEXT panel on desktop and iPad. Phones have no TEXT chip on a terminal close-up (Red 2026-10-30: phone close-up full bleed, no transcript; 交互设计's rule "iPads keep TEXT; phones don't"), so a phone player in another language would read nothing. The proposal is to show the TEXT chip on phones only when the game is not in English, which leaves the English game as Red asked. It bends Red's rule, so it is Red's call, with 交互设计; it waits for step 4.

**Strings that cannot simply be swapped (code work):**
- `FrontRoomsSettingsMenu.TextWidth` is a hard-coded Bayon A–Z width table, and everything else counts as 0.45 em; IBM Plex Mono is 0.6 em a character. Both are wrong for any other script. The segment and control geometry reads them.
- `SentenceCase()` (caught card, `.Mobile.cs`) changes English letter case by rule; it needs table entries.
- Composed strings: `FloorLabel + " / FRONT ROOMS"`, `"LEVEL B" + n`, HUD stats, the `E  ·  VERB` prompts. They need `{0}` patterns.
- Plurals: `KEY/KEYS`, `ZONE/ZONES`, `DOOR BROKEN/DOORS BROKEN` are two branches. Russian and Polish have more forms. Prefer the label style `KEYS  2`, which has no plural.
- Key names in prompts and the title legend stay as printed on the keyboard.

## 4. Fonts

Coverage read from each font's cmap on 2026-10-30.

| Face | Role | Accented Latin (FR DE ES PT PL TR) | Cyrillic | Greek | CJK, Kana, Hangul |
|---|---|---|---|---|---|
| **Bayon** (203 code points) | every label and prompt | **none** | none | none | none |
| IBM Plex Mono | meta, values | all | yes | no | none |
| Source Serif 4 | captions, explanations | all | yes | yes | none |
| Oswald Bold (in `Fonts/Period1990`, 88 KB) | candidate | all | yes | not checked | none |
| Roboto Condensed Bold (in `Fonts/Period1990`, 92 KB) | candidate | all | yes | not checked | none |
| Anton (in `Fonts/Period1990`) | candidate | all | **no** | not checked | none |
| C20 8 × 16 terminal face | CRT | ASCII only | no | no | none |

What follows:
- **Bayon cannot be the label face in any language but English.** Glyph fallback would set "É" in another face in the middle of a word. So the font must change per language, not per missing glyph: a **role map** (label, text, mono) for each language.
- **Latin and Cyrillic languages:** Source Serif 4 and IBM Plex Mono already work. They need one condensed caps face to stand in for Bayon. Oswald Bold and Roboto Condensed Bold cover everything and are already in the project. The pick is 平面视觉's. Neither has `←` `→`: those stay in Plex Mono.
- **Chinese, Japanese, Korean (平面视觉, `research/desktop_ui/LANGUAGE_MARKS.md`, type by script):** labels in Noto Sans SC / JP / KR Bold, text in Noto Serif SC / JP / KR (the same design as Source Han Serif, the family of Source Serif, SIL OFL) [21], meta in the regular gothic. CJK has no capitals, so a label is set in Bold at 18 for Bayon 20. **Size floors:** desktop 16 px at 1080p, phone 12 pt, tablet 13 pt, so today's 13 px / 11 pt meta becomes 16 px / 12 pt in CJK; the width check budgets that. Desktop was measured (13 px closes up dense characters such as 鍵 and 體, 16 px is clear); phone and tablet are a judgement and need a device check.
- **Size.** All game text is authored, so each CJK font can be subset to the characters we use: on the order of 1,000 characters per language, an estimate of under 1 MB per face (measure on the first subset). A full CJK font is far larger. Subsetting needs a tool; none is installed here, so that download needs Red's OK.
- **Legacy `Text` and dynamic fonts.** The HUD and sheets use legacy `Text` (11 script files use UnityEngine.UI; no TextMeshPro). Dynamic fonts with a per-language swap fit that. The logo uses UI Toolkit and does not change.
- **Endonyms in the row** need a very small always-present set of glyphs (§6).

## 5. Text expansion on the phone

German and Russian run longer than English, and Bayon is unusually narrow, so its replacement widens every label on top of that. CJK runs shorter. Slots at risk, with today's sizes:

- **USE disc:** Ø72 pt with the verb inside. English peaks at EXAMINE. It needs a smaller size or an agreed short verb per language.
- **QUALITY row:** BATTERY · BALANCED · QUALITY · ULTRA already uses compact padding to fit a 418 pt list.
- **Header line:** four tabs share the line with RESUME and END RUN on a 678 pt outer display, with camera give-way.
- **Caption card:** 214 pt wide, 10 + 20 × lines tall, and only 1–2 lines fit above the flash line.
- **Prompt and title legend:** `HOLD USE · BREAK GLASS`, `PAST THE RING · RUN`.

Each table row should carry a width budget. The touch harness should check every language for overflow, starting with a pseudo-language at +35 % so problems show before any translation.

## 6. System proposal

| | In-house table (recommended) | Unity Localization 1.5 |
|---|---|---|
| Fits our UI | Text is built in code with legacy `Text`: `Text.text = T("OPEN")` is a one-word change at each call | Its strength is components on scene objects; ours are mostly built in code |
| Dependency | none new | String tables live in Addressable groups [22]; the project uses `Resources` and has no Addressables |
| Risk to desktop | English returns the same string, so it stays byte-identical | new package and build step on every platform |
| Translator tools | one TSV per language | XLIFF, CSV, Google Sheets, pseudo-localization, Smart Strings [23] |
| Size | a few KB of code; tables about 100–150 KB for 9 languages (estimate) | adds package + Addressables to iOS and WebGL builds; not measured |

**Shape of the in-house table:**
- `FrontRoomsLanguage.T("OPEN")`: the English string is the key, so missing entries show English instead of nothing, and owners keep readable code.
- `Resources/Language/<code>.tsv`, LF: key, translation, context note, width budget.
- `FrontRoomsLanguage.Current`, saved in PlayerPrefs. First launch reads `Application.systemLanguage`; no match means English, with no prompt.
- A `Changed` event, like `FrontRoomsSettings.Changed`, so sheets and HUD update live.
- A font role map per language, and real text measurement in place of `TextWidth`.
- One owner per file still wraps its own strings (COMMON rule 3).

**Platforms:**
- **Mac and Windows:** same code. RT and rendering are untouched. English output is unchanged.
- **iOS:** a post-build step beside `FrontRoomsLaunchScreen.cs` declares the languages.
- **WebGL:** separate track (`webgl-changes-webgl-only`). It has no OS fonts, so every font must ship. Stay English until Red asks.

## 7. The Settings language row

**Red's words: every language in Settings. Each in its own name.**

### 7.1 The list (draft until Red's D1; this table is the source)

Each name is exactly as it displays, in this order, in every UI language. The order follows §2 and never changes.

| # | Own name | Code | Tier |
|---|---|---|---|
| 1 | English | en | source |
| 2 | 简体中文 | zh-Hans | 1 |
| 3 | Русский | ru | 2 |
| 4 | Español | es | 2 |
| 5 | Português (Brasil) | pt-BR | 2 |
| 6 | Deutsch | de | 2 |
| 7 | Français | fr | 2 |
| 8 | 日本語 | ja | 2 |
| 9 | 한국어 | ko | 2 |
| 10 | Polski | pl | 3 |
| 11 | 繁體中文 | zh-Hant | 3, added by Red 2026-10-30: the game lists it tenth, after 한국어 |
| 12 | Türkçe | tr | 3 |
| 13 | Українська | uk | 3 |
| 14 | Italiano | it | 3 |

- **Simplified and Traditional Chinese** are separate entries.
- **One Español,** neutral, with no region in its name. `Português (Brasil)` keeps its region because the text is Brazilian.
- **Nothing right-to-left.** Arabic, Thai and Vietnamese are not in the list (§2).
- **Design for 14, by a rule.** Red may pick fewer, and a language can join later.
- **Mixed case, as each language writes itself.** Never forced to capitals: CJK has none, and a sheet of Bayon caps does not apply here.

### 7.2 Row and page behaviour

**2026-10-31: the tags are now landmark keychains** (Red, 平面视觉 chat: "每个国家代表性的那种旅游地标钥匙扣"). A key heads the strip with the current language's charm on it and its name after the blade; every other charm hangs from one rail out to the right edge; a pick flies the charm onto the key. Sizes, art and motion: `research/desktop_ui/LANGUAGE_CHARMS.md`; code `FrontRoomsLanguageStrip.cs`. The one-row rule below still holds; where it speaks of tags opening and filling, read charms on the rail and on the key.


- **The row:** first row of ASSIST. `LANGUAGE` on the left, the current language in its own name on the right. Tap, click or Enter opens the page. Its mark must not depend on the current language, so a player stuck in a language they cannot read can still find it: last tab, first row, and the row mark `A文`, an outlined tag that stays the same in every UI language (Red picked A · TAG, 2026-10-30; `research/desktop_ui/LANGUAGE_MARKS.md` has the build spec).
- **One row, no page (Red, 2026-10-30).** Two earlier versions were a second-level page: a list, then a rack of tiles. Red on the list: the phone's space was not used well, "这个也是" for the desktop. On the rack: "目前还是占据太多空间，目前我希望只有被选择的那个是展开的，其他就是缩减版只有图标". So LANGUAGE is a single row, and the chosen language opens out to its tag and its own name while every other one folds to its tag:

| Screen | Room for the strip | 10 names |
|---|---|---|
| iPhone 874 × 402 | 566 pt | one line, gaps 10 pt; 8 with Português (Brasil) open |
| Duo outer 678 × 466 | 560 pt, without the word (below) | one line, gaps 10 pt; 7 with Português (Brasil) open |
| Duo inner, iPad | 562 pt | one line, names at 17 pt on iPad |
| Desktop 1920 × 1080 | 854 px | one line |

- **Where it sits:** against the row's right edge, where every control ends. On touch the row is wider than the list, so the strip runs on past it to the card's right edge and the explanation column steps down one row (`TickLanguageStrip`). A tag's target runs to the middle of the gap beside it: 44 pt on every touch screen. The gaps follow the name that is open, so only the longest name narrows them.
- **The open name** has a name gap on both sides, so it reads as its own tag's, not the next one's (平面视觉's check).
- **On a single-column sheet (Duo outer)** the word LANGUAGE gives its room to the tags and `A文` alone names the row; with the word the tags were 36 pt apart.
- **14 names** do not fit one line on a phone: about 622 pt at the tightest against 567 (平面视觉's measure). If Tier 3 is ever added, the tags take a second line at full size, since 简 and 繁 have no smaller size. `MinNameScale` .7 stays a limit to watch: it would take a CJK name under the desktop's 16 px floor, though no list of 14 or fewer reaches it on desktop.

- **No AUTO or SYSTEM entry.** While the player has never picked, the game follows the device language at each launch; no match means English. The first pick is saved and stays. An AUTO row would have no own-language name, and it is not needed to get back.
- **A pick is instant, with no KEEP / REVERT.** The sheet changes around the row. A wrong pick is undone with one more tap, because the tags never move out of order. KEEP / REVERT is only for desktop display changes.
- **Focus is not current.** The yellow bar marks the row, as on every row. With the row focused, ← → or a pointer open another tag to read its name; it stays outlined and nothing changes. Enter, Space, a click or a tap picks. Leaving the row opens the current language again. The current language has its own state beyond colour [24]: its tag fills. Never yellow, which stays focus.

### 7.3 Own names never change

Every name is always in its own language and own script, whatever the UI language (平面视觉's proposal, confirmed). The system can do this: the names are constants in the language list and never pass through `T()`, so they are not in any table. Each row is its own `Text`, so each can carry its own font.

- **Latin and Cyrillic:** Source Serif 4 is always loaded and sets all ten (measured). Oswald Bold and Roboto Condensed Bold also do, if a condensed look is wanted. Bayon cannot set Español, Português, Français, Türkçe or the Cyrillic names.
- **CJK:** 12 distinct characters: 简 体 中 文 繁 體 日 本 語 한 국 어. Each name must use its own region's glyph forms, so one shared subset is not enough. **Files, not sprites (平面视觉):** a tiny name subset and a tiny token subset per CJK language (`Fonts/LanguageName-<code>`, `Fonts/LanguageToken-<code>`; the mark's 文 is in zh-Hans's token file), about 4 KB each, always loaded in every language; real text stays sharp at every render size. A single token file was planned, but CID-keyed CFF fonts do not merge.
- **Unfinished languages:** all ten are listed as AI drafts since 2026-10-31 17:17; see D5 below.

**The mark is 平面视觉's** (told by 总控). What We're Car's research adds [25]: AAA games write the language name; flags appear mostly in indie, mobile and early PAL titles, and then beside the name. Standards advise against flags for languages [26][27]. Flags carry real risk: English has no agreed flag, Spanish and Portuguese span continents, Traditional Chinese is political, and Russian and Ukrainian sit next to each other in this list. The essence worth keeping from We're Car: recognising your language at a glance, the name always present, and one motion when it changes. FrontRooms' version should grow from its own language (keylines, tags, the key tag's typed insert), not from national colours.

## 8. Order of work

Small packages, each landed on its own (rule 23). Status 2026-10-30 23:51:

- **Done:** step 1, the settings part of step 2, and step 6. `FrontRoomsLanguage` (`T`, `F`, `Style`, `Measure`), real text measurement, settings and captions through the tables, all 8 tables at 337 rows (AI drafts), Oswald Bold for ru es pt-BR de fr, the LANGUAGE row and page (`FrontRoomsLanguagePage`). `FrontRoomsLanguageTests` lists any settings row wider than the 418 pt phone list: none, CJK by estimate until the fonts exist. Tables are `.txt` (Unity's TextAsset), not `.tsv`.
- **Done with owners:** step 4. 交互设计's wrap (Mobile, touch view, key map), 关卡设计's (Game.cs, zone names split into `{0} / THE MAZE` and `LEVEL B{0}`) and 游戏视觉's (KeyHud, Inspect, the evacuation plan's TEXT panel) are in main and in the tables. Small text in CJK takes the regular gothic and rises to its floor (`MetaFace`, `MetaFloor`). Terminal transcripts are not wrapped yet (§3). A string reaching `T` through a variable is listed in `Tools/localization/passed_keys.txt`.
- **Done with Red's OK:** step 3. 20 CJK files, 1.6 MB in all, cut from Noto Sans and Serif by `Tools/localization/subset_fonts.py` (re-run it when a table gains characters; needs Python 3.10+ and the fonttools wheel). Full sources stay in `~/FrontRoomsInteractionWork/settings/localization/fonts`. 繁體中文's faces are in too, cut from Noto Sans TC and Noto Serif TC (Red's OK).
- **With Red:** step 5, the review of 简体中文 (`Resources/Language/zh-Hans.txt`).
- **Listing, changed 2026-10-31 17:17 (§9 D4, D5):** every build except WebGL lists all ten languages as AI drafts. `Finished` is now only the review status the strip dims by (简体中文 reads unreviewed until Red signs it off), and WebGL lists English alone (`FrontRoomsLanguage.Listed`). **Not started:** step 7's store pages and Steam / App Store listings.
- **Owed:** small. The touch header fits (a chip fits its word; the tab gaps close, then the heading goes). USE verbs are kept to about 10 letters by the tables, as the Ø72 pt disc does not shrink a word. HUD lines: 游戏视觉 found nothing clipped, not on a device. CJK meta lines lose their column alignment (`MetaLine` pads by character count).

1. `FrontRoomsLanguage` + English table + real text measurement + settings strings (this line's files). No visible change.
2. Pseudo-language + harness width check, to find every slot.
3. Font role map, after 平面视觉's picks; font downloads need Red's OK.
4. Owners wrap strings: 关卡设计 (Game.cs), 交互设计 (Mobile, touch, key map), 游戏视觉 (Inspect, KeyHud), 声音设计 (captions). TEXT panel for terminals: 游戏视觉 + 叙事设计.
5. 简体中文 first: table, Red reviews, full pass on the Duo and desktop.
6. LANGUAGE row + page.
7. The other Tier 2 tables; store pages; Steam and App Store listings.

## 9. Decisions for Red

**DECIDED 2026-10-30: Red, "全部按推荐". All five as recommended below; the 9 languages are the list's first 9 rows.**

**Added 2026-10-30: Red, "我需要你增加繁体中文". 繁體中文 joins as the tenth language, by share after 한국어 (`zh-Hant`, 337 rows, AI draft in Taiwan wording, Noto Sans TC and Noto Serif TC).**

**Changed 2026-10-31 17:17: Red, in the 交互设计 chat, options B and C verbatim: "B. 简体中文先不审，直接上线，以后再审" and "C. 10 种语言都用 AI 初稿直接上线". D4 and D5 below carry the new rule; the old one is kept after "Was".**

| | Question | Recommendation | Blocks |
|---|---|---|---|
| D1 | Which languages | 9 (Tier 1 + 2); Tier 3 on evidence after release | tables, fonts |
| D2 | Does the world stay English | **No (Red 2026-11-03, 叙事设计 chat, "全部按推荐"): the world follows the language, frame A (a dubbed film).** WebGL stays English. 简体中文 first | scope of all text work |
| D3 | System | In-house table | step 1 |
| D4 | Who translates | **Changed 2026-10-31 17:17:** AI draft for all ten, shipped as it is; Red reviews 简体中文 later (the review page stays open); no native check before release. Was: Red reviews 简体中文 first and a paid native check of the rest before a public release | tables |
| D5 | Languages not finished yet | **Changed 2026-10-31 17:17:** every build lists all ten as AI drafts (WebGL: English alone); `Finished` is only the review status the strip dims by. Was: public builds list only finished languages, test builds show the rest dimmed | the page |

**AI translation:** Steam's disclosure form covers AI-generated content players consume, and press coverage says translation shipped to players is included [28]. I could not open Valve's own text, so read the form when filling it in.

## 10. Audit 2026-12-09: what a player sees in each language (line localization)

Line localization (ledger key `localization`, account A, `local_f02519a1`), 2026-12-09. **Red, 2026-12-09, 教程设计's chat:** "首先第一条告诉平面视觉，现在很多内容没有被翻译成对应语言，很多部分还是保持多语言混用而不是纯粹就是对应的语言，我需要你专门开启一个新的对话叫做localization". Main read only (code, the ten tables, `Resources/WorldText/manifest.json`, the textures and the ad video's frames); nothing run, no Unity. Player evidence: the 12-06 playtest (`/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsPlaytestWork/2026-12-06/REPORT_zh.md` item 9, figs f2 and f6: iPad, 简体中文, TestFlight build 23). Every row below has file:line detail in `~/FrontRoomsVisualWork/localization/audit/` (A title/HUD/CAUGHT/captions, B close-ups/terminals, C phone, D settings/key maps/touch/language choice, E world text, F faces). This section supersedes the status lines of §8 where they differ.

### 10.1 In short
- **Clean in all nine (checked):** every fixed word of the settings sheets (desktop and touch), the door prompts a normal run meets, the pause and CAUGHT cards, toasts, the threat readout, 22 of 23 captions, the phone's own screens, the plan transcripts, the charger card; in the world the W1 plans, EXIT, NOT AN EXIT in the stair, the stair signs, key plate, business-hours plate, annunciator, ALARM ZONE card, alarm door placard, NO SMOKING plate and magazine covers. Every copy the manifest lists exists and matches its base (0 of 317 import mismatches). Latin and Cyrillic have no face problem anywhere.
- **The mixing has five sources:** (1) new player words that landed in English before 叙事设计 signed them (the reception of 12-09, RG5 of 11-22, the lost-player sheet of 11-12): no table row, or no world copy; (2) world-text art that stopped at zh-Hans (or at five languages) when graphic work was paused on 11-10, and world items added after 11-03 that never got copies; (3) English built into the thing itself: key and button names, lines composed in code, a 3D letter kit, a video with burned-in titles; (4) the first launch is English on every device; (5) two face bugs on the desktop sheet in CJK.
- **Why the checker did not see it:** `Tools/localization/language_tables.py check` reports one missing row (`AS HIGH`), because it finds only literals written inside a `T(...)` call. Five HUD strings that reach `T` through constants (`FrontRoomsKeyHud.cs:131-137`, `FrontRoomsMapWorld.Reception.cs:62-63`, `ReceptionDesk.cs:56`) had no row in any table, and nothing flagged them.

### 10.2 Worst first: what a non-English player meets, in order

| # | Where | What the player sees | Languages | Cause | Owner of the fix |
|---|---|---|---|---|---|
| 1 | Reception terminal, VISITOR REGISTER (sets 20 and 21, 22 in flight): the sign-in that opens the key cabinet, every run | The whole screen is English (`SECURITY DESK`, `VISITORS SIGN IN HERE`, `Sign in`, `Visitor rules`); the prompt `E · 阅读屏幕` and the hint row around it are translated; on iPad the TEXT panel is English but one stray 保安台; its memos go into the phone's DOCS in English. The nine-language sets that exist (interoffice, terminal_1..3) are on no screen in a normal run | all nine | PLACEHOLDER + SWAP (no copies, not in the manifest); FONT in ja, ko, zh-Hans, zh-Hant (no terminal face, `FrontRoomsTerminalFace.cs:136-157`) | 叙事设计 signs and writes nine copies (`build_terminal_langs.py`); 游戏视觉 copies into `WorldText/<code>/Terminal/Content/` + manifest, builds the TEXT panel from the language copy (`FrontRoomsInspectTerminal.cs:458-467`); 平面视觉 the four CJK faces |
| 2 | Reception HUD lines, first minutes of every run | `已上锁` over `KEY AT SECURITY DESK` (lobby doors); `已上锁 · SIGN IN AT THE TERMINAL` (key cabinet); `READ THE EVACUATION PLAN` beside `E · 阅读平面图`; the key panel `DOOR KEY / OPENS THE LOBBY DOORS` beside `楼梯钥匙 / 打开楼梯门`; `DOOR KEY` under `E · 解锁`. Seen by the 12-06 players | all nine | ROW + PLACEHOLDER: every one already passes through `T` (`FrontRoomsKeyHud.cs:131-137, 1616-1619, 1974-1975, 2135-2141`; `FrontRoomsMapWorld.Reception.cs:62-63`; `ReceptionDesk.cs:56`) | 叙事设计 signs five lines; rows in all ten tables; CJK subsets re-cut. No code |
| 3 | Reception objects | The counter's cut-out `SECURITY` letters; the station TV ad's burned-in supers under translated `[电视]` captions; the station paper (tent card PLEASE SIGN IN, register, key sign-out, log, PHONE LIST, POST ORDERS, the KEY CONTROL card on the cabinet the player tries first) | letters and TV: all nine; paper: zh-Hant, ja, ko, ru | BAKED (`Kit_SecurityLetters` geometry, no `Model()` taker; `StreamingAssets/FrontRooms_Ad_01.mp4`, one file); SWAP (paper) | 信息设计 letters + 游戏视觉 kit copies and a follower like `FrontRoomsExitSign`; 广告 nine renders + 游戏视觉 picks the file by language; 平面视觉 paper |
| 4 | First launch, and finding LANGUAGE | Every device starts in English (`FrontRoomsLanguage.cs:253-257`: `FromDevice` takes only a `Finished` language, and only English is; contradicts §6 and §7.2). LANGUAGE is reached only from the pause (`FrontRooms3DGame.cs:2910-2914`), on the last tab, first row, through English screens. iOS declares English only (`CFBundleDevelopmentRegion = en`, no `CFBundleLocalizations`): the App Store lists English and iOS offers no per-app language. 12-06: player 2 started in English | all | FIRSTRUN, PLATFORM | 设置菜单 (`FromDevice`); iOS post-build step (§6 planned it beside `FrontRoomsLaunchScreen.cs`): 设置菜单 with App Store · 构建 |
| 5 | Keys and locked doors on floor 1 | The stair key's tag `STAIR A` (close-up, while the HUD names it in the player's language); `EMPLOYEES ONLY` on every keyed locked door of Level 0 | 8 (all but zh-Hans) | SWAP | 平面视觉 art; 游戏视觉 packs |
| 6 | Lost-player EGRESS sheet (on in the shipped profile, `Levels/FrontRoomsLevel0.asset` lostSheet 1) | The whole sheet English (title, legend, IN CASE OF ALARM, MATCH LINE, footer); the touch TEXT panel half translated, its directions English draft text; `"LEVEL B" + digits` cannot say 第 B3 层. 12-06: seen three times on a 简体中文 iPad, "看这种图就感觉跟没看一样" | all nine | SWAP (`Prop_EvacPlan_Live_Words`, `_Live_Layout` have no copies; `FrontRoomsEgressSheet.cs:538-550` already loads them) + COMPOSE + PLACEHOLDER (`FrontRoomsEgressSheetDraw.cs:1245-1339` Draft*) | 平面视觉 nine word atlases (A.12); 叙事设计 whole sentences with `{0}`; 游戏视觉 code |
| 7 | Title stream, the Run! corridor (desktop and touch, before play) | `NOT AN EXIT` stencil English while the stair's NOT AN EXIT is translated (one door word read two ways); `ELECTRICAL ROOM`, `STAFF ONLY` plates; `FIRE / PULL DOWN`, `FIRE EXTINGUISHER`; the emergency-light legend, which also hangs in every stairwell | stencil, fire gear, legend: all nine; plates: 8 | SWAP / BAKED; fire gear and legend words unsigned | 信息设计 (stencil, fire gear, proposed), 游戏视觉 (plates, legend, proposed); 叙事设计 words |
| 8 | Key and button names | `ENTER`, `ESC`, `SPACE`, `BACKSPACE` beside translated verbs on every sheet's prompt bar (`Input/FrontRoomsPromptBar.cs:733-747`), while the picture caption on the same screen translates the key; the tables disagree (zh 空格或回车 but ESC; zh-Hant 空白鍵或 Enter; ja SPACE か ENTER); PlayStation `CROSS`, `CIRCLE`, `TRIANGLE`, `OPTIONS` inside translated sentences (`按 CROSS 开始`; `Input/FrontRoomsInput.cs:1298-1314`); `LEFT CLICK`, `WHEEL`, `UNBOUND`, `RIGHT STICK` in the key map's messages and the touch keyboard list; key-map caps in US legends | all | NAME rule (§3: "key names stay as printed on the keyboard", which German, French and Spanish keyboards do not print) and NOWRAP | Red (exception L3 b); then 交互设计 wraps the names, 叙事设计 one rule and rows |
| 9 | Desktop settings in ja, ko, zh-Hans, zh-Hant | LANGUAGE strip: Русский and ñ ê ç drawn from an OS face, the Latin names in the CJK serif; the keyboard map's ~80 key caps switch to the CJK gothic at the 16 px floor (BACKSPACE about 95 px in a 75 px cap) | 4 CJK | FONT: the sweep `FrontRooms3DGame.cs:4807` restyles the sheet's own Texts | 关卡设计 (skip the desktop sheet in the sweep) with 设置菜单 |
| 10 | Settings values | `AS HIGH` under ULTRA (no row); `60 FPS · 16.7 MS · 目标 60` and no one unit rule (33 MS, +0.35 S Latin; 25 米, {0} 秒 translated); touch QUALITY default line in English word order (`默认  均衡 本设备`); the LANGUAGE preview's picture in the current language under the hovered language's words | all | ROW, COMPOSE, SWAP | 叙事设计 (rows, one unit rule); 设置菜单 (desktop, preview); 交互设计 (touch) |
| 11 | Phone after a mid-run language change | Filed titles, notes, the card and memo pages stay in the language they were filed in; across scripts they draw as `???` | any switch (and every first launch is English, so a switch is likely) | COMPOSE: translated once at filing (`FrontRooms3DGame.Phone.cs:733-795`, `FrontRoomsTerminalPhoneFiling.cs:86-90`) | 关卡设计 + 交互设计 (keep English keys, translate when drawn, as `MetaOf` does); 游戏视觉 (terminal filer) |
| 12 | Smaller | File tabs and labels (8); vending `PUSH` (9); the charger card's back shows "STAND-IN PRINT · GAME VISUAL" (9); caption `[ALARM CHIME: YOU ARE SEEN]` has no row (captions are off by default); touch CAUGHT keeps `FRONT ROOMS` in capitals inside a sentence; fr `0 CLÉS` (zero takes the singular in French); the HUD's DOOR KEY slot keeps an old face after a language change (`FrontRoomsKeyHud.cs:2112-2141`); the read cue's red line uses mm positions of the English print (`FrontRoomsInspectReadCue.cs:169-186`, inferred) | as stated | SWAP, ROW, COMPOSE, FONT | 平面视觉, 叙事设计, 交互设计, 游戏视觉 |

Latent (nothing shows today): the phone's CJK dot faces miss 10-25 characters per CJK language from the 12-05 settings rows (the phone does not draw them); the terminal's touch HELP words are hard-coded; a set that falls back to English is still labelled with the player's language (`FrontRoomsTerminalContent.cs:97`); the LegacyRuntime fallbacks (`FrontRooms3DGame.cs:528`, `FrontRoomsTouchControlsView.cs:641`) would never be restyled; the four `LanguageToken-*` faces are loaded by nothing.

### 10.3 Platforms
- **Desktop (Mac, Windows):** there is no TEXT panel; only the touch layer draws one (`FrontRoomsTouchControlsView.cs:818-1037`). §3 and 95 §1 assume one, so on desktop an English world text has no translated fallback. The fix is the world itself (rows 1, 3, 6), not a new panel.
- **iPhone:** no TEXT chip on a terminal close-up (Red 10-30); the §3 proposal (TEXT on phones only outside English) is still open with 交互设计.
- **iPad:** the TEXT panel shows the terminal's English lines (row 1).
- **WebGL:** English only, by decision (95 §6 Q5). Nothing mixes there.
- **iOS:** no languages declared (row 4).

### 10.4 Exceptions kept on purpose (each put to Red, 2026-12-09, decision L3)

| # | Exception | Examples | Rule today |
|---|---|---|---|
| X1 | Proper names in the fiction | FRONT ROOMS, HALVERSON, VISITOR, WTCZ-TV 61, FAIRVIEW, TRI-COUNTY, OFFICE MEMO, LASER 2, magazine mastheads, initials D.K. | 95 §1, 97 §3 (frame A) |
| X2 | Codes and tokens | B1, LEVEL 0's 0, A-2, stair letter A, sheet, key, room and job numbers | 95 §1, WORLD_TYPE §3 |
| X3 | US conventions | 555-01xx, $499, MM-DD-YY dates, 0200 log times, inches and feet, 911 | 95 §1, 97 §3 |
| X4 | Key and button names | E, Q, TAB, SHIFT, CTRL, ESC, SPACE, ENTER, LEFT CLICK, WHEEL; LB, RB; CROSS, CIRCLE | §3 "as printed on the keyboard" |
| X5 | Hardware and maker's marks | MODEL 4417-B, MADE IN U.S.A., 120V~ 60Hz, CLASS 2 TRANSFORMER, copier READY / DARKER / LIGHTER, phone keys HOLD / XFER / OPER | 95 §5.2 |
| X6 | The logo and the game's name | FRONTROOMSSS | 95 §1 |
| X7 | Each language's name in its own script | English, 简体中文, Русский … on the LANGUAGE row | §7.3 |
| X8 | The TV ad's voice | English voice, translated captions and supers | 95 §6 Q3, Red 11-03 |
| X9 | WebGL | English only | 95 §6 Q5, Red 11-03 |
| X10 | Technical abbreviations | FPS, MS, Hz, HDR, STP, SSAO | none written |
| X11 | Unreviewed AI drafts | all nine tables | D4, Red 10-31 |

### 10.5 Why it keeps happening, and the guard (proposals)
- **New words land before they are signed.** Proposal: a landing that adds a player string adds its row to all ten tables in the same package; while 叙事设计 has not signed it, the row is an AI draft with `UNSIGNED` in the note column (Red 10-31: AI drafts ship). An English line on screen is worse than an unsigned translation.
- **The checker is blind to constants.** Proposal: `FrontRoomsLanguage.T` records every English key it finds no row for, once each, in the Editor and development builds (a file the combined test reads); `language_tables.py check` adds the KeyHud and map constants to `passed_keys.txt`; and the pseudo-language of §5 (+35 %, marked) is listed in the Editor so any English left on screen shows in a capture.
- **World items get no copies.** Proposal: the manifest gains the list of bases that carry words; `fr land` warns when a base with words lands with fewer than nine copies.
- Owners: 设置菜单 (or this line, by Red's decision L4) for `T` and the checker; 总控 for the landing rule.

### 10.6 Plan and routing (sent 2026-12-09 to each owner's inbox, `Documentation/Takeover_2026-10-18/briefs/<line>.md`)
**Step 1, no art, can start now:** row 2's five lines + `[ALARM CHIME: YOU ARE SEEN]` + `AS HIGH` (叙事设计 signs; rows; re-cut the CJK subsets); terminal sets 20-22 signed and copied for de, es, fr, pt-BR, ru (faces exist), ja, ko and both Chinese when their faces land; the first launch follows the device + the iOS languages (L2); the sweep skips the desktop sheet (row 9); the phone keeps English keys (row 11); EGRESS directions as whole sentences; the guard of 10.5. **Step 2, art (needs Red to lift the 11-10 hold on graphic work, L1):** 121 pieces, item × language: 平面视觉 51, 信息设计 36, 广告 9, 游戏视觉 25 (list in `briefs/graphic_uiux.md` 12-09 10:3x and `audit/E_world_text.md` §2), reception first.

| Owner | Rows | Inbox |
|---|---|---|
| 叙事设计 | 1, 2, 6, 7 (words), 8, 10, 12 (caption, fr zero) | `briefs/narrative.md` |
| 设置菜单与画质预设 | 2 (rows, re-cut), 4, 9, 10, 10.5 | `briefs/settings_quality.md` |
| 平面视觉 (+ 信息设计, 广告) | 1 (CJK faces), 3, 5, 6, 7, 12 | `briefs/graphic_uiux.md`, `graphic_info.md`, `graphic_ad.md` |
| 游戏视觉 | 1, 3, 6, 7, 12 (KeyHud slot, read cue), latent terminal items | `briefs/visual.md` |
| 关卡设计 | 9 (sweep line), 11 | `briefs/map.md` |
| 交互设计 | 8, 10 (touch), 11, 12 (touch CAUGHT) | `briefs/interaction.md` |
| App Store · 构建 | 4 (iOS languages in the plist and on the store) | `briefs/store.md` |

### 10.7 Decisions for Red (asked 2026-12-09 in the localization chat)

**DECIDED 2026-12-09 10:3x: Red, in the localization chat (transcript aab41128, a plain turn): "全部按推荐". L1-L4 as recommended below.**

| | Question | Recommendation | Blocks |
|---|---|---|---|
| L1 | Lift the 11-10 hold on graphic work ("目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的") for this list only? With it, the font batch 平面视觉 asked for on 11-10: PT Mono (ParaType, OFL, 186 KB) and Caveat (OFL, 404 KB) from github.com/google/fonts, for the Russian paper | Lift for the 121 pieces only, reception first; allow the 590 KB batch | rows 1 (CJK faces), 3, 5, 6, 7, 12 |
| L2 | The first launch | Follow the device language (any of the ten, AI drafts as D4 allows), else English; iOS declares the ten languages | row 4 |
| L3 | Which English stays on purpose (§10.4, X1-X11) | Keep X1 names, X2 tokens, X3 US formats, X5 maker's marks, X6 logo, X7 own names, X8-X9 and X11 as decided; X4: letter keys stay (E, Q, TAB), named keys and buttons follow each language (空格键, 回车键, 鼠标左键, Leertaste, Strg; PlayStation ✕ ○ △ □); X10: FPS, MS, Hz, HDR stay, seconds and metres follow the language | rows 8, 10 |
| L4 | Who changes the language code and the tables | This line takes the plumbing (`FrontRoomsLanguage.cs`, `Tools/localization`, adding rows, re-cutting faces, the 10.5 guard); 设置菜单 keeps the sheet; 叙事设计 keeps the words; while 叙事设计 is away, missing rows land as AI drafts marked UNSIGNED and are signed later | step 1 of 10.6 without waking two lines |

### 10.8 Landed 2026-12-09 10:46 (this line, on L2 and L4; LANDINGS 10:46 ×2, backups `W/backup/fr_land_step1_{rows,code}_20261209-104602`)
- **Rows (row 2 and parts of 10, 12):** `KEY AT SECURITY DESK`, `SIGN IN AT THE TERMINAL`, `DOOR KEY`, `OPENS THE LOBBY DOORS`, `READ THE EVACUATION PLAN`, `[ALARM CHIME: YOU ARE SEEN]`, `AS HIGH` in all nine tables (624 rows each), each an AI draft marked `UNSIGNED (localization 12-09, Red L4)` until 叙事设计 signs it; terms reuse the tables' own (保安台 / 警衛台 / 警備デスク …, 已上锁, the plan's line 4). The seven are in `Tools/localization/passed_keys.txt`, so the checker now sees them. `language_tables.py check`: 0 missing, no character without a face, in all nine.
- **Faces:** `subset_fonts.py` re-cut; only NotoSansKR-Bold / -Regular and NotoSerifKR-Regular (+말) and NotoSansTC-Bold / -Regular and NotoSerifTC-Regular (+端) changed and landed; the other fourteen kept main's files.
- **First launch (row 4, L2):** `FrontRoomsLanguage.FromDevice` follows the device into any listed language (WebGL still English); `Finished` stays only the review mark the strip dims by. Stale comments fixed. **iOS:** new `Assets/Editor/FrontRoomsLanguagesIOS.cs` (PostProcessBuild 70) writes `CFBundleLocalizations` from `FrontRoomsLanguage.All` and keeps `CFBundleDevelopmentRegion` en. Not yet seen on a device or in App Store Connect.
- **The guard (10.5):** in the Editor and development builds `T` records each English string it finds no row for, once each (cap 2,000), and writes `persistentDataPath/language_misses_<code>.txt` when the language changes or the player quits. Nothing in a release build.
- Gate: Roslyn macOS + iOS 0 errors (code: 2 overrides). Not run in Unity (rule 25): the combined test checks it.
