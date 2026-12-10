# 门脸 · 钥匙扣对应门 · 给 Red 的选择

关卡设计（A 号, local_6d3db2ae）· 2026-12-09。这是方案，主工程里没有任何改动。研究的过程：清点所有门（20 扇）、钥匙（8 种）、HUD 上的钥匙和锁的画法，查 32 条现实和游戏里的先例；做了 A、B、C 三个方案，分别打分，然后合成一个。资料都在 `door_face/` 文件夹里（JSON 格式）。

**预览（12-09 下午，你要求先看图）：** https://claude.ai/artifact/GshtTQooua4i3GBzwPG74n （只有你能看）。图在 `sheets/door_face/`：门、钥匙箱、钥匙都是项目现有的模型和贴图，在 Blender 里渲染；新钥匙扣用项目自己的 build_tag 按本文尺寸生成；钥匙箱那一排是 1.5 米外、游戏的 76° 视角。脚本在 `door_face/preview_scripts/`（在 frontrooms_kit 的副本上跑，不写进工程）。你 12-09 的回复：第 1-3 题"全部给我把图片预览做出来，我看到实际内容再比对"；第 4 题"我看完文档逐项回"。

## 你的选择（12-09 傍晚，看过预览以后）

你的原话（附了三张截图：方案 c 卡片上的米色 STAIR A 方牌、长条牌的 STAIR A 字条、方牌的 HUD 图标）："这个可以，并且HUD上可以也把staira给做出来，如果太小可以只显示一个白色的横杠，同时前面警卫室的门的锁的钥匙扣可以直接上面写一个Security字样"

- **第 1 题 楼梯钥匙：米色方牌 + 门上那块 STAIR A 小牌（方案 a）。** EXIT 门不改。你截的图说明写着"方窗形"，那是方案 c 卡片上的同一个牌子；如果你要的是 c（EXIT 门开方窗），要另外说。
- **HUD 上的楼梯图标也要有 STAIR A：** 太小时，STAIR 显示成一条白横杠，下面是 A。在大一点的地方（拿到钥匙时的特写）显示完整的 STAIR A。
- **接待室门（警卫室的门）的钥匙扣写 SECURITY。** 有两种写法等你选：1. 直接印在深铜色圆牌上；2. 印在一块黑色小牌上，和 STAIR A 小牌同一种做法。HUD 上字太小，显示成一条白横杠。注意：深色圆加白横杠很像"禁止通行"标志，见预览页 `sheets/door_face/index.html` 的"你的选择"。
- **门钥匙的 HUD 图标（你后来补充的原话，附了写法 1 挂在钥匙箱里的截图和横杠版图标）：** "目前可能不要直接是一个横线，可以是模糊的security，否则看起来像是其他内容了"。改成一行小而模糊的 SECURITY 字，不用横杠。门钥匙按你截图看的写法 1（直接印在深铜色圆牌上），等你确认。楼梯钥匙的 STAIR 仍按你之前说的用白横杠；如果你也想改成模糊字，说一声。
- **第 2 题 楼层号：** 两个窗口现在放的是 STAIR A 和 SECURITY，所以按 (a) 不印。如果你要印，需要另外说。
- **还没定：** 第 3 题（挂着的大小，推荐 1.5 倍），第 4 题的 ②③④（材质用门板本身、以后的房间门、TR13 那行字）。

## 你说的话（原话，12-09）

"因为首先从游戏视觉的就是3D 模型的这个对话来说，应该把每一扇门的这个颜色，以及每一扇门它窗户的形状等这种设计语言去浓缩到钥匙扣的设计语言上，因为现在目前钥匙扣上头只有数字嘛，然后以及每一个门的这个钥匙扣，它不管是圆形还是方形，目前有点 unpredictable， 以及就是门的颜色和门的材质其实也应该和这个钥匙扣在某种程度上有所对应，这样子玩家就能一看就知道，哦，这是一扇黑色的木门或者白色的一个塑料门，那钥匙扣呢有那样子的一个特征，它就能够去马上的发现，就是这扇门应该由这种钥匙来打开。"

## 一句话

钥匙扣就是从门上切下来的一小块。

- **牌子本身用门板的颜色和材质**（接待室门是深铜色的钢，楼梯门是米色的钢）。
- **边用门框的颜色。**
- **外形用这把钥匙要开的那把锁的形状**，同一类门永远是同一个形状，所以外形能预料。
- **牌子上的小窗显示这扇门眼睛高度上的标志**：门上有标牌，就放这块标牌的缩小版；没有标牌，就放门窗的形状。

