# 00 · Hide cabinet: what the game has today and what any new cabinet must keep

Line: 游戏视觉 · 藏人柜子 (side session of lamp_square, account E, `local_43045d95`, ledger row `hide_cabinet`). Stage: research and options. Date: 2026-12-19.

Red's ask (12-19, relayed by the lamp_square chat, verbatim): "我也需要你以最高规格，给能够藏下一个人的柜子进行模型翻新，并且调研那个年代的柜子到底是什么形态的，给我几个选择。"

Done: main project read only; Blender 4.3 option renders in `W/hide_cabinet` (no Unity, nothing landed in Assets). Not done: no download, no change to any game file. Reused, not redone: `../hide_animation/10_aaa_reference.md` (how shipped horror games animate lockers and closets), `../interactables/07_interactable_vs_dressing.md` (how an interactable is told apart from dressing).

## 1. Today's hide closet (as landed 2026-12-19 15:21)

`Assets/Scripts/Rendering/FrontRoomsHideCloset.cs` (游戏视觉's; built by `FrontRoomsHideDress.Closet`):

| Part | Today |
|---|---|
| Kind | A built-out supply closet: stud walls 90 mm in the room's own wall finish (`Office_Wall`), a flat top at 2.1 m |
| Size | 1.0 m along the wall × 2.1 m high × 0.7 m out of the wall |
| Door | 0.70 × 1.95 m opening, steel frame 40 mm face (`Painted_Metal`), leaf 44 mm (`Door_Enamel`, white), hinged on the left jamb as seen from the room, opens out 100° |
| See-through | One louvre 0.40 × 0.42 m centred at 0.95 m (the crouched eye): 13 slats 4 × 14 mm on 28 mm pitch, tilted 6° room edge down; past 9 m a flat panel at 0.7 of the enamel |
| Hardware | `Kit_Lock_Knob` both faces at 0.92 m |
| Inside | Two plywood shelves at 1.45 and 1.80 m with cartons, paper, a fanfold box; floor clear |
| Rest state | Door ajar at `DefaultOpen` 0.1 (10°) so it reads as enterable |
| Cost | About 430 triangles of ours plus the kits; three shared meshes |

## 2. The interface a new cabinet must keep

Callers outside the closet file (grep 12-19): `FrontRooms3DGame.Hide.cs` (交互设计 · 躲藏), `FrontRoomsMapHunter.Hide.cs` and `FrontRoomsMapWorld.ReceptionDesk.cs` (关卡设计), `FrontRoomsMapInteractionTests.Hide.cs`.

| Member | Used for | Note for a new design |
|---|---|---|
| `Build(parent, doorway, w, h, d)` via `FrontRoomsHideDress.Closet` | Planned office closets; floor 1's lesson closet in reception | `doorway` = middle of the front at floor height, facing out. Planned volume 1.0 × 2.1 × 0.7 m must stay clear (`OverlapBox`) |
| `SetOpen(open01, seconds)` | Open going in and out (0.3 s), shut inside (0.3 s), the Relay's yank (0.2 s), ajar at rest (0.8 s) | Any door kind (one leaf, two leaves, bi-fold) can sit behind it |
| `DefaultOpen`, `Open01` | Rest state; the map test checks the door is ajar | Value is ours |
| `Inner` | The map test: the hidden feet + 0.3 m must lie inside | Any cabinet deeper than 0.25 m passes |
| Colliders | Walls, frame head, the leaf (turns with the hinge) | Keep the body solid, the leaf with a collider |

Constants owned by other lines (`FrontRoomsHideSpots`, 关卡设计 / 交互设计 · 躲藏), which the options below may ask to change:

- Hidden feet 0.14 m behind the front (`ClosetPeekBack`), eye 0.95 m (`ClosetEyeHeight`, crouched), stand point 1.0 m out (`ClosetStandOut`).
- Peek cone: yaw ±35°, up 20°, down 30°. Near clip 0.03 m while hidden (`HideClosetNearClip`, slats 0.11 m from the eye).
- Planned only in Office zones, against plain walls (no door, arch or window on the cell), up to 3 per chunk, until every Office cell is within 4 cells of walking of a spot.
- Captions today: "[BOXES SHIFT]" going in, "[BOXES SCRAPE]" at the Relay's look (sound line's).

## 3. What each option would ask of other lines

| Option | Change in our file only | Asks of 交互设计 / 关卡设计 |
|---|---|---|
| TODAY kept | none | none |
| A steel wardrobe | Two leaves; "shut" leaves a 30 mm crack | Hide point measured from the door plane (cabinet 0.61 deep stands against the wall, 0.09 m behind today's front) |
| B lockers | Two locker doors, the left one padlocked | Standing hide pose: eye about 1.70 m at the top louvres; hide point 0.24 m right of centre |
| C louvred bi-fold closet | Bi-fold motion (two panels, track) | Standing hide pose: eye 1.55 m looking down through the blades; hide point at the right panel (0.19 m right of centre); walls up to the room's ceiling |
| D walnut wardrobe | Two leaves; "shut" leaves a 30 mm crack | Same as A |

## 4. Files read (base sha1, first 8)

| File | sha1 |
|---|---|
| `Assets/Scripts/Rendering/FrontRoomsHideCloset.cs` | 308538d9 |
| `Assets/Scripts/Rendering/FrontRoomsHideDress.cs` | 6e571378 |
| `Assets/Scripts/FrontRooms3DGame.Hide.cs` | a0627f20 |
| `Assets/Scripts/FrontRoomsMap/FrontRoomsMapHunter.Hide.cs` | 6848b507 |
| `Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.ReceptionDesk.cs` | f7e7bc30 |
| `Assets/Editor/FrontRoomsMap/FrontRoomsMapInteractionTests.Hide.cs` | ade2ad5f |
| `Documentation/research/interactables/07_interactable_vs_dressing.md` | 595c517d |
| `Documentation/research/hide_animation/10_aaa_reference.md` | 956a1cd3 |
