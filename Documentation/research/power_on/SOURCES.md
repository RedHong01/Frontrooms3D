# Sources · power_on (20_design.md)

How read: **[search]** = read in a search engine's excerpt on 2026-12-09, the page itself not opened; **via** = taken from an earlier research page of this project, which cites and read it. Nothing was downloaded. Period references only: no real brand, product name or string goes into the game (rule 1).

| # | What | URL | How read | Used for |
|---|---|---|---|---|
| P1 | NEC 920 cellular telephone, user manual, "Operation of the phone" (c. 1990): after power-on the phone runs a short self-test, then briefly shows an all-"8" pattern | https://manualslib.com/manual/109631/Nec-920.html?page=13 | [search] | the phone's strip test (every segment lit, `88888888`) |
| P2 | Ericsson 19A705860 / 19A705870 handset maintenance manual: a power-up self-test shows RAM PASS or FAIL after 1.6 s, then a display test lights all segments in sequence | https://manualmachine.com/ericsson/19a705860p2/22970945-maintenance-manual | [search] | the self-test then display-test order; the dot test |
| P3 | NEC 920 manual: the display indicators NO SVC, IN USE, ROAM | (as P1; cited by `research/narrative/97_player_phone.md` item 6) | via 97 | `NO SVC` lighting after the search |
| C1 | IBM Support: one beep with text on the display means POST completed; more beeps are a detected error | https://www.ibm.com/support/pages/node/844830 | [search] | the terminal's one short beep at 2.45 s |
| C2 | Wikipedia, "Power-on self-test": one short beep = normal POST (a general convention; vendors differ) | https://en.wikipedia.org/wiki/Power-on_self-test | [search] | as C1 |
| C3 | AMI BIOS POST codes document: one short beep, "No errors detected, normal boot" | https://discmaster.textfiles.com/file/22286/VPR9802B.ISO/BIOS/free/686/amipost.doc/amipost.pdf | [search] | as C1 |
| C4 | TechRepublic, "Dinosaur Sightings: DOS 4.01 Shell" (Greg Shultz): DOS 4.0 (1988) and 4.01 are 1990's DOS | https://www.techrepublic.com/pictures/dinosaur-sightings-dos-401-shell/ | via `computer_ui/10_research.md` | DOS 4.01 |
| C5 | jdebp, Frequently Given Answers, "command prompts": COMMAND.COM's default prompt is $N$G, shown as `C>` | https://jdebp.uk/FGA/command-prompts.html | via `computer_ui/10_research.md` | `C>PROMPT $P$G`, then `C:\>` |
| C6 | COMPUTE! issue 133 (Sept 1991), "PROMPT $P$G, which is found on most hard disk systems" | https://www.atarimagazines.com/compute/issue133/74_Introdos.php | via `computer_ui/10_research.md` (critic) | the same |
| C7 | Novell client documentation: LOGIN.EXE lives in SYS:LOGIN, so a pre-login screen sits in the login directory | https://www.novell.com/documentation/lg/noclienu/noclienu/data/a4zwzii.html | via `computer_ui/10_research.md` (critic) | `F:\LOGIN>LOGIN DESK` (our strings are invented; NetWare's are not used) |
| C8 | Wikipedia, "VGA text mode": 80 × 25 cells of 9 × 16 (720 × 400, 70 Hz); the cursor's blink is fixed by the hardware | https://en.wikipedia.org/wiki/VGA_text_mode | via `computer_ui/10_research.md`, `41_c19_period_interaction.md` §3.5 | the raster, the cursor (its scan lines 13–14 are VGA BIOS's default for a 16-line cell; not re-checked here) |
| T1 | 游戏视觉's tube layer report and shader: the power-on collapse, warm-up and every effect | `research/screens/40_tube_layer.md`, `Assets/Resources/Rendering/FrontRoomsScreenVideo.shader` | read (main, 2026-12-09) | ported once for the previews; unchanged in the game |
