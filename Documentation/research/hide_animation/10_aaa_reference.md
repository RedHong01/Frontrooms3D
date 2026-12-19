# 10 — How shipped horror games animate hiding, the monster's check and being pulled out (hide animation, HA1)

Status: RESEARCH, 2026-12-19. Nothing in the game, the real project or any clone was changed. No media was downloaded or saved. Footage was read in the built-in browser one paused frame at a time (YouTube, seek and pause); video times are given so anyone can check them again.

Task (Red, 2026-12-19, translated): "None of the current animations is organic or natural enough, and first of all the player's camera does not change at all. First make the cut scenes for the player going into and coming out of each kind of spot, then the caught one, then the search animations. First research how all the AAA games of this type do it and at what precision, then improve this part."

This file is the research part, turned into numbers for FrontRooms. Red's order is kept: §3.1–3.4 hide in and out, §3.6–3.7 caught, §3.5 and §3.8 the Relay's check and its pull-out seen from outside.

**Binding inputs (read, not changed):**
- `Assets/Scripts/FrontRooms3DGame.Hide.cs`: `HideEnterSeconds` 0.6 (after a walk to the opening of up to 0.6 s), `HideLeaveSeconds` 0.5, door open 0.3 / shut 0.3 / yank 0.2 / ajar 0.8 s, peek cones (closet yaw ±35°, up 20°, down 30°; desk yaw ±40°, up 8°, down 30°).
- `Assets/Scripts/FrontRoomsMap/FrontRoomsMapHunter.Hide.cs`: `HideCheckSeconds` 1.4, `HidePullOutClosetSeconds` 1.4, `HidePullOutDeskSeconds` 1.6, `ClosetEyeHeight` 0.95 m, `DeskEyeHeight` 0.5 m, closet 1.0 × 2.1 × 0.7 m, stand point 1.0 m out.
- `Assets/Scripts/FrontRoomsShots/FrontRoomsCameraRig.cs` and `FrontRoomsShotTimings.cs`: the shot layers (pose, decaying offsets, rotational trauma, FOV deltas, the Camera motion setting), `MaxFovDeltaDeg` 15, `MinFovChangeSeconds` 0.4 (punches of 8° or less may be faster), base FOV 76°, standing eye 1.62 m, and `Caught` (2.0 s: whip 0.25 s with FOV −8°, Impact at 0.25 s, roll 8°, shake 2.5°, fall 0.45–1.05 s, fade 1.0–1.8 s).
- `Assets/Scripts/Rendering/Relay/FrontRoomsRelayBody.cs` (`SetPull`: reach 0–0.30, grab 0.28–0.44, haul 0.42–0.70 of the tail; `PullArms*`, `PullStoop*`, `PullDrop*`, `PullHaul`) and `Assets/Scripts/FrontRoomsRelayRig.cs` (`PullOut`, `PullLow`, `PullTarget`).

**Tags**

| Tag | Meaning |
|---|---|
| **[FOOTAGE]** | I read paused frames of a public gameplay video in the built-in browser. Times are video times. Precision about ±0.2 s (frames read 0.15–0.5 s apart). Nothing was saved. |
| **[DEV]** | A developer's own article, blog or interview that I opened and read. |
| **[TALK]** | A conference talk: its slides or its official abstract, opened and read. |
| **[DOC]** | Official engine or platform documentation. |
| **[WIKI]** | A fan wiki page I opened. Good for "what happens", weak for "why". |
| **[PRESS]** | A press article, review or guide I opened and read. |
| **[SEARCH]** | Taken from a search engine's summary of the page; the page itself refused the fetch (403/402) or was not opened. |
| **(unverified)** | From memory or inference, not confirmed against a source. |
| **PROPOSAL** | My suggestion for FrontRooms. Not a decision. |

Source list with URLs: §4.

---

## 0. Short answer for Red

1. **No shipped game cuts away for hiding.** Going in and coming out is always one continuous first-person move with input locked, and it is longer than ours. Measured: Alien: Isolation, into a locker ≈1.7 s [FOOTAGE A12]; Outlast, into a locker ≈1.0 s and out ≈0.8 s [FOOTAGE O6]; Outlast, under a bed ≈1.7 s with Miles's hand on the floor in frame [FOOTAGE O7]. Even Resident Evil 7's plain crouch takes 0.5 s [PRESS R1]. Ours is a 0.6 s slide with no turn, no duck and no settle.
2. **The beat that sells a hide is the opening closing across the eye.** Alien: step in facing the back, turn 180°, the door swings shut across the picture, then the slatted window. Under a bed: the bed frame becomes a dark band over the top of the picture.
3. **During the monster's check, the player's camera is the actor.** Alien: a prompt to lean back appears, the camera pulls away from the door so the louvres shrink in frame, the breath is held, and when it runs out the screen edge goes red and the view sags [FOOTAGE A13]. The Quarry: slow motion, heartbeat, a red and black frame [SEARCH Q1]. DOORS: a heartbeat minigame [SEARCH DR1]. Ours: nothing moves for 1.4 s.
4. **Being caught out of a hiding spot is authored, long and led by the camera.** Alien's small-locker death has three variants, ≈4.3 s, ≈8.7 s and ≈10.5 s from the first camera move to black [FOOTAGE A11]. In the standard one the Alien's hand fills the frame about 1 s in, the head follows, the camera is dragged out, face to face, the player's own hands come up, then a hard cut to black on the bite. Dead by Daylight's locker grab lasts 5 s and its empty-locker search 2.333 s [WIKI D1]. Ours: 1.4 / 1.6 s with a frozen camera.
5. **Fidelity.** AAA uses authored paired clips (the monster's body and the player's camera, often the player's hands, animated together) on top of runtime layered blending (Alien [DEV A1]). The first-person camera is hand-animated, not a raw head bone (Mirror's Edge [TALK ME1]). Synced moves are kept short where pace matters (DOOM: 30–60 frames [PRESS DM1]). For FrontRooms the camera half can be done entirely in code with the existing shot rig. The Relay half needs about four authored key poses per spot type, with the timing and the arm contact (IK) in code (§3.9).
6. **PROPOSAL numbers (details in §3):** closet in 1.3 s to the latch and 1.6 s settled, out 0.9 s; desk in 1.6 s, out 1.1 s; the check stays 1.4 s but gets light, breath and camera; the pull-out stays 1.4 / 1.6 s but is camera-driven and hands over to the existing `Caught` tail at its Impact beat, ≈3.0–3.2 s from "found" to black.

---

## 1. Summary table