远处靠明暗和外形对上号，近处靠小窗里的标志，HUD 上再加文字。颜色只是加强明暗，不单独靠颜色（色盲也能分）。

## 现在游戏里的两对

| 门 | 门的样子（不改） | 钥匙扣（新） |
|---|---|---|
| 接待室的两扇门 E1/E2（门钥匙，挂 8 号钩） | 近黑的深铜色钢门，正中一条很窄的竖窗（6 x 34 英寸），圆形锁芯 | **深铜色圆牌**，镀铬细边，正中一条浅色竖缝（就是门上那条窄窗），不印数字 |
| 每层的逃生楼梯门 EXIT / STAIR A（楼梯钥匙，挂 11 号钩） | 米色钢门，深灰褐色门框，眼睛高度一块黑色 STAIR A 方牌，锁着时挂方形挂锁 | **米色方牌**，深灰褐色细边，中间嵌一块黑底 STAIR A 小方牌（和门上那块一样，跟着语言变） |

一深一浅、一圆一方、一条竖缝对一块黑方牌：灰度下、三种色盲下都能分开。

不用钥匙开的门（开场那扇关上的门、标题里锁着的 RUN! 侧门等）：不再显示挂锁图标，只显示 LOCKED。今天它们显示的是一个红色方挂锁，因为代码给的是空的钥匙编号。

门本身这次不改。只改钥匙扣、HUD 图标，修两个代码问题。大约 6 个工作日，主要是游戏视觉的（3D 牌子 + HUD），叙事设计半天（文字），关卡设计半天（让每扇门自己决定配哪把钥匙）。

## 需要你选的

推荐的放在每题第一个。可以只回"全部按推荐"。

1. **楼梯钥匙扣的外形**
   - (a) 米色方牌，嵌 STAIR A 小牌。**推荐**：门上的挂锁和标牌都是方的；HUD 上的字母 A 有 10 像素以上；和圆牌一样大，HUD 面板不用动。
   - (b) 保留现在的长条牌，在上面贴一条黑色 STAIR A。HUD 上的 A 只有约 7 像素。便宜约 1.5 天。
   - (c) 方案 B：给每层楼梯门开一个方窗。**不推荐**：要推翻你 10-30 定的 A 组。
2. **钥匙牌上的楼层号（00、B1……）**
   - (a) 所有钥匙牌都不印。楼层号留在关卡卡片和 HUD 那行小字里。**推荐**。
   - (b) 继续印（你以前定的 DECISIONS #28/#33）。这样楼梯牌的小窗里就是 00/Bn，门钥匙的 HUD 图标还是一个白圆。
3. **接待室门的钥匙扣用什么标志**
   - (a) 门上不加牌，钥匙扣上开一条门窗形状的竖缝。**推荐**：门本身（A8）一点不动。
   - (b) 在门上加一块直径 152 毫米的白色 DOOR 08 牌，钥匙扣印同一块。远处最醒目，但深色门上出现一个白脸，而且要做九种语言的图。
4. **牌子的材质**
   - (a) 用门板自己的表面（漆过的钢、木皮、胶衣）。**推荐**：这就是你说的"材质"。
   - (b) 染成门的颜色的塑料，需要一个新材质 Prop_PlasticBronze。
5. **挂着时的大小**
   - (a) 挂着 1.5 倍，拿在手里 1 倍。**推荐**：在 1.5 米外正好和 HUD 上 26 像素一样大，2 倍的圆牌也不会再穿出钥匙箱。
   - (b) 到处都是 1 倍。1.5 米外只有约 17.5 像素。
6. **以后上锁的房间门（现在没开）**
   - (a) 保留 D1.6 的米白色门，钥匙靠刻的号码和小窗区分。**推荐**。
   - (b) 门按真实材质上锁（胡桃木、灰、白），更接近"黑色的木门"，但会失去 D1.6 测过的远处辨认。
7. **钥匙那行字（TR13）**
   - (a) OPENS THE EXIT · ONE FLOOR DOWN（开出口，往下一层）。**推荐**，交给叙事设计翻译。
   - (b) 保持 OPENS THE STAIR DOOR。

## 风险

