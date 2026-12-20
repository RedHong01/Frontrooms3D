# 70 · Terminal strings: the C19 program (叙事设计, 2026-10-30)

**Status (2026-10-30 15:15):**
- **In main:** §2–§3 as `Assets/Resources/Terminal/Content/interoffice.json` 83d5f14c (§7 lists how it landed). Readable terminals are not on in the game yet, so nobody has seen these strings on screen; 游戏视觉's next capture will show them.
- **Installed (2026-10-30 15:24):** the Phase B memo pool (§6) as `Resources/Terminal/Content/terminal_1.json` (74973f66), `terminal_2.json` (26ffac7e) and `terminal_3.json` (24dbb071). 关卡设计 deals keys 0–3; key 0, or a key with no file, shows `interoffice.json`.
- **Layout check:** a script mirroring `FrontRoomsTerminal.cs` (widths, rows, tokens, 1990 calendar) reports 0 problems on main and on sets 1–3.

**Why now.** Red answered the terminal questions on 2026-10-30 in 游戏视觉's chat (systems.json C19, C20, A38):
- C19, 10:58: "在这里选择在那个时代的电脑操作系统所使用的交互方式";
- C20 and A38 at 10:59.

游戏视觉's spec `computer_ui/41_c19_period_interaction.md` (§7) orders the work: "1. The face (平面视觉) and the MAIN strings (叙事)." This page delivers step 1, the MAIN strings (N2, 0.5 d). It also corrects the spec's draft strings for the other panels wherever they break a string rule, so nobody builds on them. The memo pool (8 memos) comes with Phase B (§6).

**Rules applied:**
- `20_design` §8.6 (no brands; dates on the live calendar; teaching true for the shipping Relay; no warning cues; no door advice before RELAY step 4);
- `41` §4.3 (no login, code or lock-out) and §4.6;
- `41` §6.4 case: the program name and memo field labels in capitals, panel titles in Title Case, everything else in sentence case;
- every character in the C20 face: ASCII plus `─ │ ┌ ┐ └ ┘ ├ ┤ █ ↑ ↓ ← → ■`. There is **no `·`**, so none is used here.

## 1. The program's name: `OFFICE MEMO` (replaces the draft `INTEROFFICE`)

`InterOffice` was Oracle's groupware product in the mid-1990s (trade press: Tech Monitor, "Oracle boosts InterOffice groupware with dedicated division"; Computing, "Questions for Oracle InterOffice"). That makes it a real product name, which rule 1 forbids. It is the same case as WXRM-LP.
- `OFFICE MEMO` is generic, says what the program holds, and reads as an in-house tool from a tenant's own IT person (D6 (a)).
- It appears on row 1 of every panel and in HELP's leave row.
- 游戏视觉 changes the 10 places in `41` and the mock's frames when convenient. The mock that was shown to Red asked nothing about the name.

## 2. MAIN (the front page and the glance): signed

| Slot | String | Notes |
|---|---|---|
| Row 1, col 2 | `OFFICE MEMO` | program name, capitals |
| Row 1, centred | `Main Menu` | panel title |
| Headline (7 block rows) | `MEMOS` | kept from the mock |
| Second line (5 block rows) | `2 UNREAD` / `1 UNREAD` / `ALL READ` | `ALL READ` is the zero word `41` §3.3 asks for. All three are 8 characters, so the block line never changes width. 平面视觉's second-line block alphabet needs `1 2 A D E L N R U` and the space |
| Memo item | `■ R.M., Facilities  Fire alarm procedure` + the date right-aligned (`10/30/90` style) | Writer plus subject (changed 2026-10-30 from `Memo from R.M., Facilities`), so a second terminal's menu never looks like the first. `■` only while unread. Writer padded to 18 columns so the subjects line up |
| Memo item | `■ D.K., Security    After hours` + the date | **`Security` was `Night Desk`.** One name per thing: the player knows that post as the `SECURITY DESK` (placard, legend, counter front). `NIGHT  DESK` stays only as the shift column in D.K.'s own log |
| Item | `Print queue` | |
| Item | `Help` | last, as CUA puts it |
| Row 24, on a memo | `Read the memo from R.M., Facilities.` / `Read the memo from D.K., Security.` | the message line describes the lit item |
| Row 24, on Print queue | `See what is waiting at the printer.` | |
| Row 24, on Help | `See which keys do what.` | |
| Row 25 | per `41` §5.2's table (`F1=Help  Enter=Select  F3=Exit`, `Return=Select  E=Exit`, `A=Select  X=Exit`, touch `[Enter] [Help]` …) | signed as specified. The action words are CUA's own: Help, Select, Exit, Cancel, Page |

