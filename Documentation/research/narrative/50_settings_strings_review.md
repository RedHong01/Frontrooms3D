# 50 · Settings strings: 叙事设计's review (2026-10-29)

**Asked for by** 设置菜单与画质预设 (account A `local_a77b85b3`) on 2026-10-24 09:42, through this line's brief Inbox: every row label and inline explanation in `Assets/Scripts/FrontRoomsSettingsMenu.cs` (the `Get(Key, Kind, LABEL, EXPLANATION, …)` calls), plus the sheet lines in `FrontRoomsDesktopSettingsView.cs` and `Input/FrontRoomsTouchControlsView.cs`. Read on main as of 2026-10-29 (files dated 10-24).

**叙事设计 writes docs only.** These are corrections for the owners to apply; nothing here was edited in code. Faces and sizes stay with 平面视觉.

**Verdict:** the set is clear and plain. Fix the two rule breaks (R1, R2) and the three over-long phone explanations (L1–L3). The rest are small clarity fixes (C1–C3); everything not listed is signed as built.

## 1. Rule breaks: the word "relay" (all player-visible strings avoid it)

The standing string rule is never the word "relay" (`40_floors_exit_tutorial_strings.md`, rules; the tutorial rules Red approved on 10-22). The hunter is never named to the player. The placard gives a role in fine print (`FLOOR WARDEN`), and the out-of-world UI already calls it **it** (`DOORS IT BROKE` on the caught card).

| # | Where | Now | Change to | Owner |
|---|---|---|---|---|
| R1a | `FrontRoomsSettingsMenu.cs:326`, label | `RELAY READOUT` | `THREAT READOUT` | settings line |
| R1b | same row, explanation | `Shows the Relay's state and distance on the HUD. An assist; off by default.` | `Shows what hunts you, its state and its distance, on the HUD. An assist; off by default.` (88) | settings line |
| R1c | `FrontRooms3DGame.cs:2553`, the older pause-card row | `RELAY READOUT` | `THREAT READOUT` | 关卡设计 |
| R1d | `FrontRooms3DGame.cs:3617`, the assist's state line | `RELAY  /  HUNT` (state name), `RELAY  /  BREAKING DOOR` | `IT  /  HUNT`, `IT  /  BREAKING DOOR` (same separator) | 关卡设计 |
| R1e | `FrontRooms3DGame.cs:3625`, the assist's distance | `RELAY  12 M` | `IT  12 M` | 关卡设计 |
| R2 | `FrontRoomsSettingsMenu.cs:312`, HAPTICS · GAMEPLAY | `Vibration for doors, glass, the Relay's lock-on and being caught.` | `Vibration for doors, glass, being seen and being caught.` (56). "Lock-on" is design jargon; the player feels it as being seen (the chime) | settings line |

Code identifiers (`Key.RelayReadout`, `SetRelayReadout`, PlayerPrefs keys, tooltips, logs) keep their names: only text the player can see changes.

## 2. Length: the phone shows explanations under the row, about 140 characters

| # | Row | Now (length) | Change to (length) |
|---|---|---|---|
| L1 | QUALITY, handheld | `Sets every detail below at once. BATTERY saves power and heat, BALANCED keeps the frame steady, QUALITY keeps the detail, ULTRA draws it all at full size. A change reads CUSTOM.` (177) | `Sets every detail at once. BATTERY saves power, BALANCED holds the frame, QUALITY keeps detail, ULTRA draws it all. A change reads CUSTOM.` (138) |
| L2 | RENDER SCALE | `Draws the picture at this share of the screen's width and height, then scales it up. Lower is smoother and softer; text and the HUD stay sharp.` (143) | `Draws the picture at this share of the screen, then scales it up. Lower is smoother and softer; text and the HUD stay sharp.` (124) |
| L3 | FRAME RATE, ProMotion | `Higher is smoother and uses more battery and heat. 40 FPS is a steady middle step on this display; iOS drops 120 in Low Power Mode or when hot.` (143) | `Higher is smoother but costs battery and heat. 40 FPS is a steady middle step here; iOS drops 120 in Low Power Mode or when hot.` (128) |

The desktop QUALITY explanation (158) opens in the side detail pane, not under the row, so it can stay.

## 3. Clarity