- 圆对方的外形差别比圆对长条小，所以更靠明暗和小窗。如果手机上挂锁图标（19.7 pt）分不清，就把方牌的圆角收紧，或者 1 题改选 (b)。
- 那条竖缝和字母 A 都很细，落地前必须先渲染检查（灰度、三种色盲、1080p/720p/iPhone）。
- 接待室的门本来就违反 D1.6（深色门加门把手看起来像是开着的门）。深色钥匙扣加圆挂锁，在第一层把这个例外教给玩家。
- 第 1、2、5 题的推荐会推翻你以前的选择：30L S11、DECISIONS #28/#33、方案 C 的 2 倍圆牌。

---

# Design detail (for 游戏视觉, 叙事设计, 关卡设计)

Below is the workflow's judged and merged proposal, verbatim apart from one corrected file name. FD = the Frontrooms3D project folder. The three full proposals (A Door Stock, B Window-cut, C Door plate) and the four inventories are in `door_face/`.


# SCORES

**A · Door Stock: 7/10.**
For:
- It comes closest to Red's colour and material ask.
- Value alone pairs each key with its door, even in greyscale (bronze L* 20 against putty L* 72, 3.9 stops).
- It keeps the Round and Long outlines, so held_pose, the slot-2 layout and the HUD footprints all stay.
- No shipped door changes.
- It removes the Red/Rect padlock from doors no key opens.
- It is the cheapest (3-4 days), and its colour-blind analysis is careful.

Against:
- The shipped pair gets no window, and Red named the window.
- Its outline anchors are small: a Ø36 mm cylinder. On the EXIT it uses the push bar, but the key actually turns the 52 x 49 mm padlock (Kit_Padlock_Body).
- Its HUD door glyph keeps a Ø17.9 px paper insert inside a 3.1 px bronze ring. Paper is about 60 % of the area, so at HUD size it still reads as a white disc and loses its own value cue.
- The stair glyph's insert stays a paper "00", which carries nothing of the door.
- Its later scope drops D1.6's measured locked read: the dark-bronze leaf failed in dim cells (interactables/05 §5.2).

**B · Window-cut: 5/10.**
For:
- It is the only literal answer to "window shape".
- The two keys differ strongly by outline.
- Three good sub-rules: the insert shows the door's own words; the free doors' panel lites never go on a fob; one size everywhere.

Against:
- It only works if the EXIT's F13 slot becomes a new F14 square on every floor. That reverses Red's set A (10-30, "A 按区域四种"), reopens door_vision/60 and ST13, moves both EXIT plates and forces a new plan sheet everywhere.
- The reception slot glyph is 8.8 px wide (6.6 pt as a phone padlock). It hangs about 18 px below the 48 px box, so slot 2 moves.
- A square window already sits on the title's locked, keyless RUN! side doors (F5).
- A window-shaped fob is a game convention, not 1990 practice.
- About 6 days.

**C · Door plate: 6/10.**
For:
- It gives the strongest close-range match and the best period grounding: the door's posted name or number on the tag, and lettered stairs.
- Its marks read at HUD size.
- It answers TR13 in words, and it keeps red and LOBBY out.

Against:
- It delivers the least of Red's ask. Colour and material shrink to a 5-7 mm rim (about 3 px on the HUD), the window is not used, and the reception fob becomes white-faced on a dark door.
- It needs a new plate kit and nine-language art on E1/E2.
- Its sizes do not agree. Its 44 mm tags would be 30.4 px at the HUD's 0.69 px/mm, not the 26.2 px it states. That either overflows the 48 px glyph box or breaks the KP-1 pixel match.
- "Hook number = door number" ties signage to a level-design constant.
- It reverses three of Red's picks.
- 7-9 days.

# MERGED PROPOSAL: "DOOR FACE" (门脸)

## Principle

A fob is a piece of the door it opens, cut down to tag size:
- its body is the leaf's own finish (colour and material);
- its edge is the frame;
- its outline is the lock the key turns, one outline per kind of door, so the shape is always predictable;
- its window shows the door's own eye-level mark: the door's sign, or its window if it has no sign.

From across a room, value and outline match key to door. Up close, the mark matches them. On the HUD, words match them. Hue only doubles value.

## Rules

