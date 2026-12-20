# Player phone · the narrative part: the device's fiction, note lines, the charger card, phone events

*叙事设计 (line `narrative`, account E, local_aa190ca0), 2026-12-03. For 系统设计 (spec `Documentation/system_design/player_phone.md` §1, §8, §9, §10; A64–A73, Red 2026-12-03 "全部按推荐") and the phone's peers: 交互设计 (contract `research/interaction/phone/CONTRACT.md`, sha1 16de381d), 关卡设计, 游戏视觉, 教程设计 (`research/tutorial/40_phone_teaching.md`, sha1 a0c5a25f, whose card, strings and `dock` condition this file adopts), 设置菜单与画质预设. Status: SETTLED by this line. This file holds text and data only (rule 3): the code that files, strikes and plays is the peers'. Nothing here needs Red. A74 is the handset (Red, 2026-12-04 14:05, "全部按推荐"; §1.9 is kept as a record), A75 (set, starting charge, stairwells) was settled by 关卡设计 under Red's delegation, and everything below holds for either placement of the set (40 §3.2 A or C). A77 is C: double type on an iPhone, with this line's soft hyphens (§3.5).*

Red, 2026-12-03, in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行".

## Summary

- **The device:** the **HALVERSON VISITOR**, a handset the building lends to after-hours visitors at the security desk. Halverson is a fictional maker of two-way radios. The name check came back clear on 2026-12-03.
- **No signal:** it is a cordless phone for the building's own base stations. Tonight none of them answers, so the status line always reads `NO SVC` and nothing ever calls it.
- **It knows the room only:** a HALVERSON ROOM MARKER in each ceiling sends that room's name and outline straight down by infrared, one way. The phone knows which room it is in, but never the spot or the facing. Nothing is sent back, so nothing in the building knows about anyone else (rule 11, built into the device itself).
- **It drains only while raised:** a tilt switch wakes it only while it is held up.
- **Notes (A71):** each note line is one sentence copied from its document, after a source prefix. That way a note is never a conclusion and never needs a new translation.
  - Plan lines are struck when the floor's stair key is taken or its stair door is passed.
  - The charger card's line is struck at the first dock.
  - Memo lines never strike.
- **The charger card (A70)** comes with the charging set and is read at its first take, in 教程设计's hand-off close-up. Its fourth item teaches the noise rule: three sounds carry, and nothing else on the VISITOR does.
- **Five phone events (A73):** all come after the set is taken. One follows the run's first dock, wherever that is; the others are on B2, B3, B5 and B7. A floor shows at most one.
- **Screen words:** 交互设计's drafts and 教程设计's §5 strings are signed as they stand, plus a fixed `NO SVC`.

## Sources

Most outside sources were read at search-result level on 2026-12-03.

1. **Project:**
   - `Documentation/system_design/player_phone.md`
   - `research/interaction/phone/CONTRACT.md` (16de381d) and `20_design.md` D8
   - `research/tutorial/40_phone_teaching.md` (a0c5a25f): the four beats, the card, the §5 strings, the asks to this line (PH8)
   - `research/reports/游戏内 随身智能设备 界面调研.md` and `research_notes/游戏内 随身智能设备 界面调研/era_fit_1990_devices.md`
   - The text in the current build: `Assets/Scripts/Rendering/Inspect/FrontRoomsInspectCatalog.cs`, `Assets/Scripts/Rendering/FrontRoomsEgressSheetDraw.cs` (`Transcript`, `WayLine`), `Assets/Scripts/Rendering/FrontRoomsLandingPlacardSheets.cs`, `Assets/Resources/Terminal/Content/*.json`, `Assets/Resources/Language/*.txt`
   - The precedent for names and trademark checks: `research/narrative/95_world_text_localization.md`