| Game | Hide in / out (method, length) | Monster's check | Caught from hiding (method, length) | Fidelity notes |
|---|---|---|---|---|
| **Alien: Isolation** (2014; iOS/Android 2021) | Locker: continuous first-person move: door opens, step in facing the back, 180° turn, door shuts across the view; ≈1.7 s to settled [FOOTAGE A12]. Under tables: free crouch, no transition (unverified). Vents: free crawl. | Sniffs at lockers and cupboards [SEARCH A6]; prompt to lean back; breath held; red screen edge and sagging view when breath runs out [FOOTAGE A13]; locker searching unlocks only after repeated locker escapes [PRESS A3] | Door ripped open or off [SEARCH A9]; three authored first-person variants, ≈4.3 / 8.7 / 10.5 s to black: hand first, dragged out, face to face, player's hands up, bite, cut to black [FOOTAGE A11]. From under a table: pulled out to death [PRESS A4] | Hand-crafted; many animations blended in 3D; runtime pose layers; head moves independently [DEV A1]. Paired clips: camera + Alien + Amanda's hands [FOOTAGE A11]. Mobile port kept content and visuals identical [DEV A17] |
| **Outlast** (2013) / Whistleblower | Locker in ≈1.0 s, out ≈0.8 s [FOOTAGE O6]; under a bed ≈1.7 s crawl, hand on the floor in frame [FOOTAGE O7]; continuous | Pursuers check random lockers and beds; you watch through metal slats [SEARCH O3, O9] | Pulled out when the check hits or when you were seen going in [SEARCH O4, O9]; first-person death clips (lengths unverified) | Full-body first person, own hands and feet visible [SEARCH O1]; animators with first-person experience hired [DEV O2] |
| **Outlast 2** (2017) | Barrels, lockers and closets, under beds, water, tall grass; hold a button to open a closet door a crack, then lean [SEARCH O5] | Enemies go out of their way to check barrels, streams, beds, carts [SEARCH O4] | Dragged out forcefully, usually killed [SEARCH O4] | Same body camera (detail unverified) |
| **The Outlast Trials** (2024) | Lockers, desks, vehicle trunks, containers [SEARCH O8] | Line of sight decides | Grabbed out of the spot with damage, not always death [SEARCH O8] | Mocap shown by Red Barrels [SEARCH O11] |
| **Dead by Daylight** | Lockers: quiet entry (slower, silent) or rushed (faster, loud noise alert to the killer) [WIKI D1] | Killer opens an empty locker: **2.333 s** [WIKI D1] | Grab from a locker: **5 s**: doors forced open, intimidation, hoisted on the shoulder [WIKI D1]; the killer's first-person camera is drawn in toward the locker [SEARCH D2] | Paired animation shown in first person (killer) and third person (survivor) |
| **DOORS** (Roblox; much played on phones) | Closets and beds with a short entry animation [SEARCH DR1]; the "Hide" entity throws out players who stay too long [SEARCH DR2] | Figure checks your closet → heartbeat minigame (Q/E or tapping the sides) [SEARCH DR1, DR2] | Older version: dragged out of the closet and killed [SEARCH DR1] | Mobile scale; reads through silhouette and sound |
| **Resident Evil 7** / Village / RE2 remake | No hide interaction; crouch 0.5 s in the standard game, instant in VR [PRESS R1]; peek past cover with the stick [SEARCH R4] | — | First-person grabs (Jack etc.), camera driven by the animation (lengths unverified) | RE Engine; the VR version removed a forced first-person event for nausea [PRESS R2] |
| **Resident Evil Requiem** (2026) | Hiding spots exist (details unverified) | One stalker works out your hiding spots and smashes them [SEARCH R3] | (unverified) | — |
| **The Last of Us** Part I / II | Third person, no spots | Stalkers and Clickers search by sound (unverified) | Synced third-person grabs, escapable with a button press (unverified) | Mocap pipeline [SEARCH T3]; motion matching in Part II [TALK T2]; melee talk covers animation syncing [TALK T1] |
| **Amnesia** (Dark Descent / Rebirth / Bunker) | Closets, wardrobes, under beds and tables; only dark spots work [SEARCH M1]; doors moved by hand, no animation (unverified) | The Bunker's Beast sniffs around tables and sometimes wrecks them (reviews) [SEARCH M3] | Short, systemic deaths (unverified) | Systemic; almost no authored hide animation |
| **SOMA** | No hide spots | The screen distorts more as the creature nears [SEARCH S1] | First catch knocks you out and you wake up limping; a second catch kills [SEARCH S1] | Death as a state change, not a clip |
| **Hello Neighbor** | Wardrobes (walk in, door shuts; unverified) | He walks out and looks around [WIKI H1] | Caught cutscenes; in Act 2 they become short playable memories [WIKI H1] | Low fidelity, stylised |
| **Granny** (mobile) | Under beds, cabinets, chests, the car, a wardrobe [SEARCH G1] | If she saw you go in she catches you anyway; under a bed she drops to the floor and lunges [SEARCH G1] | Bat-hit cutscene, one day lost [SEARCH G2] | Very low cost, cutscene based |
| **Phasmophobia** | Closets and lockers during hunts (doors closed by hand; unverified) | Ghost hunts | Death animations completely reworked in 2026; the player now has legs and a left hand [DEV P1] | Moving toward a physical body |
| **Bendy and the Ink Machine** | Little Miracle Station booth with a small window | The Ink Demon walks past, or looks into the booth [SEARCH B1] | If it is near when you enter, you die [SEARCH B1] | Fixed booth camera |
| **Until Dawn / The Quarry** | Third person, cinematic | Until Dawn: hold the controller still; The Quarry: hold a button to hold the breath, with slow motion, heartbeat, a red and black frame and a breath meter [SEARCH Q1, Q3] | Authored death scenes | Mocap cinematic |
| **Song of Horror** | Hiding places | Calm the heartbeat by tapping its rhythm [SEARCH SH1] | The Presence kills | A rhythm input, not a camera move |
| **Little Nightmares** | Third person | The Janitor's long arms reach into the gaps where you hide, often without the body in view [SEARCH LN1, LN2] | Grabbed and carried | The arms are the threat |
| **Still Wakes the Deep** (2024) | Under and inside structures, vents, a few lockers; a look-behind button [SEARCH SW1] | Hunts by sound | (unverified) | — |
| **Fears to Fathom** (Carson House) | Storage closet, crouch, stay still [SEARCH F1] | The intruder passes | Scripted | — |
| **Visage, Layers of Fear, Mouthwashing, MADiSON** | No hide-spot mechanic found [SEARCH V1, L1, MW1, MA1] | — | n/a (unverified) | — |
| **DOOM** (2016), first-person sync reference | — | — | Synced first-person kills; 30–60 frames was the sweet spot [PRESS DM1] | Strict limits on their length [DEV DM2] |
| **Mirror's Edge** (2008), camera reference | — | — | — | Mocap camera parented to the head was not good; the camera was hand-animated, to "animate the perception of a movement" [TALK ME1] |

---

## 2. Game by game

### 2.1 Alien: Isolation (Creative Assembly, 2014; Feral mobile port 2021) — the main reference

**Spots.** Tall lockers with one slatted window at eye height, small lockers with two louvred leaves, crates and cupboards, tables and desks, vents [FOOTAGE A11–A13; PRESS A4; SEARCH A6].

**Going in (measured).** Video A12 (locker with a "PERSONAL STORAGE" label):
- 0:09.8 standing at the locker; by 0:10.2 the door is already open and the camera looks into the locker (door ≈0.2–0.3 s);
- 0:10.35 inside, facing the back wall (step in ≈0.4 s);
- 0:10.7 mid-turn (dark), 0:10.85 facing out, the room seen through the open door (180° turn ≈0.4–0.5 s, motion-blurred);
- 0:11.2 the door is closing from one side across the view; 0:11.6 shut, the view is the slatted window (door ≈0.5 s).
- **Total ≈1.7 s from the press to a settled view.** No cut. Input is locked during the move (unverified, but nothing in the frames suggests free look).
- Under tables: you crouch and move under; there is no hide transition (unverified).

**Inside.** You can only lean forward, back, left and right [SEARCH A10]. The motion tracker can be raised inside the locker [FOOTAGE A11 0:11–0:12].

**The check.** The Alien listens and sniffs at lockers and cupboards [SEARCH A6]. When it is at your locker an on-screen prompt asks you to hold the stick back to lean back [FOOTAGE A13 0:38]. Leaning back pulls the camera away from the door: the louvres shrink in the frame and more of the dark locker frames them (my estimate from the frames: about a fifth less screen area) [FOOTAGE A13 0:38–0:44]. Holding the breath too long turns the edges of the screen red and the view sags and rolls toward the floor [FOOTAGE A13 0:47–0:50]; on harder settings it costs health (Steam forum reports) [SEARCH A10]. Failing to lean back and hold the breath gets you ripped out [SEARCH A8]. Locker searching (and vent crawling) are only switched on after the player has escaped that way several times, so the Alien seems to learn [PRESS A3]. GameSpot criticised the Alien's head clipping into the locker during a check for spoiling the tension [SEARCH A5].

