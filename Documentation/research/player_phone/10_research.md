# Player phone · 10 · Research: the device (游戏视觉)

- **Line:** 游戏视觉 (ledger key `visual`), account E, session local_584ef5ce, started by 系统设计 (local_2f2d0b2b) on Red's word of 2026-12-03 in 系统设计's chat (transcript 2089a5a4, a plain user turn): "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行". The task: `Documentation/Takeover_2026-10-18/briefs/visual.md`, entry 2026-12-03 20:15; the spec: `Frontrooms3D/Documentation/system_design/player_phone.md` sections 1, 3, 6, 13, 14.
- **What this file is:** the line's one research file on the phone's body, screen and presentation, updated in place. Two parts: **R1**, the period hardware the body and the LCD are drawn from (1987-1993), and **R2**, how first-person games present a held device at every field of view, and what that means here. The decisions, the build and the asks are `20_design.md`; Red's question is `40_for_red.md`; the sheets are `sheets/`.
- **Names:** code and kit comments cite "R1" and "R2" for these two parts. R2's recommendations are numbered R2.1 to R2.8.
- **Era lock:** nothing after 1993, no real brand in the game; real products are named here only as reference.

---

# R1 · Period hardware for the player handheld (1987-1993)

Research notes for modelling the carried device's BODY at hero quality (0.35 m from the eye).
Era lock: nothing after 1993; working window 1988-1991. The game shows no real brand; real products are named here only as reference.

Source conventions: every URL listed was opened and read unless marked "(search summary)" (seen only in a search-engine summary). "[unverified]" = not confirmed by any source read. Numbers are as published by the source; conversions in brackets are mine.

Already known and not repeated: MicroTAC 9800X (Apr 1989, 270 g, 8-char red LED, $2,995); DynaTAC 8000X; Motorola Advisor pager; Psion Organiser II LZ; Atari Portfolio; Poqet PC; HP 95LX; Casio SF-4000; Game Boy; Lynx / Game Gear; IBM Simon; Newton; Active Badge; ParcTab; Motorola HT600 / MT1000 and their chargers.

Status: complete. Sections 1-6 + Design implications.

---

## 1. Cellular handsets 1986-1993 as objects

### 1.1 Data table (H x W x D in mm, handset closed, without antenna unless noted)

