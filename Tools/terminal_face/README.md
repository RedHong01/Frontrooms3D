# Terminal face (C20): FR816 C20

The office terminal's 8 x 16 bitmap face, drawn by 平面视觉 (Red 2026-10-30, C20 = 1). Spec: `Documentation/research/computer_ui/45_c20_face.md` (envelope: `41_c19_period_interaction.md` §6).

- `face_c20.py`: every glyph as text art, the two block alphabets, the atlas writer and the metric / coverage check.
- Rebuild: `/usr/bin/python3 Tools/terminal_face/face_c20.py <out_dir>`, then copy `<out_dir>/TerminalFace.png` over `Assets/Resources/Terminal/TerminalFace.png` (keep its `.meta`: readable, point, uncompressed, no mips). Write `<out_dir>` outside the project.
- Previews (tube simulation, specimen, the comparison sheet) live outside the repo in `~/FrontRoomsVisualWork/c20_face/` (`preview.py`, `compare.py`).

## Language faces (W18, 2026-11-03)

- `face_lang.py`: C20 plus the code page's letters, drawn in C20's hand: CP850 for de, fr, es, pt-BR and CP866 for ru (`research/localization/WORLD_TYPE.md` §3b), with each language's big-type bands.
- Rebuild: `/usr/bin/python3 Tools/terminal_face/face_lang.py <out_dir>`, then copy `<out_dir>/<code>.png` and `<code>.json` over `Assets/Resources/Terminal/Faces/` (keep their `.meta`: the PNG as `TerminalFace.png`'s, readable, point, uncompressed, no mips). `FrontRoomsTerminalFace.LanguageFolder` reads them.
- `face_cjk.py`: the full-width faces for zh-Hans, zh-Hant, ja and ko (`WORLD_TYPE.md` §3b), cut to the characters of `Assets/Resources/WorldText/<code>/Terminal/Content/*.json` and the weekday words `FrontRoomsTerminalContent.cs` fills in, all read live. zh-Hans and zh-Hant are GNU Unifont 16, ja Shinonome 16 gothic, ko Neo둥근모 16; anything a face lacks comes from Unifont. A 16 × 16 glyph takes two slots; the glyphs stand on a 15-row body (rows 0–14), so a line does not touch the next on the terminal's 16-dot line. Big type is Fusion Pixel 12 and 10 px as `halfblock` bands. The rules are in its docstring.
- Rebuild after any change to those content sets: `/usr/local/bin/python3 -I Tools/terminal_face/face_cjk.py <out_dir>`, then copy `<out_dir>/<code>.png` and `<code>.json` over `Assets/Resources/Terminal/Faces/`. It needs Python 3.11 or later with fontTools (it takes the localization line's wheel when Python has none) and the fonts, which stay outside the repo (`~/FrontRoomsVisualWork/iconography/fonts_world/`, `~/Library/Fonts/Fusion-Pixel-Font/`). The run must end with `problems: 0`; it lists a word too long for its line, a character with no glyph, or a half-width character C20 does not draw.
- A new language PNG takes `de.png.meta`'s importer settings under its own guid (readable, point, uncompressed, no mips, no power-of-two scaling) before Unity imports it. With Unity's default import the atlas is not readable, and since the json alone switches the terminals to the language, every full-width character prints as `?`.
- Proof pages, the outline check and the review sheets live outside the repo in `~/FrontRoomsVisualWork/iconography/terminal_faces/` (`proof_cjk.py`, `verify_cjk.py`, `sheet_cjk.py`; its `README.md`).