**Caught (measured).** Video A11 shows the three small-locker death variants.
- *Standard* (chapter 0:00): inside with the tracker up (0:12.3) → the view jumps to the inner face of the doors and holds there (0:12.4–0:13.25; my reading: they are being worked open from outside) → the Alien's spread hand fills the frame (0:13.4–0:13.5) → dragged out past its head and body (0:14.0–0:15.0, Amanda's hand appears low right at 0:15.0) → out in the room, face to face, teeth bared (0:15.5) → Amanda's hands push at its jaw (0:16.0) → the inner jaw fills the frame (0:16.5) → black (≈0:16.6). **≈4.3 s from the first camera move to black; ≈3.2 s from the hand to black.**
- *Advanced* (0:22): pulled out and thrown; the camera lies on the floor with Amanda's hand beside it; the Alien crawls over; bite; black. **≈8.7 s** (≈0:28.2 → ≈0:36.9).
- *Rare* (0:39): pulled out, the camera on the floor looking up, Amanda's hand reaching across the floor, the Alien, black. **≈10.5 s** (≈0:51.0 → ≈1:01.5).
- From under a table the Alien can see you and pull you out to your death [PRESS A4]; it can also rip a locker or crate door off [SEARCH A9].

**Fidelity.** The animator (Simon Ridge) and the animation programmer (Tobias Kleanthous) describe hand-crafted animation intent, large numbers of animations blended in 3D, many layers of animations and poses changed at runtime, and body parts moving independently so the head can look toward likely hiding places; detection depends on the Alien really looking; early human-like sways, tiptoeing or plodding broke the illusion [DEV A1]. The pull-outs are authored paired clips: the camera, the Alien and Amanda's hands move together [FOOTAGE A11]. Whether the Alien itself was motion-captured is not stated (unverified). In 2026 the sequel uses legacy "turn and look at the player" transitions that the first game could not run [DEV A14]; its previews show the player hiding under tables while it searches [PRESS A16], and a catch that pins the player face to face, then cuts to black before the bite [PRESS A15].

**Mobile.** Feral says the port is identical in content and visuals, adds a touch interface, customisable on-screen controls and haptic feedback [DEV A17]; it ships Performance, Graphics and Battery Saver modes [SEARCH A18].

### 2.2 Outlast (Red Barrels, 2013), Whistleblower, Outlast 2 (2017), The Outlast Trials (2024)

**Spots.** Outlast: lockers, under beds [SEARCH O9]. Outlast 2: barrels, closets and lockers, under beds, water, tall grass [SEARCH O4, O5]. Trials: lockers, desks, vehicle trunks, containers [SEARCH O8].

**Going in and out (measured).**
- Locker, video O6: approach (0:17.5) → door open at the left edge as the camera goes in (0:17.8) → dark, turning (0:18.1) → slats faintly in view, facing out (0:18.4–0:18.7). **In ≈1.0 s.** Out: slats (1:10.2) → the door swings open to one side (1:10.6) → standing in the room (1:11.0). **Out ≈0.8 s.**
- Under a bed, video O7: standing, looking at the bed (0:49.1) → crouched, looking down at the bed (0:49.6) → low, Miles's hand flat on the floor in the lower left of the frame (0:50.0) → under the bed, the frame of the bed a dark band across the top, the room in the lower part of the picture (0:50.5–0:51.0). **In ≈1.7 s, the hands visible while crawling.**

**Inside.** You watch through metal slats [SEARCH O3]. In Outlast 2 you hold a button to open a closet door a crack and lean with the triggers [SEARCH O5]. Heavy breathing of the pursuers close by is part of the scene [SEARCH O10], and Miles's own breathing rises with fear (unverified).

**The check and the catch.** Pursuers who lose you go to the last room and check random beds and lockers, sometimes several, before leaving [SEARCH O9]. Being seen going in means being dragged out and usually killed [SEARCH O4]. In Trials, an enemy with a clear line of sight grabs you out of the spot and hurts you [SEARCH O8].

**Fidelity.** Red Barrels wanted players to see their own hands and feet so they feel they have a body, not a floating camera [SEARCH O1]. The studio replaced its first animator with one experienced in first-person games and added animators late for scripted moments [DEV O2]. Fan videos show Outlast's death animations from a third-person view, which suggests full-body paired clips with the camera attached to the body (unverified).

### 2.3 Dead by Daylight (Behaviour, 2016–)

- Entering and leaving a locker: quiet (slower, no notification) or rushed (faster, a loud noise notification to the killer) [WIKI D1].
- Killer searching an empty locker: **2.333 s** (open, look, close) [WIKI D1].
- Killer pulling a survivor out: **5 s**: the doors are forced, the survivor is intimidated, then hoisted on the shoulder [WIKI D1].
- During the grab the killer's first-person camera is drawn in toward the locker even without mouse input [SEARCH D2]. The survivor sees the same paired clip in third person.
- Sound is a rule: rushed entry is heard, regular entry is quieter but door creaks still carry, blood left on entry and soft whimpers can still betray the spot, while the locker muffles breathing and grunts [WIKI D1].

### 2.4 DOORS (LSPLASH, Roblox)

- Closets and beds play a short entry animation (crawling under a bed or stepping into a closet) [SEARCH DR1]. Length not found (about 1 s, unverified).
- The "Hide" entity throws out players who stay too long; after that you cannot hide for about 10 s [SEARCH DR2].
- When Figure checks your closet a heartbeat minigame starts: press Q and E, or tap the screen sides, as the heart halves line up [SEARCH DR1, DR2]. In an older version a failure meant Figure dragged the player out of the closet and killed them [SEARCH DR1].
- Relevance: the best low-cost, phone-scale version of "hide, the monster checks, you hold your nerve".

### 2.5 Resident Evil 7, Village, RE2 remake, Requiem

- RE7 has no hide interaction: you crouch behind objects and peek with the stick [SEARCH R4]. The standard version's crouch transition is **0.5 s** (0 frames in VR); the standard game also had camera shake and a visible hand when handling objects, both removed in VR [PRESS R1, R2].
- The VR version removed the opening event where the player gets up from the floor, and shows a scripted collapse as if on a large screen, because forced first-person camera moves cause nausea [PRESS R2]. Being dragged by the leg was named as an effect that is hard to use in VR [SEARCH R1].
- Requiem (2026): one stalker works out where you hide and smashes the hiding spot [SEARCH R3].
- RE2 remake: Mr. X grabs are third-person paired animations; there are no hide spots (unverified).

### 2.6 Amnesia: The Dark Descent, Rebirth, The Bunker (Frictional)

- Hiding works only in darkness: closets and cupboards, under beds and tables, dark corners [SEARCH M1]. Closet doors are physical objects moved by the player; there is no entry animation (unverified).
- An interview citing Thomas Grip's blog: the closet scene they want (hide and watch it pass) is fragile because the player is free to ruin it [SEARCH M2].
- The Bunker: reviewers describe the Beast sniffing around tables and sometimes wrecking them to see if you are under one [SEARCH M3].
- Relevance: the systemic end of the scale. Cheap, but it never gives the authored "pulled out" moment Red is asking for.

### 2.7 SOMA (Frictional)

- No hide spots. The picture distorts and glitches as a creature nears [SEARCH S1].
- The first catch knocks you down and you wake up limping with a blurred view; a second catch sends you back [SEARCH S1]. Frictional's aim was to keep the fear that a death and reload would drain [SEARCH S1].

### 2.8 Hello Neighbor (Dynamic Pixels / tinyBuild)

- Wardrobes are the hiding spots; the Neighbor walks out of the room and looks around [WIKI H1].
- Being caught plays a cutscene; in Act 2 each catch plays a short playable memory [WIKI H1]. Entry animation: walk in, the door shuts (unverified).

### 2.9 Granny (DVloper, mobile)

- Hide under beds, in cabinets, chests, the car, a wardrobe [SEARCH G1].
- If she saw you go in she catches you anyway; under a bed she drops to the floor and lunges with a screech [SEARCH G1].
- Caught: a cutscene with the bat, one of the five days lost [SEARCH G2].
- Relevance: what "mobile, cheap" looks like: a cut to an authored cutscene.

### 2.10 Phasmophobia (Kinetic Games)