| # | Row | Now | Change to | Why |
|---|---|---|---|---|
| C1 | CAMERA MOTION | `How much shots, shakes and dips move the camera. …` | `How much close-ups, shakes and dips move the camera. OFF keeps the view still; everything still happens.` (104) | "Shots" reads as gunfire; the scripted camera moves are close-ups (the key, the unlock) |
| C2 | CAPTIONS | `Captions for the sounds that hunt you, with where each one comes from.` | `Captions for its steps and the other sounds that matter, with where each one comes from.` (88) | Sounds don't hunt; the caption list also holds doors, glass and the far stair slam (`[DISTANT DOOR SLAMS]`) |
| C3 | Desktop detail pane meta (`FrontRoomsDesktopSettingsView.cs:580`) | `FRAME COST     HIGH: THE BIGGEST LEVER` | `FRAME COST     HIGH: CHANGE THIS FIRST` | Says what to do with the fact; "lever" is a designer's word. Optional |

## 4. Signed as built (no change)

- Tabs `GRAPHICS` / `COMFORT` / `CONTROLS` / `ASSIST`; every option word (`BATTERY` … `ULTRA`, `CUSTOM`, `FOLLOW` / `IGNORE`, `FLOATING` / `FIXED`, `HOLD E` / `TAP E`, `HOLD USE` / `TAP USE`, `WHILE TOUCHING`, …).
- `REDUCE FLASHING`: "Lamp strobes become soft dips and dead tubes stop blinking. It reduces flashing; some bright changes remain." It promises no more than it does.
- The key and gesture rows, including `SLOW · UNHEARD` / "Keep the stick inside its ring: you walk slowly, and slow steps are not heard." (true while the creep is silent; `40` §4).
- `SPRINT` "Hold it while you move to run." describes a control; it is not advice (the never-RUN rule covers advice only).
- The sheet lines `TAP THE PICTURE TO SEE IT FULL SCREEN`, `PREVIEW  ·  TAP ANYWHERE TO RETURN`, `CLICK THE PICTURE OR PRESS SPACE TO SEE IT FULL SCREEN`, `CLICK, SPACE OR ESC TO RETURN TO SETTINGS`, `END RUN`, `QUIT TO TITLE`, `TRY AGAIN`, `RESTART`, `TAP TO START`.
- Real product and tech names in settings (`iPhone Duo`, `iOS Low Power Mode`, `FSR 1`) are fine: settings are out of the 1990 world.

## 5. Addendum 2026-10-29 20:1x: the tier joins the readout (Relay v2 V1)

Asked for by 关卡设计 (account A `local_91e132eb`). Red's C04 Q5c (2026-10-21) moved TIER off the always-on HUD and the caught card into the off-by-default readout; V1 built it (`FrontRooms3DGame.cs` f0c6ce55, in main).

| # | Where | Now | Verdict |
|---|---|---|---|
| T1 | `FrontRooms3DGame.cs:3979`, the readout's distance line (only while the assist is on and it is released; tier 1–5) | `IT  23 M  /  TIER 2` | **Signed as built.** On the IT line the tier reads as its level. The `  /  ` separator is the HUD's own. TIER stays the one name (LEVEL names floors). Three-digit distances fit (upper right, Overflow). |
| T2 | `FrontRoomsSettingsMenu.cs:326`, THREAT READOUT explanation (settings line) | `Shows what hunts you, its state and its distance, on the HUD. An assist; off by default.` (88) | Change to `Shows what hunts you, its state, its distance and its tier, on the HUD. The tier rises as you explore. An assist; off by default.` (129, under the phone's 140). The player meets TIER only here, so the row says what moves it. True to the redesign's §12 (1 + new cells ÷ 150, never falls); "explore" leaves out walking back. Label unchanged. |

## 6. The DISPLAY group (desktop), 2026-12-11

Asked by 总控 (B, `local_5f104a43`) for 设置菜单与画质预设's DISPLAY rows, in main since 20:42 (Red, 12-11 18:16:49, 总控's chat: 「同时目前应该分辨率上我也需要你在游戏里按照3A游戏去给不同的分辨率选择，画面比例选择等…」; spec `~/FrontRoomsInteractionWork/settings/research/display_group.md`). Signed in English and written in the nine languages here; localization lands the tables.