- **R1 Body = leaf.** The tag's face, back and tab use the surface the leaf is shaded with: Prop_SteelBrown (reception), Stair_DoorSteel (stair doors), and later Door_Enamel, Door_PoolGelcoat_*, Door_Veneer. It carries no other colour. The red/blue/white tint set retires from shipped keys and stays for tools.
- **R2 Edge = frame.** A 1.5 mm face band, 0.3 mm proud, in the frame's surface where the frame is at least 1 stop off the leaf. Where the frame is the leaf's colour, the band uses the door's trim metal instead. It is kept through LOD2.
- **R3 Outline = the lock the key turns, one per door kind, never a hash.**
  - Station doors (round mortise cylinder): DISC Ø38.
  - Stair doors (laminated padlock on the chain, under a square letter plate): SQUARE 38 x 38, R 3.
  - Room doors, later (the 2:1 key plate beside the knob): OBLONG 57 x 29, today's Rect body.
  - Long leaves shipped use.
  - The HUD padlock, whose body is the tag, then draws the lock the player is about to use.
- **R4 Mark = the door's own eye-level mark.**
  - A door with a sign plate: the plate in miniature (same art, field and ink).
  - A door without one: its lite, cut to the lite's shape and place, with plain paper behind.
  - Never on a fob: the free doors' 10 in panel lites (F1 10 x 30, F4b 10 x 48), or signs that are only words (EMPLOYEES ONLY, STAFF ONLY, NO REENTRY, NOT AN EXIT, ALARM WILL SOUND).
- **R5 No floor token on any tag, 3D or HUD (Q2).** It printed the same 00/Bn on every key. The floor stays on the level card and may join the meta line.
- **R6 One look from hook to hand to lock to HUD.**
  - Every hung fob faces the room (twist 0).
  - Size is 1.5x at rest and 1x in the hand and the lock (Q5).
  - HUD glyph and padlock are the 1x outline at the HUD's 0.69 px/mm. The body is filled with the leaf's mean sRGB inside the 1 px paper rim and the #141414 keyline. The edge is a 1-unit band where it is darker than the body. The insert is drawn as on the fob.
- **R7 A padlock only where a key opens.** A locked door that no key opens shows LOCKED alone. E rattles the door as now, and the D·3 shake plays on the dot.
- **R8 Never colour alone.** Any two fobs a player can hold or see together differ in outline, and in value or mark. No red, amber, yellow, manila or safety blue: red stays the EXIT sign's and the alarm's.
- **R9 The door decides the key.**
  - Identity comes from the door's row (M6), never from FrontRoomsKeyIdentity.Stub's coordinate hash, which stays for tools.
  - Same look, same key family.
  - M3 narrows to stair doors before any inner door locks on a station floor.
- **R10 Era and no radar.**
  - Materials are period: a tag dipped in the door's touch-up paint, an engraved two-ply chip cut from the sign stock, wooden or moulded fobs. No brands, nothing after 1993.
  - Fobs are lit only by the room's lamps: no glow, outline, sound or marker.

## Pair table

**1. Reception doors E1 (north) and E2 (west): the door key, cabinet hook 08. SHIPPED.**

- **Door look (unchanged).**
  - Leaf: an 8 ft flush hollow-metal DA leaf in dark bronze (Prop_SteelBrown, about sRGB 58/46/37, L* 20), in a bronze sleeve.
  - Lite: one 6 x 34 in wired lite, centred high (glass 1.31-2.17 m). It is the brightest thing on the leaf; E1 shows the red EXIT through it.
  - Hardware: satin-chrome levers on round roses on both faces; a Ø36 mm round chrome cylinder on the station face; a deadbolt; kick plates; stainless corner guards on the station face.
  - Sign: none.