- Players hide in closets and lockers during hunts (doors closed by hand; unverified).
- 2026 player-character update: the death animations were completely reworked, and the player now has legs and a left hand [DEV P1]. The old death was criticised as too short and flat [SEARCH P2].

### 2.11 Bendy and the Ink Machine (Kindly Beast)

- The Little Miracle Station is a booth with a window. The Ink Demon walks past it, or in one scene looks into it and leaves; if it is near when you enter, you die [SEARCH B1].

### 2.12 Until Dawn, The Quarry, The Dark Pictures (Supermassive)

- Until Dawn: "Don't Move" — hold the controller still [SEARCH Q3].
- The Quarry: "Don't Breathe" — hold a button; time slows, a heartbeat plays, a red and black frame closes in, a breath meter drains; letting go early or running out gives you away [SEARCH Q1].
- The Dark Pictures: a heartbeat rhythm input [SEARCH Q2].
- Relevance: the camera and the screen frame carry the held breath.

### 2.13 Song of Horror (Protocol Games)

- Hiding has a rhythm input: tap with the character's heartbeat until it settles; the time it takes depends on the character [SEARCH SH1]. Doors can be listened at, with a visual option for players who cannot hear [SEARCH SH1].

### 2.14 Little Nightmares (Tarsier) — third-person reference

- The Janitor is blind; his arms are twice the length of his torso; he hunts by sound [SEARCH LN2]. One of the best scenes is a pair of arms reaching into the gap between walls without the creature in view [SEARCH LN1].
- Relevance: the reaching hand alone is enough to sell the grab. FrontRooms sees the Relay at 0.3–0.6 m through an opening: hands and the lens are what the player sees.

### 2.15 The Last of Us Part I / II (Naughty Dog) — third-person reference

- Naughty Dog's mocap pipeline is well documented [SEARCH T3]; Part II moved to motion matching [TALK T2]; the GDC 2014 melee talk covers how they sync paired animations [TALK T1].
- Grabs by Clickers and Runners are synced third-person clips with a button-press escape (unverified). Useful only as a reference for contact and weight.

### 2.16 Others

- **Visage**: defences are items and light; closets are puzzle props, not hiding spots [SEARCH V1].
- **Layers of Fear**: scares through camera tricks and the environment changing behind you; no hide spots [SEARCH L1].
- **Mouthwashing**, **MADiSON**: no hide mechanic found [SEARCH MW1, MA1].
- **Fears to Fathom: Carson House**: hide in the storage closet, crouch, stay put [SEARCH F1].
- **Still Wakes the Deep**: hide under or inside structures and in vents; a few lockers; a button to look behind you [SEARCH SW1].
- **Remothered: Tormented Fathers**: music starts when the stalker is near, changes as it closes in and drops as it leaves while you hide [SEARCH RM1].

### 2.17 Camera and timing references outside horror

- **Mirror's Edge (DICE, GDC 2009)** [TALK ME1]: mocap with the camera parented to the head looked poor; an aim constraint about 15 m ahead was better but dull; the final camera was hand-animated to show what the player perceives, with the eyes compensating for head motion. Early on the camera moved far more than intended, which caused motion sickness. Moves were iterated 5–6 times.
- **DOOM (id, 2016)** [PRESS DM1; DEV DM2]: synced first-person kills of 30–60 frames; longer felt removed from play, shorter left players unsure what had happened.
- **Apex Legends (Respawn, GDC 2024)** [PRESS AP1]: first-person reference was shot with a phone held in the mouth, close to eye level; a head-mounted camera was a few degrees off. Cheap way to film reference for our crouch, crawl and squeeze.
- **Camera shake**: Eiserloh's GDC 2016 talk is the usual source for trauma-based shake: each hit adds trauma, the shake follows trauma² or trauma³, sampled from smooth noise [TALK C1; details SEARCH]. Preferring rotation to translation in 3D is common practice (unverified as the talk's own claim). FrontRooms already has rotational trauma (`AddTrauma(degrees, decaySeconds)`).
- **Accessibility**: Xbox Accessibility Guideline 117 asks for camera shake, head bob and motion blur to be avoidable or switchable [DOC C2]. FrontRooms already has the Camera motion setting.

---

## 3. What this means for FrontRooms (PROPOSAL)

### 3.0 Ten patterns that make it read as organic (with the reference behind each)

1. **Anticipation before every big move.** In Alien the view is held on the doors for about 1 s before the hand comes in [FOOTAGE A11]. For us: a 0.1–0.15 s wind-up before the door, the reach and each tug.
2. **The hand arrives before the body.** In Alien the hand fills the frame ≈1 s before the head and body [FOOTAGE A11]; Little Nightmares sells a grab with arms only [SEARCH LN1]. For us: the Relay's hand enters 0.1–0.2 s before its shoulder moves; the lens comes last.
3. **Line-of-sight breaks are the beats.** The door closing across the view [FOOTAGE A12], the bed frame band [FOOTAGE O7], the cut to black on the bite [FOOTAGE A11; PRESS A15]. For us: door latch, desk edge passing overhead, the cut to the caught card.
4. **Animate what the eye perceives, not the head bone.** Mirror's Edge [TALK ME1]. For us: hand-keyed camera curves; the eye leads the turn, the body follows; no head bob in the forced moves beyond footfalls.
5. **Inertia.** The camera's rotation lags its translation and overshoots a little (a spring), so a pull reads as the body being moved, not the camera.
6. **The head follows the threat.** In Alien the camera goes to the hand, then to the face [FOOTAGE A11]. For us: a gentle gaze pull toward the Relay's hand, then the lens.
7. **Overshoot and settle.** Eye height undershoots a squat by a few centimetres and recovers; doors overshoot 1–2° (our own `Open` shot already uses 2°).
8. **Sound on the contact frame.** DBD makes entry noise a rule [WIKI D1]; Remothered scores distance [SEARCH RM1]; heartbeats in The Quarry, Song of Horror and DOORS. For us: latch click, grip, jamb knock and floor scrape land on the exact frame of the camera kick.
9. **Variation and learning.** Alien has three pull-out variants, one rare [FOOTAGE A11], and only starts checking lockers once you rely on them [PRESS A3]. For us: two timing variants per spot later; the first check of a run could be slower.
10. **Never clip.** GameSpot singled out the Alien's head clipping into the locker [SEARCH A5]. For us: the lens stops at the opening plane, 0.30–0.35 m from the eye, on a per-spot locator.

### 3.1 Conventions for the key tables

- Spot frame: x across the opening (+ right as seen from the room), y up from the floor, z along the opening's normal (**+z out into the room**; 0 = the closet's door plane or the desk's front edge). The camera keys are the eye in this frame.
- Yaw 0° = facing into the spot (−z); 180° = facing out. Pitch + = up. Roll + = right side down.
- FOV is absolute at the default 76°; the code stores deltas (`fovDelta`), kept within `MaxFovDeltaDeg` 15. FOV ramps take at least 0.4 s; punches of 8° or less may be faster (`MinFovChangeSeconds`).
- Between keys: the rig's in-out eases (`Ease`, cubic, or `SineIn`, sine) unless a key says otherwise. Rotation is spring-filtered on top (ω ≈ 14 rad/s, ζ ≈ 0.7, about 0.1 s of lag; design estimate, unverified against a game) so it trails the position.
- Every offset keeps the existing 0.1 m spherecast clamp. Frames at 60 fps (×0.5 for 30 fps).
- The Camera motion setting scales everything as today. At motion 0 the moves cut: a 0.12 s dip to black and the end pose.

### 3.2 Closet, hide-in (1.3 s to the latch, 1.6 s settled; was 0.6 s)