**English: every word signed as built; two explanations change** (the code's English must change too, because `T()` keys on it):

| Row | Built | Signed | Why |
|---|---|---|---|
| ASPECT RATIO | `The picture's shape. AUTO matches the screen; another shape adds black bars and keeps the height of the view.` | `The picture's shape. Wider shows more at the sides. In full screen, a shape other than the screen's adds black bars.` | WINDOWED with another shape makes the window that shape, with no bars, so "adds black bars" was only true in full screen. "Keeps the height of the view" is said the way the player sees it. AUTO needs no words: its note shows the screen's own shape (`16:10`) |
| RESOLUTION | `The pixels the game sends to the screen. Below the screen's own size the whole picture, text included, is scaled up and softer; RENDER RESOLUTION is the sharp way to gain frames.` (180) | `The pixels sent to the screen. Below its own size everything, text too, is scaled up and softer; for more frames, use RENDER RESOLUTION.` (136) | Same facts; at 180 characters German and Russian ran to three lines |

MONITOR, WINDOW MODE and APPLY DISPLAY's explanations are signed as built (`WINDOWED is a window you can move and resize` is true: `resizableWindow: 1`).

**One key, two places.** `DISPLAY` is already the note under VSYNC on the frame-rate row (`DesktopRateNotes`) and now also the group's header; `T()` has no context keys, so one translation serves both. The existing rows are nouns for "the screen" and read well as a header, so they stay, with one change: **zh-Hans `DISPLAY` 显示器 → 屏幕**, so that `MONITOR` can be 显示器 (the word Chinese players expect for choosing a monitor) and the header and the row no longer read the same. 屏幕 also matches zh-Hant 螢幕. In every language `MONITOR` differs from `DISPLAY`.

**Words** (`RESOLUTION`, `AUTO` and `FIXED` keep their rows):

| English | de | es | fr | pt-BR | ru | zh-Hans | zh-Hant | ja | ko |
|---|---|---|---|---|---|---|---|---|---|
| `DISPLAY` | DISPLAY | PANTALLA | ÉCRAN | TELA | ЭКРАН | 屏幕 | 螢幕 | 画面 | 화면 |
| `MONITOR` | MONITOR | MONITOR | MONITEUR | MONITOR | МОНИТОР | 显示器 | 顯示器 | モニター | 모니터 |
| `WINDOW MODE` | FENSTERMODUS | MODO DE VENTANA | MODE D'AFFICHAGE | MODO DE TELA | РЕЖИМ ЭКРАНА | 显示模式 | 顯示模式 | 表示モード | 화면 모드 |
| `FULL SCREEN` | VOLLBILD | PANTALLA COMPLETA | PLEIN ÉCRAN | TELA CHEIA | ПОЛНЫЙ ЭКРАН | 全屏 | 全螢幕 | フルスクリーン | 전체 화면 |
| `WINDOWED` | FENSTER | VENTANA | FENÊTRÉ | JANELA | В ОКНЕ | 窗口 | 視窗 | ウィンドウ | 창 모드 |
| `EDGE TO EDGE` | RANDLOS | SIN BORDES | BORD À BORD | SEM BORDAS | БЕЗ РАМОК | 铺满屏幕 | 填滿螢幕 | 画面全体 | 화면 가득 |
| `MOVABLE` | VERSCHIEBBAR | MOVIBLE | DÉPLAÇABLE | MÓVEL | ПОДВИЖНОЕ | 可移动 | 可移動 | 移動可能 | 이동 가능 |
| `ASPECT RATIO` | SEITENVERHÄLTNIS | RELACIÓN DE ASPECTO | FORMAT D'IMAGE | PROPORÇÃO | СООТНОШЕНИЕ СТОРОН | 画面比例 | 畫面比例 | アスペクト比 | 화면 비율 |
| `NATIVE` | NATIV | NATIVA | NATIVE | NATIVA | РОДНОЕ | 原生 | 原生 | ネイティブ | 네이티브 |
| `APPLY DISPLAY` | DISPLAY ÜBERNEHMEN | APLICAR CAMBIOS | APPLIQUER L'AFFICHAGE | APLICAR MUDANÇAS | ПРИМЕНИТЬ НАСТРОЙКИ | 应用显示设置 | 套用顯示設定 | 画面設定を適用 | 화면 설정 적용 |
| `APPLY` | ÜBERNEHMEN | APLICAR | APPLIQUER | APLICAR | ПРИМЕНИТЬ | 应用 | 套用 | 適用 | 적용 |
| `APPLYING` | WIRD ÜBERNOMMEN | APLICANDO | EN COURS | APLICANDO | ПРИМЕНЕНИЕ | 正在应用 | 正在套用 | 適用中 | 적용 중 |
| `KEEP THIS DISPLAY?` | DISPLAY BEHALTEN? | ¿MANTENER LOS CAMBIOS? | GARDER CET AFFICHAGE ? | MANTER AS MUDANÇAS? | ОСТАВИТЬ НАСТРОЙКИ? | 保留此显示设置？ | 保留此顯示設定？ | この画面設定を維持する？ | 이 화면 설정을 유지할까요? |
| `KEEP` | BEHALTEN | MANTENER | GARDER | MANTER | ОСТАВИТЬ | 保留 | 保留 | 維持 | 유지 |
| `REVERT` | RÜCKGÄNGIG | REVERTIR | RÉTABLIR | REVERTER | ОТМЕНИТЬ | 还原 | 還原 | 元に戻す | 되돌리기 |
| `GOES BACK IN {0} S` | RÜCKGÄNGIG IN {0} S | SE REVIERTE EN {0} S | RETOUR DANS {0} S | VOLTA EM {0} S | ОТМЕНА ЧЕРЕЗ {0} С | {0} 秒后还原 | {0} 秒後還原 | {0}秒後に戻る | {0}초 후 되돌림 |
| `RENDER RESOLUTION` | RENDERAUFLÖSUNG | RESOLUCIÓN DE RENDER | RÉSOLUTION DE RENDU | RESOLUÇÃO DE RENDER | РАЗРЕШЕНИЕ РЕНДЕРА | 渲染分辨率 | 渲染解析度 | レンダー解像度 | 렌더 해상도 |

**Explanations:**

**MONITOR.** `The screen the game shows on.`

- de: Der Bildschirm, auf dem das Spiel läuft.
- es: La pantalla en la que se ve el juego.
- fr: L'écran sur lequel le jeu s'affiche.
- pt-BR: A tela em que o jogo aparece.
- ru: Экран, на котором идёт игра.
- zh-Hans: 游戏显示在哪台显示器上。
- zh-Hant: 遊戲顯示在哪台顯示器上。
- ja: ゲームを表示するモニターです。
- ko: 게임을 표시할 모니터입니다.

**WINDOW MODE.** `FULL SCREEN fills the screen edge to edge. WINDOWED is a window you can move and resize.`

- de: VOLLBILD füllt den Bildschirm randlos. FENSTER ist ein Fenster, das du verschieben und in der Größe ändern kannst.
- es: PANTALLA COMPLETA ocupa la pantalla de borde a borde. VENTANA es una ventana que puedes mover y redimensionar.
- fr: PLEIN ÉCRAN remplit l'écran bord à bord. FENÊTRÉ est une fenêtre que vous pouvez déplacer et redimensionner.
- pt-BR: TELA CHEIA preenche a tela de ponta a ponta. JANELA é uma janela que você pode mover e redimensionar.
- ru: ПОЛНЫЙ ЭКРАН занимает экран от края до края. В ОКНЕ — окно, которое можно двигать и менять в размере.
- zh-Hans: 全屏：铺满整个屏幕。窗口：可以移动、调整大小的窗口。
- zh-Hant: 全螢幕：填滿整個螢幕。視窗：可以移動、調整大小的視窗。
- ja: フルスクリーンは画面全体に表示します。ウィンドウは移動やサイズ変更ができます。
- ko: 전체 화면은 화면을 가득 채웁니다. 창 모드는 옮기고 크기를 바꿀 수 있는 창입니다.

**ASPECT RATIO.** `The picture's shape. Wider shows more at the sides. In full screen, a shape other than the screen's adds black bars.`

- de: Die Form des Bildes. Breiter zeigt mehr an den Seiten. Im Vollbild sorgt eine abweichende Form für schwarze Balken.
- es: La forma de la imagen. Cuanto más ancha, más se ve a los lados. A pantalla completa, una forma distinta añade barras negras.
- fr: La forme de l'image. Plus elle est large, plus on voit sur les côtés. En plein écran, une autre forme ajoute des bandes noires.
- pt-BR: O formato da imagem. Quanto mais larga, mais se vê nas laterais. Em tela cheia, outro formato adiciona barras pretas.
- ru: Форма картинки. Чем шире, тем больше видно по бокам. В полноэкранном режиме другая форма даёт чёрные полосы.
- zh-Hans: 画面的形状。越宽，两侧看到的越多。全屏时，与屏幕不同的比例会出现黑边。
- zh-Hant: 畫面的形狀。越寬，兩側看到的越多。全螢幕時，與螢幕不同的比例會出現黑邊。
- ja: 画面の形です。横長ほど左右が広く見えます。フルスクリーンで画面と違う比率にすると黒い帯が入ります。
- ko: 화면의 모양입니다. 넓을수록 양옆이 더 보입니다. 전체 화면에서 화면과 다른 비율을 고르면 검은 띠가 생깁니다.

**RESOLUTION.** `The pixels sent to the screen. Below its own size everything, text too, is scaled up and softer; for more frames, use RENDER RESOLUTION.`

- de: Die Pixel, die der Bildschirm bekommt. Unter seiner eigenen Größe wird alles, auch Text, hochskaliert und unschärfer; für mehr FPS nimm RENDERAUFLÖSUNG.
- es: Los píxeles que se envían a la pantalla. Por debajo de su tamaño todo se amplía y pierde nitidez, también el texto; para más FPS, usa RESOLUCIÓN DE RENDER.
- fr: Les pixels envoyés à l'écran. En dessous de sa taille, tout est agrandi et moins net, texte compris ; pour plus de FPS, utilisez RÉSOLUTION DE RENDU.
- pt-BR: Os pixels enviados à tela. Abaixo do tamanho dela, tudo é ampliado e perde nitidez, inclusive o texto; para mais FPS, use RESOLUÇÃO DE RENDER.
- ru: Пиксели для экрана. Ниже родного разрешения всё растягивается и теряет чёткость, даже текст; чтобы поднять FPS, используйте РАЗРЕШЕНИЕ РЕНДЕРА.
- zh-Hans: 发送到屏幕的像素。低于屏幕自身尺寸时，整个画面（包括文字）都会被放大、变模糊；想提高帧率，请改用渲染分辨率。
- zh-Hant: 傳送到螢幕的像素。低於螢幕本身尺寸時，整個畫面（包括文字）都會被放大、變模糊；想提高幀率，請改用渲染解析度。
- ja: 画面に送るピクセル数です。画面本来のサイズより低いと、文字も含めて全体が拡大されてぼやけます。フレームレートを上げるならレンダー解像度を使ってください。
- ko: 화면으로 보내는 픽셀 수입니다. 화면 원래 크기보다 낮으면 글자를 포함해 전체가 확대되어 흐려집니다. 프레임을 높이려면 렌더 해상도를 쓰세요.

**APPLY DISPLAY.** `Display changes wait here until you apply them. Then you have 20 seconds to keep them, or they go back.`

- de: Display-Änderungen warten hier, bis du sie übernimmst. Dann hast du 20 Sekunden, sie zu behalten, sonst werden sie rückgängig gemacht.
- es: Los cambios de pantalla esperan aquí hasta que los apliques. Luego tienes 20 segundos para mantenerlos; si no, se revierten.
- fr: Les changements d'écran attendent ici que vous les appliquiez. Vous avez ensuite 20 secondes pour les garder, sinon ils sont annulés.
- pt-BR: As mudanças de tela esperam aqui até você aplicá-las. Depois você tem 20 segundos para mantê-las, ou elas voltam.
- ru: Изменения экрана ждут здесь, пока вы их не примените. Затем у вас 20 секунд, чтобы их оставить, иначе они отменятся.
- zh-Hans: 显示设置的改动先停在这里，应用后才生效。之后有 20 秒确认保留，否则自动还原。
- zh-Hant: 顯示設定的變更先停在這裡，套用後才生效。之後有 20 秒確認保留，否則自動還原。
- ja: 画面設定の変更は、適用するまでここで待機します。適用後20秒以内に維持しないと元に戻ります。
- ko: 화면 설정 변경은 적용할 때까지 여기서 기다립니다. 적용 후 20초 안에 유지하지 않으면 되돌아갑니다.
**Notes on choices:**
- REVERT never reuses a word already on another button. German ZURÜCK is BACK and ZURÜCKSETZEN is RESET, so REVERT is RÜCKGÄNGIG ("undo"). Russian ВЕРНУТЬ already starts BACK TO DEFAULT (ВЕРНУТЬ ПО УМОЛЧАНИЮ), so REVERT is ОТМЕНИТЬ, the word Windows uses in its own keep-display dialog.
- Each language uses one verb for REVERT, the countdown and the APPLY DISPLAY explanation: de RÜCKGÄNGIG, ru ОТМЕНИТЬ / ОТМЕНА / отменятся, zh 还原 / 還原, ja 元に戻す / 戻る, ko 되돌리기 / 되돌림. `{0}` keeps its place for the figure space the code puts before one digit; ja writes `{0}秒` without a space, as its table writes `{0}`, zh keeps its tables' `{0} 秒`.
- ja KEEP is 維持 (Windows' word in the same dialog), and the question is plain (`この画面設定を維持する？`, like `このランを終える？`).
- "Softer" is said as "less sharp" (de unschärfer, es / pt-BR pierde / perde nitidez, fr moins net, ru теряет чёткость, zh 变模糊 / 變模糊, ja ぼやけます, ko 흐려집니다): word for word, "softer" reads as smoother, a good thing, in several of them.
- "For more frames" says FPS where the tables already do (de, es, fr, pt-BR, ru); zh 帧率 / 幀率, ja フレームレート, ko 프레임.
- `NATIVE` now qualifies only RESOLUTION, so it takes resolution's gender: es / pt-BR NATIVA, fr NATIVE, ru РОДНОЕ (разрешение), de NATIV. ru's RESOLUTION explanation says "ниже родного разрешения", the same word as the note.
- Questions follow each table's habit: fr `GARDER CET AFFICHAGE ?` (space before ?), zh full-width ？, ko `…할까요?`.
- Forms of address follow the tables: de du, fr vous, es tú, pt-BR você, ru вы.
- `APPLY DISPLAY` is said as "apply the changes / display settings" where "apply the screen" would read oddly (es APLICAR CAMBIOS, pt-BR APLICAR MUDANÇAS, ru ПРИМЕНИТЬ НАСТРОЙКИ, fr APPLIQUER L'AFFICHAGE).

**Fit, all ten languages.** Measured with the game's own faces and the sheet's own rule (`FrontRoomsDesktopSettingsView.BuildSecondLine`, `ControlWidth`, `FrontRoomsLanguage.Measure`): the sentence is Source Serif 4 18 (CJK: Noto Serif 18) in the room left of the control and its notes, two lines at most by design. Labels Bayon 20 / Oswald Bold 17 / Noto Sans Bold 18; notes Plex Mono 12 (CJK Noto Sans 16).
- At the 16:9 and 16:10 list widths (1026 and 1005 units) **every explanation fits in two lines in every language**. ASPECT RATIO's five mono cells (412 units) leave the least room, which is why its sentence is the shortest.
- At 794 units (a 5:4 monitor) ASPECT RATIO and RESOLUTION take a third line in most languages, as in English, and ASPECT RATIO a fourth in es, fr, pt-BR and ru; the row grows and nothing is cut.
- Script and words: `~/FrontRoomsNarrativeWork/settings/display_fit.py` and `display_words.json`; the rows as a table to land: `~/FrontRoomsNarrativeWork/settings/display_rows.tsv` (English, language, signed; 198 rows).

## 7. STP, the display prompt bar, and localization's UNSIGNED rows (2026-12-11)

On 总控's 12-11 ask: the next TestFlight build also goes to App Review.
- **STP** (设置菜单 11-04 13:2x; inert until STP is live): the UPSCALING explanation and the `STP` note are signed as built, in English and the nine languages. One fix: ru gets a dash in both UPSCALING rows (FSR 1 and STP): `МЯГКО — это простое плавное растяжение`.
- **The display question's prompt bar** (localization 21:1x: `{0}  APPLY`, `{0}  KEEP`, `{0}  REVERT`, built from §6's cells): signed. The bar uses the cell's word.
- **Localization's UNSIGNED rows:** 12-09 steps 1–2 and 12-11 steps 7–13, 212 English keys, about 1,370 rows in nine tables. Among them: BACKWARD, the K6 key and pad names, the LOOK group, the run / slow-walk toggles, the pad settings, the reception's lines and TR5's alarm log. Each was read once in every language, against the English, the tables' own terms, the house rules and L3. **Signed, with 63 corrections** in `~/FrontRoomsNarrativeWork/rows/signoff_corrections.tsv` (English, language, live draft, signed words, reason). The rest are signed as drafted.
  - **Key names.** L3's "named keys follow the language" had been applied unevenly:
    - de ENTER → EINGABE (de SHIFT stays: UMSCHALT would clash with UMSCHALTEN, the TOGGLE word);
    - fr SHIFT → MAJ;
    - es SHIFT → MAYÚS, ENTER → INTRO, OPTION → OPCIÓN;
    - the pad's CREATE → ERSTELLEN / CRÉER;
    - the older rows naming these keys follow (SPACE OR ENTER, RIGHT SHIFT);
    - ru keeps ENTER, as its keycaps print it.
  - **Register:** fr's TURN YOUR HEAD rows now say vous like the rest of the table. The es and ko HUD prompts take the HUD's form of address (LEE, 읽으세요); the signs keep theirs.
  - **Truth and terms:**
    - zh DOOR KEY 大门 → 大厅: 大门 is the building's main entrance, locked after hours, and this key opens the lobby doors. The slot face needs a re-bake.
    - zh-Hant numeric keypad: 數字鍵盤.
    - ja seconds are 秒 (80°/秒, +0.35 秒; L3).
    - ja UNHEARD uses one word, 聞こえない, because 聞かれない also reads "not asked".
    - TR5: fr NOUVEAU BÂTIMENT, ru УДАР ДВЕРЬЮ, zh 被门板击中 (the log voice), zh-Hant 打破.
    - The ru W1 legend rows are printed on the plan: they change with a re-bake.
  - **Kept against a reviewer:**
    - ko DOOR SLAMMED keeps 쾅: 문을 쾅 닫다 is the idiom, and it ties the line to the caption.
    - de UNLOCK AT TERMINAL keeps ENTSPERREN, the terminal's own verb (the cabinet is unlocked from the terminal, not with a key).
  - **Rows never marked UNSIGNED.** Thirteen rows of 12-04 / 12-05 (PUT AWAY, PHONE HINTS, VOLUMETRIC LIGHT, A78's touch rows) are signed. Their corrections are in the same file:
    - ja しまう for putting the phone away;
    - de angehoben;
    - the phone's body is Gehäuse / coque / carcasa / carcaça;
    - es GUARDAR.
- **Held rows** (localization 01:4x, `held_table_fixes.tsv`): words for all 11, in `~/FrontRoomsNarrativeWork/rows/held_rows_words.tsv`. A baked row changes together with its re-bake.
  - zh-Hant ALARM WILL SOUND: kept.
  - zh-Hant 值班 D.K.
  - DOOR KEY: 大厅钥匙 / 大廳鑰匙.
  - ja 照明不点灯, ko 전등 나감 (the lamps failed).
  - de AUSGANG ÜBER DIE TREPPE, and VERSCHLOSSEN.
  - es SUPERVIVENCIA, SOFÁS 3 PIEZAS.
  - pt-BR PERSONALIZADO (fits: 设置菜单 measured 114 px in a 147 px cell on desktop, the touch row 373 of about 577 pt), NÃO REENTRE: the exit-door plate's verdict, like NÃO ENTRE / NÃO FUME on Brazilian signs. SEM REENTRADA ran 28 mm over the plate at the 1-inch cap (信息设计 22:0x); the house order takes a shorter signed word before a smaller size.
- **Step 14's eight rows** (localization 22:1x; 交互设计 landed them 17:53 and 17:56: CONTROLLER VIBRATION, VIBRATION STRENGTH, their two sentences, the phone's STRENGTH and its sentence, the PHONE key-map notes HOLD · UP IF HELD and TOGGLE · STAYS UP). The English is signed as built. The nine languages are signed as drafted, with two fixes to the HOLD note, which must set it apart from TOGGLE (up only while held): es `MANTENER · ARRIBA SI MANTIENES` (AL PULSAR fits TOGGLE too), ru `ДЕРЖАТЬ · ПОКА ДЕРЖИТЕ` (жать is colloquial). If the key map has no room for the two extra letters, the fallbacks are es `MANTENER · MIENTRAS PULSAS` (one letter shorter than the old draft, still 'only while held') and ru the old draft `ДЕРЖАТЬ · ПОКА ЖМЁТЕ`. The phone-strength sentence's translations say "device", which keeps it apart from the in-game phone.
