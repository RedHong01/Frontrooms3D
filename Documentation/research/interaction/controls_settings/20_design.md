# AIM ASSIST · small usable things catch the crosshair (交互设计, in main since 2026-12-20)

## Ask and decision

- **Problem.** QA's 12-06 playtest (subject 1, iPad with a pad): putting the crosshair on small things took long (the key in the
  cabinet, the TV).
- **Red, 2026-12-09 10:03 PST, 交互设计's chat (plain turn):** 「玩家可以在设置界面菜单去增加一个新的 assist 的一个默认打开的一个选项，
  就是说，如果你在用这个摇杆或者有这个高灵敏度的这个鼠标之后，它能不能够就是去把一些比如说小于多少 point size 的这个在屏幕上面的这种就是
  objects， 它就能够玩家移动到附近的时候就能吸附上去。」
- **Red, 2026-12-19, side chat 交互式小电脑的游戏时机:** 「目前从交互设计来说，似乎玩家需要对准一个内容才能够与其交互，但是是否可以做成有tolerance的吸附？」
- **The landing.** Films with the game's sound went to Red on 12-19 (21:0x-21:2x) with two questions: the strength, and the mouse too
  or the pad only. They have no answer of their own. On 2026-12-20 Red wrote in 总控's chat 「全部照常做」 (01:19:01) and
  「做完之后统统给整合到我项目里这样我就能让其他agent给我打包了」 (01:19:27). 总控 took the recommended answers: strength NOW, the mouse too.
  Red can still change both: see Numbers.

## What the player sees

- With a mouse or a controller, aiming just beside a small usable thing aims at it. The dot, the prompt, E and the lift
  (`../interact_cue/20_design.md`) answer together, as if the crosshair were on it.
- It stays aimed while the view settles, so the prompt does not flicker.
- A controller also turns slower near it and leans a little toward it while the stick turns. A resting stick never moves the view.
- The mouse keeps its 1:1 motion. Touch is unchanged: it has its own tap rings.

## The setting

ASSIST > AIM ASSIST, OFF / ON, **ON by default**. PlayerPrefs `FrontRooms.Assist.AimAssist`, read through
`FrontRoomsSettings.AimAssist`. The row shows on every device, since a handheld may play with a pad or a mouse; its line says it is
for those two. Its words are AI drafts in the nine tables, marked UNSIGNED until 叙事设计 signs them.

## Numbers

Strength NOW is in the game. To switch, change the values at the top of `FrontRoomsAimAssist.cs`.

| | WEAK | **NOW** | STRONG |
|---|---|---|---|
| Rings round the centre, pad (degrees, 8 rays each) | 1 / 2 / 3 | **1.5 / 3 / 4.5** | 2 / 4 / 6 |
| Rings, mouse | 0.5 / 1 | **1 / 2** | 1.5 / 3 |
| Pad friction: the stick's turn near a small thing | x 0.7 | **x 0.5** | x 0.4 |
| Pad pull: share of the stick's own turn, and its cap | 0.25, 20°/s | **0.4, 30°/s** | 0.6, 45°/s |

In every strength:

- a thing counts as small below 8 degrees of angular radius;
- a held target stays aimed within 1.5 x the outer ring.

Pad only: make `FrontRoomsAimAssist.Current` return `Device.None` where it returns `Device.Pointer`.

## The rules it keeps

- **What it catches:** a key, and close-up targets (the terminal, a plan, a screen). Never a door's peek.
- **What the centre ray already aims stays as it was:** doors in any state, panes within 1.2 m, latches, hide spots, and the desk's and
  the phone's own targets. The guard's phone lies beside the terminal, so the terminal never takes its aim.
- **Never through a wall.** The ray the game gets is probed again and must find the very same target.
- **Off while hidden, while the phone is raised, and in the game's own autopilot,** which aims on purpose. A close-up's look is never slowed.
- **Nothing is marked.** It prefers nothing the player cannot see, and it never reads the Relay.

## Where it lives

| File | Part |
|---|---|
| `Scripts/Input/FrontRoomsAimAssist.cs` | the numbers, the rings, stickiness, the pad's friction and pull |
| `Scripts/FrontRooms3DGame.AimAssist.cs` | what may be aimed; the assisted ray; the frame's target |
| `Scripts/FrontRooms3DGame.cs`, `UpdateAim` | three lines: the ray, the key test on it, the publish after `PhoneAim` |
| `Scripts/Input/FrontRoomsInput.cs`, `ReadPhysicalFrame` | the pad's look, after CONTROLLER LOOK SPEED, INVERT and DEAD ZONE |
| `Scripts/FrontRoomsSettings.cs`, `FrontRoomsSettingsMenu.cs` | the setting and its row |

## Checks

- 2026-12-19 20:40, one silent pass in a clone (Unity 6000.6.3f1, 1920 x 1080): 30 of 30. The key on the SILENT ALARM plate, the
  terminal and a plan, with a mouse and a virtual pad: OFF never aims them from just beside, ON does, and the dot, the prompt and
  the cue agree on every assisted frame. A box between the eye and the key stops it.
- The settings row and its words came after that pass. They are compiled and the tables check clean, but nobody has seen the row in
  the game yet: it is on the combined test list.

## Open

- Red's eye on the strength and on the mouse, in play.
- An iPad with a pad, where the problem was found.
- The run log does not record this setting yet (`FrontRoomsRunLog.Sources.cs`, 玩家数据与遥测调研's file).