Choice: **in, turn, door shut in front**, the Alien/Outlast order [FOOTAGE A12, O6]. The alternative, turning outside and backing in, keeps the room in view and never shows the back wall, but loses the "door closes across the eye" beat; keep it as the fallback if the 0.7 m depth makes the turn clip.

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 1.62, 1.00) | 0 | 0 | 0 | 76 | E at the stand point; latch click |
| 0.10 | (0, 1.60, 0.96) | 3 | −4 | 0 | 76 | anticipation: weight forward, the eye to the handle |
| 0.35 | (0.04, 1.52, 0.68) | 8 | −6 | 1 | 76 | door fully open (0.05–0.35, existing 0.3 s, ease-out, 2° overshoot); first step |
| 0.60 | (0.04, 1.32, 0.05) | 40 | −10 | 2 | 76 | second step crosses the door plane; the head ducks; the eye starts the turn (head before body) |
| 0.85 | (0, 1.15, −0.30) | 120 | −8 | 3 | 75 | turning inside, the body catching up; boxes shift (existing caption) |
| 1.05 | (0, 1.00, −0.40) | 180 | −4 | 1 | 73 | facing out, squatting; the arm reaches for the door |
| 1.30 | (0, 0.92, −0.42) | 180 | −2 | 0 | 72 | **door latches** (shut 1.00–1.30); `Kick` 0.3°; 3 cm undershoot; spot counts as entered here |
| 1.60 | (0, 0.95, −0.40) | 180 | 0 | 0 | 71 | settled; breathing begins (§3.5) |

- Turn: yaw 8° → 180° between 0.35 and 1.05 s; most of it (40° → 180°) in 0.45 s, about 310°/s on average and near 450°/s at the peak. Alien's turn took ≈0.4–0.5 s [FOOTAGE A12]. At half motion stretch it ×1.5 (`HalfMotionTimeScale`).
- FOV: 76 → 71 over 0.75–1.60 s (0.85 s ≥ 0.4 s). Inside the closet −5° makes it tighter without a punch.
- Input: move and look locked 0–1.30 s; look returns at 1.30 inside the existing cone; LEAVE accepted from 1.45 s.
- Light: exposure −0.3 EV as the door closes (the louvres cut the light), over 0.3 s from 1.0 s.

### 3.3 Closet, hide-out (0.9 s; was 0.5 s)

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 0.95, −0.40) | 180 | 0 | 0 | 71 | LEAVE |
| 0.12 | (0, 0.93, −0.33) | 180 | −3 | 0 | 71 | anticipation: lean to the door, the hand pushes |
| 0.40 | (0, 1.05, −0.15) | 180 | −2 | 1 | 72 | door open (0.10–0.40, ease-out, 2° overshoot), creak |
| 0.70 | (0, 1.50, 0.45) | 180 | 2 | 1.5 | 74 | rising, stepping out |
| 0.85 | (0, 1.635, 0.90) | 180 | 0 | 0 | 76 | standing; 1.5 cm overshoot |
| 0.95 | (0, 1.62, 1.00) | 180 | 0 | 0 | 76 | settled |

- Move input back at 0.70 s (a push buffered from 0.55 s, like `DoorShotBufferedPush`); look widens from the peek cone to free between 0.40 and 0.85 s.
- FOV 71 → 76 over 0.15–0.85 s. Measured reference: Outlast ≈0.8 s [FOOTAGE O6].
- Optional later (Outlast 2 [SEARCH O5]): "crack and look": the door to 15° for 0.3 s before the full open when the Relay is on the floor.

### 3.4 Desk, hide-in (1.6 s; was 0.6 s) and hide-out (1.1 s; was 0.5 s)

The knee hole is closed at the back, so head-first crawling ends facing the modesty panel. Proposal: **turn, sit, scoot back** (the room stays in view; the desk edge passes over the eye). Frame: z = 0 at the desk's front edge, the eye ends at z ≈ −0.28. Keep the eye at least 0.12 m under the desk top's underside where it passes the edge (check per desk kit).

Hide-in:

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 1.62, 0.90) | 0 | −5 | 0 | 76 | E |
| 0.15 | (0, 1.58, 0.88) | 0 | −15 | 0 | 76 | anticipation: look down into the knee hole |
| 0.55 | (0.10, 1.00, 0.70) | 140 | −12 | 3 | 76 | crouch and turn (yaw starts at 0.10, the drop at 0.20) |
| 0.80 | (0.05, 0.66, 0.55) | 175 | −10 | 1 | 75 | sit: 2 cm dip, `Kick` 0.6°, floor thump |
| 1.05 | (0, 0.62, 0.25) | 180 | −8 | −1 | 74 | first scoot back (0.25 s, 0.3 m), cloth scrape |
| 1.30 | (0, 0.56, −0.10) | 180 | −6 | 1 | 73 | second scoot; the desk edge passes overhead (the dark band enters the top of the frame), head ducks 3°; spot counts as entered here |
| 1.45 | (0, 0.49, −0.28) | 180 | −2 | 0 | 72 | knees up, back to the panel (1 cm undershoot), desk creak (existing caption) |
| 1.60 | (0, 0.50, −0.28) | 180 | 0 | 0 | 72 | settled; look returns in the peek cone |

Hide-out:

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 0.50, −0.28) | 180 | 0 | 0 | 72 | LEAVE |
| 0.10 | (0, 0.48, −0.26) | 180 | −6 | 0 | 72 | anticipation: duck the head |
| 0.40 | (0, 0.52, 0.15) | 180 | −4 | 1 | 73 | scoot out 0.4 m; the desk edge leaves the frame |
| 0.65 | (0, 0.95, 0.45) | 180 | −2 | 2 | 74 | onto one knee |
| 1.00 | (0, 1.635, 0.80) | 180 | 1 | 0 | 76 | standing, 1.5 cm overshoot |
| 1.10 | (0, 1.62, 0.85) | 180 | 0 | 0 | 76 | settled; move input back at 0.85 s |

- Reference: Outlast's under-bed entry ≈1.7 s, with the hands on the floor [FOOTAGE O7].
- FOV in the knee hole −4° (72); the desk underside as a dark band across the top of the frame is the "I'm hidden" read.

### 3.5 While hidden, and the Relay's check from the player's eye (1.4 s, unchanged)

**Breath layer (new, small offsets every frame):**
- Calm: 0.25 Hz (4 s), eye ±0.6 cm, pitch ±0.25°.
- The Relay within 8 m: 0.45 Hz (2.2 s), ±1.0 cm, ±0.35°; breath audible.
- The Relay within 3 m and coming closer, and during the check: **held** — amplitude to 0 over 0.3 s, then a tremor of 0.15° at about 8 Hz (smooth noise). After it leaves: one release, the eye drops 1.5 cm and pitch −0.6° over 0.6 s, with the exhale sound.
- These amplitudes are design estimates (unverified against a game); they sit below the existing door-blow shakes (0.2–0.6°).

**Closet check** (t = 0 at `HideCheckBegan`, the Relay facing the spot):

| t (s) | camera | FOV | light / sound |
|---|---|---|---|
| −1.5–0 | breath held; look cone narrows 35° → 20° over 0.5 s | 71 → 69 over 0.6 s | its body blocks the room light: exposure −0.3 EV (the slats darken); footsteps, each a 0.2° kick within 3 m |
| 0.00–0.20 | the yank (existing 0.2 s): flinch back 4 cm, pitch +2°, `AddTrauma` 0.8° / 0.25 s | punch to 66 (−3°) | door bang; light floods in (+0.5 EV flash, settle) |
| 0.20–1.20 | gaze pulled 25% toward the lens (resistible inside a 12° cone); tremor 0.15° | 66 | the lens comes down into the opening and **stops 0.30–0.35 m from the eye**; room tone −6 dB; lens servo whine; a focus click at ≈0.8 |
| 1.20–1.40 | stillness: tremor off, nothing moves for 0.15 s | 66 | everything drops but a low tone: the decision beat |

**Desk check** (the Relay has to fold down, so the player sees legs first, like the feet seen from under a bed in Outlast):

| t (s) | camera | FOV | picture / sound |
|---|---|---|---|
| −1.5–0 | breath held; footsteps 0.2° kicks | 72 → 70 | its shoes and shins fill the opening |
| 0.00–0.50 | still | 70 | the knees bend in frame; a hand slaps the floor at 0.45 (0.5° kick, dust) |
| 0.50–1.20 | recoil into the panel at 0.60 (3 cm, 0.6° kick, thud); gaze pull 25% | punch to 67 at 0.60, then 66 by 1.20 | the lens lowers into the opening **with the head rolled 70–90°**, 0.45–0.55 m away |
| 1.20–1.40 | stillness | 66 | decision beat |

