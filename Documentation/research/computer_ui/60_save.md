# Save at a computer, continue later

Red, 2026-12-24, 总控 B's chat: 「同时我希望这个游戏玩家可以前往有电脑的部分进行进度保存然后继续游戏，给我做这部分调研和落地。」
Ledger row `save_terminal`. Work folder: `/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsMapWork/save_terminal/` (research with sources, mockups, the boards sent to Red).
Status 2026-12-24 15:4x: design drawn, Red has not answered yet. No game code written. Nothing landed.

## 1. What other games teach (sources in the work folder, `research/01`, `02`, `03`)

- **Alien: Isolation** (its lead designer's own article): one hunter that is never far away makes saving hard. Load it where it was and the player dies in a loop; remove it on load and sprinting to a save point becomes a trick. Their answer: the player has to be safe before saving.
- **Returnal, Enter the Gungeon, Hades**: a save is refused, or not offered, in a fight.
- **Resident Evil, SIGNALIS**: the save point is a place of relief, found by its look. The Backrooms 1998: each save point works once.
- **Roguelikes**: "stop here" and "a second chance" are two decisions. A save that can be lost needs a crash exception.
- **Amnesia**: repeating the same stretch kills fear. After a return, something should have moved on.
- **Minecraft, No Man's Sky**: store the seed and a short list of changes, plus the generator's version. After an update the same seed is another building.
- Unity 6 ships no `File.Move(…, overwrite)`. `File.Replace` works on every platform but throws when there is no old file. On iOS `OnApplicationQuit` is not called, so write at the key press.

## 2. The design (recommended)

1. **Where.** Every office terminal (one per Office zone, all floors; about 1 zone in 7). Not the front desk of floor 1: its program is the first lesson, and FLOOR PLAN stays off it for the same reason (教程设计's R1).
2. **How.** MAIN's first line is `Save your place`, the bar already on it. SELECT writes at once and shows a page in the program's block type: `SAVED` / `LEVEL B2`, the time, the minutes played, the stair key. E, then Enter: two presses. The page asks something only when the save on file belongs to another run: `This replaces your place on Level B4, saved 12/20/90.`
3. **Danger.** READ is already hidden while the player perceives the Relay (`ThreatPerceivable`), and the close-up already stops the world. So nobody can save in a chase, and nothing new is needed.
4. **Title.** With a save on file: `SPACE  CONTINUE  LEVEL B2 · 12/24 9:41 PM` and `N  NEW GAME`. Touch: a yellow CONTINUE chip (as TRY AGAIN) and an outlined NEW GAME chip. Without a save the title is today's.
5. **Continue** opens inside that computer's screen and pulls back to the player standing at the desk (the close-up's own exit). The world starts when the player steps back.
6. **The Relay** is never restored: it starts away, not hunting, on its floor-start clock, as on a new floor.
7. **NEW GAME** leaves the old save alone until the new run saves.
8. **Caught.** The caught screen's NEXT line says where TRY AGAIN leads. Red chooses:
   - **A (recommended):** always back to this run's last save. `NEXT: LEVEL B2 · YOUR LAST SAVE`.
   - **B:** one save gives one return; after that, find a computer again. `NEXT: LEVEL B2 · YOUR SAVE, USED UP`.
   - A run that never saved starts again at LEVEL 0, as today.
9. **Booth mode:** off: no item, no CONTINUE, nothing read or written (agreed by the booth chat `local_3d6fdf64`, 2026-12-24). Its switch is `FrontRoomsBooth.On` (`Assets/Scripts/Booth/FrontRoomsBooth.cs`), not in main yet. Until it lands, one member reads the launch argument `-booth`: `FrontRoomsSave.BoothRun`; the booth package then points it at `FrontRoomsBooth.On`. `On` is set at SubsystemRegistration: read it in Awake or later. The booth starts its run through `restart = true` with a fixed seed, so a save is loaded only when the title's CONTINUE or a TRY AGAIN with a save asked for it, never because `restart` is set.
10. One slot and one hidden copy of the save before it.

## 3. What a run holds, and what the save does with it

**Saved.** Run: `runSeed`, `floor`, `floorSeed`, `tier` and `tierCells`, `zonesVisited`, `floorZones`, `keysTaken`, `elapsed`, `relay.DoorsBroken`, `stationRun`, `floorExplored`, the station and EXIT times. Floor frame: map root position, start rect, start door cell, `floorStartedOnStair`, the exit plan's X. Map records, all keyed by edge or cell and therefore independent of built chunks (`FrontRoomsMapWorld.cs` 779-900; `NextFloor`, line 2736, clears exactly this list): `openDoors`, `ajarDoors`, `brokenDoors`, `keptBlows`, `doorSides`, `unlockedDoors`, `brokenWindows`, `glassBreaks`, `priedWindows`, `sashHolds`, `trippedFoils`, `trippedAlarmDoors`, `lampModes`, `decayDead`, `keysHeld`, `keysAnnounced`, `exitLocked`, `stationKeyTaken`. Cache: `revisions`, `chunkTiers`, `zoneTiers` (a chunk is a pure function of seed, coordinate, revision and first tier, so without these three the rooms differ). The office deal (`officeDealt`, `officeUsed`, the guard sets). The Relay's wall traces per room and visit (`FrontRoomsRelayTraces`: bare walls must stay true, RULES 11). Phone: charge, charger, `Records` (floors, documents, happened).
**Rebuilt from the seed.** Rooms, walls, furniture, lamps, paper, the way out, the terminals and their stands.
**Reset on purpose.** The Relay, chase and warning lamps, stamina, captions, chairs moved by hand, open close-ups, the phone's pose.
**Already kept elsewhere** (PlayerPrefs): settings, the rules learned, the deepest floor, touch hints.

## 4. The file

`persistentDataPath/save/run.json` (JsonUtility: arrays of structs, no dictionaries), `run.bak`, `run.tmp`. Header: `format` (this layout), `map` (a generator version to raise whenever generation changes), `appVersion`, `writtenAt`. Write `run.tmp`, `Flush(true)`, close, then `File.Replace(tmp, json, bak)`, or `File.Move` for the first one. Read: main, else backup, else no CONTINUE. A checksum line catches a cut file. An older `format` is read through one upgrade step; another `map` value restores the floor's start and the run's totals, not the place (the building is no longer the same), and the terminal's page says so. WebGL: compiles, keeps its files in memory unless the page syncs, so the item stays off there (rule 5).

## 5. Build plan

- `FrontRoomsSave.cs` (new): the data classes, read, write, backup, versions. Pure C#, testable without a scene.
- `FrontRoomsMapWorld.Save.cs` (new partial): `ExportRecords` / `ImportRecords` before `Begin`; the cache's three tables need a small accessor in `FrontRoomsMap.cs`.
- `FrontRooms3DGame.Save.cs` (new partial): capture at the terminal, `ContinueRun`. Continue = `CreateEmbedded` with the run seed, then for floor 2 and deeper `NextFloor(floorSeed, …)` with the saved frame, `PlanExit`, `HoldFloorStation` as `ChangeFloor` does, records in, player at the terminal's stand (`TerminalReader`, 0.75 m), `floorDoorOpened = floorLeftStart = floorStartShut = true`, `Begin`, black until `ReadyAround` and the terminal is `Readable`, `BeginInspect(ReadTarget)`, fade in. Floor 1 needs the title strip's rect and the station plan (`PlanStation`) at the same root.
- Hooks: `RequestTitleStart` (continue or new), `ReloadForRetry` (a static "from the save"), `UpdateTitlePrompt` rows, the touch title, `FrontRoomsCaughtCause`'s NEXT line.
- Terminal: `TerminalPanel.Save` appended; `SaveOffered`, `SaveSource` beside `PlanOffered`, `PlanSource`; words as a `SavePage` with defaults in `FrontRoomsTerminalContent`, as `PlanPage`.
- Words in all tables: CONTINUE, NEW GAME, YOUR LAST SAVE (or YOUR SAVE, USED UP), and the terminal's page in the nine copies.
- Sounds: posted events only (saving, saved, refused); 声音设计 decides.
- Owners to ask (rule 3): 关卡设计, 交互设计, 叙事设计, 声音设计, 游戏视觉 (`Rendering/Screens`), localization.

## 6. The one test

Save on LEVEL 0 and on B1 after opening, breaking and unlocking doors, with the stair key; quit; continue; compare the exported state with the file. A cut file falls back to the copy; a wrong `format` gives no crash and no CONTINUE. Then the film with the game's sound: save, quit, continue.