| Model (maker) | Date | Size / weight | Display | Notes for the modeller | Source |
|---|---|---|---|---|---|
| Technophone Excell PC105T (UK) | 1986 | "7 in tall, 3 in wide, 1 in deep" [~178 x 76 x 25]; 525 g (MPM) / 0.54 kg (SMG) | not stated | Flat soft MEMBRANE keypad "same technology as the Sinclair ZX81"; integrated non-removable thin cells; accessories list a "short stubby aerial" and a "long aerial" (i.e. swappable screw-on antennas). Marketed as first phone to fit a shirt pocket. SMG lists 32 x 74 x 820 mm (820 = catalogue error). | [MPM PC105T](https://mobilephonemuseum.com/phone-detail/excell-pc105t), [SMG 2013-134](https://collection.sciencemuseumgroup.org.uk/objects/co8360002/technophone-excell-pc105t-mobile-telephone-1986), [Wikipedia Technophone](https://en.wikipedia.org/wiki/Technophone) |
| Motorola DynaTAC 8000X | 1983-87 | 195 x 40 x 80 (RigPix W*H*D 40*195*80, no antenna); 790 g; 25 cm tall "not including its flexible rubber duck whip antenna" | red LED | 12-key pad + 9 specials Rcl Clr Snd Sto Fcn End Pwr Lock Vol | [RigPix](https://rigpix.com/analogcellphones/motorola_dynatac8000x.htm), [Wikipedia DynaTAC](https://en.wikipedia.org/wiki/Motorola_DynaTAC) |
| Motorola 8500X | 1986 US / 1987 export | 730 g (MPM); 26 oz (Rewind) | red LED, larger than 8000X; status words "In Use", "No Svc", "Roam" | 12 keys + 9 function keys RCL CLR SND STO FCN END PWR NAME VOL; 99 named memories. Colour: US "putty", overseas "dark charcoal grey" (Rewind) | [MPM 8500X](https://mobilephonemuseum.com/phone-detail/8500x), [Rewind Museum](https://rewindmuseum.com/brickphone.htm) |
| Motorola 8800X | 1990 (LCD version 1991) | ~20 mm thinner than 8500X; 1992 F09Y unit 0.51 kg with battery | early: two-line red LED; from 1991: two-line LCD | cost-reduced 8000-series brick | [MPM 8800X](https://mobilephonemuseum.com/phone-detail/motorola-8800x), [SMG 1993-725](https://collection.sciencemuseumgroup.org.uk/objects/co34202/8800x-cellular-mobile-block-phone-model-no-f09y) |
| Mobira/Nokia Cityman 900 | 1987 | 183 x 79 x 43 (Wikipedia "183x43x79"); 760 g; RigPix "Mobira Cityman" 186 x 79 x 44, 790 g | "8 numbers", monochrome | battery UL61 9.6 V 1000 mAh NiCd; RigPix: "Integrated antenna" | [Wikipedia](https://en.wikipedia.org/wiki/Mobira_Cityman_900), [RigPix](https://rigpix.com/analogcellphones/mobira_cityman.htm) |
| Ericsson NH72 HotLine | 1989 | 440 g | not stated | evolution of Ericsson's first handheld "HotLine Pocket" | [MPM NH72](https://mobilephonemuseum.com/phone-detail/nh72-hotline) |
| NEC 9A (TACS / E-TACS) | Sep 1987 / 1988 | 195 x 62 x 50, 0.69 kg (museum-digital, search summary); 700 g (MPM) | - | brick | MPM 9A pages (search summary) |
| Motorola Ultra Classic | 1989 (US) | 570 g | - | 8500X layout with LOCK replacing NAME | [MPM Ultra Classic](https://mobilephonemuseum.com/phone-detail/ultra-classic) |
| NEC P3 | 1990 (UK) | 440 g | - | "first truly personal pocket phone" (NEC); clock with alarm, 99 named memories | [MPM NEC P3](https://mobilephonemuseum.com/phone-detail/nec-p3) |
| Motorola MicroTAC 9800X | Apr 1989 | 6.75 x 2.25 x 1.25 in [171 x 57 x 32] (Rewind); "over 9 in (23 cm) long when open" (Wikipedia) | 8-char red dot-matrix LED "similar to an early calculator" (MPM) | pull-up antenna is a FAKE (internal antenna inside; US focus groups expected one); metal Motorola plate on flip; mic + ringer in the flip (early units); Wikipedia: "white-translucent keys on gray background" (uncited) | [MPM 9800X](https://mobilephonemuseum.com/phone-detail/microtac-9800x), [Wikipedia MicroTAC](https://en.wikipedia.org/wiki/Motorola_MicroTAC), [Rewind](https://rewindmuseum.com/brickphone.htm) |
| Motorola Digital Personal Communicator (MicroTAC body) | 1989 | 171.5 x 60.3 x 31.8 (6.75 x 2.375 x 1.25 in); 12 oz | Wikipedia: green or orange 7-char segment LED (uncited) | black and grey; printed "MOTOROLA" above screen; status legends printed RIGHT of the screen "IU / NS / Rm" (In Use / No Service / Roam); "The long plastic antenna is just for show" | [The Henry Ford 2008.125.4](https://www.thehenryford.org/collections/explore/artifact/360213) |
| Nokia Cityman 100 | 1989-90 | 260 x 60 x 35 [length probably incl. antenna]; 485 g | "Monochrome LCD" (search summary) | TACS | [Engaging with Communications](https://www.engagingwithcommunications.com/Technology/Mobiles/TACS/tacs_mobile.php?ref=65) |
| Motorola MicroTAC Lite | 6 Aug 1991 | 220-226 g | GREEN LED (not LCD) | prismatic NiMH; mic and ringer moved into body, thinner flip | [MPM MicroTAC Lite](https://mobilephonemuseum.com/phone-detail/microtac-lite) |
| Motorola MicroTAC Classic | 1991 | SMG 2005-638: 170 x 60 x 40 (record says "170 cm", an error) | 10-char LCD replaced red LED (Wikipedia, uncited) | keys "changed from white to black"; antenna base shortened | [SMG](https://collection.sciencemuseumgroup.org.uk/objects/co8448547/motorola-microtac-classic-mobile-telephone-1991-2000), Wikipedia MicroTAC |
| Motorola MicroTAC II (F09) | 1991 (unit 1992) | CLOSED 160 x 59 x 21; open (flip down, antenna up) 350 long; 225 g. Standard battery 120 x 58 x 12, slim battery 120 x 58 x 8; "Intellicharge XT" desk charger 168 x 80 x 46; mains adaptor 87 x 87 x 57 | Wikipedia: "green backlit single-line LCD or red dot-matrix LED" (uncited) | battery = most of the back face (120 of 160 mm) | [SMG 1993-723](https://collection.sciencemuseumgroup.org.uk/objects/co34200) |
| MicroTAC variants for Storno / SIP | early 1990s | - | "10-character alphanumeric LCD with green backlight" (Wikipedia, uncited) | same black housing, different metal badges | Wikipedia MicroTAC |
| Motorola International 3200 (GSM, "Knochen") | 3 Sep 1992 (sold Aug 1993) | 500-520 g | "small dot matrix LCD" | 21 keys: 12 + MR, a/c, Call, M+, Fcn, End, Pwr, Menu, Vol; flexible rubber-duck antenna ~2/3 of case length; 750 or 1500 mAh packs | [Wikipedia](https://en.wikipedia.org/wiki/Motorola_International_3200), [MPM](https://mobilephonemuseum.com/phone-detail/motorola-international-3200) |
| Nokia 1011 (GSM) | 10 Nov 1992 | 195 x 60 x 45; 475 g (MPM) / 495 g (Wikipedia) | "2-line, 8-character monochrome LCD with dedicated function symbols" | black keypad whose paint wears off at key edges to WHITE (MPM) [wear detail]; extendable antenna, battery has a groove for it; diamond-shaped earpiece; NiCd 7.2 V 900 mAh | [Wikipedia](https://en.wikipedia.org/wiki/Nokia_1011), [MPM 1011](https://mobilephonemuseum.com/phone-detail/1011) |
| Nokia 101 | 1992 | 280 g | - | "well spaced keys that also have backlight for use in the dark"; first Nokia candybar | [Wikipedia](https://en.wikipedia.org/wiki/Nokia_101_(1992)) |
| Ericsson GH172 (GSM) | Q4 1992 | 173 x 65 x 33; 440 g | mono LCD | - | gsmchoice.com (search summary) |
| NEC "920" handheld (date not found, early 1990s [unverified]) | - | - | status words PWR, FCN, IN USE, NO SVC, HF, MUTE, ROAM, signal-strength bar | Manual p.22: "The phone keypad and display are illuminated ... The backlights come on when you press any key and go off 10 seconds after your last key press." Keys PWR SND END CLR VOL | [manualslib NEC 920 p.11](https://www.manualslib.com/manual/109631/Nec-920.html?page=11), [p.22](https://www.manualslib.com/manual/109631/Nec-920.html?page=22) |

MPM = Mobile Phone Museum; SMG = Science Museum Group collection.

### 1.2 Display chronology (what lit up, when)
- 1983-1990 handhelds: RED LED digits (7-8 characters, one line) behind a dark red/smoked window [window tint is my description, not sourced]. DynaTAC 8000X/8500X/8800X early, MicroTAC 9800X (dot-matrix red LED). The window is small: one line of calculator-sized characters.
- 1989-1991: Motorola adds GREEN or ORANGE LED (DPC 1989 7-char segment; MicroTAC 950 1990 8-char dot matrix; Lite 1991 green). Still self-luminous LED, still one line. (Orange for the "VIP" trim is the 1994 Elite, post-era.)
- 1990-1992: first LCDs on handhelds: two-line LCD on the 8800X (1991), 10-char LCD on MicroTAC Classic (1991), "green backlit single-line LCD" on MicroTAC II (1991, Wikipedia), 2-line 8-char LCD on Nokia 1011 (1992), "small dot matrix LCD" on Motorola 3200 (1992). Backlight behaviour: keypad AND display light together, on any key press, off after ~10 s (NEC 920 manual).
- Conclusion for the game: a handset with a full multi-line dot-matrix LCD (say 6-8 lines) did not exist in 1990; real handsets showed 1-2 lines of 8-14 characters. A bigger screen is a deliberate fiction; making it a green/yellow-green backlit LCD (as on 1991-92 handsets) is the period-true choice. Red LED would be the 1989 "look" but cannot show a map.

### 1.3 Keys and legends
- Standard US analogue layout: 3x4 digit block + function keys around it. Motorola 8000 series: RCL CLR SND STO FCN END PWR (LOCK on 8000X, NAME on 8500X) VOL (MPM 8500X; Wikipedia DynaTAC). NEC: PWR SND END CLR VOL FCN. GSM 1992 (Motorola 3200): MR, a/c, Call, M+, Fcn, End, Pwr, Menu, Vol, i.e. SND became "Call" on GSM.
- Key colour evidence: MicroTAC 9800X white(-translucent) keys on grey; MicroTAC Classic 1991 keys turned black; Nokia 1011 black keys painted over a WHITE base material that shows at worn edges. Technophone 1986 used a flat membrane.
- Status legends were often PRINTED next to the display (DPC: "IU / NS / Rm" right of the screen) rather than drawn by the display.

### 1.4 Antenna facts
- Brick era: flexible "rubber duck" whip screwed into a socket on top (DynaTAC 8000X; Motorola 3200 has one ~2/3 of case length).
- Technophone offered a short stubby and a long aerial as accessories.
- MicroTAC 9800X / DPC: a pull-up plastic antenna that was a DUMMY ("just for show", The Henry Ford; added because US focus groups expected one, MPM).
- Nokia 1011: real extendable antenna, battery grooved to receive it.

### 1.5 What reads as "1990 cellular phone" at a glance (synthesis of the above)
1. A tall narrow SLAB, roughly 160-200 mm tall x 57-65 mm wide x 21-45 mm deep, about 3:1 height to width; corners radiused, faces flat.
2. An ANTENNA on top: screw-in rubber-duck whip or a pull-up rod with a fat base at the top-right corner.
3. A SMALL display window near the top, one or two lines, under a tinted window (red LED era) or a grey-green LCD with green backlight (1991-92).
4. A dense block of keys: 3x4 digits + 6-9 function keys with three-letter legends (SND END CLR FCN STO RCL PWR VOL).
5. A battery pack forming the back (MicroTAC II: battery 120 x 58 mm of a 160 x 59 mm back) and a desk "Intellicharge" cradle.
6. Earpiece slots/holes at the top of the face, microphone at the bottom (or in the flip), dark charcoal/black body, printed status words beside the screen.

---

## 2. Handheld data terminals and rugged handhelds 1983-1993

| Unit | Date | Size / weight | Display | Keys / body / carry / charge | Source |
|---|---|---|---|---|---|
| Husky Hunter (UK) | 1983 (in Met Police use 1980-89) | terminal 220 x 160 x 34 mm, 1.224 kg (SMG) | 40 chars x 8 lines LCD | "chiclet" keyboard; ruggedised (predecessor Husky 144 "waterproof", drop-proof); "four rechargeable batteries" (SMG); AA, ~14 h (search summary); used by police to log clamped vehicles | [SMG co519678](https://collection.sciencemuseumgroup.org.uk/objects/co519678/husky-hunter-mobile-data-terminal-hand-held-com-hand-held-computer), [Wikipedia Husky](https://en.wikipedia.org/wiki/Husky_(computer)) |
| FedEx SuperTracker | 1986 | not obtained | "small display window" | black plastic case, rounded POINTER (wand) protruding on one side with clear plastic/glass tip; white plastic keys each with a letter, digits printed ABOVE ten of them; keys "SP", "CLEAR", "SHIFT", "GO", "MODE" + four blank keys; "ON" key on the BACK; plastic, rubber and metal; docks into terminals | Smithsonian NMAH 1398551 (search summary; page refused automated fetch) |
| Telxon PTC-600 | late 1980s [unverified] | - | 4 lines x 16 chars LCD | 35-key full alphanumeric; snap-on reversible barcode scanner; RS-232 25-pin | [cybarcode PTC-600](https://cybarcode.com/node/2051) |
| Telxon PTC-620 / PTC-755 | publicity photos 1987 | - | - | "portable inventory controllers" | CHM catalog 102783969 (search summary) |
| UPS DIAD (first) | 1991 | "11 x 14-inch, 6-pound units" [~280 x 356 mm, 2.7 kg] | "modified LCD displays" | custom-built by InfraWrite (San Mateo) to UPS spec (NOT Motorola in this source); water-tight, survives 6-ft drops onto concrete; programmable function keys + barcode reader; customer signs a separate pad a couple of inches from the screen; sealed unit with NO cable port: data passes by INFRARED through a sealed LED to a matching LED in the end-of-day rack/charging cradle | [Pen-Based Computing, May 1991](https://www.penbasedcomputing.com/?p=5085) |
| UPS DIAD II | Nov 1993 | 12 x 7 x 1.75 in [305 x 178 x 44 mm] | - | maker "Unknown" in CHM | [CHM Revolution](https://www.computerhistory.org/revolution/mobile-computing/18/319/2008) |
| Psion HC 100/110/120 | 1991 | 200 x 80 x 35 mm (7.87 x 3.15 x 1.38 in); 539 g (19 oz) with battery | "Black and white retardation film backlit LCD", 160 x 80 px, 32 chars x 9 lines; backlight only on 120al/120nl/110al | 53-key alphanumeric (or 31-key numeric/function); "splashproof and dustproof"; 600 mAh NiCd pack; LIF connector on the BOTTOM carries data + charging; "HC Docking Station" with security lock and holster, trickle or fast-charge versions, separate AC adapter | [Psion HC models](https://psion.tornadodesign.co.uk/psion/bioeddie/models/Psion-Hc.html), [oldcomputer.info](https://oldcomputer.info/others/psion/index.htm) (calls its backlit LCD "quite poor") |
| Telxon PTC-860 | manual dated 10/20/94; launch year [unverified] | 25.5 oz / 0.7 kg with pack (search summary) | supertwist LCD, up to 16 lines x 16 or 21 chars, graphics; TWO LEDs above the display: one lit while the pack charges, one when batteries are low | plastic keyboard overlay labels the function keys; NiCd pack | search summaries of the manual on manualsonline/manualmachine |
| Symbol PDT 3100 | 1990s | - | 4- or 8-line x 20 char | DOS terminal family | barcodesinc (search summary) |

Pattern for modelling: a rugged terminal of 1987-1993 is a 200-220 mm long brick, 80-160 mm wide, 34-44 mm deep, 0.5-1.2 kg, with a 4-16 line text LCD in a recessed window at the top third, a full-width rubber keypad below, a scanner nose or wand at the head, a connector or IR window at the foot, and lives in a charging cradle/rack. The colour in the period sources is BLACK (SuperTracker); the "safety yellow" rugged look is not documented in what I read for this era [unverified].

---

## 3. Two-way radios that building security carried c. 1990

| Radio | Date | Size / weight | Display | Controls / details | Source |
|---|---|---|---|---|---|
| Kenwood TH-25A (ham, as reference for small HTs) | 1987-89 | 58 x 138 x 30 mm with PB-6 pack; 400 g | "Backlit display" | - | [RigPix TH-25A](https://rigpix.com/kenwood/th25a.htm) |
| Motorola Saber I / IE / II / III | ~1989 (military first, then police/fire) | "long, thin shape"; secure models longer by ~5/8 in between speaker grille and battery | I: none. II: "8-character LCD (with green backlight)" (RadioReference), Wikipedia: Model II backlit, 5 alphanumeric chars on the 120-channel version. III: same + DTMF pad | "3 red buttons directly below the screen" (Menu/Select/Enter); on TOP: channel selector knob, volume knob, Secure/Clear toggle marked "O" and "Ø"; PTT on the side; Heliflex (helical) antenna on a 1/4-32 thread, COLOUR DOT on the antenna base marks the band (red = UHF 403-435, green = UHF 435-470); submersible versions; NTN4734A single-unit desk rapid charger, NTN4976/4977 six-pocket gang charger | [RadioReference Saber II](https://wiki.radioreference.com/index.php/Saber_II), [Repeater-Builder Saber info](https://repeater-builder.com/motorola/saber/saber-info.html), [Wikipedia Saber](https://en.wikipedia.org/wiki/Motorola_Saber) |
| Motorola HT1000 | early 1990s [year unverified] | 6.30 x 2.34 x 1.49 in [160 x 59 x 38 mm] radio only, 10.2 oz (spec sheet 8/04); brochure 19.4 oz [with battery] | none | 2 or 16 channel models | search summary of Motorola spec sheet / brochure |
| Motorola Visar (compact) | 1990s | 56 x 103 x 28 mm; 312 g with medium battery | not listed | 16 channels, 7.5 V NiMH pack | [RigPix Visar](https://rigpix.com/protrx/motorola_visar.htm) |
| Motorola MTS2000 | manuals (c) 1992-1993 | spec sheet values not readable | 14-character one-line LCD with 8 status annunciators above the characters; backlight switched by the light button (side button 1), stays lit for a preset time | Model II: 3x2 button keypad; Model III: full keypad | search summary of MTS2000 manual and spec sheet (repeater-builder) |

Chargers (period evidence is thin):
- Saber NTN4734A desk charger: a forum owner describes a green light that "cycles" at power-up; another forum user describes upper-left light = charge complete, lower-left RED = charging, lower-right RED = bad battery (RadioReference forum, search summaries only; pages refused fetch). [unverified]
- Later Motorola desk chargers (CP200/CP140/Impres, mid-1990s-2000s, NOT period) use: single green blink at power-up, steady red = rapid charge, flashing green = ~90 %, steady green = full, blinking red = bad battery/contact, flashing yellow/orange = waiting (battery outside 5-40 C). A 1990 charger can safely use the simpler subset: RED = charging, GREEN = charged. ([manualslib CP200 p.20](https://www.manualslib.com/manual/106964/Motorola-Cp200.html?page=20), search summary.)
- MicroTAC II "Intellicharge XT" desk charger 168 x 80 x 46 mm with a separate mains adaptor 87 x 87 x 57 mm (a big plug-top brick) (SMG 1993-723, above).

---

## 4. Palmtops, organisers and pagers with BACKLIT screens by 1993

| Device | Date | Screen | Backlight evidence | Source |
|---|---|---|---|---|
| Sharp Wizard OZ-7000 | 1989 | 96 x 64 dots (8 x 16 or 4 x 12 text); clamshell 163 x 94 x 21.5 mm closed, 184 mm open | "without a back light", contrast adjustable | [Wikipedia Sharp Wizard](https://en.wikipedia.org/wiki/Sharp_Wizard) |
| Sharp Wizard OZ-8000 / 8200 | 1991 | 240 x 64 dots; 162 x 94 x 21.5 mm | not stated | same |
| Sony PalmTop PTC-500 | Mar 1990 | pen on a fold-out screen, no keyboard; ~8 x 6 x 2 in, 2.8 lb | not found | computinghistory.org.uk (search summary) |
| Sony PTC-300 / Sharp PA-9500 / Kyocera Refalo (pen palmtops) | Feb 1992 report | PA-9500 192 x 145 px; Refalo 2.75 x 3.5 in LCD | PTC-300 "not backlit" | [Pen-Based Computing Feb 1992](https://www.penbasedcomputing.com/?p=5144) |
| PoqetPad | Feb 1992 | 7.25 in, 640 x 200 "reflective supertwist" | none; 16 h on 2 AA | [Pen-Based Computing Feb 1992](https://www.penbasedcomputing.com/?p=5139) |
| Psion HC 110al/120al/120nl | 1991 | 160 x 80 px "black and white retardation film backlit LCD" | yes (only those variants) | [Psion HC](https://psion.tornadodesign.co.uk/psion/bioeddie/models/Psion-Hc.html) |
| Poqet PC Plus | May 1993 | 7.25 in 640 x 200, 4 greys, "transreflective", backlit | backlight drains battery faster, can be switched off; 130 x 230 x 36 mm, 700 g | [palmtops.net](https://palmtops.net/DOSPALMTOP/poqetplus.html) |
| Motorola Bravo Plus pager (1 AA) | date not found [c. 1990-92, unverified] | numeric pager | manual: "Press the On/Off Switch for backlighting in low-light conditions" | manualmachine/manualsdir Bravo Plus manual (search summary) |
| Timex Indiglo (Ironman) | 1992 | watch | EL; "greenish-blue" / green-blue glow lights the whole dial evenly | [Wikipedia Indiglo](https://en.wikipedia.org/wiki/Indiglo) |
| Casio EL watches | 1995 | - | Casio's own EL backlight came in 1995 (post-era) | same |

EL facts for the look:
- Powder EL panels give "a gentle green-cyan glow"; sample spectrum peaks at 492 nm, ~85 nm wide; ZnS:Cu = greenish, ZnS:Ag = blue; 60-600 V AC from a boost converter that "often produces a faint whine or siren-like sound" while lit ([Wikipedia Electroluminescence](https://en.wikipedia.org/wiki/Electroluminescence)).
- Palmtop Paper (HP LX user magazine): "The most common color is a blue-green because this is the most power-efficient color for EL technology"; EL panels "produce a very even light"; the author's retrofitted panel made the unlit contrast "terrible" ([Palmtop Paper mirror](https://www.shot.org/mirrors/hplx/www.palmtoppaper.com/PTPHTML/46/46c0000e.htm)).
- EL half-life rated ~3,000 h (to 50 % brightness): old units glow dimmer, unevenly aged ([Focus LCDs](https://focuslcds.com/journals/el-backlights-vs-led-backlights-legacy-display-technology-vs-cutting-edge/)).
- Before 1993 a backlit monochrome handheld was the EXCEPTION (HP 95LX, Poqet, Psion Series 3, Newton, Zoomer all unlit; see brief). Backlit ones were radios (Saber II green), phones (MicroTAC II green), rugged terminals (Psion HC) and pagers: tools for people working in the dark, which fits a building-security object.

Power: "An efficient backlight for a monochrome display uses around 4 watts of power ... the power to run a backlight completely dwarfs the power consumption of all other sub-systems"; "a one kilogram (2.2 pound) battery is needed to support this backlight for 10 hours" (David Mentley, Stanford Resources, in [Pen-Based Computing, Aug 1991](https://www.penbasedcomputing.com/?p=5107); figures are for pen-tablet-size panels). This is the period justification for a screen that eats the battery in minutes.

---

## 5. LCD optics to reproduce (monochrome dot matrix, c. 1990)

Panel types and colours
- STN = 180-270 deg twist (Nehring and Scheffer, early 1980s; Brown Boveri 540 x 270 prototype 1984). Plain STN is not black and white: early STN "tended to produce blue and yellow images" ([Display Daily](https://displaydaily.com/super-twisted-nematic-stndstn-lcs/); [Wikipedia STN](https://en.wikipedia.org/wiki/STN_display)).
  - YELLOW(-GREEN) MODE, positive: "a yellow green background, which is the most common backlight for the STN displays, and the pixels are black" ([Riverdi](https://riverdi.com/blog/monochrome-lcd-displays-how-they-work-and-where-to-use-them)); in practice black with a blue cast. Positive mode stays readable with the backlight OFF. Unlit and reflective it reads as the Game Boy "pea soup" olive green.
  - BLUE MODE, negative: blue field, light pixels where the (white) backlight passes; "If we switch off the backlight in a negative display, we will not see anything" (Riverdi). A patent describes blue mode as "pale yellow select state and a blue non-select state"; rotating one polariser by 90 deg gives the yellow mode (US patent 4944578, search summary). Negative = unusable when the battery is flat, which suits the fiction but is less common on battery devices.
  - GREY MODE: dark blue pixels on silver-grey (vendor codes "STN positive grey"; Hitachi LMG6401 described as "blue-on-grey STN, transflective, EL backlight" in a search summary).
  - DSTN (double cell) and FSTN (retardation film) neutralise the cast to near black-on-white; FSTN is thinner, cheaper ([Orient Display](https://orientdisplay.com/?p=452496)). The Psion HC 1991 already sold a "black and white retardation film backlit LCD", so a neutral grey-white FSTN is period-possible by 1991, but the yellow-green STN is the cheaper and more common look.
- Reflective vs transflective vs transmissive: Game Boy = reflective (no light source); a backlit handheld must be transflective (works in room light through a semi-mirror, worse contrast) or transmissive (unreadable unlit). Epson ET-10 (1984) shows the period compromise: "can be illuminated either by the internal light or by ambient light"; opening a reflective back panel saves battery ([antiqueradio.org](https://www.antiqueradio.org/EpsonET-10ColorTelevision.htm)).

Speed, ghosting, temperature
- STN response about 200 ms vs about 60 ms for TN ([Display Daily](https://displaydaily.com/super-twisted-nematic-stndstn-lcs/)).
- Mentley 1991: STN "not yet capable of video rate performance. Even with rapid scrolling it is difficult to maintain an image on the screen"; below room temperature response slows; "At 0 degrees centigrade, many STN LCDs have a response time on the order of several seconds"; in sun the LC goes isotropic and "gets black until it cools down" ([Pen-Based Computing Aug 1991](https://www.penbasedcomputing.com/?p=5107)). Game use: smear on map scroll (~0.2 s decay), worse in a cold room; a dead-black panel if left on a hot surface.

Game Boy-class reflective look (best documented reference)
- Reflective STN, 47 x 43 mm, 160 x 144, 4 shades; Sharp's STN chosen over TN for viewing angle (Wikipedia Game Boy, search summary). [My arithmetic: 47/160 = 0.29 mm pitch.]
- Pixel shadow: "The shadow effect, where the LCD blocks light on both the way in and the way out"; the gap from liquid crystal to reflector with oblique light causes parallax; "Apparent on Game Boy (DMG) and Game Boy Pocket (MGB); absent on Game Boy Color (CGB) and later" ([NESdev/GBDev forum, 2019](https://archive.nes.science/nesdev-forums/f20/t18321.xhtml)). Shader: duplicate the dark-pixel layer, offset it away from the key light by ~0.3-0.6 pixel, lower opacity, slight blur [offset value is my estimate].
- Bright areas show the reflector's own colour and texture, "a fine pattern like Japanese washi paper": grains 0.3-0.5 dot, non-directional, +/-3.9 % reflectance, MULTIPLIED (vanishes under dark ink). Aged units: dark blotches from decaying polariser film, not LCD failure (Brick Boy developer in [Time Extension 2026](https://www.timeextension.com/news/2026/08/the-most-gorgeous-game-boy-emulation-ive-ever-seen-brick-boy-goes-the-extra-mile-to-copy-the-consoles-nostalgic-display)).
- "even colors 0 and 3 can bleed into each other" at low contrast (forum, above).

Backlight look
- LED edge-lit: yellow-green GaP:N LEDs, peak "approximately 567 nm" (patent US6144044, search summary); modern yellow-green STN modules list 568 nm typ, 568-574 nm (Varitronix and other datasheets, search summary). Monochrome LCD backlights are "yellow, green, blue, or white"; edge-lit LEDs feed a light guide and diffuser; "Uniformity is hard to achieve, especially as the LEDs age" ([Wikipedia Backlight](https://en.wikipedia.org/wiki/Backlight)). Visual rule: 2-4 brighter lobes along the LED edge, fall-off across the panel [visual inference].
- EL: even sheet glow, blue-green ~492 nm, faint whine (section 4). EL behind a yellow-green STN gives a greener, colder field than LED yellow-green [inference].
- Viewing angle: "When we change the viewing angles, we can see that the contrast is lost very quickly", and far off-axis the image may vanish (Riverdi); STN keeps a yellow or blue cast unless compensated (Orient Display). [Exact angle numbers and the direction of the colour shift not found in an opened source; model it as contrast collapse plus a shift of the field toward the cast colour.] Riverdi also claims STN "can be faster than TN", which conflicts with Display Daily and with Mentley's 1991 measurements; trust the latter.
- Unlit panel in room light: transflective panel reads as a dull grey-green/grey mirror with low-contrast dark pixels; a transmissive one is nearly black. Dead panel = polariser colour only (grey-green), with no pixel contrast [inference from the sources above].

---

## 6. Pocket TVs and other backlit pocket screens (battery reference)

| Set | Date | Screen | Light | Power | Source |
|---|---|---|---|---|---|
| Casio TV-10 | 1983 | 67 mm diag mono LCD, "rather poor" contrast | - | - | [guenthoer.de](https://guenthoer.de/e-history.htm) |
| Epson ET-10 "Elf" | Aug 1984 | 2 in, 52,800 px active matrix colour | internal light OR ambient via opening reflective back | 5 AA (search summary: 460 g); 7.5 V DC socket | [antiqueradio.org](https://www.antiqueradio.org/EpsonET-10ColorTelevision.htm), guenthoer.de |
| Citizen 05TA / 06TA | 1985 / 1986 | passive colour | "foldable backlight unit" (05TA); 06TA views the LCD in a mirror, optional add-on light | - | guenthoer.de |
| Sony Watchman FDL-320 | 1988 | first colour LCD Watchman (active matrix) | - | Watchman line generally "about 3 hours on fresh batteries" (iFixit FDL-220R, search summary) | guenthoer.de |
| Casio TV-470 | c.1991 | 60 mm diag colour | - | 2.7 W, about 3 h on batteries | radiomuseum.org (search summary) |
| Atari Lynx / Game Gear | 1989 / 1990 | colour, backlit | - | 3-5 h on 6 AA (brief) | - |

Take-away: every backlit pocket screen of 1984-1991 ran 3-5 hours on 4-6 AA cells, and designers offered an ambient-light mode to save power. A fictional device that dies in minutes of backlit use with a small pack is an exaggeration in the same direction, not a contradiction.

---

## Design implications (for the 3D modeller)

### 0. Common to all three bodies
- Screen glass stack (front to back): flat clear window (acrylic/PC) with a black silk-screened mask border printed on its BACK face, set 1-2 mm below the bezel surface; air gap; LCD glass with front polariser; rear polariser + transflective reflector; light guide or EL sheet. The reflector sits a glass thickness behind the liquid crystal, which is why dark dots cast a displaced shadow (sec. 5).
- Default screen look (period-safest): STN POSITIVE YELLOW-GREEN, transflective. Unlit in room light: dull olive grey-green field, dark blue-black dots, low contrast. Lit: yellow-green field (LED ~567-570 nm), 2-4 brighter lobes along the LED edge, falloff across the panel. Optional colder variant: EL blue-green (~492 nm) even glow behind a grey/FSTN panel (Psion HC 1991 precedent). Never pure white light.
- Behaviour cues worth animating: ~200 ms STN smear on scroll, worse when cold; light turns on with any key and off ~10 s after the last press (NEC 920); faint EL whine if EL is chosen (sound team; rule 24 still applies).
- Dot pitch vs render: at 0.35 m, 1 mm subtends ~9.8 arcmin [arithmetic]. At 1080p with a 60 deg vertical FOV one screen pixel is ~3.3 arcmin, i.e. ~0.34 mm on the device. A Game Boy-like 0.29 mm pitch would sit BELOW one screen pixel and shimmer; a 0.42-0.50 mm pitch (period-plausible for larger graphic modules [unverified, datasheet not readable]) keeps each LCD dot >= 1.3-1.5 screen pixels. Gap between dots ~6-10 % of pitch [visual inference].
- Body plastic: BLACK or dark CHARCOAL ABS/PC, fine matte spark-erosion texture, no gloss (8500X export "dark charcoal grey", DPC "black and gray", Nokia 1011 black, SuperTracker black). Light "putty" was the US alternative (8500X). Separate front bezel with a visible parting line; screws on the back hidden under the battery.
- Printed legends: small white or light-grey sans-serif capitals; three-letter function abbreviations; status words printed beside the screen rather than drawn by it (DPC "IU / NS / Rm", 8500X "In Use / No Svc / Roam"). Maker name printed above the screen (DPC) -> fictional maker's word mark there.
- Battery: slide-on NiCd (or NiMH from 1991) pack with a printed label of the form "7.2 V 600 mAh Ni-Cd" (Nokia 1011 pack 7.2 V 900 mAh NiCd). Not Li-ion (first Li-ion MicroTAC: Elite, June 1994).
- Charging: desk drop-in cradle (MicroTAC II Intellicharge XT 168 x 80 x 46 mm) + separate plug-in transformer (87 x 87 x 57 mm); RED = charging, GREEN = charged is the safe period subset.

### A. Cellular handset with a big screen (current recommendation)
- Envelope: 190-200 mm tall (without antenna) x 60-64 mm wide x 32-40 mm deep, ~450-500 g feel. Between Ericsson GH172 (173 x 65 x 33) and Nokia 1011 (195 x 60 x 45); a MicroTAC (160-171 x 57-60 x 21-32) is too small to hold a big screen with a full keypad.
- Face, top to bottom: antenna boss top-right (10-12 mm dia) | earpiece grille (row of slots, or Nokia-style diamond) ~10 mm below the top | maker word mark | screen window ~52 x 46 mm opening, active area ~48 x 40 mm (e.g. 96 x 80 dots at 0.5 mm, or 120 x 96 at 0.42 mm) with printed status words at its side | one or two rows of function keys | 3 x 4 digit block | microphone hole(s) 8-12 mm above the bottom edge.
- Keys: ~21 keys (12 digits + 9 functions, the 8500X/3200 count), rounded rectangles ~10 x 7 mm on ~13 x 10 mm pitch [proportion estimate], silicone-rubber mat with printed legends; light grey keys on a charcoal face (1989 MicroTAC "white-translucent keys on gray") or black keys (1991 Classic). Legends in the period three-letter style (SND END CLR FCN STO RCL PWR VOL); the fiction can swap in MAP / DOC / LGT etc. in the same style. Paint wear on key edges shows a lighter base plastic (Nokia 1011).
- Antenna: screw-in flexible rubber-duck (Motorola 3200 ~2/3 of case length) or a short helical stub, or a pull-up rod with a fat base. A DUMMY antenna is period-true (MicroTAC 9800X and DPC "just for show"), which suits a device with no signal.
- Back: battery pack covering ~75 % of the back (MicroTAC II: 120 of 160 mm; standard pack 12 mm, slim 8 mm thick), release latch at its top edge, contacts at the bottom for the desk charger; optional leather case with clear window (an 8800X owner mentions "leather casing" in a comment at [Museum of Technology](https://museumoftechnology.org.uk/objects/_expand.php?key=1120), which also says the 8800X/8900X were "a whole 2cm less deep" than the 8000/8500 and made 1990-1994).
- Backlight: yellow-green LED, lighting keypad and screen together (MicroTAC II "green backlit", Nokia 101 backlit keys).
- Avoid: colour or white-lit screens; icon-menu UIs and soft keys labelled on screen (Motorola menu-icon display = Elite 1994); internal-antenna-only bodies; flip phones under ~110 g (Elite 1994); soap-bar organic shapes, translucent coloured plastic, chrome or silver paint (later 1990s, [general knowledge, not checked here]).

### B. Palmtop / organiser
- Envelope: Sharp Wizard OZ-7000/8000 clamshell 162-163 x 94 x 21.5 mm closed (184 mm open, 96 x 64 or 240 x 64 dots); Psion HC bar 200 x 80 x 35 mm, 160 x 80 dots; Portfolio/95LX class (brief). Screens are WIDE (240 x 64 is 3.75:1); a map wants 240 x 128 (95LX) proportions.
- Keys: small hard-plastic calculator keys, often ABC order rather than QWERTY (OZ-7000), with a row of function keys and a membrane or rubber option.
- Backlight: rare before 1993 (Wizard OZ-7000 unlit; HP, Poqet, Psion Series 3, Newton, Zoomer unlit); a backlit organiser reads as a special or industrial version (Psion HC al/nl variants; Poqet PC Plus May 1993).
- Practical issue: a clamshell needs two hands to open, which fights a one-hand "raise to read" action.
- Avoid: stylus-only Palm/Newton-style slab (Palm 1996; Newton Aug 1993 is at the edge); pen palmtops existed (Sony PTC-500 Mar 1990, 2.8 lb; PTC-300 1992) but were niche Japanese products.

### C. Rugged terminal / radio-style unit (building security)
- Radio envelope: 160-180 mm body x 60-64 mm x 36-42 mm (HT1000 160 x 59 x 38 radio only; Kenwood TH-25A 138 x 58 x 30 with pack; Visar 103 x 56 x 28 as the compact extreme) + helical antenna 80-120 mm [length estimate] with a COLOURED BAND DOT at its base (Saber code).
- Radio details: TOP DECK with a channel selector knob, a volume/on-off knob and a two-position toggle printed "O / Ø" (Saber); long PTT bar on the left side; front = LCD window in the upper third (Saber II: 8 characters, green backlight; MTS2000: 14 characters + 8 annunciators) with 3 soft buttons right under it (Saber II's three red Menu/Select/Enter buttons), optional 3 x 4 pad (Saber III), perforated speaker grille below; battery forms the lower back; spring belt clip on the battery or a leather holster.
- Terminal envelope: Psion HC 200 x 80 x 35 mm / 539 g; Husky Hunter 220 x 160 x 34 mm / 1.2 kg; UPS DIAD 1991 11 x 14 in / 6 lb (too big). Head: scanner nose or sealed IR window (UPS DIAD used a sealed LED for IR data to its cradle; FedEx SuperTracker had a pointer wand with a clear tip). Face: recessed LCD window (4-16 lines), two small indicator LEDs above it (charge / low battery, Telxon PTC-860 manual), rubber keypad under a printed plastic overlay; foot: data/charge connector (Psion HC LIF); docking station with lock and holster.
- Colour: black (Motorola radios; SuperTracker). Safety-yellow housings were not found in period sources here [unverified for 1987-93; do not rely on it].
- Charger: single drop-in pocket desk charger (Saber NTN4734A) or six-pocket gang charger (NTN4976/4977); red/green LEDs.
- Avoid: Windows-CE-style colour touch terminals and pistol-grip colour units (mid/late 1990s [general knowledge]); white LEDs (first sold autumn 1996, [Wikipedia LED](https://en.wikipedia.org/wiki/Light-emitting_diode)); USB; Li-ion labels.

### Anachronism checklist (post-1993, with source where checked)
- White LED light of any kind: first white LEDs sold autumn 1996 (Wikipedia LED). Blue LEDs: developed early 1990s (same).
- Li-ion battery labels: first in the MicroTAC line June 1994 (Wikipedia MicroTAC).
- Menu-icon displays, separate signal/battery LED meters: MicroTAC Elite 1994.
- Casio-style EL watches 1995; any EL use is fine from 1992 (Indiglo) and earlier in pagers/radios/terminals.
- A multi-line graphic screen on a cellular handset: fictional (real handsets 1-2 lines through 1993); acceptable only as the game's declared fiction.

### Sources that refused automated reading
Smithsonian NMAH (si.edu), radiomuseum.org, MOTAT, Salford/"engaging with communications" ETACS list (certificate error), manualshive, cybarcode/manualmachine PDFs, bitsavers 1987 Hitachi LCD data book (PDF; not downloaded per brief). Facts from them are marked "(search summary)".

---

# R2 · Presenting the raised handheld (size across FOV, framing, motion, darkening, legibility)

Research notes for how the player's handheld is shown when raised: fixed on-screen size whatever the world FOV, pose and framing, raise/lower motion, world darkening, text legibility (XAG 101), and in-world screen vs screen-space overlay.

Source conventions: every URL listed was opened and read unless marked "(search summary)" (seen only in a search-engine summary). "[unverified]" = not confirmed by any source read. Numbers are as published by the source; conversions in brackets are mine.

Already known and not repeated: Alien: Isolation manual (vision focuses on the tracker, held key to look past it); SCP-CB darkens the world while the navigator is in hand; Fallout 4 Pip-Boy shrinks with wide FOV (mods fix it); Dark Deception tablet toggled with Space, players said it blocked the view; Far Cry 2 map and GPS held in the hands while moving; XAG 101 numbers (console 26 px at 1080p, PC 18 px at 1080p, mobile 18/36/72 px at 100/200/400 DPI, scale to 200 %).

Status: COMPLETE (3 Dec 2026). Section order: 1 FOV methods, 5 text rules, 4 darkening, 2 shipped framing, 3 motion, 6 in-world vs overlay, then Recommendations.

---

## 1. Keeping a held item the same size whatever the world FOV

### 1.1 Source engine (Half-Life 2, TF2, CS)

Source: `src/game/client/view.cpp` in Valve's public Source SDK 2013 repo, https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/client/view.cpp (opened; lines quoted verbatim).

- The viewmodel (hands + weapon) has its own FOV ConVar, default 54 in every game:
  ```
  #ifdef TF_CLIENT_DLL
  // 54 degrees approximates a 35mm camera - we determined that this makes the viewmodels
  // and motions look the most natural.
  ConVar v_viewmodel_fov( "viewmodel_fov", "54", FCVAR_ARCHIVE, "Sets the field-of-view for the viewmodel.",
   true, 0.1, true, 179.9, true, 54, true, 70, NULL );
  #else
  ConVar v_viewmodel_fov( "viewmodel_fov", "54", FCVAR_CHEAT, ... true, 0.1, true, 179.9 );
  ```
  So in HL2 it is a cheat (fixed at 54 for players); in TF2 it is archived and the menu range is 54-70.
- It is a HORIZONTAL angle defined at 4:3 and widened for widescreen by keeping the vertical angle fixed (Hor+):
  `float aspectRatio = engine->GetScreenAspectRatio() * 0.75f; // / (4/3)` then `viewEye.fovViewmodel = ScaleFOVByWidthRatio( viewEye.fovViewmodel, aspectRatio );` (the function scales tan(half-angle) by the ratio).
  [My conversion] 54 deg h @4:3 = **41.8 deg vertical** (68.4 deg h at 16:9). 60 = 46.8 v; 68 = 53.7 v; 70 = 55.4 v. A real 35 mm lens on 36x24 film is 54.4 h / 37.8 v, which is what Valve's comment refers to.
- The viewmodel FOV ignores the player's FOV preference but follows temporary zoom:
  ```
  //Find the offset our current FOV is from the default value
  float fDefaultFov = default_fov.GetFloat();
  float flFOVOffset = fDefaultFov - viewEye.fov;
  //Adjust the viewmodel's FOV to move with any FOV offsets on the viewer's end
  viewEye.fovViewmodel = g_pClientMode->GetViewModelFOV() - flFOVOffset;
  ```
  i.e. a separate projection is used for the viewmodel, so its on-screen size does not change when the player widens the world FOV; only zoom (current FOV below the default) narrows it.
- TF2 history (TF2 wiki, https://wiki.teamfortress.com/wiki/Viewmodel, opened): default "a Field of View (fov) of 54"; slider added 2 Feb 2009, removed, then re-added 28 Jul 2016 as 54-70 and allowed in Competitive, with "Improved and fixed many animations when using a higher viewmodel field-of-view"; 11 Feb 2015 clamped after extreme values crashed clients. Lesson: once players can change the viewmodel FOV, the animations must be authored to survive the extremes.
- Valve Developer Community pages (Fov, Dynamic_Viewmodel_FOVs) returned 403 to the fetcher; per search summary they state that a weapon script without `ViewModelFOV` "assumes 54" and that FOV is "horizontal FoV at 4:3" (search summary).
- CS:GO / CS2: viewmodel_fov default 60, range 54-68 (csdb.gg and other guides, search summary; see 1.5).

### 1.2 Unity URP (Unity 6): Render Objects renderer feature with a camera override

Unity 6.6 manual, "Render Objects Renderer Feature reference", https://docs.unity.com/en-us/engine/current/manual/render-pipelines/universal-render-pipeline/customizing-urp/urp-renderer-feature/renderer-feature-render-objects (opened; old docs.unity3d.com URL redirects here). Setting names quoted exactly:
- **Event**: "Sets the injection point in the URP queue when Unity executes this renderer feature."
- **Filters > Queue** (Opaque / Transparent), **Filters > Layer Mask**: "Renders objects only from the selected layer."
- **Overrides > Depth**: **Write Depth**, **Depth Test** ("Specifies the comparison function used to determine when the renderer feature renders pixels of a given object"), **Set As Input Attachment** ("Reads depth as a read-only input attachment from on-chip memory instead of sampling the depth texture, which reduces memory bandwidth on tile-based GPUs").
- **Overrides > Stencil**: Value, Compare Function, Pass, Fail, Z Fail.
- **Overrides > Camera**: "Overrides camera matrices and uses perspective projection."
  - **Field Of View**: "Defines the field of view when rendering objects, measured in degrees along the vertical axis. Unity uses this value instead of the value specified on the camera."
  - **Position Offset**: "Moves objects by this offset from the original camera position."
  - **Restore**: "Resets the camera matrices after executing the render passes in this renderer feature."
- Script side: `RenderObjects.CustomCameraSettings` has `overrideCamera`, `cameraFieldOfView`, `offset`, `restoreCamera` (API pages for URP 17.x, search summary).
- The manual's own worked example (https://docs.unity.com/en-us/engine/6000.6/manual/render-pipelines/universal-render-pipeline/customizing-urp/urp-renderer-feature/how-to-custom-effect-render-objects, opened) is the see-through silhouette (layer `DrawBehind`, Event `AfterRenderingOpaques`, Depth Test `Greater`), NOT a first-person example; the page does not mention FOV. The first-person FOV example lived in Unity's old "UniversalRenderingExamples" GitHub project, which its listing says is no longer maintained and does not work in Unity 2022+ (search summary).
- Unity's field is VERTICAL degrees, Source's is horizontal @4:3, Unreal's is horizontal (below). Convert before copying numbers between engines.
- URP source `RenderObjectsPass.cs` (https://raw.githubusercontent.com/Unity-Technologies/Graphics/master/Packages/com.unity.render-pipelines.universal/Runtime/Passes/RenderObjectsPass.cs, opened): `Matrix4x4.Perspective(cameraFieldOfView, cameraAspect, camera.nearClipPlane, camera.farClipPlane)`, so near/far stay the camera's and depth stays comparable with the world; the offset is added to the view matrix translation (camera space); the override runs in the RenderGraph path (`RecordRenderGraph` -> `ExecutePass`) and is skipped with a warning in stereo XR.

### 1.3 Unity URP: overlay camera (camera stacking) instead

- Unity 6.6 "Camera stacking in URP" (https://docs.unity.com/en-us/engine/6000.6/manual/cameras/urp/multiple/camera-stacking-concepts.md, opened): use cases named are "a 3D model in a 2D UI, or the cockpit of a vehicle"; "You should only apply post-processing to the last camera in the stack"; you "must be careful not to order the cameras in a way that causes excessive overdraw".
- "Advanced camera topics" (https://docs.unity.com/en-us/engine/current/manual/cameras/urp/advanced, opened): each Overlay camera repeats culling and rendering "in full"; "When **Clear Depth** is set to true, the Overlay Camera clears the depth buffer and draws its view to the color buffer on top of any existing color data"; with stacks "Unity draws each pixel in the render target for each Camera in the Camera Stack".
- Unity 6.5 "On-tile rendering" (https://docs.unity.com/en-us/engine/6000.5/manual/analysis/graphics-performance-profiling/in-urp/on-tile-rendering, opened): lists **Camera stacking** among features to avoid because they break on-tile rendering on tile-based mobile GPUs (also depth/opaque textures, TAA, MSAA, HDR, upscaling, dynamic resolution, deferred). With Render Graph's **Enable Validity Checks** ("Tile-Only Mode") it throws an exception when a pass breaks on-tile.
- => For iPhone/iPad (Apple GPUs are tile-based) the Render Objects override (one camera, one extra draw of a few hundred triangles) is cheaper than an overlay camera (second cull + store/load of the targets).

### 1.4 Unreal Engine 5.5+: native "First Person Rendering"

- Epic doc "First Person Rendering" (https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-rendering, opened, 5.9 docs): features "Render first person primitives with a custom field of view (FOV)" and scaling so "first person primitives ... always render on top of the scene", so arms and weapons do not "clip with (protrude into) walls".
  - Per primitive: **First Person Primitive Type** = None / First Person / World Space Representation. "First Person": "does not cast shadows onto the scene and will also not be visible in the raytracing world". "World Space Representation": "invisible to the owning first person camera" (used for the shadow-casting body).
  - Camera: **Enable First Person Field Of View** + **First Person Field Of View** ("the horizontal field of view (in degrees)"), **Enable First Person Scale** + **First Person Scale**.
  - The geometry is morphed so it "looks like it is rendered with a different projection matrix" with a "smaller depth range". Self-shadowing by screen-space tracing (`r.FirstPerson.SelfShadow`, "as of 5.6"). Advanced features need a First Person GBuffer bit, so they do not work with the mobile or forward renderers; without Virtual Shadow Maps or ray-traced shadows there are no first-person shadows on the ground.
- Epic tutorial "Adding a first-person camera, mesh and animation" (https://dev.epicgames.com/documentation/en-us/unreal-engine/coder-04-adding-a-firstperson-camera-mesh-and-animation, opened): `FirstPersonFieldOfView = 70.0f` (horizontal degrees) and `FirstPersonScale = 0.6f`; "Narrowing the FOV can reduce this distortion and reducing the scale prevents those objects from protruding into walls." [My conversion: 70 deg h at 16:9 = 43.0 deg vertical.]
- Forum (https://forums.unrealengine.com/t/how-to-use-first-person-rendering-5-5-new-experimental-feature/2122644, opened): feature arrived in 5.5 undocumented; custom camera classes (Lyra) must copy `FirstPersonFieldOfView`/`FirstPersonScale`/`bUseFirstPersonParameters` into the view or nothing happens; reduced scale produced tiny or glitching shadows. Epic bug UE-250355 (403 to fetcher; search summary): scale and FOV were not applied to the depth prepass, so depth and base pass mismatched.

### 1.5 Older tricks: vertex-shader projection, Panini, second camera

- Epic "Panini Projection" (https://dev.epicgames.com/documentation/en-us/unreal-engine/panini-projection-in-unreal-engine, opened): a Panini-projected weapon pointing at screen centre "is going to keep its straight lines going towards the center", ideal for FPS; can be done as post (`r.LensDistortion.Panini.D > 0`) or as "a Material function outputting a world position offset"; Unreal Tournament used the WPO version for weapons "instead of rendering at a different FOV". Distortion example at FOV 120.
- Forum "First Person Viewmodel Correction (Z clipping and separate FOV)" (https://forums.unrealengine.com/t/first-person-viewmodel-correction-z-clipping-and-separate-fov/147783, opened): a material function with a weapon-FOV input and `Z_Scale` that "puts every vertex closer to camera while keeping visual scale the same" (needs near clip ~0.5); worked from 60 to 120. Same idea as UE's FirstPersonScale.
- Sahil Dhanju, "Render First-Person Meshes with a Separate FOV" (20 Jun 2021, https://sahildhanju.com/posts/render-first-person-fov/, opened): override `GetRenderMatrix()` with M_adj = M * V * P_adj * V^-1 (scale X,Y by the FOV ratio) so animators work at one fixed FOV while the world FOV changes; attachments and particles must get the same matrix or they misalign; "The Viewmodel FOV of 60 better matches the World FOV at 80 than the Viewmodel FOV at 80."
- Garry Newman, "Unity Viewmodels" (7 Apr 2014, https://garry.net/posts/unity-viewmodels, opened), Rust: a second camera with its own FOV is "not affected by the lights of the first camera" (no shadows on the viewmodel in built-in Unity of 2014); Rust instead used custom viewmodel shaders with a modified projection (near/far) drawn after a depth clear, which gave "proper shadows" and FOV control; particles on the viewmodel broke because they are "projected and written to the depth buffer differently".
- Game settings that expose a separate weapon FOV (search summaries only): Call of Duty MW2/MW3 "Weapon Field of View" Narrow / Default / Wide (changes the gun's on-screen size only) and "ADS Field of View" Affected / Independent (dexerto MW4 page opened: Affected "Your ADS view scales with your selected FOV", Independent "Your view narrows more noticeably when aiming", https://www.dexerto.com/wikis/modern-warfare-4/best-fov-settings/); Battlefield 6 separate infantry, vehicle and weapon FOV with Weapon FOV Narrow/Wide (EA help page did not answer; search summary); CS2 `viewmodel_fov` 54-68, default 60 (several guides, search summary); Apex: no viewmodel FOV setting found (EA: FOV above 90 "may impact performance", search summary). Overwatch: no weapon-FOV setting found [unverified].

### 1.6 What a separately projected item does to lighting, shadows and post

Pulled together from 1.2-1.5:
- Lighting: in all the methods above the object keeps its true world position (only the projection changes), so per-pixel lighting and received shadows stay correct; Unity 2014 second-camera setups lost scene lights, URP overlay cameras do not (same renderer, same lights) [URP: inference from the docs].
- Shadows CAST by the item: wrong or missing. Unreal's First Person primitives cast none (a hidden World Space Representation casts them); Unity Render Objects draws the caster at its world position, so cast shadows ignore the override [inference].
- Depth-based effects: the item's depth is in a different projection or a compressed range, so SSAO, depth of field, fog, motion blur and TAA reprojection read wrong values for it. Unity issue "Ambient occlusion appears incorrect when character is rendered with a fixed fov using render objects" exists (title only, 502 on open); UE-250355 (depth prepass mismatch). Standard cure: draw the item AFTER the depth-reading effects, or exclude it with stencil.
- FrontRooms implication: if the world gets a constant darken while the device is up, the darken must be applied BEFORE the device is drawn (or the device masked out), otherwise the device darkens too.

## 5. Text size rules: XAG 101, Apple HIG, Game Accessibility Guidelines

(Answered before 2-4 because the numbers drive the framing.)

### 5.1 XAG 101 (Microsoft Learn, https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101, opened; page now says it is an archive and points to https://docs.xbox.com/build/game-principles/accessibility/xag-deep-dives/xag-101-text-display, also opened: same numbers)
- **How size is measured: BODY HEIGHT, not cap height, x-height or em size.** "The following pixel measurements are based on body height, which is the sum of the number of pixels in the descender space, the x-height space, and the ascender space." docs.xbox.com: "Font size in the XAGs is **body height** - the pixel distance from the lowest descender to the highest ascender." Method: screenshot, box "from the highest ascender to the lowest descender" of a word that has both; anti-aliased edge pixels count only if their contrast to the background is above 2:1.
- Minimum default sizes: "**Console:** ... 26 px at 1080p, 52 px at 4K"; "**PC/VR:** ... 18 px at 1080p, 36 px at 4K"; "**Mobile/XBOX Game Streaming:** 18 px at 100 DPI, 36 px at 200 DPI, 72 px at 400 DPI, Scale linearly as DPI increases" with the note "a 5.5" screen with a 1080p resolution is roughly 400 DPI". "Platform-provided screen magnification tools aren't an appropriate mitigation for small text size."
  [My conversion] the mobile rule is a PHYSICAL size: 18 px / 100 DPI = 0.18 in = **4.6 mm body height**, at any DPI.
- **Scaling**: "Players should be able to resize text up to 200 percent of the minimum font sizes (as previously listed), without the loss of content, functionality, or meaning." Text that then overflows needs "a method to be read (scrolling text, text pop-up windows, or appropriate abbreviations)"; no two-direction scrolling; scaling below the minimum is allowed at the player's discretion. Icons/glyphs "should also scale with text scaling up to 200 percent".
- **Case**: "Provide the ability to display text in proper sentence case rather than in full caps" (one- or two-word labels exempt). Relevant to an all-caps LCD font: (a) the body-height measure of an all-caps line is just the cap height (plus Q/J), so caps must reach the full 18 px; (b) document lines need a sentence-case option.
- Spacing for blocks over two lines: line width <= 80 characters (40 CJK); line spacing >= 1.5 (measured ascender to ascender); paragraph spacing >= 2x line spacing; letter spacing >= 0.12x font size; word spacing >= 0.16x.
- **In-world / diegetic screens: not mentioned** on either page. The rules cover "Text in gameplay environments" (HUD, cues, inventory keys) without exempting diegetic text, so text the player must read on the device should be held to the same minimums [my reading].
- Contrast: delegated to XAG 102 (not opened here).

### 5.2 Apple HIG (opened via the JSON form of the pages)
- Typography (https://developer.apple.com/tutorials/data/design/human-interface-guidelines/typography.json; human page https://developer.apple.com/design/human-interface-guidelines/typography): iOS/iPadOS default **17 pt**, minimum **11 pt**; macOS 13/10; tvOS 29/23; visionOS 17/12. "you need to test game text for legibility on each platform on which your game runs"; avoid Ultralight/Thin/Light weights; for Unity games use https://github.com/apple/unityplugins to support Dynamic Type, otherwise "be sure to let players adjust text size in other ways".
- Designing for games (https://developer.apple.com/tutorials/data/design/human-interface-guidelines/designing-for-games.json): same size table; buttons 44x44 pt default, 28x28 pt minimum on iOS/iPadOS; "Games need to look good and behave well at various aspect ratios, such as 16:10, 19.5:9, and 4:3"; use safe areas for rounded corners and camera housing; "If creating resolution-independent assets isn't possible, match the resolution of your game to the resolution of the device."
- [My conversion] an iPhone point is about 1/153-1/163 in (iPhone 15 Pro: 460 ppi / 3 = 153 pt per inch), so an 11 pt em is ~1.8 mm and 17 pt ~2.8 mm (body height ~0.9-1.0 em). XAG's 4.6 mm body height is about 1.7x Apple's default size and is the stricter rule; meet XAG and Apple is met.

### 5.3 Game Accessibility Guidelines
- "Use an easily readable default font size" (https://gameaccessibilityguidelines.com/use-an-easily-readable-default-font-size/, opened): Basic; cites "28px minimum when viewed on a 1080p screen" (Amazon 10-foot UI) as a floor. No mobile figure, no mention of in-world text.
- "Allow the font size to be adjusted" (http://gameaccessibilityguidelines.com/allow-the-font-size-to-be-adjusted/, opened): Advanced; "there isn't a single set size that everyone can read"; player quote about GTA IV map text forcing them to get up to the TV. No mention of diegetic screens.
- Neither XAG nor GAG nor Apple gives a rule for diegetic screens. The practical consequence used by shipped games (section 2): either render the device large enough that its text meets the HUD minimum, or provide a readable view (zoom / full-screen document reader).

## 4. Darkening or defocusing the world while the device is up

### 4.1 SCP - Containment Breach: exact code (Main.bb)

Source: https://raw.githubusercontent.com/Regalis11/scpcb/master/Main.bb (opened in three slices; 379,682 characters; lines quoted verbatim).
- Overlay object, created in `LoadEntities()`:
  ```
  DarkTexture = CreateTexture(1024, 1024, 1 + 2)
  Dark = CreateSprite(Camera)
  ScaleSprite(Dark, Max(GraphicWidth / 1240.0, 1.0), Max(GraphicHeight / 960.0 * 0.8, 0.8))
  EntityTexture(Dark, DarkTexture)
  EntityBlend (Dark, 1)
  EntityOrder Dark, -1002
  MoveEntity(Dark, 0, 0, 1.0)
  EntityAlpha Dark, 0.0
  ```
  i.e. a full-screen black sprite parented to the camera, normal alpha blend; its alpha is the darkening amount.
- Every frame of play `Local darkA# = 0.0`, then each cause raises it with Max(), then `EntityAlpha(Dark, darkA)`. The navigator line:
  ```
  If SelectedItem <> Null Then
  	If SelectedItem\itemtemplate\tempname = "navigator" Or SelectedItem\itemtemplate\tempname = "nav" Then darkA = Max(darkA, 0.5)
  End If
  If SelectedScreen <> Null Then darkA = Max(darkA, 0.5)
  ```
  So: **alpha 0.5 black over the 3D world = world luminance x 0.5, constant, applied instantly (no fade in or out)**; the same 0.5 floor is used when looking at a wall screen (`SelectedScreen`). Other causes in the same Max() chain: low sanity `Min((-Sanity - 200) / 700.0, 0.6)`, blinking `Sin(Abs(BlinkTimer * 18.0))`, light flicker `LightBlink * Rnd(0.3, 0.8)`, no night vision in darkness `(1.0-SecondaryLightOn)*0.9`.
- The S-NAV itself is a **2D image drawn after the 3D world** (DrawGUI), so it is never darkened:
  ```
  x = GraphicWidth - ImageWidth(SelectedItem\itemtemplate\img)*0.5+20
  y = GraphicHeight - ImageHeight(SelectedItem\itemtemplate\img)*0.4-85
  width = 287
  height = 256
  DrawImage(SelectedItem\itemtemplate\img, x - ImageWidth(...) / 2, y - ImageHeight(...) / 2 + 85)
  ```
  [My reading] the picture's left edge sits at `GraphicWidth - w + 20` (20 px off the right edge) and its top at `GraphicHeight - 0.9h` (bottom 10 % off-screen): a fixed-pixel picture anchored BOTTOM-RIGHT, map window 287 x 256 px, text in `Font3` ("MAP DATABASE OFFLINE", "LOCATION UNKNOWN", SCP names on the Ultimate model), battery as an 80 x 20 box of bars. No `MenuScale` in this block, so it does not scale with resolution: the map window is 22 % x 36 % of a 1280x720 screen but only 15 % x 24 % of 1920x1080 [my arithmetic].

## 2. On-screen size, pose and framing of held devices in shipped games

Method: fractions are MY measurements of published gameplay screenshots viewed in a browser (image-search previews; nothing saved), given as share of screen width (W) x height (H). The screenshot source is named; treat each as +-3 % and one frame of one moment. Where I had no screenshot the row says so.

| Game, device | Measured / described framing | Hands | Screen content | Source |
|---|---|---|---|---|
| Alien: Isolation (2014), motion tracker | Device body ~27 % W x ~52 % H, LEFT of centre (centre at ~25 % W), top at ~48 % H, runs off the bottom edge; its radar screen ~18 % W x 25 % H; slight roll. Centre of screen stays clear. | one (left) gloved hand on the grip | in-world screen; minimal text (distance digits) | GameSpot review screenshot 1280x720 (gamespot.com/a/uploads/.../2677427-0004.jpg) |
| | Raising it pulls focus: "The dof in this game is only visible when you use the motion tracker ... you can switch focal point between it and the environment" (Steam user); players who hate DoF turn the setting off ("makes the game unplayable"). Lead UI artist Jon McKellan: "a clunky box that feels broken and has to be aimed", "an active UI element rather than passive" (Develop talk, 12 Feb 2014). | | | https://steamcommunity.com/app/214490/discussions/0/616189743021884059/ ; https://mcvuk.com/development-news/18-things-we-learned-about-alien-isolation-last-night/ |
| Firewatch (2016), map + compass | Map ~37 % W x ~57 % H, CENTRED, top at ~43 % H, runs off the bottom; tilted back (top narrower) and rolled a few degrees. Compass in the right hand at lower right (~13 % W). 2D prompts "LB ZOOM IN" and "LOWER MAP" bottom-left = the map has a zoom-in view for reading. | two (map left, compass right), bare forearms | in-world texture with hand annotations | MobyGames PS4 screenshot 1200x675; Gabriel Naro, Game Developer 1 Aug 2018: the map is an object "blocking your view and preventing the character from interacting with other objects while holding it"; "On the right hand, a compass." https://www.gamedeveloper.com/design/diegesis-and-designing-for-immersion |
| Metro Exodus (2019), map binder | Binder ~60 % W x ~82 % H, centred, top at ~15 % H; tilted back. Compass dial on its top-left corner, quest marker drawn on the map. | two, at the bottom corners | in-world | melonsour.com screenshot 860x484; GamesRadar/GMTK: map "sellotaped to a leather binder", objective compass "strapped to your wrist" (search summary) |
| Subnautica (2018), PDA | PDA fills ~95 % W x ~90 % H; world only at the corners. | two, at the left/right edges | in-world frame around a full UI | Bing image results, Subnautica wiki shots (thumbnails only) |
| Outer Wilds (2019), translator | Device screen ~58 % W x ~32 % H, bottom centre-left, top at ~66 % H; projector part extends right. Text line ~3.4 % of screen height [= ~37 px at 1080p]. | glove barely visible | in-world screen, mono font | Outer Wilds wiki screenshot 640x360 (static.wikia.nocookie.net/outerwilds_gamepedia/.../Translation_tool_(3).jpg) |
| Silent Hill: Shattered Memories (2009), phone | Portrait phone ~26 % W x ~77 % H on the RIGHT (centre ~75 % W), top at ~23 % H, runs off the bottom; screen ~23 % W x 35 % H showing the GPS map; soft-key labels "Zoom" / "Back" ~2.7 % H [~29 px at 1080p]. Photo mode turns it landscape and much larger. | one (right), thumb on the d-pad | phone UI drawn on the phone | silenthillmemories.net screenshot 794x480; producer Tomm Hulett: Wii controls drive the phone "so it feels like you're holding an actual phone" (search summary) |
| Dark Deception (2018), tablet | Portrait tablet ~24 % W x ~53 % H on the LEFT (centre ~18 % W), perfectly flat and axis-aligned (a 2D overlay). "COLLECT ALL SOUL SHARDS" ~1.3 % H [~14 px at 1080p, under XAG]. | none | 2D overlay | Steam guide screenshot 1920x1080 |
| SCP - Containment Breach (2012+), S-NAV | Fixed-pixel 2D picture anchored bottom-right, map window 287 x 256 px; world darkened 50 % (section 4.1). | none drawn (picture of the device only) | 2D | Main.bb, read |
| Content Warning (2024), video camera | Camera held at right with a small flip-out screen (~15 % W) showing a render texture of the recording; brought nearer the centre when filming. | one | in-world render texture | Bing image thumbnails only |
| Doom 3 (2004), PDA | Thumbnails show the PDA in two hands at centre; id Tech 4 GUIs are drawn on a virtual 640x480 canvas ("as if the screen is always 640x480") and can be placed "on an in-game model, to work as a panel or as a computer screen" | two [thumbnail only] | in-world GUI surface | ModDB GUI tutorial (search summary) |

Not checked by screenshot (from memory, [unverified]): Outlast camcorder replaces the whole view with a 2D viewfinder (REC, battery, night-vision tint); FNaF Security Breach Faz-Watch opens a full-screen 2D menu; Phasmophobia tools sit in the lower right in one hand with in-world readouts, the journal is a 2D full-screen book; Lethal Company has no screen device in hand (terminal is a fixed screen); Prey (2017) and Alien: Isolation zoom the camera onto in-world terminals so the screen fills the view; Half-Life: Alyx puts status on the back of the hand (VR); Cyberpunk 2077 phone calls are a 2D HUD card top-right; Death Stranding's map is a full-screen hologram view; Amnesia: The Bunker's map is read at a desk in safe rooms (Wikipedia, search summary), not carried; Iron Lung, Signalis, Duskers, Mouthwashing have no comparable first-person handheld.

Patterns:
1. Devices that must be read while moving (Alien tracker, SH:SM phone, Dark Deception tablet, S-NAV) take ONE side of the screen, about 25 % W x 50-77 % H, and leave the centre clear. Devices that are read while stopped (Metro binder, Subnautica PDA, Firewatch map with zoom) sit in the middle and take 37-95 % W.
2. Every in-world screen that carries text was made big: Outer Wilds ~37 px and SH:SM ~29 px text at 1080p. Dark Deception's 2D tablet text is small (~14 px, under XAG); its known player complaint is that the tablet blocked the view, not the text size.
3. Readable-detail escape hatch is common: Firewatch "ZOOM IN", SH:SM "Zoom", Alien/Prey camera move onto terminals [unverified].
4. Tension with the FrontRooms spec: devices read on the move sit to one side; the spec puts ours bottom-centre, so on iPhone (R2.3) it will cover the screen centre while raised.

## 3. Raise / lower motion, sway and bob, motion sickness

- No studied game publishes a raise curve for its device. The only shipped numbers found are Valve's (Source SDK 2013, `src/game/shared/hl2/basehlcombatweapon_shared.cpp`, https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/shared/hl2/basehlcombatweapon_shared.cpp, opened):
  - lowered -> raised: `Ready()` sets the raise timer 0.5 s ahead; a weapon deployed while lowered blocks firing for 1.0 s.
  - viewmodel bob: `HL2_BOB_CYCLE_MAX 0.45f` (vertical cycle 0.45 s, lateral cycle twice that = 0.9 s), `HL2_BOB_UP 0.5f`; amplitude = speed x 0.005 (speed clamped to 320), 30 % constant + 70 % sine, clamped -7..4; applied as origin forward/up 10 %, roll 50 %, pitch -40 %, yaw -30 %, sideways 80 % of the bob. [My arithmetic at HL2 run speed 190 u/s: roll about +-0.5 deg, pitch about +-0.4 deg, sideways about 0.8 unit (~2 cm).] Small: the item moves less than 1 % of the screen.
- XAG 117 "Visual distractions and motion settings" (https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117, opened): "Avoid the use of camera shake, camera bobbing effects, motion blur, mouse blur, and more or provide an option to turn off these behaviors"; "Avoid any repetitive side-to-side or up-and-down on-screen movement, except that which is core to game play. This includes behaviors such as "weapon sway" or "camera bobbing.""; players "can also experience motion-sickness while trying to read text that is scrolling or moving". Examples: Halo Infinite sliders 0-100 % for blur, screen shake, full-screen effects; Cyberpunk 2077 "additive camera motions"; ESO head-bob slider.
- Apple HIG Motion (https://developer.apple.com/tutorials/data/design/human-interface-guidelines/motion.json, opened): "Make motion optional"; "don't make people wait for an animation to complete before they can do anything, especially if they have to experience the animation more than once"; (visionOS section) "Consider giving people a stationary frame of reference", "avoid showing an oscillation that has a frequency of around 0.2 Hz".
- Fixed reference objects: Purdue 2015 "virtual nose" (https://www.purdue.edu/newsroom/releases/2015/q1/virtual-nose-may-reduce-simulator-sickness-in-video-games.html, opened): 41 subjects on Oculus Rift lasted 94.2 s longer in a villa walk-through (2.2 s on a roller coaster) with a fixed nose in view, "It isn't clear why"; a later preregistered study (n = 32) found no significant effect (search summary, https://openaccess.cms-conferences.org/publications/book/978-1-958651-94-0/article/978-1-958651-94-0_10). So a steady device in frame is at best a weak comfort aid; the real rule is: text that must be read should not bob.
- Practical reading of all this for a held screen: keep any idle/walk sway well under 1 % of screen height while the device is up, damp it further while the player is not moving, never use the 0.2 Hz band for idle breathing, keep lower faster than raise and let input interrupt both (Apple: never make people wait).

### 4.2 Alien: Isolation's focus pull and what the alternatives cost

- Alien: Isolation uses depth of field: the tracker in focus and the world blurred, with a held input that swaps focus to the world (Steam thread above; manual already known). Players who dislike DoF disable it in settings, losing the effect.
- Unity URP manual "Post-processing in URP for mobile devices" (https://docs.unity.com/en-us/engine/current/manual/post-processing-and-full-screen-effects/urp/integration-with-post-processing, opened): "Post-processing effects can take up a lot of frame time"; "mobile-friendly" by default: Bloom (High Quality Filtering off), Chromatic Aberration, Color Grading, Lens Distortion, Vignette; "For depth-of field, Unity recommends that you use Gaussian Depth of Field for lower-end devices."
- "On-tile post-processing" (Unity 6.5+, https://docs.unity.com/en-us/engine/current/manual/post-processing-and-full-screen-effects/urp/on-tile-post-processing, opened): only **Color grading, Vignette, Tonemapping, Dithering, Film Grain** run on-tile; standard post "stores each tile to the framebuffer in main memory, then loads it back". DoF also needs the depth texture, which the on-tile page (1.3) lists as breaking on-tile rendering.
- => On iPhone/iPad a constant darken is nearly free if done as (a) a per-pixel multiply inside color grading / a post-exposure offset, or (b) one alpha-blended full-screen quad drawn after the world and before the device. DoF costs a depth texture plus several blur passes at reduced resolution and breaks on-tile; it also varies with what is behind the device, which the spec forbids (constant, never varying).
- SCP-CB's 0.5 (world x 0.5) is the only published number; it is a strong cut meant to make a 2D picture read as "in front". FrontRooms' spec says "slightly".

## 6. In-world screen vs screen-space overlay: what practitioners report

- Legibility vs immersion: Naro (Game Developer 2018, above): non-diegetic UI lets players "read this information in a simple and quick way"; "One must balance the aesthetics with practicality"; "diegesis doesn't mean quality of experience".
- Text through a render texture shimmers or blurs: Unity thread "TextMeshPro blurry with Render Texture" (https://discussions.unity.com/t/textmeshpro-blurry-with-render-texture/861321, opened): TMP rendered into an RT on a curved screen "shakes" on Quest 2; mipmaps stopped the shake but made it blurry; 4000x4000 RT and MSAA x4 tried; no confirmed fix ("No luck yet", Dec 2021). Unreal threads report the same trade (search summary).
- Meta, Trevor Dasch, "Common Rendering Mistakes" (22 Aug 2019, https://developers.meta.com/horizon/blog/common-rendering-mistakes-how-to-find-them-and-how-to-fix-them/, opened): MSAA does not fix transparent UI ("requires writing to the depth buffer"), so make solid UI quads opaque; add "a border of transparent pixels around all of your UI sprites"; "trilinear filtering samples the two closest mipmaps"; anisotropic "is a mildly expensive technique"; for a texture seen at a fixed distance "pick the perfect resolution so that it samples at a 1:1 pixel resolution match". A raised device has a fixed pose, so its LCD can be matched 1:1.
- Unity mipmap facts (https://docs.unity3d.com/Manual/texture-mipmaps-introduction.html, search summary): mips cost +33 % memory and "provide no benefit when a texture is only rendered at its full resolution".
- SDF text stays sharp when magnified: TextMesh Pro manual, "look crisp when you transform and magnify them" (https://docs.unity3d.com/Packages/com.unity.textmeshpro@3.2/manual/FontAssetsSDF.html, search summary).
- Touch on an in-world screen: `RaycastHit.textureCoord` (https://docs.unity.com/en-us/engine/current/script-reference/unityengine/raycasthit/texturecoord, opened): "requires the collider to be a MeshCollider"; "In builds, RaycastHit.textureCoord will return (0, 0) unless the mesh's import settings have Read/Write Enabled checked". Touch targets: Apple 44x44 pt default, 28x28 pt minimum (5.2).
- Scanlines, dot masks, flicker: Game Accessibility Guidelines "Avoid flickering images and repetitive patterns" (https://gameaccessibilityguidelines.com/avoid-flickering-images-and-repetitive-patterns/, opened, Basic): avoid "more than 8 static or 5 moving high contrast repeated stripes", static repeated patterns over 40 % of the screen, moving ones over 25 %, more than three flashes per second over 25 % of the screen; "lines of text formatted as capital letters only" also act as stripes. XAG 117 (section 3) asks for options to remove full-screen effects (Halo Infinite slider).
- Scaling: XAG 101 wants 200 % "without the loss of content" and says platform magnifiers are no substitute (5.1). A physical LCD with a fixed glyph grid cannot reflow; the text layer must be a real UI layout that reflows.

| | In-world device (3D model, own FOV) | Screen-space overlay (2D image, SCP-CB / Dark Deception) |
|---|---|---|
| Reads as | held object; gets scene light, grading, darkening order control | HUD; Dark Deception's flat axis-aligned tablet is the example |
| Text sharpness | needs 1:1 RT or SDF text on the mesh; tilt/roll resamples | pixel-perfect |
| 200 % text, colour/contrast options | done in the 2D layer behind the RT, same as overlay | trivial |
| Touch | raycast + textureCoord, or map touches through the LCD's projected quad | trivial |
| Cost | one Render Objects draw + RT update; RT size = LCD pixel size | one quad |
| Risk | shimmer when moving, moire of dot masks, clipping into walls | breaks the fiction, does not sit in the scene |

## Recommendations for FrontRooms

Numbers below are my synthesis of the sources above; where a number is a judgement it says so.

**R2.1. The text rule decides the size, not the look.** Minimum body height (descender to ascender, XAG 101) in pixels = `max(18 * Screen.height / 1080, 18 * Screen.dpi / 100)`; that is 1.67 % of screen height on desktop, 2.3-3.9 % on iPads (iPad 10.2" 2.93 %), 6.4-7.8 % on iPhones (iPhone 15 Pro 7.0 % = 83 px). At 200 % double it. A real 45 mm LCD at 0.35 m in the 76 deg world camera covers only 8.2 % of screen height, so the device MUST be drawn bigger than life with its own projection; it cannot simply be parented to the world camera.

**R2.2. Viewmodel FOV: 40 deg vertical, the same on every platform** (Unity's Render Objects field is vertical). Basis: Valve's 54 deg h @4:3 = 41.8 deg v ("look the most natural"), Epic's tutorial 70 deg h = 43 deg v at 16:9, a 35 mm lens = 37.8 deg v. Do not tie it to the world FOV (Source keeps it fixed while the player's FOV changes); widening the world camera on iPad then changes nothing on the device. Per-platform size comes from the device pose (R2.3), solved in code: distance = LCD height / (2 * f * tan 20 deg), i.e. 5.3x, 4.0x and 2.75x the LCD's height for f = 26 %, 34 %, 50 %. Then scale the whole device about the eye point by ~0.4 so it sits within ~0.15 m of the camera: the picture is identical (similar triangles), but it stays inside the player's collision capsule so walls never cut it (Epic's First Person Scale 0.6 is the same idea). Camera near clip <= 0.03 m. Depth testing against the world stays valid because Unity's override changes FOV only, not near/far.

**R2.3. Placement, all bottom-centre, device bottom cropped by the screen edge** (every shipped held device in section 2 runs off the bottom edge; one that floats whole reads as a HUD):

| Platform | LCD centre (x, y from top) | LCD height | Text at 100 % / 200 % that fits the LCD | Device body (visible) |
|---|---|---|---|---|
| Desktop 16:9 (1920x1080 or 4K) | 50 %, 63 % | 26 % H (281 px @1080p) | ~8 lines / ~4 lines | ~50 % H tall (top at ~45 % H), ~20-24 % W |
| iPad 4:3 (10.2", 264 ppi) | 50 %, 60 % | 34 % H | ~6 / ~3 (iPad mini ~4 / ~2) | ~65 % H, ~30-35 % W |
| iPhone 19.5:9 landscape (15 Pro, 460 ppi) | 50 %, 52 % | 50 % H | ~4 / ~2 | ~90 % H (top at ~8 % H), ~22-25 % W; the outer ~35 % each side stays free for thumbs and touch controls |

Lines assume a 4:3 landscape LCD, 8 % padding top and bottom, 1.5 line spacing (XAG). Text widths: about 28-34 monospace characters per line at 100 % on desktop, half that at 200 %.

**R2.4. Reading mode is required.** No platform can show a document at 200 % on the in-world LCD (desktop 4 lines, iPhone 2). Add a "read" action (Firewatch "ZOOM IN", SH:SM "Zoom", Alien/Prey terminal close-ups are the precedent): the device moves toward the eye over 0.25 s until the LCD is ~88 % of screen height, then the same text layout is swapped to a screen-space layer at the end of the move (invisible switch). In reading mode an iPhone 15 Pro gets ~7 lines x ~46 characters at 100 % and ~3.5 x ~23 at 200 % using the full width (scroll in one direction only, XAG). On iPhone, documents should open straight into reading mode.

**R2.5. In-world device, 2D text layer, hybrid reader.** 3D model on its own layer, drawn by a Render Objects feature (Layer Mask = device layer, removed from the Opaque Layer Mask; Event `BeforeRenderingPostProcessing`; Overrides > Camera > Field Of View 40, Restore on; Depth: Write Depth on, Depth Test Less Equal). The LCD content is a UI Toolkit/uGUI layout rendered to a render texture at the LCD's on-screen pixel size (desktop 1080p ~375x281, 4K ~750x563, iPad 10.2" ~735x551, iPhone 15 Pro ~786x590; recompute on resolution change; redraw only when content changes), trilinear with mips (+33 % of a <2 MB texture) so the raise animation does not shimmer; at full raise it samples mip 0 at 1:1 (Meta's "1:1 pixel resolution match"). Draw the LCD dot mask and backlight in the device shader, not into the texture, keep the mask under ~15 % contrast and under the GAG stripe limits, and give a "Reduce screen effects" switch that removes mask, scanlines, flicker and glare (XAG 117). Pose when fully raised: roll 0 deg, top tilted away 6-10 deg (enough to look held, small enough not to blur text). Text scaling, colour and contrast options act on the 2D layer, so they are identical in device and reader. Touch: map touches through the LCD's projected quad, or `RaycastHit.textureCoord` on a MeshCollider (Read/Write Enabled); buttons on the LCD >= 44 pt. Use a custom device shader that does not sample SSAO and does not need motion vectors (Unity's own issue tracker records wrong AO on fixed-FOV Render Objects); no TAA on the device. Reason for not using a 2D overlay: it reads as HUD (Dark Deception) and cannot sit in the scene's light; reason for not using camera stacking: it breaks on-tile rendering on iPhone/iPad (Unity 6.5 on-tile page).

**R2.6. No hand (judgement).** The game shows no body anywhere; a hand that exists only while the device is up is an inconsistency players notice when it appears and vanishes; at the size R2.3 needs, a hand would be the largest organic object on screen and must be hero-quality skin or glove with animation; on iPhone/iPad the player's own thumbs are already at the bottom of the glass. Holding is sold instead by: the bottom crop (R2.3), the 6-10 deg tilt, a 30-60 ms lag on fast turns, and the raise path rising from below the frame. If art later wants a hand, use one hand from the lower right gripping the lower body, never over the LCD (Silent Hill: Shattered Memories layout).

**R2.7. Raise / lower (judgement anchored on HL2's 0.5 s raise and Apple's "don't make people wait").** Raise 0.30 s, ease-out (cubic, no overshoot), path from ~20 % H below the frame bottom; LCD input live from 70 % of the raise. Lower 0.20 s, ease-in. Either can be interrupted by the other at any time. While up: walk bob at most 0.25 % of screen height vertical and 0.3 deg roll (HL2's viewmodel uses about +-0.5 deg roll), zero when standing, no idle breathing loop, nothing near 0.2 Hz (Apple); "Reduce motion" sets all bob and lag to 0 (XAG 117).

**R2.8. Darkening: world x 0.80 (black at alpha 0.20, about -0.32 EV), constant while raised.** It ramps on the same curve as the raise (0.30 s) and off with the lower, and never pulses or follows the scene. SCP-CB's x 0.50 is a hard cut for a 2D picture; FrontRooms' spec asks for "slightly". Implement as a Full Screen Pass that outputs constant black with alpha (no colour fetch, stays on-tile), listed BEFORE the device's Render Objects feature at the same event so the device is not darkened; do not use depth of field (needs the depth texture, breaks on-tile on iPhone/iPad, and varies with the scene). Keep the darkening when "Reduce screen effects" is on: it is a legibility aid, not an effect.

**Open points for 总控 / the device art line:** the LCD's real aspect and pixel grid (part R1 of this file) change the line counts in R2.3; whether the player can run with the device up (if yes, consider limiting raised movement to walk speed); XAG 102 contrast numbers were not opened in this pass.