**Dates.** Month unpadded, day two digits, as landed: `10/30/90`, `1/01/90`. The two memos are dealt from the pool. The newer is dated this month, the older four months back, both computed from the live date with 1990 weekdays (`20_design` §8.5; `station/01` §5). The mock's `10/30/90` and `6/30/90` were that rule applied on 10-30, not fixed strings.

**`20_design` §8.6 rule 5** ("no word for leaving the program") was written for the pager. Red's C19 answer brings the period's own EXIT verb (`F3=Exit`; HELP's leave row), so `41` supersedes the rule. 系统设计 amends §8.6 with the §7/§8 amendments `41` §7 already lists.

## 3. DOC, LIST and HELP: frames signed, two draft lines corrected

**Panel titles:** `Read Memo`, `Print Queue`, `Help` (Title Case). Headings: `Memo 1 of 2`, `Keys`.

**DOC field labels:** `FROM:`, `TO:`, `DATE:`, `RE:` (capitals, as drafted).

**The mock's memo** (R.M., Facilities, to `All tenants`, RE: `Fire alarm procedure`). It is the first memo of the pool. Two lines change:

| Draft | Signed | Why |
|---|---|---|
| `Breaking any window on this level sounds the alarm for the whole level.` | `Breaking a window sounds the alarm.` | `20_design` §8.5's teaching line. "For the whole level" promises a level-wide bell that nothing builds. v2's device sounds at the device and calls to it (RELAY §6) |
| `Next drill: Tuesday, November 13, at 10:00 AM.` | `Next drill: <Weekday>, <Month> <D>, at 10:00 AM.` | A future date is computed from the live date: month and day only, 1990 weekday, never a year (`station/01` §5). The mock's line was that rule on 10-30 |

The other lines stand:
- `In a fire alarm, walk; do not run. Follow the posted plan to Stair A.`
- `On alarm, a floor warden checks every room.` (the placard's own sentence; a tenant memo repeating a posted rule is ordinary)
- the sign-off `R.M.`

**Folder-end refusals** (row 24, BRIGHT, until the next accepted key):
- before the first memo: `Top of folder: no earlier memos.`
- after the last: `End of folder: no more memos.`

**LIST (the print queue):**
- Header: `Queue: MAIN`, `Printer: LASER 2`, `Status: Printing`. Generic names; no maker.
- Columns as drafted: `Job  Document  Owner  Pages  Status`.
- Jobs:

| Job | Document | Owner | Pages | Status | Row 24 when lit |
|---|---|---|---|---|---|
| `0412` | `Fire drill notice` | `R.M.` | `2` | `Printing` | `Printing page 2 of 2.` |
| `0413` | `Key sign-out sheet` | `D.K.` | `1` | `Waiting` | `Waiting for the printer.` |

- **Why these jobs:**
  - 0412 is the memo above, stuck on its last page (`screens/30` §6's stuck tenant job).
  - 0413 is the desk's own form (the key sign-out sheet at the security desk). It says nothing about the hunter.
  - Neither job uses a lamp, dark or door word (`20_design` §8.6).
- **NotAuthorized** (Enter on a job), as drafted: `Not authorized: only the owner of a job can change it.` It is about ownership, never a code (`41` §4.3).

**HELP: three label sets.** Same rows, each naming the player's real control (`41` §5.2):

| Keyboard (Windows / Linux) | Mac keyboard | Pad (Xbox; PlayStation names in brackets) | Touch |
|---|---|---|---|
| `↑ ↓` Choose an item | `↑ ↓` Choose an item | `d-pad` Choose an item | `Tap an item` Choose it |
| `← →` Previous or next | `← →` Previous or next | — | — |
| `Enter` Open the chosen item | `Return` Open the chosen item | `A (CROSS)` Open the chosen item | `Tap it again` Open it |
| `PgUp PgDn` Previous or next page | `fn ↑ ↓` Previous or next page | `LB RB (L1 R1)` Previous or next page | `Swipe` Previous or next page |
| `Esc` Back one step | `Esc` Back one step | `B (CIRCLE)` Back one step | `Cancel` Back one step |
| `F3` Leave OFFICE MEMO | `E` Leave OFFICE MEMO | `X (SQUARE)` Leave OFFICE MEMO | `BACK` Leave OFFICE MEMO |
| `F1` This help | — (Help is the menu's last item) | — | `Help` This help |

On WebGL, `Bksp` replaces `Esc` (Esc belongs to the browser, `41` §5.1). A player who has moved USE sees their own key in the leave row (`41` §5.2). Words and keys are both in the face.

## 4. What stays the same

- **Nothing on any panel names the hunter, warnings, darkness, doors or running.** No login, code, countdown or all-clear (`41` §4.3, §4.6).
- **Memos never say walking is silent.** Walking is heard on every platform since A36.
- **No door advice until RELAY step 4:** nothing on closing, holding or what a door stops. A plain fact about the building is not advice (`After hours the main entrance is locked.`).

## 5. For the owners

- **游戏视觉 (`41`, the mock):** the rename (§1), `D.K., Security` (§2), the two memo lines (§3), the print queue rows. Nothing here changes a layout. Every row stays inside its frame: `OFFICE MEMO` has the same 11 characters as `INTEROFFICE`, so the title row and HELP's leave row keep their lengths.
- **平面视觉 (the face and the block alphabets):** no new glyphs. The second line's block letters are `1 2 A D E L N R U`; the headline's are `E M O S`.
- **系统设计 (`20_design` upkeep):** §8.6 rule 5 is superseded by C19 (§2).

## 6. The memo pool (Phase B): 4 sets of 2, written 2026-10-30

Each set pairs one memo from R.M. (Facilities) with one from D.K. (Security): the newer dated this month, the older four months back. The aim: a second terminal never reads like the first. All four sets share the same `list`, `help`, `words` and `refusals`.

**Files:** set 0 is `Assets/Resources/Terminal/Content/interoffice.json`; sets 1–3 are `terminal_1.json` to `terminal_3.json` in the same folder. **The files in main are the source of truth for the text;** `research/narrative/terminal_sets/` keeps the first drafts only. `FrontRoomsTerminalContent.Load(contentKey)` reads `terminal_<key>.json` and falls back to `interoffice.json`; 关卡设计's deal passes the key through `FrontRoomsTerminalScreen.Attach(monitor, contentKey)`.

An L6 check of terminals met per run may change the pool's final size. Door memos wait for RELAY step 4.

| Set | This month | Four months back |
|---|---|---|
| 0 | R.M., `Fire alarm procedure` | D.K., `After hours` |
| 1 | D.K., `Key sign-out` | R.M., `Remodeling` |
| 2 | R.M., `Carpet cleaning` | D.K., `Lost and found` |
| 3 | D.K., `Visitors` | R.M., `No smoking` |

**Set 1**

D.K., Security, `Key sign-out`:
```
Please sign keys back in before you leave for the day.
Last week three office keys were not returned.

A key that is not signed back in by 0700 is reported missing.
Please do not lend your key. Each key is signed out to one person.
```

R.M., Facilities, `Remodeling`:
```
Remodeling continues on several floors.
Until it is finished, a floor may differ from its posted plan.

If the posted plan on your floor is out of date, please tell Facilities.

Thank you for your patience.
```

**Set 2**

R.M., Facilities, `Carpet cleaning`:
```
Carpets on every floor will be cleaned this weekend.
Please clear the floor under your desk before you leave on Friday.

The carpet may still be damp on Monday.
The smell is from the cleaning solution and fades in a day or two.

Questions to Facilities.
```

D.K., Security, `Lost and found`:
```
Items found on the night tours are kept at the security desk for 30 days.
Please ask for them during business hours.

Items not claimed in 30 days are given to charity.
```

**Set 3**

D.K., Security, `Visitors`:
```
All visitors sign the register at the security desk.
Please meet your visitors at the desk and see them out when they leave.

After 1800, visitors are admitted only if a tenant has called the desk.
```

R.M., Facilities, `No smoking`:
```
As of the first of the month, there is no smoking anywhere in the building.
This includes offices, restrooms and the stairs.

Please smoke outside, away from the main entrance.
```

**Why they pass the rules:** initials only; ordinary tenant business; nothing about the guard's fate; no hunter, warnings, darkness or running. `a floor may differ from its posted plan` echoes the placard's `THIS FLOOR MAY DIFFER FROM PLAN`, and `Security tours` and `night tours` agree with the guard's log.

## 7. As landed (`interoffice.json` 83d5f14c)

Differences from §2–§3's first text:
- **Case:** mixed case on the C20 face, with lowercase (`41` §6.4).
- **`DATE:` row:** every memo's head has four rows: `FROM:`, `TO:`, `DATE:`, `RE:`.
- **Tokens:** `{DATE_NOW}`, `{DATE_BACK4}`, `{DRILL_WEEKDAY}`, `{DRILL_MONTH}`, `{DRILL_DAY}`, `{UNREAD}`, `{N}`, `{M}`, `{PROGRAM}`.
- **Set 0's second memo,** D.K., Security, `After hours`:
```
After hours the main entrance is locked.
Please sign in and out at the security desk.

All keys must be signed out.

Security tours the building once an hour, 2300 to 0700.
```
- **Menu lines:** writer plus subject (§2), landed 2026-10-30. The row-24 messages still read `Read the memo from R.M., Facilities.`

## 8. The reception's VISITOR REGISTER (sets 20, 21), signed 2026-12-11

On 总控's 12-11 ask before the App Review build. 关卡设计 A wrote both sets on 12-09 as placeholders (09:56; revised 10:5x, and 13:46 after Red moved the terminal behind the counter). This line owns them and replaces them whole.
- **English signed** (`terminal_20.json` 1a099aa8 → 25d76ee0, `terminal_21.json` 4b114ffb → 943ae684). The player text stands as written: it is true to the 12-09 build (the phone named by its print, the VISITOR, on the security desk; the sign-in with it in hand; the cabinet behind the desk; hooks 8 and 11), fits the C20 block (DESK / SIGN IN) and is plain ASCII. Three changes:
  - set 21's STATE reads `Unlocked {CLOCK}`, like set 20's `Locked`;
  - the key register's floor is `Level` / `Level 0`, the plans', HUD's and title blocks' name for this floor. It said `Floor 1`, which half the translations rendered as the ground floor and half as a floor above LEVEL 0;
  - `_about` says signed.
- **Nine languages** (`Assets/Resources/WorldText/<code>/Terminal/Content/terminal_20.json`, `terminal_21.json`, new, each with a new .meta). Built by `~/FrontRoomsVisualWork/narrative_terminal/build_reception_langs.py` from three sources: the signed English, `terminal_strings.py` (the office sets' words: D.K.'s and R.M.'s memos, help, footer) and `terminal_strings_reception.py` (this set's 68 strings). 0 problems: cells against FrontRoomsTerminal.cs's slots, each language's 1990 character set, tokens kept, and the reception's MAIN limits (6 and 8 letters; CJK 6 and 7 glyphs).
  - MAIN: de POSTEN / ANMELDEN · fr POSTE / ARRIVÉE · es PUESTO / REGISTRO · pt-BR POSTO / REGISTRO · ru ПОСТ / ОТМЕТКА · zh-Hans 保安台 / 访客登记 · zh-Hant 警衛台 / 訪客登記 · ja 警備デスク / 入館記帳 · ko 데스크 / 방문 기록.
  - Choices:
    - head labels are mixed case, like the shipped `Datum:` / `Date:`;
    - `Stair A` keeps its no-break space;
    - the Hook column is N° / N.º / Nº (Latin) and 番号 (ja);
    - fr keeps the terminal's `word:` colon, as the office sets do;
    - "the security post downstairs" uses each language's security-desk word;
    - VISITOR, D.K., R.M. and the hook numbers stay.
  - Who sees what: de, es, fr, pt-BR and ru show on the terminal now (their faces exist). zh-Hans, zh-Hant, ja and ko are what the phone files in the player's language; they show on the terminal once 平面视觉's CJK terminal faces land.
- Found while building: the office builder keeps the print queue's owner / pages / sign fields in English. In this register those fields are words (Level, Round, Long, Security), so the reception builder translates them.

## 9. The first room's stage 2 (sets 20, 21), signed 2026-12-19

Red, 2026-12-18 about 23:00 in the course chat "PPT 修改与视频分析" (local_bfb187e4, voice-typed): "第一个门呢可以不用是钥匙……让这个电脑上就能去进行一个解锁。然后在……第一个这个 exit 的时候才要用这个钥匙去打开 exit。" Then 2026-12-19 00:01, same chat: "有钥匙才放行第一扇门，可以". 关卡设计's fork (local_9109f949) lands it in two stages (`~/FrontRoomsMapWork/notes/floor1_start_group_plan.md` §11.5d); Red, 00:5x in its chat: 「等叙事设计签字」. Beats: 教程设计's `research/tutorial/10_proposal.md` §3c (S0, S2, S4) and `20_requests.md` OP1, OP3, OP7. Written and signed by 叙事设计 E local_36726157.
- **One verb, UNLOCK.** The lobby door says `LOCKED  ·  UNLOCK AT TERMINAL` (the row the shut cabinet used, signed 12-11 in nine languages), the menu says `Unlock lobby door`, the page says unlocks. The player matches one word by eye in ten languages. "Release" (the plan's working word) is security jargon that drifts in translation and also means "let go"; "Open" would promise a door that swings open, when it only cracks.
- **Set 20** (the VISITOR still on the guard's desk): memo 0's last line `Then sign in here. The lobby door is unlocked from this terminal.`; memo 1 `Unlock lobby door`, DOOR `Lobby door`, STATE `Locked`, body: take the phone first; the door unlocks from here with the VISITOR and the stair key in hand.
- **Set 21** (the VISITOR in hand): memo 0 says `This floor's way to the EXIT is now on your VISITOR.` (superseded by §11: `The way out of this lobby is now on your VISITOR.`) under `You are signed in…`, then `Next: take the stair key from its plate beside the fire panel, behind this desk,` / `then choose Unlock lobby door on the main menu.` (the stair key hangs alone on the SILENT ALARM plate beside the fire annunciator); the two plan-read lines go (D1 is off: Red 12-18 23:52 「去掉」; the night note still says the phone keeps every plan read). Memo 1 `Unlock lobby door`: DOOR `Lobby door`, STATE `{LOBBY_DOOR}` (the game's token, confirmed by the fork: `Locked. Take the stair key first.` until E1 is unlocked, `Unlocked.` after; the terminal lays the page out again after MemoRead, so the page shows whether it worked; two table rows); body `After hours, visitors leave by Stair A.` / `The lobby door unlocks only while you hold the stair key.` / `The stair key is the only key on this floor. It opens only the EXIT.` / the route line. The first line is the gate's reason inside the fiction; the third is the stair-key rule. Memo 0, or memo 1 if opened first, signs in and stores the floor's route (the fork's answer and 教程设计's §3c), so both pages carry the route line. Set 21 keeps exactly 6 memos (memo 5 Call hall desk; SetPieceTests' DialItem), set 20 exactly 4.
- **Both sets:** D.K.'s memo here drops `All keys must be signed out.` and reads `Visitors sign in at the security desk.` for `Please sign in and out at the security desk.` (no register and no sign-out sheet on floor 1 since stage 1; "sign out" promised a return the start door forbids). The key register has no hooks: `No.` / `Key` / `Level` / `Tag` / `Where`; `01 Stair A (opens only the EXIT)` by the fire panel, `Lobby door (no key)` at this terminal, the lower floors' stair keys at each desk.
- **Nine languages:** built by `~/FrontRoomsNarrativeWork/first_room/tools/build_reception_langs.py` (the 12-11 builder, reading `strings_1219.py` over `terminal_strings_reception.py`), 0 problems (cells, 1990 character sets, tokens, MAIN limits). The CJK copies list `{LOBBY_DOOR}`'s two words in `tokenWords` beside `{LINE_214}`'s. Every character is already in the terminal faces: where a first wording needed a glyph the faces lack (唯, 板, 编, 編; ko 림, 엽, 와, 판), the line was reworded (本层只有楼梯钥匙这一把钥匙; 保安台后面; この階の鍵は階段の鍵だけです; 출구만), so no face is re-cut. The Latin and Cyrillic lines keep `Stair A`'s no-break space.
- **Rows (localization's tables, these words):** `{LOBBY_DOOR}`'s two rows ride the fork's stage 2, with `HIDE` and `LEAVE`, the lesson closet's controls (`E  ·  HIDE` / `E  ·  LEAVE`, split at the dot): they had no rows, so the first room's closet spoke English in nine. E1's line 2 reuses `UNLOCK AT TERMINAL` (游戏视觉's key HUD constant). Proposed, each its own landing: the tent card `SIGN IN AT THE TERMINAL BEHIND THE DESK →` (OP1, drops AFTER HOURS; 平面视觉 re-marks the breaks and re-bakes the station paper) and placard line 3 `3 IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA OR HIDE.` (OP7; Red's decision). Nine languages for both in `~/FrontRoomsNarrativeWork/first_room/tools/rows_1219.py`; every CJK character is in the UI faces.

## 10. The first room's stage 3 (sets 20, 21): the raise signs in, the release hold; signed 2026-12-19

Red, 2026-12-19: 08:00 in 教程设计's chat (transcript 3386a05b, reported by 教程设计): 「排进下一包」 for OP3 and OP4; then 「做第三步」 in 关卡设计's fork chat (local_9109f949, reported by the fork). 教程设计's OP3 (S2: the raise is the sign-in) and OP4 (S3: the release waits while the set piece plays), `research/tutorial/20_requests.md`; the fork's plan §11.7.

**How the sets show now** (the fork, 12-19): set 20 shows while the VISITOR lies on the desk, and after the take until the raise signs in (E is refused then, so only MAIN is seen, with the highlighted item's message on the message row); at the sign-in set 21 replaces it and MAIN repaints. In the fallback modes (`-raiseSignInOff` in the Editor, or no phone) set 21 comes up at the take and opening memo 0 signs in, as in stage 2.

**The sets** (the same memos in the same order: set 20 four, set 21 six):
- Set 20, memo 0's message: `Hold the VISITOR phone up to this terminal to sign in.` (was `Sign in as a visitor.`), so the CRT says what the HUD says while the phone waits to be raised.
- Set 20, memo 0's last line becomes two (CJK body lines do not wrap): `Then hold it up to this terminal to sign in.` / `The lobby door is unlocked from here.` (was `Then sign in here. The lobby door is unlocked from this terminal.`).
- Set 21, memo 0 is the visitor's pass: index `Visitor pass` (was `Sign in`); its message `Authenticating... VISITOR confirmed.` (was `Sign in with your VISITOR.`) is the CRT's confirmation, on MAIN's message row when set 21 comes up with the first item highlighted; its body as in §9 (signed in, the route line, the next step to the stair key and Unlock lobby door, the evacuation lines).
- Set 21, memo 1's STATE `{LOBBY_DOOR}` has three words: `Locked. Take the stair key first.` until E1 is unlocked, `Floor check in progress. The door unlocks after the check.` while the set piece holds the release, `Unlocked.` after.
- MAIN keeps `DESK` / `SIGN IN` in both sets: it names the desk; a confirmation does not fit the block type (the second line holds 8 characters in English), and new block glyphs would need 平面视觉's re-cut.

**Table rows**, three per table (`~/FrontRoomsNarrativeWork/first_room/stage/rows/`): `HOLD UP THE VISITOR PHONE` (E · SIGN IN refused before the raise, after the raise input, `TAB  ·  HOLD UP THE VISITOR PHONE`; alone on touch); `FLOOR CHECK IN PROGRESS` (E1's line 2 under LOCKED while held); the third {LOBBY_DOOR} word (the CJK copies carry it in tokenWords).

**Why these words:**
- One verb for the raise on the HUD and the CRT, the same in each language: de hochhalten, es levantar, fr lever, pt-BR erguer, ru поднять, zh 举, ja 持ち上げる, ko 들어 올리다.
- "after the check", not "when it ends": a bare "it" reads as the hunter.
- The floor check is the building checking the floor while the set piece plays. CJK say a round is on (zh 巡查, ja 巡回, ko 순찰): someone walks the floor, never who. Floor nouns: the HUD's on E1 (de STOCKWERK, es PISO), the terminal's on the page (de Etage, es planta), as the route line on the same page.
- The CRT line reads as a log line, the attempt and its result: `Authenticating... VISITOR confirmed.` (plain ASCII dots). CJK say reading (zh 正在读取 / 已通过) or matching (ja 照合中, ko 대조 중), because 验 确 (zh), 証 (ja) and 증 (ko) are not in the terminal faces.

**Faces: no re-cut.** Every character of the sets is in the terminal faces and every row in the UI faces (12-19, the faces' own files and `Tools/localization/language_tables.py`'s reader). Avoided: zh 验 确 核 识 对 也 结 束 (terminal), 证 (UI); ja 証 検 構 (terminal), 掲 (UI); ko 증 검 점 식 완 (terminal).

## 11. Set 21's route line (TW4): the lobby's way out, not this floor's way to the EXIT; signed 2026-12-19

教程设计's TW4 (`research/tutorial/20_requests.md`; plan `10_proposal.md` §3d P4), settled 12-19 18:5x with 关卡设计 · 第一间房 (local_61ba45b3): the words change, not the route.

**Why.** The sign-in stores only the reception placard's plan (`FrontRoomsMapWorld.Phone.cs` 415-446). Its route runs from the placard out through the lobby door (E1) and on to the paper's edge, and the EXIT lies beyond it. §9's line `This floor's way to the EXIT is now on your VISITOR.` (memo 0, and memo 1's last line) promised more than the phone holds. A full route from the first desk would undo the wall arrows' job and the map's rule that the EXIT is drawn only once seen, so the route stays as built.

**The line** (memo 0's second line and memo 1's last line, one sentence and one translation per language): `The way out of this lobby is now on your VISITOR.`
- It promises only the room's way out. Memo 0's evacuation lines still send the player to find the EXIT to Stair A themselves.
- "This lobby", because the door is the lobby door everywhere the player meets it (the menu's `Unlock lobby door`, the page's `DOOR: Lobby door`, the key HUD's `OPENS THE LOBBY DOORS`).
- §9's "signs in and stores the floor's route" now reads: signs in and stores the reception placard's plan.

| Language | The line |
|---|---|
| en | The way out of this lobby is now on your VISITOR. |
| de | Der Weg aus diesem Foyer ist jetzt auf Ihrem VISITOR. |
| es | El camino para salir de este vestíbulo ya está en su VISITOR. |
| fr | Le chemin pour sortir de ce hall est maintenant sur votre VISITOR. |
| pt-BR | O caminho para sair deste hall já está no seu VISITOR. |
| ru | Путь из этого вестибюля теперь в вашем VISITOR. |
| zh-Hans | 离开大厅的路线已存入 VISITOR。 |
| zh-Hant | 離開大廳的路線已存入 VISITOR。 |
| ja | このロビーを出る道順が VISITOR に入りました。 |
| ko | 이 로비를 나가는 길이 VISITOR에 저장되었습니다. |

**Terms.** Each language uses its lobby door's own word (de Foyer, es vestíbulo, fr hall, pt-BR hall, ru вестибюль, zh 大厅 / 大廳, ja ロビー, ko 로비) and keeps its old route line's frame (de `jetzt auf Ihrem VISITOR`, zh `已存入 VISITOR`, ja `VISITOR に入りました`, ko `VISITOR에 저장되었습니다`). No line carries the EXIT word (AUSGANG, SALIDA, SORTIE, SAÍDA, ВЫХОД, 出口).

**Faces: no re-cut.** Every character is in the terminal faces (`~/FrontRoomsNarrativeWork/first_room/tools/stage_route.py` checks; tool `strings_route.py`). The builder's cells, 1990 character sets and tokens: 0 problems.

**What lands** (on Red's 「批准落地」 in this line's chat): set 21 in English (`Assets/Resources/Terminal/Content/terminal_21.json`), its nine WorldText copies and their docs copies (`terminal_sets/<code>/`), and this section. Set 20 does not change. No table row, code or test carries the line.