Note: in FrontRooms a check of the player's own spot always finds them, so these 1.4 s are the build-up to the pull-out. AAA games give a counter here (lean back, hold breath, heartbeat); that would be a mechanic change for Red to decide, not part of this pass.

### 3.6 Pull-out, closet, from the player's eye (1.4 s, then the `Caught` tail)

From the grip on, the camera is **carried by the Relay's grip hand**: eye = grip point + a chest-to-eye offset (0.2 m up, 0.1 m back), through the rotation spring. This is the code version of a paired clip: the camera and the hand cannot drift apart.

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 0.95, −0.40) | 180 | 0 | 0 | 66 | found; 80 ms of silence |
| 0.12 | (0, 0.95, −0.43) | 178 | 2 | 0 | 66 | wind-up: the lens backs off, the camera shrinks back 3 cm |
| 0.30 | (0, 0.96, −0.45) | 176 | 3 | −2 | 62 | the hand fills the frame; flinch (yaw −4°); **GRIP**: `AddTrauma` 2.0° / 0.3 s, roll kick 6°, FOV punch −4°; cloth grab + low hit |
| 0.45 | (0, 1.00, −0.25) | 180 | −8 | 6 | 64 | the hitch: yanked 12–15 cm toward the opening; the head lags (whiplash) |
| 0.75 | (0, 1.25, 0.25) | 182 | −4 | −5 | 64 | haul at peak speed ≈3 m/s; the shoulder hits the jamb at ≈0.62 (1.2° kick, wood knock) |
| 1.05 | (0, 1.55, 0.85) | 180 | 6 | 2 | 63 | clear of the closet, lifted; rotation overshoots and settles |
| 1.40 | (0, 1.60, 1.00) | 180 | 10 | 0 | 62 | face to face: the lens 0.3 m away, a 5 cm push-in; hand over to `Caught` at its Impact beat |

- Haul shake: smooth noise 0.7° at about 5 Hz from 0.45 to 1.05 s.
- FOV stays within 76 − 14 = 62 (inside `MaxFovDeltaDeg` 15).
- Then the existing `Caught` from Impact (its 0.25 s): silence and tinnitus, roll 8°, shake 2.5°, the drop (fall 0.45–1.05 s reads as being let go), fade 1.0–1.8 s, the card. Found to black ≈1.4 + 1.55 = **2.95 s**; the hand to black ≈2.65 s, against ≈3.2 s in Alien's standard variant [FOOTAGE A11].

### 3.7 Pull-out, desk, from the player's eye (1.6 s, then the tail without the fall)

| t (s) | eye (x, y, z) m | yaw | pitch | roll | FOV | beat / sound |
|---|---|---|---|---|---|---|
| 0.00 | (0, 0.50, −0.28) | 180 | 0 | 0 | 66 | found; 80 ms of silence |
| 0.15 | (0, 0.50, −0.31) | 180 | −6 | 0 | 66 | a hand slides in along the floor; recoil 3 cm into the panel (0.6° kick, thud) |
| 0.35 | (0, 0.46, −0.15) | 180 | −12 | 3 | 62 | **GRIP on the ankle** (below the frame): yanked 13 cm; `AddTrauma` 1.8°; FOV punch −4° |
| 0.65 | (0, 0.40, 0.25) | 180 | 5 | −4 | 63 | first tug: onto the back, the desk edge passes overhead and leaves the frame |
| 0.80 | (0, 0.38, 0.35) | 180 | 12 | 2 | 63 | stall: hand over hand |
| 1.10 | (0, 0.35, 0.85) | 180 | 25 | −3 | 63 | second tug, out in the open; floor-scrape shake 0.6° at about 7 Hz |
| 1.60 | (0, 0.35, 0.95) | 180 | 40 | 0 | 62 | looking up: the Relay leans over, the lens comes down to 0.5 m; hand over to `Caught` at Impact |

- Each tug: ≈0.5 m in 0.25 s (peak ≈3 m/s), then a 0.1 s stall.
- Use the `Caught` tail **without its fall** (the player is already on the floor): Impact, roll, shake, fade, card. Found to black ≈1.6 + 1.55 = **3.15 s**.

### 3.8 The Relay seen from outside: check and pull-out

The player sees the Relay at 0.3–0.6 m through an opening, so the hands, the forearms and the lens get the fidelity; the legs mostly do not (Little Nightmares makes the same choice [SEARCH LN1]).

**Approach (both spots).** Slow down over the last 1.2 m (0.6 s); the lens turns to the spot 0.25 s before the body stops; the last step lands square to the opening; the pelvis settles 4 cm over 0.2 s.