- **Fob outline:** a DISC Ø38 x 4.2 mm with the top tab (today's Round body). It is the round cylinder the key turns, and it is the same size as the cylinder it hangs under in the unlock shot.
- **Material and colour:** body in Prop_SteelBrown. Edge of 1.5 mm in Prop_ChromeSatin: the lever, rose and cylinder metal, used because the frame is the leaf's own bronze.
- **Marking:** the lite. One centred vertical window, 4.5 x 25 mm, R 1 (1:5.6 against the lite's 1:5.7), with blank paper behind (atlas cell 99). No text, no 00.
- **Size and hang:**
  - At rest: 1.5x on hook 08 (Ø57 mm, slit 6.8 x 37.5 mm).
  - In the hand and in the lock: 1x.
  - Twist 0, so it faces the room (today: 150°, face to the wall).
  - The brass O-bow key and satin-chrome ring are unchanged.
- **HUD:**
  - Panel: Round rim Ø26.22 px; body #3A2E25; no band; paper slit 3.1 x 17.3 px (r 0.7); no digits. The key part is a new O-bow, from two_keys' O-bow mock.
  - Padlock on E1/E2: the same dark disc with its slit, under the shackle.
  - Phone: x0.85 in the panel, x0.75 for the padlock (slit 2.3 pt).
  - Words: DOOR KEY, plus 叙事设计's replacement for OPENS THE LOBBY DOORS.
- **Why:** a near-black door whose one feature is a bright slit, and a near-black disc with one pale slit. It is dark where the stair fob is pale.

**2. EXIT, STAIR A (every floor whose station stands): the stair key, hook 11. SHIPPED.**

- **Door look (unchanged).**
  - Leaf and frame: a putty leaf (Stair_DoorSteel #B7B09E, L* 72) in a brown-grey frame (Stair_DoorFrame #5F5A50, L* 38).
  - Lite: F13, a 4 x 25 in wired slot toward the latch side.
  - Plate: the black 152 mm STAIR A plate centred at 1.524 m on the push face.
  - Lock: the crossbar at 1.0 m, with a 3/8 in chain and a laminated padlock (body 52 x 49 mm, black) while locked.
  - Over the head: the lit red EXIT sign.
- **Fob outline:** a SQUARE 38 x 38 x 4.2 mm, R 3, with the top tab. It is the padlock the key turns, and the square plate above it.
- **Material and colour:** body in Stair_DoorSteel. Edge of 1.5 mm in Stair_DoorFrame, 2.1 stops darker.
- **Marking:** a 24 x 24 mm window (R 1) holding the door's own STAIR A plate in miniature:
  - black field, off-white STAIR (about 3 mm caps) over a large A (about 12 mm);
  - made from the plate's own textures (FrontRoomsStairSigns Plate.LetterA), so it changes language with the door's plate (楼梯 A);
  - in the fiction, an engraved two-ply chip cut from the sign stock.
- **Size and hang:**
  - At rest: 1.5x on hook 11 (57 mm; plate 36 mm, A about 18 mm).
  - In the hand and in the lock: 1x.
  - It faces the room, as now. The nickel-silver key and ring are unchanged.
- **HUD:**
  - Panel: Square rim 26.22 px (r 2.1); paper rim, then a 1-unit #5F5A50 band, then the #B7B09E body; a black 16.6 px insert with a paper A at about 10 px cap (the plate's face; STAIR is dropped at this size); no floor token.
  - Padlock on the EXIT: the same square under the shackle (a about 8.5), with the A on the aim point.
  - Phone: x0.85 in the panel, x0.75 for the padlock (A 7.5 pt).
  - Words: STAIR KEY / OPENS THE EXIT · ONE FLOOR DOWN (TR13; 叙事设计).
- **Why:** from 6-10 m the EXIT is a pale leaf in a dark frame with one dark square at eye level; the fob is a pale square in a dark edge holding that same dark square. The A matches from about 4 m, and in the hand-off the A is about 24 px.

**3. Doors no key opens: no fob, no padlock.** These are:
- the start door after it shuts, and the static entrance;
- the title RUN! room's ELECTRICAL ROOM, STAFF ONLY and NOT AN EXIT doors;
- the sealed EXIT seen from the stair (the walkable shell's static leaf, C22's south leaf);
- the title LOW cage gate (only in programmes that do not ship).

HUD: LOCKED alone. Today they show a Red/Rect padlock, because Kind leaves keyZone at (0,0). The stair far door and C22's north door keep no prompt.

**4. Free doors: no fob, no padlock.** L0-F, OF-F and BH-F, and every title pair. Their panel lites never appear on a fob, so a panel lite keeps meaning "free".

**5. Alarm push-bar door (dormant): no fob.** A locked one would take its row's fob, and no fob ever copies the red placard.

**6. LATER: locked room doors L0-K / OF-K (dormant; doorsNeedKeys 0).**
- Door look: kept as built. D1.6's almond Door_Enamel leaf, the knob on its 57 x 203 mm escutcheon, the F1 lite and EMPLOYEES ONLY.
- Door change: the hash-tinted 100 x 50 number plate becomes one black engraved key plate with the key's two-digit number (M6).
- Fob: OBLONG 57 x 29 x 4.2 (today's Kit_KeyTag_Rect body) in Door_Enamel, with a dark-bronze edge. Its 40 x 19 window holds that same plate, white digits on black. 1x.
- HUD: Rect 39.3 x 20 with an almond fill, a bronze band and a black insert with paper digits at about 10 px (the best-reading insert today).

**7. LATER: BH-K.** As 6, plus three moulded louvre bars beside the window.

**8. LATER: RN-K.** As 6. The window is a 19 x 19 square (the F5 lite) holding the number.

**9. LATER: PL-K.** The body is the locked leaf's gel coat: aqua today, or white if Red keeps that leaf white (his "white plastic door"). The edge is 630 stainless. The window is round, Ø19, in a raised ring (the A1 porthole), holding the number.

**10. LATER: EX-K.** As 6, with an aluminium edge (Kit_DoorFrame_Steel_Alu_DA's frame).

**11. LATER: a locked second stair, ST-K.** It locks the EXIT's way, with chain and padlock under its own plate, STAIR B. Its fob is a SQUARE in its leaf's finish holding the B plate.

**12. LATER: doors hung in a floor station's E1/E2.** The reception leaf, so the bronze disc with the slit, on that station's cabinet.

**13. WebGL.** Cube keys and cube leaves (DressOnWebGL false), so only the HUD glyph and the words carry the language there.

**Dressing keys**, if S14's Kit_KeyBunchDressing is ever built: blank putty tags with only the hook number, never a door finish.

## Door-side changes

**Shipped scope: no 3D change to any door.**
- E1/E2 stay as A8 built them.
- The EXIT keeps F13, its STAIR A plate, the chain, the padlock and the EXIT sign.

**Fixes that are not doors:**
1. **No padlock on a door no key opens.** FD/Assets/Scripts/FrontRooms3DGame.cs:5331 today calls SetAimLockedDoor(HudIdentity(aimKeyZone)) with (0,0), which gives Red/Rect.
2. **EXIT cut fallback.** In FD/Assets/Scripts/Rendering/Exit/FrontRoomsExitUnlockCut.cs:183, Stub((0,0)) becomes the stair fob.
3. **Cabinet hook strips.** Optional typed strips under hooks 08 and 11 with the keys' words (RT7).
4. **Evacuation plan (optional, P2).** tutorial_placard.swift keyTag() and padlock() draw a Rect tag and a Rect padlock. Redraw them as the square A tag and a square padlock, then regenerate the 31 Prop_EvacPlan sheets and their 499 language copies.

**Later (dormant rows):**
- Locked rows keep almond. Kit_DoorNumberPlate's red/blue/white tints become one black engraved key plate.
- ST-K takes the EXIT's chain and its letter plate.
- M6 gives each locked door one key, with a number unique on the floor.
- M3 narrows to stair doors.

## Colour-blind check

**The two shipped keys differ in four ways that survive protan, deutan, tritan and greyscale:**
- Outline: a disc against a square. The HUD padlock repeats it.
- Value: L* 20 against L* 72, 3.9 stops. The edges invert too: a light chrome edge on the dark disc, a dark L* 38 edge on the pale square.
- Mark: one pale vertical slit against a black square holding a light A.
- Words: DOOR KEY against STAIR KEY, and STAIR A on the fob.

**Each fob matches its door without hue:**
- E1/E2 are a near-black leaf with one bright centred slit; the door fob is a near-black disc with one pale centred slit.
- The EXIT is a pale leaf in a dark frame with a black square plate holding an A; the stair fob is a pale square in a dark edge holding the same plate.

**Conditions:**
- Bronze against putty hue only doubles the value difference.
- Value survives the Office grade (saturation −22) and dim cells (05 §2).
- No red/green or blue/yellow pair carries a meaning.
- On the HUD every fill sits inside the paper rim and keyline, so the dark disc never reads as a hole.

**Thinnest marks, to render-check:** the slit (3.1 px; 2.3 pt on a phone padlock) and the A (about 10 px; 7.5 pt). Check both in greyscale and in the three CVD simulations, at 1080p, 720p/800p and on an iPhone.

**Later:** room keys on one floor share outline and finish by design. They differ by the engraved number and the window mark (pattern), never by hue.

## What each owner builds

The shipped scope is about 6 person-days. Q1(b) saves about 1.5 days, and the optional plan adds about 1 day. Each account runs progress.py start / beat / job / release while it builds. 平面视觉 has been paused by Red since 11-11, so its usual share (HUD masters, the plan) falls to 游戏视觉 or waits for it.

**游戏视觉 (about 5 days)**

*Kits (must be modelled):*
- FD/Tools/Blender/frontrooms_kit/assets/interact_key_common.py: build_tag gets an optional face-edge band with its own slot.
- New Kit_KeyTag_Square: 38 x 38 x 4.2, R 3, a 24 x 24 R 1 window, slots body / edge / Prop_KeyTagNo.
- New Kit_KeyTag_RoundLite: Ø38 with a centred 4.5 x 25 R 1 window and the edge slot. build_tag already accepts a rect window on a round body.
- Both kits: 1,200 / 400 / 60 tris, LOD 1.0 / 7.5 / 15 m as the Long tag's, so no LOD step shows at the cabinet.

*Materials:*
- No new surfaces: Prop_SteelBrown, Stair_DoorSteel, Stair_DoorFrame and Prop_ChromeSatin all exist.
- In FrontRoomsInteractableKit.Key.cs DressKey, swap the slots at runtime, as SatinNickel does.
- The stair insert uses the LetterA plate's textures (FrontRoomsStairSigns.Acquire, released with the key).
- The door insert uses cell 99, and the floor-token refresh skips both tags.

*Code:*
- Rendering/Keys/FrontRoomsKeyIdentity.cs:
  - add Shape Square, Tint→Finish (Bronze, Putty; Red/Blue/White kept for tools), and a Mark (Token, StairLetter, Lite, KeyNumber);
  - DoorFob = Round·Bronze·Lite and DeskFob = Square·Putty·A;
  - DoorFobScale 2.0 → 1.5;
  - update Equals and GetHashCode.
- Rendering/Keys/FrontRoomsKeyAssembly.cs: twist 0 for the door fob; add a Square entry to HeldShapeOffsets, measured at the KP-1 swap.
- Rendering/UI/FrontRoomsKeyHud.cs: mirror the Identity, StubIdentity and DoorIdentity changes; fills #3A2E25 and #B7B09E, band #5F5A50; no padlock when there is no key.
- FrontRoomsKeyHudMotion.GeoOf:
  - a Square case: rim 26.22, r 2.1, insert 16.56, a about 8.5, centre (27.22, 34.258);
  - a slit insert on Round.
- FrontRoomsHudVector.shader: an insert-colour uniform, black, with the A in paper ink; and a 1-unit band.
- FrontRooms3DGame.cs:
  - :5331 as in fix 1;
  - HudIdentity (:5457) and the harness packing;
  - give the presented door key the P4 flight (OnKeyHandoff returns early for DoorKeyZone).
- FrontRoomsExitUnlockCut.cs:183 as in fix 2.

*HUD glyph:*
- New SVG masters: B_round_bronze with the slit, B_square_putty with the band and the black A insert, Lock_square_*, and the O-bow key part.
- /Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsVisualWork/hudkey/pipeline/build_parts.py: add 'square' to SHAPES and change TINTS to finishes. Regenerate Resources/UI/KeyHud and FrontRoomsKeyHudParts.cs, and add one A cell for the padlock's typed reveal.

*Checks:*
- Edit-mode tests: the 3D identity equals the HUD identity; no padlock on a door no key opens; the cut's fallback.
- One render pass: the cabinet at 1.5 and 3 m; both hand-offs; both unlock shots; the HUD on the darkest Level 0 and Office frames; greyscale and the CVD simulations; phone.

**叙事设计 (about 0.5 day, with the localization session for the nine tables)**
- TR13 meta line.
- Replace OPENS THE LOBBY DOORS (narrative/40 §9: never LOBBY).
- Padlock line 2 now that the keys hang in the cabinet.
- The staged register's Tag column, 'Round' / 'Long' (/Users/redwang/FrontRoomsMapWork/integration/reception_desk_v2/files/Assets/Resources/Terminal/Content/terminal_20.json and terminal_21.json), for example 'Bronze disc' / 'Putty square, STAIR A'.
- The hook-strip words.

**关卡设计 (about 0.5 day now)**
- Identity per door:
  - KeyFor(E1/E2) → the door fob on CabinetDoorHook (hook_r1_c1 = 08);
  - KeyFor(EXIT) → the stair fob on CabinetStairHook (hook_r1_c4 = 11);
  - both read from the door's row, not the stub (FrontRoomsMapWorld KeyFor / KeyZoneAt; FrontRoomsInteractableKit.Door.cs FaceIdentity).
- FrontRoomsMapWorld.Kind reports "no key" for registered locked doors. Today IsLockedDoor returns before keyZone is set (about :6024).
- Later: M6 (KeyFor by DoorMemberFor's row plus a number unique on the floor), M3 narrowed to stair doors, and room keys on the cabinet's free hooks.

## Open questions for Red

1. **The stair fob's outline.**
   - (a) A putty SQUARE carrying the STAIR A plate. RECOMMENDED: the EXIT's padlock and plate are both square, the A stays at 10 px or more on the HUD, and the footprint matches the disc's, so the panel does not move.
   - (b) Keep the LONG bar (A's version): a putty bar with a brown-grey edge and a black STAIR A strip. The A is only about 7 px on the HUD, and it is about 1.5 days cheaper.
   - (c) B's square window on every EXIT. Not recommended: it reverses set A.
2. **The floor token on the tag.**
   - (a) Off every tag; the floor stays on the level card and the meta line. RECOMMENDED.
   - (b) Keep it (DECISIONS #28/#33). The stair insert then shows 00/Bn, and the door glyph stays a paper disc.
3. **A mark for the reception doors.**
   - (a) No plate; the fob carries the lite. RECOMMENDED: A8 stays untouched.
   - (b) C's Ø152 white DOOR 08 plate on the station face, shown in the fob. Strongest at range, but it gives a white face on a dark door and needs nine-language art.
4. **The tags' material.**
   - (a) The leaf's own surface: painted steel, veneer, gel coat. RECOMMENDED: this is the "材质" in Red's ask.
   - (b) Moulded plastic tinted to the door: keeps era note R10 literally, and needs a new Prop_PlasticBronze.
5. **Size at rest.**
   - (a) 1.5x for both, 1x in the hand. RECOMMENDED: at 1.5 m the fobs are exactly the HUD's 26 px, and the 2x disc no longer clips the cabinet.
   - (b) 1x everywhere (17.5 px at 1.5 m).
6. **Later locked room doors.**
   - (a) Keep D1.6's almond leaf; tell keys apart by the engraved number and the window mark; narrow M3. RECOMMENDED.
   - (b) A's finish-true locked leaves (walnut, grey, white). Truer to "black wooden door", but it loses D1.6's measured far read, and it hangs walnut in the station, whose palette keeps walnut out (station/30_look §2).
7. **The key's words (TR13).**
   - (a) OPENS THE EXIT · ONE FLOOR DOWN. RECOMMENDED.
   - (b) Keep OPENS THE STAIR DOOR.

## Risks

- Disc against square is a smaller outline step than disc against bar, so the pair leans on value and mark. If the phone padlock (19.7 pt) confuses the two, tighten the square's corners to R 2 or take Q1(b).
- The slit and the A are thin. Render-check them before landing.
- Painted tags and a plate chip under a tag window are plausible but undocumented. The documented 1990 practice is colour = area and number = lock (US 4,133,195).
- The reception doors still break D1.6 (a dark leaf with a lever reads as free). The dark fob and the round padlock teach that exception on floor 1.
- Q1, Q2 and Q5 reverse earlier Red picks: 30L S11, DECISIONS #28/#33, and option C's 2x disc.

## How this answers the 12-06 playtest

The stair key in hand is now a small piece of the EXIT itself: its putty paint in its dark frame, holding the same black STAIR A plate that hangs on that door at eye level, cut square like the padlock on its chain. So the pale door with a dark square, seen from 6-10 m, matches the pale key with a dark square in the HUD, and aiming at the door shows that square as its padlock.

The panel also names the door as it is signed, OPENS THE EXIT · ONE FLOOR DOWN (TR13), so the key no longer says STAIR while the door says EXIT.

This was a read-only pass: nothing was written, run or rendered, and I did not run progress.py (the parent holds the ledger line). Sizes come from the sidecars and code constants plus my own arithmetic. I checked the kit names against FD/Assets/Resources: every surface named exists, and the kits that must be modelled are listed above.