2. **Finding people room by room with infrared, 1989–93.** In the Olivetti/Cambridge Active Badge system, each badge sent infrared to sensors in the ceiling, and the system located people room by room (https://www.cl.cam.ac.uk/research/dtg/attarchive/ab.html). Xerox PARC's ParcTab put one infrared cell in each room's ceiling (USENIX 1993, https://static.usenix.org/publications/library/proceedings/mobile93/full_papers/kantarjiev.txt).
3. **One-way beacons:** an aviation marker beacon sends a narrow beam straight up. The aircraft only receives, and learns only what it is flying over (Wikipedia, "Marker beacon").
4. **Infrared before 1990:** TV remotes switched from ultrasound to infrared in the early 1980s (HowStuffWorks; Invention & Technology, a history of the remote). HP's 82240A thermal printer (1986) received pages from the HP-28C (1987) by infrared (HP Museum, https://hpmuseum.net/display_item.php?hw=734; Smithsonian NMAH 472830).
5. **Cordless phones inside buildings, 1989:** CT2 (Wikipedia, "CT2"); the Science Museum's Zonephone (1989–91); wireless PBX systems for offices (Cabling Installation & Maintenance).
6. **`NO SVC` on period handsets:** the NEC 920 handset manual lists the display indicators NO SVC, IN USE and ROAM (manualslib). Also the Radio Shack CT-354 and CT-400 cordless phone manuals (manualsonline). These are period references only; no real brand goes into the game.
7. **Charging and sound:** Motorola two-way-radio rapid chargers charged fast, then trickled (repeater-builder.com). A transformer hums at twice the mains frequency, which is 120 Hz in the US (applied-ee; Live Science).
8. **Tilt switches:** mercury tilt switches were used from the 1930s into the 2000s (Wikipedia, "Mercury switch").
9. **Name check, 2026-12-03:**
   - Justia trademark search: no HALVERSON mark in electronics, telecommunications or radio.
   - General web search: no Halverson electronics or phone maker.
   - VANTRELL, TELVANE and TELLAN were also clear, and were not taken (§8 D1).

## 1. The fiction (spec §1)

### 1.1 Maker and model
- **HALVERSON.** In the fiction this is Halverson Electronics, a Midwest maker of two-way radios since 1946, which later made pagers, cellular handsets and building systems. The game shows only the wordmark HALVERSON; the backstory is printed nowhere.
- **VISITOR.** The building lends this handset to after-hours visitors. The name says what it is for, and it matches the player's role in the canon: an after-hours visitor. No handset or pager of the period with this name was found.
- **No model number.** The body reads HALVERSON and VISITOR only. Never a number ending in 9000: HAL is an accident of the name, and should not become a joke.

### 1.2 Why there is no signal
- **What it is.** The VISITOR is a cordless phone that works on the building's own base stations, like the in-building cordless systems of 1989 (CT2 and Zonephone in Britain, wireless PBX in US offices). It was never meant to work outside the building.
- **What happens tonight.** None of the base stations answers. The status line reads **`NO SVC`** from the first moment to the last, and nothing ever calls the phone. The game never says why the base stations are silent.
- **What it can still do.** The phone half is dead. The VISITOR still does the two things that need no base station: it shows plans and keeps pages.

### 1.3 How it knows the room (the ceiling sensors)
- **The markers.** Every room the phone can name has a **HALVERSON ROOM MARKER** in the ceiling (confirmed with 游戏视觉's N9, 12-11: none in floor 1's start strip, so the phone picks up the building at the reception; two on the walkable stair, STAIR A over the exit landing and LANDING on the far one; two in a corridor that crosses a chunk border, which the phone names as two HALLs): a small flat unit with a dark smoked infrared window facing down, and one steady green lamp. The lamp only shows that the unit has power: it never blinks or changes. It sends its room's name and outline straight down, over and over. The name is the one the building's plans print for that room where they print one (SECURITY DESK, STAIR A), else the kind of room it is (§3.1).
- **What the phone knows.** The VISITOR hears the marker of the room it is in and lights that room on the map. It does not know where in the room it is, or which way it faces (A66: no dot, no facing).
- **Nothing goes back.** The markers only send: they hear nothing and keep no record. The VISITOR sends nothing back. So the building does not know where the VISITOR is, and the VISITOR knows nothing about anyone else in the building. Rule 11 is built into the device: nothing in the system can sense a person.
- **The period basis.** The infrared badge systems of 1989–93 (Active Badge, ParcTab) located people room by room through sensors in the ceiling. The VISITOR's markers send in the other direction, like an aviation marker beacon, which tells a receiver only what it is passing over.

### 1.4 How pages get onto it
- The posted evacuation plans and the office terminals each have a small infrared window. Reading one with a VISITOR in hand copies its page: the plan's drawing goes to the map, the text to DOCS. HP's 1986 printer took pages from a calculator in the same way.
- It copies only what the player has read (A66, A71). Nothing about a floor arrives before the player has read that floor's plan.

### 1.5 Why it drains only while held up
- A tilt switch turns the VISITOR on when it is held up to read, and off when it is put away. This is the reason in the fiction for A69's drain-only-while-raised rule. The backlight is the era's own reason for a short battery (spec §1).
- Put away, it draws nothing: no standby and no idle drain.

### 1.6 The charging set and the battery
- **The set:** a HALVERSON wall transformer and a drop-in cradle. It belongs to the same family as the two-way-radio charger on the security counter, which stands empty (A68, A75).
- **The card:** a printed card comes with the set and says how to charge and which sounds carry (§5).
- **The pack:** NiCd. It charges fast to about three quarters, then slowly to full, as the rapid chargers of the period did (spec §6). The cradle's red lamp is lit while it charges fast; the green one lights at the switch to slow (40 PH7).
- **When empty:** the screen goes dark, and a memory cell keeps every plan, page, note and stamp (spec §5).

### 1.7 What it never does
- It never rings or calls.
- It never finds a person.
- It never lights the room (the glow is too weak to see by).
- It never shows or hears anything of what walks the floors.
- If a player wonders why the phone gives no warning, the fiction has the answer: the VISITOR hears nothing at all, and only the ceilings talk to it.

### 1.8 Where the player got it
- VISITORs are lent at the security desk. The player starts at the desk with one in hand (spec §1: the phone is carried from the start), and the visitor register on the desk is blank (`station_register`).
- The game never says who lent it or why the register is blank. One memo note keeps the question open (M7: "After 1800, visitors are admitted only if a tenant has called the desk.").

### 1.9 If A74 picks the palmtop
- **Not taken:** Red chose the handset (A74 = A, 2026-12-04 14:05). This section only records what the palmtop would have changed.
- The palmtop has the same maker, name, markers, pages, tilt switch, pack and memory. Only the phone half goes: no antenna and no `NO SVC`. The VISITOR then becomes a visitor's organiser issued by the building.

## 2. Device marks (游戏视觉 modelled them on 2026-12-03 with blank plates and labels; 平面视觉 prints the words when back)

| Part | Mark |
|---|---|
| Handset face | **HALVERSON** on the screen's top frame; **VISITOR** small, under the screen (as modelled) |
| Status line | `NO SVC`, fixed: an LCD annunciator that never changes (handset body only), in 交互设计's status line |
| Antenna | a whip pushed down, only its knob showing (as modelled; it fits `NO SVC`) |
| Room marker (ceiling) | a small flat rectangular unit in putty (modelled 110 × 62 × 24 mm); a dark smoked infrared window facing down; one steady green lamp that never changes; a tiny moulded HALVERSON is optional (平面视觉's). Never round, never red (below) |
| Wall transformer | HALVERSON · CLASS 2 TRANSFORMER · 120V AC 60Hz, on an off-white rating label on its side |
| Cradle | HALVERSON VISITOR, a plate on the pod's front |
| Cradle lamps (40 PH7) | two, side by side: red while charging fast (to 75 %), green from the switch to slow and at full; no words on them (the card names them) |
| Two-way-radio charger on the security counter | may carry HALVERSON too (optional; ties the set to it) |
| On nothing | a model number, a city, a slogan, a real brand |

- **The marker is never round and never red** (游戏视觉, 2026-12-03). The alarm detector (`Kit_AlarmDetector`) is a round head on a red base, and red is the game's ALARM ZONE colour. A round marker with a red window would read as an alarm detector, and players would fear tripping an alarm under every ceiling. Green is free: the EXIT signs are red.
- **No real brand** (40 PH7): HALVERSON is fictional. 教程设计 confirmed on 2026-12-03 that this is what PH7 meant, so HALVERSON stays on the set.

## 3. Screen and prompt words (signed)

The drafts of 交互设计 (20_design D8) and 教程设计 (40 §5) are kept as they stand: none of the research gave a reason to change them. The zh-Hans words below are drafts for 设置菜单与画质预设's tables.

| Words | Where | From | zh-Hans draft |
|---|---|---|---|
| `MAP · NOTES · DOCS` | soft keys | 交互设计, signed | 地图 · 笔记 · 文件 |
| `MAP`, `NOTES`, `DOCUMENTS` | a screen's heading, where space allows (D8). The soft key stays `DOCS`, which still fits at 200 % text | 交互设计, signed | 地图、笔记、文件 |
| `NO PLAN STORED` | the map before anything is known | 交互设计, signed | 未存平面图 |
| `STAND STILL TO READ` | 1.5 s, on OPEN while moving | 交互设计, signed | 停步才能阅读 |
| `DOOR · KEY · NOTE · ?` | stamps. Icons on the dot grid since 2026-12-04 (交互设计, main 08:30), so no words: 设置菜单 dropped the `DOOR`, `KEY (door key)` and `NOTE` rows at 08:42 | 交互设计, signed | 门 · 钥匙 · 注 · ? |
| `◀ LEVEL 0 ▶` | floor switcher | existing rows `LEVEL 0`, `LEVEL B{0}` (B10+ is `LEVEL B{0}` with "10+", as 关卡设计's code builds it) | 第 0 层 |
| `OPEN`, `BACK` (only if drawn as words) | lists, reader | `BACK` exists; `OPEN` new if drawn | 打开 |
| `LOW BATTERY` | status line, from the warning until docked (40 beat 2.1) | 教程设计, signed (a period word) | 电量低 |
| `RECHARGE` | status line, the last 5 s of raised charge (40 beat 2.2) | 教程设计, signed | 请充电 |
| `NO SVC` | status line, fixed, handset body only | this line, new | 无服务 |
| `UNTITLED` · `NO NOTES` · `NO DOCUMENTS` · `{0} NEW` | a document with no title; the empty lists; the Documents heading's count of unread pages | 交互设计 (23:16), signed in all nine languages in §3.3 | 无标题 · 无笔记 · 无文件 · 未读 {0} |
| `TAB  ·  PHONE` · `RB  ·  PHONE` · touch chip `PHONE` | a stored plan's close-up, prompt row (40 beat 1.1) | 教程设计, signed | `TAB  ·  手机` · `RB  ·  手机` · 手机 |
| `PHONE` | the touch phone button's word (40 PH5) | 教程设计, signed | 手机 |
| `E  ·  TAKE CHARGER` | the charging set | 教程设计 and this line, signed | 拾取充电器 (as `TAKE KEY` 拾取钥匙) |
| `E  ·  CHARGE PHONE` | an aimed outlet, phone lowered, set taken | 教程设计 and this line, signed | 给手机充电 |
| `NO CHARGER` | an aimed outlet before the set, a refusal like `LOCKED` (40 PH6) | 教程设计, signed | 无充电器 |
| `E  ·  TAKE PHONE` | the docked phone | the contract's word, signed | 取回手机 |

- **`LOW BATTERY` and `RECHARGE` replace this line's first draft, which had no battery word.** 教程设计's reason holds: A73's events make the screen misbehave on purpose, so the battery needs a word of its own that stays on. Then neither the warning nor the dark screen reads as an event or as a threat (40 §2.3, §2.7).
- **`NO SVC` is the status line's lowest priority.** When space runs short (for example beside `LOW BATTERY`), it is the one that gives way. It is fixed text, so hiding it never varies with anything outside the phone.
- **The clock.** Suggestion to 交互设计 and, when back, 平面视觉 · 信息设计: write dates as the station paper writes them, MM-DD-YY (12-03-90). The DateWrong events (§6) use the same form.
- **World text rule.** The phone's screen is world text. HALVERSON and VISITOR stay English in every language (proper names, frame A); every other word is translated.

### 3.1 Room names (signed 2026-12-03 for 关卡设计's placeholders)

The phone names the room the player is in, on the map, and the room each document was read in (交互设计 D8). The name comes from `FrontRoomsMapWorld.PhoneSpaceAt` (关卡设计's `FrontRoomsMapWorld.Phone.cs`; MAP_GENERATION.md, "Rooms (EnterRoom)"). In the fiction it is what the room's marker sends (§1.3).

| Space | Placeholder | Signed | zh-Hans draft | Why |
|---|---|---|---|---|
| the station, on every floor that has one | `SECURITY` | `SECURITY DESK` | 保安台 (existing row, every table) | the plans print SECURITY DESK and `SECURITY DESK (KEY)`; their note lines say `KEY AT SECURITY DESK` |
| the exit stairwell | `STAIRWELL` | `STAIR A` | 楼梯 A (existing row, every table) | the plans print STAIR A under EXIT; the stair key's fob reads STAIR A |
| the stairwell a floor begins in (floors 2 and on) | `STAIRWELL` | `LANDING` | 楼梯平台 (new) | see below |
| a carved room in an Office zone | `OFFICE` | `OFFICE` | 办公室 (new) | kept |
| a carved room in any other zone | `ROOM` | `ROOM` | 房间 (new) | kept |
| a hall run in an Office zone | `CORRIDOR` | `CORRIDOR` | 走廊 (new) | kept |
| a hall run in any other zone | `HALL` | `HALL` | 过道 (new) | kept; not 大厅, which reads as a lobby |
| any space in a pool zone | `POOL` | `POOL` | 泳池 (new) | kept |
| floor 1's start strip; a chunk never generated | none | none | — | as built: no name shows |

- **Why the arrival stairwell is `LANDING`.**
  - The plans name one stair, the exit: STAIR A. The door the player came in by carries only `NO REENTRY`.
  - STAIR A there would put the exit's name on the wrong side of the floor.
  - STAIRWELL there would say "the stair" where nothing goes down, while the plan's line says `EXIT BY STAIR, ONE FLOOR DOWN`.
  - LANDING names the place and promises no way out. It is also the team's own word for the plan that hangs there (`plan:<n>:landing`).
- **In code (关卡设计's, landed 2026-12-03 22:10):** the exit area takes `PhoneStairName` = `STAIR A`, the start area the new `PhoneLandingName` = `LANDING`. The names reach the screen in English, for 交互设计's view to translate (asked 22:00).
- **The other words stay as drafted.** OFFICE or ROOM, and CORRIDOR or HALL, tell the player which kind of zone they are in. In each language keep each pair as two different words.
- **Translated** like every screen word except HALVERSON and VISITOR (world text rule above). The longest today is es `PUESTO DE SEGURIDAD` (19 characters); pt-BR `POSTO DE SEGURANÇA` is 18 and de `SICHERHEITSPOSTEN` 17.

### 3.2 The nine tables, signed (2026-12-03, 设置菜单与画质预设's 34 rows, LANDINGS 22:17)

Every phone row in the nine tables was read against this file: §3's words, §3.1's room names, §5's card (both item-2 lines) and 声音设计's three captions. All are signed as drafted except these ten rows in four languages:

| Row | Language | Draft | Signed | Why |
|---|---|---|---|---|
| `PHONE`, `TAB  ·  PHONE`, `RB  ·  PHONE`, `CHARGE PHONE`, `TAKE PHONE` | ja | 電話, … 電話を充電する, 電話を取る | 携帯, `TAB  ·  携帯`, `RB  ·  携帯`, 携帯を充電する, 携帯を取る | 電話を取る means "answer the phone", and the VISITOR never rings (§1.7). 携帯 also matches zh 手机 |
| `NO PLAN STORED` | ru | ПЛАН НЕ СОХРАНЁН | НЕТ ПЛАНА В ПАМЯТИ | the draft reads as a save that failed; this matches fr AUCUN PLAN EN MÉMOIRE |
| `CORRIDOR` / `HALL` | es | PASILLO / CORREDOR | CORREDOR / PASILLO | as in English, the Office zones take the formal plan word and the other zones the everyday one |
| `DOCUMENTS` | de | DOKUMENTE | AKTEN | the heading and the soft key name one screen. English DOCS / DOCUMENTS are visibly one word; AKTEN / DOKUMENTE are not |
| `OFFICE` | ja | オフィス | 事務室 | the word Japanese plans and doors print for an office room, the register of 办公室 and 사무실 |

- **Accepted as 设置菜单 chose:**
  - zh-Hans 充电座 for the cradle (this file now says 充电座 too, §4.3 and §5); zh-Hant 充電座 and 電量不足.
  - The stamp's own row `KEY (door key)`, shown as KEY in English, because the `KEY` row is a keyboard key. Dropped on 2026-12-04 with `DOOR` and `NOTE`, once the stamps became icons (§3).
  - de AKTEN and ru ДОКУМ. on the soft key; ja 圏外 and ko 통화권 이탈 for `NO SVC`, the words phones there show.
  - HALL kept apart from CORRIDOR in every language.
- **Checked across rows:** in each language the card's click, hum and tone use the captions' words, and item 4 ends on the VISITOR's own sounds (R6). Every card row keeps its leading number, which the note strips (`WithoutNumber`).
- **`OPEN (document)`** is the phone's own row since 22:28, used only if 交互设计 draws OPEN as a word. Signed as drafted: zh-Hans 打开, zh-Hant 開啟, ja 開く, ko 열기, de ÖFFNEN, es ABRIR, fr OUVRIR, pt-BR ABRIR, ru ОТКРЫТЬ. The `OPEN` row stays the door's verb (ja 開ける).
- **Lengths:** the longest soft key is 7 letters (de NOTIZEN, ru ЗАМЕТКИ); the longest room name is 19 (es PUESTO DE SEGURIDAD, ru ЛЕСТНИЧНАЯ ПЛОЩАДКА).
- **Applied in main** (设置菜单, LANDINGS 22:28) and checked here: the ten rows read as signed above, and the JP faces gained 携 and 帯.

### 3.3 Four more words and the status line's budget (交互设计, 2026-12-03 23:16)

The phone core is in main (LANDINGS 23:05). 交互设计 asked for four words and measured the status line at 100 % on a desktop: about 20 columns after the battery, of which the date takes 8; a CJK character counts 2. So `NO SVC` shows beside the date only at 11 columns or fewer, and `LOW BATTERY` keeps the date beside it only at 11 or fewer.

**The four words, signed in all nine languages** (set as written; no AI round):

| English | Where | zh-Hans | zh-Hant | ja | ko | de | fr | es | pt-BR | ru |
|---|---|---|---|---|---|---|---|---|---|---|
| `UNTITLED` | a document with no title | 无标题 | 無標題 | 無題 | 제목 없음 | OHNE TITEL | SANS TITRE | SIN TÍTULO | SEM TÍTULO | БЕЗ НАЗВАНИЯ |
| `NO NOTES` | the empty Notes list | 无笔记 | 無筆記 | メモなし | 메모 없음 | KEINE NOTIZEN | AUCUNE NOTE | SIN NOTAS | SEM NOTAS | НЕТ ЗАМЕТОК |
| `NO DOCUMENTS` | the empty Documents list | 无文件 | 無文件 | 書類なし | 문서 없음 | KEINE AKTEN | AUCUN DOCUMENT | SIN DOCUMENTOS | SEM DOCUMENTOS | НЕТ ДОКУМЕНТОВ |
| `{0} NEW` | right of the Documents heading: unread pages | 未读 {0} | 未讀 {0} | 未読 {0} | 새 문서 {0} | {0} NEU | NON LUS : {0} | {0} SIN LEER | NÃO LIDOS: {0} | НОВЫХ: {0} |

- Each uses its language's own word for the screen (de AKTEN, ja 書類, ru ЗАМЕТКИ).
- `{0} NEW` counts unread pages (`records.UnreadCount`). Where a plural would have to agree with the number, the word is a label before it (fr, pt-BR, ru) or a phrase that never changes (es, de).

**The status words, refitted to 11 columns or fewer:**

| Word | Language | Was (columns) | Now (columns) |
|---|---|---|---|
| `NO SVC` | es | SIN SERVICIO (12) | SIN SEÑAL (9) |
| `NO SVC` | fr | AUCUN SERVICE (13) | HORS RÉSEAU (11) |
| `LOW BATTERY` | de | AKKU SCHWACH (12) | AKKUWARNUNG (11) |
| `LOW BATTERY` | es | BATERÍA BAJA (12) | CARGA BAJA (10) |
| `LOW BATTERY` | fr | BATTERIE FAIBLE (15) | BATT FAIBLE (11) |
| `LOW BATTERY` | ja | 電池残量低下 (12) | 残量低下 (8) |
| `LOW BATTERY` | pt-BR | BATERIA FRACA (13) | CARGA BAIXA (11) |
| `LOW BATTERY` | ru | НИЗКИЙ ЗАРЯД (12) | МАЛО ЗАРЯДА (11) |

- **Why fit them rather than let them give way.** `NO SVC` is the fiction's one visible proof that there is no signal (D12), and es and fr players would never see it. While `LOW BATTERY` shows, the date is the line DateWrong rewrites (§6), so it should stay in view.
- Each short form keeps a word of its caption or card where it can (de AKKU-, ja 残量低下, ru ЗАРЯД, fr BATT… FAIBLE). `RECHARGE` fits in all nine and stays.
- The handheld budgets come with 交互设计's next package; these words may need another pass then.
- **`OPEN (document)`:** the phone draws no OPEN word (USE opens; the reader's key reads BACK). The row is signed (§3.2); keep or drop it as 设置菜单's check needs. If 信息设计 draws OPEN later, it comes back with §3.2's words.
- **Applied in main** (设置菜单, 23:23) and checked here: all 44 rows (the four words in nine languages, the eight status words) read as above, and the JP faces gained 未. `OPEN (document)` stayed, its note marked signed, until 信息设计 answered (12-03 23:43: the look draws no OPEN); 设置菜单 dropped the row at 00:24 (LANDINGS), and its words stay in §3.2.

### 3.4 No break inside a measure (charger card item 4; 交互设计, 2026-12-04 08:36)

The phone now draws on 信息设计's fixed dot grid (main 08:30). 交互设计 saw the reader break item 4 of the card (§5) between a number and its unit, in en and ru. Run through the grid's own rules (`Wrap` in `FrontRoomsPhoneCanvas.Type.cs`: the reader's 132 dots, 20 columns after the `4 ` indent, the CJK faces' half and wide lists), seven of the ten languages break a measure today (⏎ is the line end):

| Language | Breaks today |
|---|---|
| en | `(3 ⏎ m)`, `(6 ⏎ m)` |
| fr | `(10 ⏎ pieds)`, `(20 ⏎ pieds)` |
| pt-BR | `(10 ⏎ pés)`, `(20 ⏎ pés)` |
| ru | `(10 ⏎ футов)`, `(20 ⏎ футов)` |
| zh-Hans | `（10 英 ⏎ 尺）`, `（20 ⏎ 英尺）` |
| zh-Hant | `（10 ⏎ 英尺）` |
| ko | `3 ⏎ m(10피트)` |

de, es and ja happen not to.

**Signed: a number never parts from its unit** (D15).
- **en, de, fr, es, pt-BR, ru:** the space inside each measure is U+00A0, as the memos already use it (ru `лестнице A`). The Latin wrap breaks only at U+0020, and U+00A0 draws as the space (decision 14), so the page looks the same.
- **zh-Hans, zh-Hant, ja:** U+00A0 cannot help here. The CJK wrap counts it as white space and breaks there, and it breaks between any two characters, so `英尺` and `フィート` can split as well. The measure is written closed up in Latin letters, `3m（10ft）`, which the wrap keeps whole as one Latin run. ja already printed `約3m`, and Chinese and Japanese spec cards print measures this way.
- **ko:** the Korean wrap breaks between words and counts U+00A0 as a space between words. The measure is closed up into one word, `3m(10피트)`, as `10피트` already was.
- **Two more no-break spaces in the same line,** where the language's own print rules want them, so the mark cannot start a line: fr before the colon (`CALMES :`), ru before the dash (`заряда —`).

**The fragments that change.** `\u00a0` stands for the character itself: in the tables it is written as the character (UTF-8 `C2 A0`), because `Parse` unescapes only `\n`; in C# the escape is fine.

| Language | Was | Now |
|---|---|---|
| en (the game file's line, and the key of all nine rows) | `10 ft (3 m)` · `20 ft (6 m)` | `10\u00a0ft (3\u00a0m)` · `20\u00a0ft (6\u00a0m)` |
| zh-Hans | `约传 3 米（10 英尺）` · `约传 6 米（20 英尺）` | `约传 3m（10ft）` · `约传 6m（20ft）` |
| zh-Hant | `約傳 3 公尺（10 英尺）` · `約傳 6 公尺（20 英尺）` | `約傳 3m（10ft）` · `約傳 6m（20ft）` |
| ja | `約3m（10フィート）` · `約6m（20フィート）` | `約3m（10ft）` · `約6m（20ft）` |
| ko | `약 3 m(10피트)` · `약 6 m(20피트)` | `약 3m(10피트)` · `약 6m(20피트)` |
| de | `3 m (10 Fuß)` · `6 m (20 Fuß)` | `3\u00a0m (10\u00a0Fuß)` · `6\u00a0m (20\u00a0Fuß)` |
| fr | `CALMES :` · `3 m (10 pieds)` · `6 m (20 pieds)` | `CALMES\u00a0:` · `3\u00a0m (10\u00a0pieds)` · `6\u00a0m (20\u00a0pieds)` |
| es | `3 m (10 pies)` · `6 m (20 pies)` | `3\u00a0m (10\u00a0pies)` · `6\u00a0m (20\u00a0pies)` |
| pt-BR | `3 m (10 pés)` · `6 m (20 pés)` | `3\u00a0m (10\u00a0pés)` · `6\u00a0m (20\u00a0pés)` |
| ru | `3 м (10 футов)` · `заряда —` · `6 м (20 футов)` | `3\u00a0м (10\u00a0футов)` · `заряда\u00a0—` · `6\u00a0м (20\u00a0футов)` |

- **Checked with the same rules:** no measure breaks in any language. The longest piece that can no longer break is 11 columns (fr `(10 pieds),`, ru `(10 футов),`), so it fits the indented line (20) and a double-type line (11) if D21 brings one. zh-Hans, zh-Hant and ja lose a line of item 4; en and ru gain one.
- **One landing:** the English line is the key of all nine rows (`FrontRoomsLanguage.T` matches it exactly). If 关卡设计's line and the nine keys change apart, every language shows the English card until both are in. So they change together, or 设置菜单 adds the new-key row beside the old one first and drops the old one after 关卡设计 lands; the two lines took that second order (12-04). A third copy comes when 游戏视觉 registers `paper_charger_card` (their D11 item 2): the catalog's lines then win over 关卡设计's array (`PhoneFileChargerCard`), so its item 4 must be §5's line exactly, or `T` misses in all nine languages (关卡设计's catch).
- **Unchanged:** what the English card says and how it looks, items 1–3, and the distances (A70's start values).
- **Applied in main** (设置菜单's nine rows at 08:57, beside the old ones; 关卡设计's line at 08:58) and checked here at 08:59: the game's line decodes to the new key, and each table has exactly one row for it, reading as signed (U+00A0 as the character: four in de, es and pt-BR, five in fr and ru, none in zh, ja and ko). No CR, no duplicate keys. Run through the grid's wrap rules on the live text, no language breaks a measure. 设置菜单 dropped the old rows at 09:00; checked here at 14:21, each table holds the new key's row and no old one. 游戏视觉's transcript, once registered, must match (above).

### 3.5 Soft hyphens for double type (A77 = C; 系统设计, 2026-12-04 14:19)

Red answered A77 with C (14:05). Past the fit on an iPhone the phone draws double type: 11 columns in the reader and the toast, 10 in notes and document titles (信息设计, `research/info_type/PHONE_SCREEN_SPEC.md` §3.4, VL518). The view breaks a word only where the word is longer than its line: after a hyphen of its own, else at a soft hyphen (U+00AD, drawn as `-`), else before the line's last column with a hyphen added, wherever that falls (`SICHERHEIT-` `SPOSTEN`, `пользовать-` `ся`). 信息设计 §11 asks this line for soft hyphens "in every word the phone may show that is longer than 10 letters".

**What was read.** Everything the phone files or shows, in ten languages, read from main on 2026-12-04:
- the plans' transcripts (P1–P5, and P6's fixed lines);
- the eight memos in each language's set (`Assets/Resources/WorldText/<lang>/Terminal/Content/`: head, body and sign, as the filer builds them);
- the card (§5), the room names (§3.1) and the phone's rows (§3.2, §3.3).

A word counts with its punctuation, as the view counts it.

**Signed: 87 words take soft hyphens** (D16): de 37, fr 16, es 9, pt-BR 7, ru 18.
- None in en: the longest is `Facilities.` (11 columns), which shows only in the reader, where it fits.
- None in zh-Hans, zh-Hant, ja and ko: their wraps break between characters (ko between words), and no Latin run in them is longer than a line.

**The rules:**
- **Order of preference.** Between a compound's parts first, then after a prefix or before an ending. A syllable break inside a part goes in only where that part alone is longer than a line (`Reini·gungs·mittel`, `Благо·твори·тель·ность`).
- **A mark only where the break reads well.** The view takes the furthest mark that fits, so every mark is an offer it may take. `Wand·steckdose` has no mark in `steckdose`, or `Wandsteck-` `dose` would win over `Wand-` `steckdose`.
- **Never one letter alone.**
  - French: never right after an elided article (`d'ac·cueillir`, not `d'·accueillir`).
  - Russian: never part й or ь from the letter before (`направ·ляйте`).
- **A no-break space holds.** A word glued by one (`l'escalier A.`, `escalera A.`, `лестнице A.`) breaks inside the word, never at the space.
- **Case does not matter.** Caps and lower case take the same marks (`SICHER·HEITS·POSTEN`, `Sicher·heits·posten`).

**The list.** `·` stands for U+00AD. Each word matches in any case, and the punctuation around it is not part of it:

```
de    Akku·warnung Aus·gehängte Aus·gehängten Aus·getragen Besucher·buch Bruch·linie Büro·schlüssel
de    Dienst·schluss Ein·getragen Ein·schlägt Geschäfts·zeiten Ge·spei·chert Haupt·eingang Haus·technik
de    Heraus·nehmen Mass·stäblich Nacht·runden Rauch·verbot Regel·geschoss Reini·gungs·mittel Schlies·sen
de    Schlüs·sel Schlüssel·ausgabe Schreib·tisch Schrift·feld Sicher·heits·dienst Sicher·heits·posten Teppich·reinigung
de    Treppen·absatz Treppen·haus·tür Treppen·häuser Treppen·türen Ver·schlossen Vorhänge·schloss Wand·pfeile
de    Wand·steckdose Zurück·gegeben
fr    Asso·cia·tion Bourdon·nement Cade·nas·sée Cari·ta·tive D'ac·cueillir D'ouver·ture D'évacua·tion
fr    Inter·diction L'esca·lier L'im·meuble L'inten·dance Pour·suivent Prin·ci·pale Raccom·pagner
fr    Respon·sable Verrouil·lées
es    Acom·páñelas Bene·fi·cencia Desac·tua·li·zado Devol·vieron Esca·lera Mante·ni·miento Proce·di·miento
es    Remode·lación Silen·cio·sos
pt-BR Desa·tua·li·zada Devol·vidas Escri·tó·rios Expe·diente Manu·ten·ção Proce·di·mento Silen·cio·sos
ru    Благо·твори·тель·ность Востре·бованные Выве·шенного Выве·шенному Лест·нице Направ·ляйте Обозна·чения
ru    Обра·щай·тесь Останови·тесь Отме·чай·тесь Пере·да·вайте Пользо·ваться Поне·дельник Посети·телей
ru    Продол·жается Пропус·кают Распи·сы·ваются Рас·ходятся
```

**Checked** with the view's own rule (`SplitLongWord`, `FrontRoomsPhoneCanvas.Type.cs` 206abe5b), at 10 and 11 columns, on every form found:
- No break is forced, and no piece is under two letters.
- At 11 columns, for example: `Wand-` `steckdose`, `Schlüssel-` `ausgabe`, `Geschäfts-` `zeiten`, `d'ac-` `cueillir`, `Manteni-` `miento`, `desatuali-` `zada,`, `благотвори-` `тельность.`.
- VL518's 15 sample words break exactly where 信息设计's marks put them (`TREPPEN-` `TÜREN`, `heraus-` `nehmen.`, `VERROUIL-` `LÉES.`, `bourdon-` `nement`, `SILENCIO-` `SOS:`, `ОСТАНОВИ-` `ТЕСЬ,`, `пользо-` `ваться`, …).
- Three pieces appear only where a word is longer than two lines (`SICHER-` `HEITS-` `POSTEN.`).

**Not marked:**
- The sound captions `[LADESCHALE KLICKT]` and `[ГУДИТ ЗАРЯДНОЕ УСТРОЙСТВО]`: the caption line draws them, not the phone.
- Item 4's measures `(10 pieds),` and `(10 футов),` (11 columns): they show only in the reader, where they fit (§3.4).
- P6's way line: an English draft today; its words get marks when they are signed (backlog).

**Where the marks live: a finding, and a proposal to 交互设计 and 信息设计.** The spec's §3.4 puts them in the tables. But the same rows and memo sets are drawn by two other renderers that do not know U+00AD:
- **The close-up's TEXT panel** (touch: `FrontRoomsTouchControlsView.BuildTranscript`; desktop: `FrontRoomsInspect.TranscriptText`).
  - It uses Unity's legacy `UI.Text`, which has no soft-hyphen rule. TextMeshPro has one, but the game does not use it.
  - Its two fonts draw U+00AD as a hyphen. SourceSerif4 maps it to its hyphen glyph (advance 312). IBM Plex Mono Regular has a visible glyph of its own (advance 600).
  - So the plan's TEXT panel would read `TREPPEN-TÜREN` in mid-line. The card would read `Wand-steckdose` there once `paper_charger_card` is registered.
- **The terminal**, which draws the memos from the same sets. Its grid puts `?` for any character outside its face (`FrontRoomsTerminalGrid.cs` lines 130 and 138), so a memo would read `Sicher?heits?posten`.

**Proposal: a phone-only list.**
- The list above becomes a resource only the phone reads; 交互设计 places it, for example beside `Phone.json`.
- Before the view splits a word longer than its line, it puts U+00AD where the list marks that word's letters. 信息设计's reference does the same, so the port stays equal.
- What it saves: no table row, memo set, key or other renderer changes. A word missing from the list still breaks as it does today.

**The alternative, marks in the text as §3.4 says,** needs three things:
- about 30 rows in five tables (de 15, fr 7, ru 6, es 1, pt-BR 1; 设置菜单与画质预设);
- the 20 memo files (four sets in five languages; this line's, rebuilt through `build_terminal_langs.py`);
- U+00AD dropped by the TEXT panel on both platforms and by the terminal.

The words are the same either way. Which of the two to build is 交互设计's and 信息设计's call.

**Chosen: the phone-only list** (交互设计, 2026-12-04 14:35).
- **When and where.** 交互设计 lands it with the double-type build, after N30. It goes in `Assets/Resources/Phone/PhoneHyphens.txt` beside `Phone.json`; 信息设计 agreed at 14:44, since that is their package's folder.
- **What the file holds.** The block above, byte for byte: its 15 lines between the fences, each ending in LF, sha1 5399f9c1. A line starting with `#` is ignored.
- **How the view uses it.** In a token longer than its line, the view finds each run of letters (an inner apostrophe included; ' and ’ alike) and looks it up in any case, as a whole word only. It inserts U+00AD at the marks, then `SplitLongWord` runs as before.
- **Who owns the words.** From the landing on they are this line's, changed by a CLAIM like any row.
- **Checked by 信息设计 too** (14:44, `W/info_type/phone/long_words.py`). Their reference's own wrap ran every string the phone shows, at the width it is shown at.
  - 70 tokens in five languages are longer than their line. With the list, none is forced and no piece is under two letters.
  - VL518's sheet, now reading the list, is the same pixel for pixel.
  - Their spec's §3.4 no longer puts the marks in the tables (985c568f), and `lcd_render` reads this block as it stands (536f02f1).
- **32 words never reach a line they overflow** in that scan. Some are in plan bodies, which the phone keeps only as a record (OPEN on a plan shows the map, D8); the rest fit the reader. They stay marked: a mark acts only in a word longer than its line, so it costs nothing, and a later width or screen finds them ready.

## 4. Note lines (spec §8, A71)

### 4.1 Rules
1. **Copied, never concluded.** A note is one sentence copied from its document, after a short source prefix:
   - a plan: its LEVEL;
   - a memo: its sign;
   - a paper: no prefix.

   Copying cannot conclude anything (A71), and each part already has its row in all ten tables, so a note needs no new translation.
2. **Which sentence.**
   - A plan's note is its item-4 line, without the list number.
   - The charger card's note is its item 1, without the number.
   - A memo's note is one whole `body` entry of the loaded set. Every language then has it as it stands; nothing is split into sentences.
3. **Strike conditions.** Each line's condition (`noteUse`) is authored with the line (§4.2). A line with no condition (`null`) is never struck. Struck lines stay in the list.
4. **Filed struck.** A note whose condition has already happened this run is filed already struck. Example: the floor's stair key was taken before its plan was read. The phone keeps the run's happened conditions for this (ask in §7).
5. **No duplicates.** The same note text on the same floor is kept once. Every document is still filed in DOCS.
6. **Case.** Notes keep their source's case: plans in capitals, memos in mixed case as the terminal shows them.

### 4.2 Conditions (`noteUse`)

| `noteUse` | Posted by | When |
|---|---|---|
| `key:stair:<n>` | 关卡设计 | floor n's stair key is taken |
| `stairdoor:<n>` | 关卡设计 | the player goes through floor n's stair door (leaves by the EXIT) |
| `dock` | 交互设计, on `Docked` (40 PH4 d) | the phone is docked (the first dock strikes the card's line, 40 beat 4.3) |

- **`<n>`.** This is the map's floor number, the same int as `FrontRoomsPhoneDocument.floor`. LEVEL 0 = 1, B1 = 2, and so on, as `FrontRoomsEgressSheetDraw.LevelText` counts (关卡设计 to confirm).
- **Nothing else is needed now.** "Desk reached" would always be true: every floor starts at its own security desk. There are no codes yet. When codes come (spec §8), `code:<id>` joins this table.

### 4.3 Every document the player can read in the current build

| # | Document | kind | id (proposed) | title | note | noteUse |
|---|---|---|---|---|---|---|
| P1 | Station plan, stair lock live (`placard_station_room`) | Plan | `plan:<n>:station` | `EVACUATION PLAN · LEVEL 0` | `LEVEL 0 · STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.` | `key:stair:<n>` |
| P2 | Station plan, Phase 0 (`placard_station_room_phase0`) | Plan | `plan:<n>:station` | same | `LEVEL 0 · EXIT BY STAIR, ONE FLOOR DOWN.` | `stairdoor:<n>` |
| P3 | Tutorial placard, Phase 0 (`placard_q16`) | Plan | `plan:1:q16` | `EVACUATION PLAN · LEVEL 0` | `LEVEL 0 · EXIT BY STAIR, ONE FLOOR DOWN.` | `stairdoor:1` |
| P4 | Stairwell landing copy, full (`placard_landing_B1` … `B10+`) | Plan | `plan:<n>:landing` | `EVACUATION PLAN · LEVEL Bn` | `LEVEL Bn · STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.` | `key:stair:<n>` |
| P5 | Stairwell landing copy, Phase 0 | Plan | `plan:<n>:landing` | same | `LEVEL Bn · EXIT BY STAIR, ONE FLOOR DOWN.` | `stairdoor:<n>` |
| P6 | Live EGRESS sheet (lost player, `FrontRoomsEgressSheetDraw.Transcript`) | Plan | `plan:<n>:sheet:<k>` (its SHEET A-k) | its first line | the floor's item-4 line, as P1 on a station floor, else as P2 | as P1, else as P2 |
| M1 | `interoffice.json` memo 0 (R.M., Fire alarm procedure) | Terminal | `memo:interoffice:0` | `R.M., Facilities · Fire alarm procedure` | `R.M. · Breaking a window sounds the alarm.` (body[3]) | null |
| M2 | `interoffice.json` memo 1 (D.K., After hours) | Terminal | `memo:interoffice:1` | `D.K., Security · After hours` | `D.K. · After hours the main entrance is locked.` (body[0]) | null |
| M3 | `terminal_1.json` memo 0 (D.K., Key sign-out) | Terminal | `memo:terminal_1:0` | `D.K., Security · Key sign-out` | `D.K. · Please do not lend your key. Each key is signed out to one person.` (body[4]) | null |
| M4 | `terminal_1.json` memo 1 (R.M., Remodeling) | Terminal | `memo:terminal_1:1` | `R.M., Facilities · Remodeling` | `R.M. · Until it is finished, a floor may differ from its posted plan.` (body[1]) | null |
| M5 | `terminal_2.json` memo 0 (R.M., Carpet cleaning) | Terminal | `memo:terminal_2:0` | `R.M., Facilities · Carpet cleaning` | `R.M. · The carpet may still be damp on Monday.` (body[3]) | null |
| M6 | `terminal_2.json` memo 1 (D.K., Lost and found) | Terminal | `memo:terminal_2:1` | `D.K., Security · Lost and found` | `D.K. · Items found on the night tours are kept at the security desk for 30 days.` (body[0]) | null |
| M7 | `terminal_3.json` memo 0 (D.K., Visitors) | Terminal | `memo:terminal_3:0` | `D.K., Security · Visitors` | `D.K. · After 1800, visitors are admitted only if a tenant has called the desk.` (body[3]) | null |
| M8 | `terminal_3.json` memo 1 (R.M., No smoking) | Terminal | `memo:terminal_3:1` | `R.M., Facilities · No smoking` | `R.M. · As of the first of the month, there is no smoking anywhere in the building.` (body[0]) | null |
| G1 | The charger card (new, §5; read at the set's first take) | Memo | `paper:charger_card` | `HALVERSON VISITOR · CHARGER` | `Charge in the cradle at any wall outlet.` (item 1, without its number) | `dock` |
| G2 | The night desk's daily activity report (`station_dar`), only once it is registered as readable | Memo | `paper:dar` | `{DAR_DATE}  NIGHT  DESK` | `0200  TOUR 3` | null |

**The same notes in zh-Hans** (from the existing rows and `terminal_sets/zh-Hans`; nothing new):
- P1/P4: 第 0 层 · 楼梯门已上锁。钥匙在保安台。
- P2/P3/P5: 第 0 层 · 走楼梯撤离，下一层。
- M1: R.M. · 打破窗户会触发警报。
- M2: D.K. · 非办公时间，大楼正门上锁。
- M3: D.K. · 请勿外借钥匙。每把钥匙只登记给一人。
- M4: R.M. · 装修完成前，楼层可能与张贴的平面图不符。
- M5: R.M. · 周一地毯可能仍有些潮湿。
- M6: D.K. · 夜间巡查拾到的物品在保安台保管 30 天。
- M7: D.K. · 1800 以后，访客须经租户致电保安台方可进入。
- M8: R.M. · 自本月一日起，大楼内全面禁止吸烟。
- G1: 在任意墙上插座用充电座充电。 (the card's own row, §5)

**How the filers build each field:**
- **Plan note:** the `LEVEL …` row, then ` · `, then the item-4 row without its leading `4 `. Each part goes through the language table, as the close-up's TEXT panel does.
- **Plan body:** the close-up's transcript, minus the `\u0002` head lines and the `\u0001` marks. OPEN on a plan shows the map (D8), so the body is only a record.
- **Memo title:** `head[0].value · head[3].value` (FROM · RE) of the loaded set.
- **Memo body:** the head lines (label and value), the body entries (an empty entry is a blank line), and the sign.
- **Memo note:** `sign · body[i]` of the loaded set, with i from the table.
- **When a memo is filed:** when it opens in Read Memo. Seeing it in the list does not count.
- **When the card is filed:** when the set's hand-off close-up closes at its first take (40 beat 3.3). Its body is §5's transcript.

**Not filed** (looks, signs and programs, not pages):
- the key sign-out sheet, the visitor register and the key plate (one-line looks);
- door signs (READ SIGN);
- the station TV (WATCH TV);
- the terminal's Main Menu, Print Queue and Help;
- clocks and alarm devices.

If one of these later becomes a page to read, it gets a line in this table first.

## 5. The charger card (spec §9, A70; 教程设计 40 beat 3.3, §5, PH8)

- **What it is:** a printed card that comes with the charging set. Every player who takes the set reads it, in the take's hand-off close-up (a reading close-up, so the world pauses; 40 beat 3.3).
- **Why a card and not a page:** this line's first draft was a longer user's-guide page lying beside the set, optional to read. 教程设计's form is better on both counts, so it replaces the draft:
  - A page left beside the set would often be missed (40 §2.4).
  - Four items read on one screen at the XAG sizes (40 §5: "at most four lines").
- **Filing and the first strike:** the card is filed as G1 when that close-up closes. Its note is struck at the first dock (`dock`), the first strike-through the player sees (40 beat 4.3).
- **The noise rule (A70) is item 4:** the three sounds that carry, with their distances, then "Nothing else on the VISITOR carries." There is no word about anyone listening, and no RUN or HIDE advice. The sentence names the VISITOR so that a player cannot read it as "nothing I do is heard": steps are heard, as the controls legend says (`SLOW · UNHEARD`, `SLOW · QUIET STEPS`). This is 教程设计's R6 point, taken 12-03.
- **Numbers:**
  - The distances are A70's start values (3 m, 3 m, 6 m). If 系统设计 changes them, the card is re-signed.
  - Durations are left out: 240 s, 18 s and 60 s are start values, and a printed four-minute battery would break the fiction of a real device.
  - Feet come first in the English (a 1990 US print), with metres in brackets. Metric languages put metres first.
  - A number never parts from its unit (§3.4, D15): U+00A0 inside each measure in the Latin scripts; zh and ja print `3m（10ft）`, ko `3m(10피트)`.
- **Lamps:** item 2 names 游戏视觉's two cradle lamps (40 PH7). They are built (LANDINGS 2026-12-03 22:58), and the game's card carries this line.
- **Look:** mixed case, as a maker's card; the building's plans stay in capitals. The print is a placeholder until 平面视觉 is back (paused since 11-13). The numbered items follow the plans' own "1 WALK, DO NOT RUN." form.

Transcript (`FrontRoomsInspectCatalog` format, proposed id `paper_charger_card`; a card has no regions):

```
"paper_charger_card", new[]
{
    "HALVERSON VISITOR · CHARGER",
    "1 Charge in the cradle at any wall outlet.",
    "2 Red lamp: fast, to about three quarters. Green lamp: slow, to full.",
    "3 Lift the VISITOR out at any time. It cannot be used in the cradle.",
    "4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10\u00a0ft (3\u00a0m), the low-battery tone about 20\u00a0ft (6\u00a0m). Nothing else on the VISITOR carries.",
}
```

zh-Hans draft, in the same order (for 设置菜单与画质预设's tables; 叙事设计 signs):

| English | zh-Hans |
|---|---|
| HALVERSON VISITOR · CHARGER | HALVERSON VISITOR · 充电器 |
| 1 Charge in the cradle at any wall outlet. | 1 在任意墙上插座用充电座充电。 |
| 2 Red lamp: fast, to about three quarters. Green lamp: slow, to full. | 2 红灯：快充到约四分之三。绿灯：慢充到满。 |
| 3 Lift the VISITOR out at any time. It cannot be used in the cradle. | 3 随时可以取出 VISITOR。放在充电座上时无法使用。 |
| 4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10 ft (3 m), the low-battery tone about 20 ft (6 m). Nothing else on the VISITOR carries. | 4 在安静的地方：充电座的咔哒声和充电器的嗡嗡声约传 3m（10ft），低电量提示音约传 6m（20ft）。VISITOR 的其他声音都传不开。 |

In item 4's English the space inside each measure is U+00A0, as in the transcript above (§3.4); that line is the tables' key.

## 6. Phone events (spec §10, A73)

**Rules for all five:**
- **Only after the set is taken (`HasCharger`).** This keeps A73's floor-1 rule under either placement of the set. It also follows 教程设计's proposed rewording, "no phone event before the charging set is taken" (40 §3.2; 系统设计 to reword): the battery's lessons come before the screen misbehaves on purpose.
- **When it fires:** each fires at most once per run, only while the phone is `Up`, its screen alive (not `Dead`) and the reader closed. Otherwise it stays armed.
- **One per floor:** a floor shows at most one event; whichever fires first takes the floor.
- **Disarming:** leaving the floor disarms that floor's event.
- **Nothing else reads into it:** nothing reads the Relay, and an event makes no sound (cosmetic key clicks come only from the player's own presses).
- **REDUCE SCREEN EFFECTS:** the content is the same, with no transition (no flicker, noise or sweep). PlanGarbled is one still wrong frame and then right, at most two changes, never a loop.
- **Same everywhere:** identical on desktop, iPhone and iPad.
- **Who runs it:** 关卡设计 hosts the triggers (the rooms are theirs) and calls `FrontRoomsPhone.PlayEvent(type, seconds, text)`. The "entry room" of a floor is the first room `EnterRoom` reports on that floor.

| # | Floor (n) | Type | Anchor room | Armed | Fires | `text` | s | Why |
|---|---|---|---|---|---|---|---|---|
| E1 | wherever the run's first dock is (LEVEL 0 under A75 as recommended, B1's station under 40 §3.2 C, or a landing) | DateWrong | the room of the first dock | at the first `Undocked` | the next time the phone is `Up` in that room (a raise that grabs from the dock counts) | the DAR's night (`RunStamp`, MM-DD-YY), and `2:00 AM` if the status line shows a time | 3 | The station paper's night ends at `0200  TOUR 3`, and WTCZ 61 signs off at 2 AM. It comes after the set and the first charge, clear of 教程设计's beats 3 and 4, and under either placement of the set. It reads like a clock reset after power, until the player knows the date. |
| E2 | B2 (3) | PlanGarbled | the entry room | on entering | the Map shown there | null | 2 | The first floor after the set for most players. B2's stored plan is drawn wrong for one still frame (walls and doors in the wrong rooms), then right. With no plan stored, the walked rooms are drawn wrong instead. Every plan says THIS FLOOR MAY DIFFER FROM PLAN; M4 says the same. B1 is left to E1, since under C the first dock is usually at B1's station. |
| E3 | B3 (4) | ForeignNote | the room where the player files a memo on B3 | at `Filed("memo:…")` on floor 4 | Notes shown in that room | `LEVEL B3 · YOU ARE HERE` | 5 | Right after the player takes a note, a line they did not write: one more line on top, not struck and not stored. It uses only plan words, whose rows exist. If no memo is read on B3, there is no event. |
| E4 | B5 (6) | DateWrong | the room of the floor's stair door | on entering | the phone `Up` there | today's month and day one year back (…-89) | 3 | The year the plans were printed (PRINTED 11/89), shown at the door out. |
| E5 | B7 (8) | ForeignNote | the entry room | on entering | Notes shown there | `LEVEL 0 · YOU ARE HERE` | 5 | Deep down, a line insisting the player is on LEVEL 0. |

- No other floor has an event of its own (B1, B4, B6, B8, B9, B10+). E1 can still fall on one of them, since it follows the first dock.
- Five events across a full run, and fewer in a short one, keeps them rare.
- Both ForeignNote lines are made of existing rows (zh-Hans: 第 B3 层 · 您所在位置; 第 0 层 · 您所在位置).

## 7. Asks (sent to each line's inbox on 2026-12-03)

- **交互设计:**
  1. Use §3's words as final, with `NO SVC` added to the status line (handset body only, lowest priority).
  2. Records: keep this run's happened conditions. `FileDocument` files a note already struck if its condition has happened. The same note text on the same floor is kept once.
  3. Post `Happened("dock")` on `Docked` (40 PH4 d).
  4. Draw the events as §6 says. ForeignNote is one transient line on top of Notes. PlanGarbled is one still wrong frame. DateWrong replaces the status line's date text. All silent.
  5. Dates as MM-DD-YY.
- **关卡设计:**
  1. File P1–P6 at the close-up's exit with §4.3's fields. Post `Happened("key:stair:<n>")` and `Happened("stairdoor:<n>")`, and confirm `<n>`.
  2. Host §6's triggers.
  3. File the card (G1) when the set's hand-off close-up closes.
  4. Show §3's prompts: `TAKE CHARGER`, `CHARGE PHONE`, `NO CHARGER`, `TAKE PHONE`.
- **游戏视觉:**
  1. The terminal files M1–M8 when a memo opens in Read Memo (§4.3).
  2. The card in the set's hand-off close-up, with its transcript (§5) added to `FrontRoomsInspectCatalog`. No words on the cradle lamps.
  3. The marks in §2 (already sent).
- **教程设计:**
  1. Your card, note, `dock` and §5 strings are adopted and signed, with the noise rule as the card's item 4 (please check that item 4's length fits your four lines).
  2. E1 follows the run's first dock, and every event waits for the set, so §6 holds under A75 as recommended and under your C.
  3. PH8's "how a read plan reaches the phone" is §1.4.
  4. On PH7's "no brand": the set carries the fictional HALVERSON (§2).
- **设置菜单与画质预设:** new rows for §3's new words and §5's card. zh-Hans drafts are here; the other eight languages go in as AI drafts in your tables, and 叙事设计 signs them. Note lines and event texts need no new rows.
- **Added later on 2026-12-03, after 关卡设计's 21:51 note (§3.1):** 关卡设计 by message (the signed names; split the stairwell name). Inbox lines to 交互设计 (draw the name through the language tables; up to 19 characters), 设置菜单与画质预设 (rows LANDING, OFFICE, ROOM, CORRIDOR, HALL, POOL; SECURITY DESK and STAIR A exist) and 平面视觉 · 信息设计 (the lengths).

- **Added on 2026-12-04, after 交互设计's 08:36 note (§3.4):** inbox lines and messages to 关卡设计 (item 4's English line in `ChargerCard`, `FrontRooms3DGame.Phone.cs`) and 设置菜单与画质预设 (the nine rows' key and text), to land as one; 交互设计 told.
- **Added on 2026-12-04, after 系统设计's 14:19 note (A77 = C, §3.5):** inbox lines and messages to 交互设计 and 平面视觉 · 信息设计, with the signed list and the proposal on where the marks live (theirs to choose). The phone settings rows' words wait for 设置菜单与画质预设, who builds them now.

## 8. Decisions and why

- **D1 · The maker is HALVERSON.**
  - The name check was clear (§Sources 9).
  - A plain American surname sits with the world's other invented names (FLOORPLATE, TRI-COUNTY BUSINESS, FAIRVIEW, WTCZ-TV 61).
  - A radio maker's lineage ties the cradle to the empty radio charger on the security counter.
  - VANTRELL, TELVANE and TELLAN were also clear, but read as invented tech names.
- **D2 · The model is VISITOR.** It names what the handset is for and agrees with the player's role. No product of the period with this name was found.
- **D3 · No signal, because it belongs to the building's own cordless system and none of the base stations answers (`NO SVC`).**
  - This keeps Red's 手机 (A74's recommended handset).
  - It gives a reason true to the period: in-building cordless phones existed by 1989.
  - It leaves the silence unexplained, which suits the game.
- **D4 · Room markers send, the phone only listens.** The period systems found people room by room. Reversing the direction means the building records nothing and the phone hears nothing about anyone. Rule 11 then holds inside the fiction, not only in the code.
- **D5 · Pages copy by infrared, and only from what is read.** This is A66 and A71 in the fiction. There was an infrared page link by 1986 (HP).
- **D6 · A tilt switch.** It gives A69 its in-world reason (drain only while raised) without a menu or a standby state.
- **D7 · Note lines are copied sentences, with a source prefix.**
  - A71 forbids conclusions, and a copy cannot conclude.
  - Every part already has rows in all ten tables.
  - The only "uses" in the build are a key taken, a stair door passed and a dock, so plan lines strike on the first two and the card's line on the dock.
  - Memo lines never strike: they are standing notices, not steps.
  - A "desk reached" condition was dropped, because every floor starts at its own desk.
  - The memo key line (M3) was not tied to taking a key, because the line is not used up by it.
- **D8 · An EGRESS sheet's note is the floor's item-4 line, not its way line.**
  - The way line's "ON YOUR LEFT" is true only at the wall.
  - The stored plan already keeps the printed route.
  - The Draft* way words are still unsigned (the 11-12 item, next on this line).
- **D9 · Choosing the memo lines.** Each memo gives the sentence that matters most to someone crossing the building at night: the window alarm (M1), the locked main entrance (M2), the plan that may differ (M4).
  - The warden line (M1 body[1]) and the hourly tours line (M2 body[5]) were not taken, so the phone never points at what walks the floors.
  - The 0700 key line (M3 body[3]) was not taken, so it cannot read as a time limit.
  - M7 keeps the question of who called the desk.
- **D10 · The manual page is 教程设计's charger card, with the noise rule as its item 4.**
  - The card is read at the set's first take, which every player who takes the set sees. This line's first draft, an optional user's-guide page beside the set, would often have been missed.
  - Four items fit one screen at the XAG sizes.
  - Its note, struck at the first dock, teaches how Notes keep count (40 beat 4.3).
  - It teaches A70 as a period courtesy note ("IN QUIET PLACES"), with no RUN or HIDE advice and nothing about anyone listening.
- **D11 · The events.**
  - Each one is a different place and beat: the first charge, the first floor after the set, right after a note, the door out, deep down.
  - Each uses only the contract's three types and existing words.
  - Every event waits for the set, and E1 follows the first dock, so the plan holds whichever way Red decides A75 (40 §3.2 A or C), and the battery's lessons come first.
  - E2 moved from B1 to B2: under C, B1's station is usually where the first dock and E1 happen.
  - E3 needs a memo read on B3, so it is rarer still.
- **D12 · The screen words are signed as drafted** (交互设计 D8, 教程设计 40 §5), because the research gave no reason to change them.
  - `NO SVC` is the one addition, as the fiction's visible proof that there is no signal.
  - `LOW BATTERY` and `RECHARGE` replace this line's first draft of no battery word: 教程设计 showed that a word that stays on keeps the warning and the dark screen from reading as an A73 event.
- **D13 · Room names follow the printed plans (§3.1).**
  - The station and the exit take the plans' own words, SECURITY DESK and STAIR A. The phone, the plan, the note line and the key fob then say the same thing at the same place, and both rows already exist in every language table.
  - The arrival stairwell is LANDING: the plans give it no name, and a stair word there would point at a way down that is not there.
  - 关卡设计's other drafts stay: they are the plain words of the period.
  - Names, not numbers: §1.3 said "number" until 12-03, but no plan prints a room number, so a number would match nothing the player has read.
- **D14 · The ceiling marker is flat, with a smoked window and a steady green lamp** (游戏视觉's change, 2026-12-03).
  - A round head with a red window reads as the alarm detector, and red is the alarm colour, so players would fear every marker.
  - The fiction is unchanged; only the look leaves the alarm family. The lamp never changes, so rule 11 holds.
- **D15 · A number never parts from its unit on the phone (§3.4, 交互设计's note of 2026-12-04).**
  - A measure split over two lines reads as two things ("3", then "m") on the one card that teaches how far the phone's sounds carry.
  - U+00A0 is the fix where the grid breaks only at spaces (the Latin scripts). The CJK and Korean wraps count it as white space, so there the measure is written so that it cannot break: closed up in Latin letters (zh, ja), or as one word (ko).
  - All ten follow the rule, including de, es and ja, which do not break today, so a later change in the words, or double type (D21), cannot bring the breaks back.
- **D16 · Soft hyphens for double type: the 87 words of §3.5 (A77 = C; 信息设计 §3.4 and §11).**
  - Double type leaves 10 or 11 columns. Without a mark the view cuts a long word before its last column wherever that falls: `SICHERHEIT-` `SPOSTEN`, `пользовать-` `ся`.
  - The marks go only where the break reads well, because the view takes the furthest mark that fits. Compound parts come first, then a prefix or an ending. A syllable inside a part is marked only where that part alone is longer than a line.
  - The marks are signed as words, not as rows, so they serve either home for them (§3.5).
  - A phone-only list keeps them off the close-up's TEXT panel and the terminal, which would draw them as `-` and `?`. 交互设计 chose it on 12-04 at 14:35.

## 9. 教程设计's §3d words: the stored plan, the low battery, the hide rule, the warning (signed 2026-12-19)

教程设计's plan (`research/tutorial/10_proposal.md` §3d; rows TW5, TW6, TW10, TW11 in `20_requests.md`), decided by Red in 教程设计's chat 12-19 19:1x PST (「全部按推荐」 for D1-D4, reported by 教程设计). Rows: `~/FrontRoomsNarrativeWork/phone_hide_warning/rows/<item>/<code>.tsv` and `SHA1S.txt`; the tool `words.py` checks every character in the phone faces and the UI faces (0 problems). Each row lands with the code that asks for it, on Red's 「批准落地」 in the carrying line's chat.

| Item | Where | English | 简体中文 | Carrier |
|---|---|---|---|---|
| TW5 | phone map legend, row 3: a plan a terminal stored | `PLAN STORED` | 已存平面图 | 交互设计 · 手机地图 |
| TW5 | the same row: a plan the player read (TR17) | `PLAN YOU READ` | 读过的平面图 | the existing row, signed now |
| TW6 | phone glass, the first low-battery warning, under `LOW BATTERY` | `CHARGE AT AN OUTLET` | 请到插座充电 | 交互设计 |
| TW2 | touch's name for the phone raise, before `HOLD UP THE VISITOR PHONE` at the reception terminal | `SWIPE` (the existing row, signed) | 滑动 | 交互设计 · 手机与规则教学 |
| TW10 | phone RULES page; replaces `HIDE WHEN IT COMES.` | `HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN.` | 在它看见你之前躲起来。它听见你躲进去，就会看里面。 | 交互设计 (codex) |
| TW10 | caught card, the alarm log (TR5) | `LOCATED: HEARD GOING IN` | 发现：躲入时被听见 | 关卡设计 |
| TW11 | phone RULES page, filed in S3 | `WHEN THE LIGHTS FLICKER, IT IS NEAR.` | 灯闪烁时，它就在不远处。 | 交互设计 (codex), after the zone look is in main (D3) |
| TW13 | phone RULES page, filed in S3 (with TW11) | `IN THE GRAY, THE WALL ARROWS POINT TO IT, NOT THE WAY OUT.` | 变成黑白的地方，墙上箭头指向它，不再指路。 | 交互设计 (codex), after the zone look |
| TW13 | the last guard's hint, a floor with no station (`Anomalies.cs` 289) | `There is no key on this floor. The EXIT is unlocked: follow the arrows, but never in the gray.` | 这层没有钥匙。出口没有上锁：跟着箭头走，但在变成黑白的地方别跟。 | 关卡设计 |
| TW13 | the last guard's hint, a station floor whose plan gives no direction (`Anomalies.cs` 297) | `The stair key hangs in the cabinet by the TV. Take it, then follow the arrows to the EXIT, but never in the gray.` | 楼梯钥匙挂在电视旁边的钥匙柜里。拿上它，再跟着箭头走到出口，但在变成黑白的地方别跟。 | 关卡设计 |
| TW13 | the same two hints from B2 down, where forged hollow arrows appear (关卡设计's floor check) | `…follow the solid arrows, but never in the gray.` / `…then follow the solid arrows to the EXIT, but never in the gray.` | …跟着实心箭头走… / …再跟着实心箭头走到出口… | 关卡设计 |

**Why these words:**
- **TW5.** `PLAN STORED` is the signed `NO PLAN STORED` without the NO, so the empty screen and the legend share one phrase; de says `PLAN IM SPEICHER`, because a legend row holds two lines of 9 columns in double type and `GESPEICHERT` would split over three (交互设计 · 手机与规则教学, 19:4x). `PLAN YOU READ` stays for a plan the player read; its nine drafts are signed as drafted (ru `ПЛАН ПРОЧИТАН` fits the same two lines; `ПРОЧИТАННЫЙ` would break mid-word).
- **TW6.** de `AN STECKDOSE LADEN` (one line in single type). The line names the place, as the charger card does (`1 Charge in the cradle at any wall outlet.`). It stays true without the charger: an outlet then answers `NO CHARGER`, and set 21's night note says where the charger is. The warn bar keeps `LOW BATTERY` above it, so the line does not repeat it. It is in the VISITOR's own imperative (`RECHARGE`, `CHARGE PHONE`), and at 19 characters it is as long as the toast `STAND STILL TO READ`.
- **TW10.** TR22's meaning. `IT LOOKS IN` (TR22 drafted `IT LOOKS`) says it checks the hiding place, and pairs with `GO IN`. The register is the codex's: informal where a rule addresses the player (de du, es tú, ru ты, ko plain; fr vous, pt-BR você, ja plain), as in `IT MAKES ITS ROUNDS. NOISE BRINGS IT STRAIGHT TO YOU.`. The card line follows TR5's alarm log (`LOCATED: BY SIGHT`, `BY CONTACT`, `DOOR THROWN`).
- **TW11.** It sets each language's flicker verb (de flackern, es parpadear, fr clignoter, pt-BR piscar, ru мигать, zh 闪烁 / 閃爍, ja ちらつく, ko 깜박이다) and reuses placard line 3's noun for the lights (LICHTER, LUCES, LUMIÈRES, LUZES, СВЕТ, 灯 / 燈, 照明, 조명). Line 3 and the arrow legend reuse both once the lighting is picked; until then line 3 stays held (Red 12-19 08:21:13). NEAR, not HERE: the words never say where it is. fr says `ÇA APPROCHE`, because `ÇA EST` is not French.
- **TW13** (Red 12-19 19:27 in the zone-look chat, relayed by 教程设计: 「指向怪物」, in the gray the wall arrows point at it; outside it they point the way out; B2's hollow ones lie). The rule says what the player must not do (follow them in the gray) and why. One word for the gray in each language, the same in the rule and the hints: de `im Grau`, es `en lo gris`, fr `dans le gris`, pt-BR `no cinza`, ru `в серой зоне`, zh `变成黑白的地方` / `變成黑白的地方`, ja `グレーの中`, ko `회색 속` (灰 and 色 are not in the phone faces). The arrows keep the legend's own words (WANDPFEILE ZEIGEN DEN WEG, SEÑALAN EL CAMINO, INDIQUENT LE CHEMIN, APONTAM O CAMINHO, УКАЗЫВАЮЩИЕ ПУТЬ, 指路, 道を指す, 길 표시). GRAY is US spelling, as the building is. The guard's hints say `never in the gray` without `it`, which would read as the EXIT there.
- **Faces.** zh avoids 若, 往 and 附, which the phone or UI faces lack: the hide rule's "if" is carried by the clause itself, and NEAR is 不远处; zh-Hant says 不要跟 (別 is not in its UI face). The guard's hints also print on the office terminals, whose CJK faces are cut from WorldText and tokenWords only: set 30's CJK copies carry every {GUARD_HINT} and {GUARD_RUN} sentence in tokenWords (map_events, 12-17; one set serves the shared face), so TW13's package swaps the two old hints there for the four new ones and re-cuts the faces (关卡设计, face_cjk.py; they lack zh-Hans 但 变 实, zh-Hant 但 填 滿 白 變 黑, ko 색 채 today).

- **TW2** signs the existing `SWIPE` row rather than a new `SWIPE IN`: the settings already name the touch PHONE control `SWIPE`, as `TAB` and `Y` name it on keys and pads, so one word names it everywhere; the edge mark's chevron shows where it starts.
- **TW13's B2 variants** (关卡设计 19:4x: forged turn sets begin on B2; Red 12-17 made untrustworthy arrows hollow, 「空心」): `solid` is the hollow arrows' opposite. zh-Hans `实心箭头` (空心's opposite); zh-Hant `填滿的箭頭` and ko `채워진 화살표` (filled), ja `中が空でない矢印` (not empty inside), because 心 (zh-Hant UI), 찬 (ko) and 塗, 詰, ふ (ja) are not in the faces.

**Also from TW13 and the 09:13 ruling** (Red: 「暗电路交给 W1 的痕迹」; `territoryShed` off in main 12-19 19:00):
- **The arrow legend** is re-signed with placard line 3 when the lighting is picked (it is baked into the plan art and written in `FrontRoomsLandingPlacardSheets.cs`, `FrontRoomsEgressSheetDraw.cs` 1557 and `FrontRoomsTouchPlaytestDriver.cs` 2505). English draft: `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS FLICKER (NOT IN THE GRAY)`; the parentheses follow the legend's own `STAIR (EXIT)` and `SECURITY DESK (KEY)`.
- **Set 31, the last guard's B2 memo `The lights`, still teaches the dark circuits** (`Down here a whole room of lights goes out at once…`, `The dark is where it has been.`, `If a room is on its emergency lights, I keep out of it.`), which Red handed to W1's trace. English draft, to land with W1's wall look (the trigger CS6 waits on), RE `The walls`: `Down here the walls tear open where something has stood a while.` / `Not damp. Not age. The fresh tears are where it has been.` / `If a wall is freshly torn, I keep out of that room.`, then `{GUARD_HINT}` and `{GUARD_RUN}` as now. Sets 30-35 and their nine copies are still 关卡设计's AI drafts (map_events, 12-17) for this line to sign.