**Closet check (1.4 s).**
- 0.00–0.20: the near hand reaches the door (the hand leads the shoulder by about 0.08 s), the yank; the torso counter-leans back 6°, then forward.
- 0.20–1.20: stoop (spine 30–40°, knees 20°); the neck stretches (the rig's neck stretch, up to 1.25×); the lens moves into the opening and stops at a per-spot `LookIn` locator, 0.30–0.35 m from the eye, never past the door plane; head tilt 8–12° at 0.6 s; the free hand rests on the door frame (contact).
- 1.20–1.40: freeze 0.15 s.
- **Empty read** (seen from another spot): the lens withdraws over 0.4 s, glances back at the opening for 0.2 s (doubt), then turns away; the door is left ajar (as today). Alien's search order makes it backtrack and look doubtful [PRESS A2].

**Desk check (1.4 s; 1.6 s if the fold needs it).**
- 0.00–0.50: fold down: one knee to the floor (impact at 0.45), the near hand plants on the floor beside the desk (contact).
- 0.50–1.20: the head rolls 70–90° so the lens is horizontal and lowers under the desk top; this is the least human beat and the one to author with care.
- 1.20–1.40: freeze.
- Empty: the lens withdraws; it rises over 0.6 s (getting up is slower than going down).

**Closet pull-out (1.4 s)**, retiming today's `SetPull` (reach 0–0.30, grab 0.28–0.44, haul 0.42–0.70 of the tail):
- 0.00–0.12 (0–0.09): wind-up: shoulders up, the lens backs 5 cm, both hands rise.
- 0.12–0.30 (0.09–0.21): reach; the right hand arrives at 0.30, the left 0.08 s later (overlap); fingers close at 0.30.
- 0.30–0.45 (0.21–0.32): hitch: a sharp 0.15 m pull; the pelvis drops 5 cm as it takes the weight.
- 0.45–1.05 (0.32–0.75): haul: one step back (0.6–0.8 m) while straightening (spine 35° → 10°), the arms drawn to the chest.
- 1.05–1.40 (0.75–1.00): lift and present: the hands bring the player to lens height; the lens tilts down to the face.

**Desk pull-out (1.6 s)**:
- 0.00–0.15: one hand slides under along the floor, palm down.
- 0.15–0.35: grip on the ankle; the arm straightens.
- 0.35–1.05: two hand-over-hand tugs (0.3 s each), shuffling back on one knee.
- 1.05–1.60: rises to a crouch over the player; the free hand pins the chest; the lens comes down to the face.

### 3.9 What code can do, and what needs authored animation

| Part | Procedural in Unity (curves + rig layers) | Needs authoring |
|---|---|---|
| Player camera in/out, check, pull-out | **Yes, fully.** `AnimationCurve` per channel (or the rig's sine ease) feeding a `ShotSpec.target` each frame; rotation spring; `AddTrauma`, `Kick`, `PushFov`, `AddOffset`; a new breath layer; new `ShotKind` values appended at the end (append-only, as the enum says) | Optional: phone-in-mouth reference video of a real crouch, crawl and scoot (the Apex method [PRESS AP1]) to tune the curves |
| Doors | Yes (existing open, shut, yank, ajar) | — |
| Relay approach, stop, turn to the spot | Yes (gait, the lens leading) | — |
| Relay look-in | Mostly: spine and neck bend toward a `LookIn` locator, head tilt, the lens stop | 1 key pose per spot type (closet stoop; desk fold with the head on its side) |
| Relay reach, grip, haul, lift | Timing, overlap and contact: yes. Hands to the door frame, chest or ankle by an analytic two-bone IK in the rig (Unity's Animation Rigging needs an `Animator`, which the Relay's pose system does not use [DOC C4]) | **3–4 key poses per spot type** (reach, grip, haul, present; desk: slide-in, ankle grip, tug, loom), made in Blender and exported with the existing pose JSON (`relay_night_shift.py`); finger curl as one grip pose |
| Secondary motion | Yes: damped springs on spine, neck, fingers (follow-through) | — |
| Camera carried by the hand | Yes: eye = grip point + offset after the grip (§3.6) | — |
| Player hands in view (Alien, Outlast) | No | A first-person arms mesh and clips: a large step; skip for now, the camera carries the read |
| Full AAA-style paired clip | No | One 84–96 frame clip per spot (Relay + a camera bone) baked to curves; only if the pose-key version still reads stiff |
| Variants | Two timing and offset variants per spot | More key poses |

Unity extras not in the project (`Packages/manifest.json` has no Cinemachine, Timeline or Animation Rigging): none is needed; the shot rig already does Impulse-like trauma (Cinemachine's Impulse would be the packaged equivalent [DOC C3]).

### 3.10 Mobile (iPhone, iPad)

- Animation data costs almost nothing; Alien: Isolation kept its content and visuals identical on phones [DEV A17]. Keep every key and every beat on mobile.
- Cut or keep cheap: no motion blur, no depth of field, no chromatic aberration on the grip (or only with Reduce flashing off); use vignette and exposure, which are cheap.
- Shakes and FOV already scale with the Camera motion setting; prefer rotation to translation (near plane 0.06 m in tight spaces).
- At 30 fps keep every contact beat at least 2 frames long (66 ms) and the punches 2–3 frames.
- Haptics on the latch and the grip, as Feral added for Alien on phones [DEV A17] (optional, needs a native plugin).

### 3.11 Gameplay constants this would touch (for Red to decide)

| Constant (today) | PROPOSAL |
|---|---|
| `HideEnterSeconds` 0.6 | closet 1.30 (counts as hidden at the latch), desk 1.30 (the second scoot); the visual settle continues to 1.6 |
| `HideLeaveSeconds` 0.5 | closet 0.90, desk 1.10 (move input back at 0.70 / 0.85) |
| `HideCheckSeconds` 1.4 | keep; desk 1.6 if the fold-down needs it |
| `HidePullOutClosetSeconds` 1.4 / `HidePullOutDeskSeconds` 1.6 | keep; add the `Caught` tail from Impact (closet with the fall, desk without) |
| Optional rule from DBD [WIKI D1] | a rushed entry (0.8 s, louder) while the Relay chases |

A longer entry means a longer window in which the Relay finds you "going in"; that is a balance call.

---

## 4. Sources

Footage (read frame by frame in the built-in browser, 2026-12-19; nothing saved):
- **[A11]** "Alien Isolation - 3 types of small locker death animations" (Max Headshot): https://www.youtube.com/watch?v=rzfsqNIw3hA — chapters 0:00, 0:22, 0:39.
- **[A12]** "Alien: Isolation locker hiding" (Nate Philips): https://www.youtube.com/watch?v=wtqPBixsBE0 — entry 0:09.8–0:11.6.
- **[A13]** "Alien: Isolation holding breath" (mmaiden666): https://www.youtube.com/watch?v=tF8wVKUKFjQ — lean-back prompt 0:38, breath strain 0:47–0:50.
- **[O6]** "OUTLAST: Hiding In a Locker Gameplay": https://www.youtube.com/watch?v=yyHp5a3mmIs — in 0:17.5–0:18.7, out 1:10.2–1:11.0.
- **[O7]** "Hiding Under The Bed AGAIN | Outlast": https://www.youtube.com/watch?v=51ARk85Y7GA — 0:49.1–0:51.0.

Alien: Isolation:
- **[A1]** [DEV] Simon Ridge and Tobias Kleanthous, PlayStation Blog, 2014-10-07: https://blog.playstation.com/archive/2014/10/07/creative-assembly-brought-iconic-monster-life-alien-isolation
- **[A2]** [PRESS] Tommy Thompson, "The Perfect Organism: The AI of Alien: Isolation", Game Developer: https://www.gamedeveloper.com/design/the-perfect-organism-the-ai-of-alien-isolation
- **[A3]** [PRESS] Tommy Thompson, "Revisiting the AI of Alien: Isolation", Game Developer, 2020-05-20: https://www.gamedeveloper.com/design/revisiting-the-ai-of-alien-isolation
- **[A4]** [PRESS] Game Informer survival guide, 2014-10-07: https://gameinformer.com/b/features/archive/2014/10/07/alien-isolation-tips-survival-guide-game-informer.aspx
- **[A5]** [SEARCH] GameSpot review: https://www.gamespot.com/reviews/alien-isolation-review/1900-6415897/
- **[A6]** [SEARCH] TheSixthAxis review: https://www.thesixthaxis.com/2014/10/03/alien-isolation-review/ ; PixlBit review: https://pixlb.it/blog/8508/alien_isolation
- **[A8]** [SEARCH] GamesBeat preview: https://gamesbeat.com/alien-isolation-preview/
- **[A9]** [SEARCH] Digital Trends hands-on: https://digitaltrends.com/?p=591717 ; PC Gamer hands-on: https://www.pcgamer.com/alien-isolation-hands-on-pc-gamer-vs-the-monster
- **[A10]** [SEARCH] Steam guide "Alien Isolation: The Universal Guide": https://steamcommunity.com/sharedfiles/filedetails?id=373183140 ; Steam discussions: https://steamcommunity.com/app/214490/discussions/0/1474222595310520321
- **[A14]** [DEV] TechRadar, 2026-09-23 (interview, Alien: Isolation 2): https://techradar.com/gaming/alien-isolation-2s-xenomorph-has-animations-initially-designed-for-the-first-game-but-the-team-didnt-have-the-technology-at-the-time-to-use-them-but-now-the-alien-is-even-more-responsive-and-reactive
- **[A15]** [PRESS] Game Informer preview, 2026-06-11: https://www.gameinformer.com/preview/2026/06/11/an-early-but-unclear-look-at-the-changes-ahead
- **[A16]** [PRESS] Xbox Wire, 2026-06-10: https://news.xbox.com/en-us/2026/06/10/alien-isolation-2-poised-to-deliver-another-bold-chapter/
- **[A17]** [DEV] Feral interview, Gfinity, 2021-12-15: https://www.gfinityesports.com/article/interview
- **[A18]** [SEARCH] Android listing and Feral support: https://support.feralinteractive.com/en/mac-linux-games/alienisolation/faqs/ios_new_options

Outlast:
- **[O1]** [SEARCH] PC Gamer preview, 2013-03-29: https://www.pcgamer.com/outlast-preview
- **[O2]** [DEV] Philippe Morin, Game Developer, 2015-01-29: https://gamedeveloper.com/design/horror-in-the-making-how-red-barrels-outlasted-i-outlast-i-
- **[O3]** [SEARCH] GameSpot review: https://www.gamespot.com/reviews/outlast-review/1900-6413987/
- **[O4]** [SEARCH] Prima Games, Outlast 2 tips: https://primagames.com/tips/outlast-2-tips-how-hide-survive-and-make-it-out-alive
- **[O5]** [SEARCH] Twinfinite, Outlast 2 hiding and peeking: https://twinfinite.net/guides/outlast-2-how-hide/
- **[O8]** [SEARCH] Epic Games Store, The Outlast Trials tips: https://store.epicgames.com/news/the-outlast-trials-12-tips-to-help-you-survive
- **[O9]** [SEARCH] Outlast wiki: https://outlast.fandom.com/wiki/Outlast ; TrueAchievements walkthrough: https://www.trueachievements.com/walkthroughfull.aspx?walkthroughid=1403
- **[O10]** [SEARCH] Game Rant, claustrophobic horror games (hiding under beds and in lockers while pursuers breathe nearby): https://gamerant.com/most-claustrophobic-horror-games/
- **[O11]** [SEARCH] Rely on Horror, The Outlast Trials motion capture footage: https://www.relyonhorror.com/latest-news/outlast-trials-motion-capture

Dead by Daylight:
- **[D1]** [WIKI] Lockers: https://deadbydaylight.wiki.gg/wiki/Lockers
- **[D2]** [SEARCH] Behaviour forums, locker-grab camera reports: https://forums.bhvr.com/dead-by-daylight/discussion/342358/demogorgon-and-blight-locker-bug

DOORS:
- **[DR1]** [SEARCH] DOORS wiki, Hiding: https://doors-game.fandom.com/wiki/Hiding
- **[DR2]** [SEARCH] rblxguide, Hide: https://rblxguide.com/games/doors/entities/hide

Resident Evil:
- **[R1]** [PRESS] Game*Spark on Capcom's CEDEC 2016 talk (Kazuhiro Takahara): https://www.gamespark.jp/article/2016/08/29/68267.html
- **[R2]** [PRESS] Famitsu on the same talk: https://www.famitsu.com/news/201608/25114111.html
- **[R3]** [SEARCH] GamesRadar on Requiem's stalker: https://www.gamesradar.com/games/resident-evil-requiem-reveals-a-new-enemy-channeling-some-serious-alien-isolation-and-amnesia-the-bunker-stalker-energy
- **[R4]** [SEARCH] Twinfinite RE7 tips: https://twinfinite.net/ps4/resident-evil-7-tips-tricks-beginners/4/

The Last of Us:
- **[T1]** [TALK] Anthony Newman, "Unsynced: The Last of Us Melee System", GDC 2014 (abstract): https://www.gdcvault.com/play/1020368/Unsynced-The-Last-of-Us
- **[T2]** [TALK] "Motion Matching in The Last of Us Part II", GDC 2021 (listing): https://gdcvault.com/play/1027118/Motion-Matching-in-The-Last
- **[T3]** [SEARCH] 80.lv, the motion capture pipeline of The Last of Us: https://80.lv/articles/the-motion-capture-pipeline-of-the-last-of-us

Amnesia and SOMA:
- **[M1]** [SEARCH] Amnesia wiki, Hiding: https://amnesia.fandom.com/wiki/Hiding
- **[M2]** [SEARCH] KitGuru interview with Frictional: https://www.kitguru.net/gaming/jon-martindale/frictional-on-machine-for-pigs-soma-and-the-future/
- **[M3]** [SEARCH] Amnesia: The Bunker reviews (the table-wrecking report; the exact review was not identified): https://pcgamer.com/amnesia-the-bunker-review
- **[S1]** [SEARCH] Kotaku SOMA review: https://kotaku.com/soma-the-kotaku-review-1732012757 ; Bloody Disgusting: https://bloody-disgusting.com/news/3292474/frictional-wants-postpone-death-soma/

Other horror:
- **[H1]** [WIKI] Hello Neighbor, Gameplay: https://helloneighbor.wiki.gg/wiki/Gameplay
- **[G1]** [SEARCH] Granny (character), Slendrina wiki: https://slendrinahorrorgame.fandom.com/wiki/Granny_(character)
- **[G2]** [SEARCH] Granny (game), Granny wiki: https://granny.fandom.com/wiki/Granny_(game)
- **[P1]** [DEV] Corey Dixon (Kinetic Games), Xbox Wire, 2026-05-05: https://news.xbox.com/en-us/2026/05/05/phasmophobia-player-character-update/
- **[P2]** [SEARCH] Phasmophobia wiki, Death: https://phasmophobia.fandom.com/wiki/Death ; gamepressure: https://www.gamepressure.com/phasmophobia/death-what-will-happen/z2db7e
- **[B1]** [SEARCH] Bendy wiki, Ink Demon: https://bendy.wiki.gg/wiki/Ink_Demon
- **[Q1]** [SEARCH] Pro Game Guides, The Quarry "Don't Breathe": https://progameguides.com/the-quarry/how-to-do-dont-breathe-events-in-the-quarry/
- **[Q2]** [SEARCH] The Dark Pictures wiki, Keep Calm: https://thedarkpictures.fandom.com/wiki/Keep_Calm
- **[Q3]** [SEARCH] Until Dawn (Wikipedia): https://www.wikipedia.org/wiki/Until_Dawn
- **[SH1]** [SEARCH] God is a Geek, Song of Horror review: https://godisageek.com/reviews/song-of-horror-review/
- **[LN1]** [SEARCH] Game Developer on Little Nightmares: https://gamedeveloper.com/design/crafting-the-bizarre-off-kilter-gameworld-of-i-little-nightmares-i-
- **[LN2]** [SEARCH] GamesRadar, Tarsier on its monsters: https://gamesradar.com/ahead-of-little-nightmares-2-tarsier-studios-reveals-the-stories-and-secrets-behind-its-most-monstrous-creations
- **[SW1]** [SEARCH] Epic Games Store, Still Wakes the Deep guide: https://store.epicgames.com/news/still-wakes-the-deep-guide-how-to-survive-monsters
- **[F1]** [SEARCH] Gamer Journalist, Carson House: https://gamerjournalist.com/how-to-beat-fears-to-fathom-carson-house/
- **[RM1]** [SEARCH] TrueAchievements, Remothered walkthrough: https://www.trueachievements.com/game/Remothered-Tormented-Fathers/walkthrough/2
- **[V1]** [SEARCH] Visage (Wikipedia): https://wikipedia.com/wiki/Visage_(video_game) ; Wccftech review: https://wccftech.com/review/visage-terrifying-mystifying-satisfying
- **[L1]** [SEARCH] Game Developer, Bloober on Layers of Fear: https://www.gamedeveloper.com/design/designing-unsettling-hidden-horror-with-i-layers-of-fear-i-dev-bloober-team
- **[MW1]** [SEARCH] Game8 on Mouthwashing: https://game8.co/articles/reviews/mouthwashing-gameplay-and-story
- **[MA1]** [SEARCH] Inverse, MADiSON review: https://www.inverse.com/gaming/madison-pc-review

Camera, timing, platforms:
- **[ME1]** [TALK] DICE, "Creating First Person Movement for Mirror's Edge", GDC 2009 (slides): https://www.slideshare.net/slideshow/creating-first-person-movement-for-mirrors-edge-3151885/3151885
- **[DM1]** [PRESS] Game Developer, DOOM's glory kills, 2016-07-15: https://gamedeveloper.com/design/-i-doom-s-i-glory-kill-animations-nearly-cost-the-game-its-chainsaw
- **[DM2]** [DEV] Bethesda, "The guts and gore of DOOM glory kills": https://bethesda.net/en-AU/news/the-guts-and-gore-of-doom-glory-kills
- **[AP1]** [PRESS] Game Developer on Apex Legends' first-person reference, 2024-03-18: https://gamedeveloper.com/art/the-secret-to-apex-legends-gorgeous-first-person-animation-mouth-cameras
- **[C1]** [TALK] Squirrel Eiserloh, "Math for Game Programmers: Juicing Your Cameras With Math", GDC 2016: https://gdcvault.com/play/1023146/Math-for-Game-Programmers-Juicing
- **[C2]** [DOC] Xbox Accessibility Guideline 117: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117
- **[C3]** [DOC] Unity Cinemachine Impulse: https://docs.unity3d.com/Packages/com.unity.cinemachine@3.1/manual/CinemachineImpulseSourceOverview.html
- **[C4]** [DOC] Unity Animation Rigging constraints: https://docs.unity3d.com/Packages/com.unity.animation.rigging@1.2/manual/ConstraintComponents.html
