# C10 W1 warning lamps: lamp-look check after the 10-22 fix (analysis)

游戏视觉 workflow, analysis stage, 2026-10-22 10:0x–10:3x (session local_5656cffd), **corrected 10:5x after the verify stage** (see "Verify-stage corrections" below). It replaces the 08:43 report on the pre-fix build, which now sits in `prefix_1f631b10/analysis_prefix/` with its `10_*` data and images.

**Input.** The recapture on current main, 20 sequences at 60 fps, 1920 × 1080, through the game camera and post, seed 516574485:
- run 2 `p11_full` (09:15–09:29): natural spots, 8 sequences;
- run 3 `p13_pinned_ctl` (09:38–09:58): the pre-fix viewpoints pinned (`*Pre`), plus the same views with no warning (`*PreCtl`), 12 sequences.

**Code checked in main (read-only, sha1 re-checked 10:5x):**
- `FrontRoomsWarnLamps.cs` b11d8f93 (committed in 18acaa16, 09:48), `FrontRooms3DGame.cs` 88c93b09, `FrontRoomsMapWorld.cs` 7ef0ca45, `FrontRoomsMapHunter.cs` fb2fe3dd;
- `MAP_GENERATION.md` 47cc5b54, `FrontRoomsMapInteractionTests.cs` d9b51f23;
- `FrontRoomsExitSign.cs` 4848e486, `FrontRoomsPhosphor.cs` 257086e7, `FrontRoomsPlacardGlow.cs` c03448c9.

Nothing lamp-related has landed since 09:11 (LANDINGS.md read 10:05 and 10:5x).

**Load.** Both captures and this analysis ran UNDER LOAD: 1-minute load 41–248 during the captures, 33–121 during the analysis and the correction. Nothing below depends on wall time. Every capture frame advanced the game by 1/60 s (measured steps 0.0166–0.0167 s in all 20 logs), so every rate and envelope is on the game clock. No Unity job ran in the analysis or the correction.

## After-fix verdict (for the Alpha snapshot)

**W1 as it is in main is safe to ship in the Alpha. Photosafety: PASS.**
- The Failing-lamp snap that failed Reduce Flashing is **FIXED**: the step at the first dip and at the stage-0 return is now 0.011 or less, in all three rooms, RF off and on (it was 0.36–0.96).
- The lamps W1 dips peak at 2 flashes/s with RF off (the design target) and 1 with RF on.
- **By area a W1 dip is a WCAG general flash**, but never more than 2 a second: up to 35 % of a 10° field changes at once (L0 natural), 1.0 flash/s in the 10° field and 2.0 in the stricter 1/4 field. No W1 dip makes a screen-wide flash. The limit is 3.

**Pre-existing, not W1, and more urgent than this report first said:** a Stutter lamp lights a whole wall. In the Office natural view, Stutter 277,209 makes more than 3 flashes/s over 37 % of a 1/4 field (38 % at full resolution) and 21 % of a 10° field (21.5 % at full resolution). That fails the 1/4-field test and passes WCAG's 10° test by only 3.5 points. No W1 dip falls in that second, the Office no-warning control flickers the same way (20 % of a 1/4 field), and Stutter lamps flicker like this in every build. The fix is M2 (§9.5 ambient limiter), first in line after the Alpha.

What is still open for W1 is look and consistency, not safety, and it does not block the snapshot:
- the lit lenses stay white while the room dims;
- the zone reflection and the bounce stay flat;
- the room's broken tubes keep flickering through a warning (their flicker predates W1).

All of these are the agreed after-Alpha items (M1–M4, V1–V2).

**Open call for Red (does not block W1):** the Office Stutter flicker above is in every build, with or without W1. If the Alpha should also pass the stricter 1/4-field test, M2 has to land before the snapshot. Recommended: ship as is, because the WCAG 10° test passes, and land M2 first after the Alpha.

| Old finding (08:43 report, WarnLamps 1f631b10) | Now (b11d8f93) | Evidence |
|---|---|---|
| **Photosafety FAIL with Reduce Flashing:** the held-Steady snap moved a Failing lamp +0.65…+0.69 in one frame at the first dip and −0.38…−0.67 at stage 0: one hard-stepped flash per episode | **FIXED.** Edge steps RF on: L0 +0.001 / −0.005, Office +0.009 / +0.007, Tall −0.001 / +0.011. The RF burst is one sag to ×0.70 lasting 1.10–1.13 s. Sags start ≥ 3.9 s apart (start to start), so the quiet time between two sags is ≥ 2.7 s | `images/10_failing_edges_before_after.png`, `10_failing_snap_frames.jpg`, `video/10_L0_rf1_before_after.mp4` |
| **Failing lamps at 2.5 (L0) and 3.0 (Office) flashes/s with RF off** (snap + dips + the lamp's own fall) | **FIXED.** Stutter/Failing lamps take 0 dips (0 `LampDipped` in 14 W1 sequences, against 12–91 pre-fix) and 0 mode changes. Their counts equal the no-warning control. The lamps W1 dips peak at 2.0/s RF off, 1.0 RF on | `images/10_photosafety.png` |
| **Pops / an all-clear:** a Failing lamp went to full at the first dip and dropped back on the stage-0 frame (Office 0.98 → 0.02) | **FIXED.** Edge steps RF off: L0 +0.008 / −0.002, Office −0.003 / +0.004, Tall −0.003 / −0.010. The largest one-frame step of a dipping lamp is 0.104 (the 0.10 s attack). Every lamp ends at its base level and mode, with 0 overrides | `images/10_failing_edges_before_after.png`, `video/10_Office_rf0_before_after.mp4` |
| **Consistency FAIL:** the rendered lens stays white while the room dims | **OPEN** (V1, after the Alpha). Lens centre −0.7 to −6.6 % linear against LampLevel −39 to −45 %. Crops (L0 / Office / Tall): lens −7 / −18 / −5 %, surround −24 / −47 / −8 % | `images/10_lens_steady_vs_trough.jpg`, `10_follow.png` |
| Zone reflection and ambient bounce flat | **OPEN** (V2, after the Alpha). 0.50 / 0.45 through every dip | `images/10_follow.png` |
| Tall: a room-set Stutter lamp outside the burst set chattered at 9 flashes/s inside the warning | **Pre-existing, and now in every room:** no Stutter/Failing lamp is held any more. 5–11 flashes/s per Stutter lamp RF off inside warnings, 6–14 in the controls. A Stutter lamp lights a whole wall, so it is not a small-area flicker: Office natural > 3 flashes/s over 37 % of a 1/4 field and 21 % of a 10° field (limit 25 %), Office pinned 20 % / 11 % with and without a warning. §9.5 limiter = M2, first after the Alpha | `images/10_photosafety.png`, `10_ambient_through_warning.png` |
| Placard view: the Dead lamp's strike near a burst | **Pre-existing.** 2 strikes in this capture (4.43 s and 14.37 s, 2.0 s and 0.23 s from a burst). About 90 % of a 10° field, one isolated flash each (1.0/s, also when the second one ends on a W1 dip start at 14.65 s) | `images/10_placard_dead_blink.jpg` |
| Readability FLAG | **Still FLAG.** A little weaker where a broken tube is in view: the fix shrank the burst set (L0 6 → 4 live lamps, Office 8 → 5, Tall 28 → 21) | `images/10_readability.png` |
| Look FLAG (even V dips, white sources) | **Still FLAG.** The W1 constants did not change | `images/10_envelope_proposal.png`, `10_stage_rhythm.png` |
| Rules: not a radar, darkness never cover | **PASS, unchanged.** Depth, hold and gaps come from the run's RNG and the stage only. The hunter reads no lamp (0 hits for LampLevel / LampModeOf / intensity in `FrontRoomsMapHunter.cs`). A dip goes no lower than ×0.53 and lasts ≤ 0.47 s | code |

| # | Item | Verdict | One line |
|---|---|---|---|
| 1 | Photosafety | **PASS** (the snap: FAIL→FIXED) | W1 lamps ≤ 2.0 flashes/s RF off and 1.0 RF on. By area a dip is a general flash: ≤ 1.0/s in the 10° field (35 % of it in L0 natural), ≤ 2.0/s in the 1/4 field, 0 screen-wide. RF on: one sag per burst, no step, the 10° field never reaches 25 %. Above 2 is only ambient Stutter flicker, the same with no warning, and it exceeds 3/s over 37 % of a 1/4 field in Office natural (pre-existing, M2). |
| 2 | Readability | **FLAG** | Rooms dim 15–24 % linear (6–11 % Y′) from the natural spots. But where a broken tube is in view (L0 and Office pinned), a dip is no bigger than that tube's own flicker in the control. The lenses barely change, and stage 2 looks like stage 1. |
| 3 | Consistency | **FAIL** (visual side; not a blocker) | Light, lens emission value, walls, G14 glass and the placard glow follow LampLevel. The rendered lens and the zone reflection do not. EXIT signs: none on the map. Stutter/Failing lamps are left out as now specified, so their flicker shows through. |
| 4 | Look | **FLAG** | Not a strobe and not a UI pulse in timing. But the sources stay white, the dips are even metronomic Vs, and broken tubes ignore the brown-out, so it reads as the picture pumping, not 1990 ballasts sagging. |
| – | Rules | **PASS** | Not a radar; darkness is never cover. |

### Verify-stage corrections (applied 10:5x)

The verify stage re-measured the natural L0, Office, Tall and Placard sequences and the pinned views with their controls from the raw JPEGs and logs, with its own zigzag counter. It confirmed the ship verdict, the lamp counts, the edge steps, the readability medians, G14 and the placard. It corrected the following, now applied throughout:
1. **W1 dips are general flashes by area.** The first version said no W1 dip makes a 10° field flash; the old header of `10_photosafety.png` and VL331 said so too. Per pixel, the third dip of L0 natural's first burst puts 35 % of a 10° field in transition at once (1.0 flash/s), and a burst reaches 2.0/s in the 1/4 field. W1 also reaches 25 % of a 1/4 field in 8 other sequences (for example OfficePre_rf0 at its 15.567 s dip and Placard_rf0 at 14.65 s), not only in L0. Still ≤ 2/s, so PASS holds.
2. **The 64 × 60 px block method is retired.** It merged instants 0.1 s apart and ignored direction:
   - it undercounted fast flicker (Office_rf0: Stutter 277,209 at 22.55–23.55 s is > 3 flashes/s over 37 % of a 1/4 field, which the old table showed as 2.5, amber);
   - it overcounted same-direction instants (Office_rf1: two falls at 2.25 s and 2.37 s counted toward 1.5/s; it is 0.5).

   §1 now uses the verify stage's per-pixel method for every one of the 20 sequences and the 6 pre-fix ones.
3. **The frame-mean test cannot fire here.** Frame means are 0.045–0.110 linear, too low to swing by 0.10, so "0 frame-mean flashes" was no evidence and is dropped. The brightest 10 % (0.17–0.43) can swing and is kept.
4. **"One fixture each, so never a 10° or screen flash" was wrong.** A Stutter lamp lights a whole wall (item 2 above). Pre-existing and not W1, so the W1 verdict stands, but M2 is now marked as the first after-Alpha item.
5. **"Gaps ≥ 3.9 s" under RF was the start-to-start period.** The quiet time between two sags is ≥ 2.7 s (2.7–6.6 s; sags last 1.10–1.13 s).

### Message for 关卡设计 (exact)

> W1 lamp check on your 09:11 fix (WarnLamps b11d8f93, main 18acaa16): photosafety PASS, safe to ship in the Alpha, nothing to change on your side before it.
> FIXED: the one-frame Stutter/Failing snap at the first dip and at stage 0 (edge steps ≤ 0.011, were 0.36–0.96, RF off and on).
> FIXED: the Reduce Flashing hard step. RF is one ×0.70 sag per burst (1.1 s), sags ≥ 3.9 s apart start to start, ≥ 2.7 s quiet between them.
> FIXED: the extra flash on Failing lamps (the burst set peaks at 2.0 flashes/s RF off, 1.0 RF on) and the stage-0 all-clear (0 mode changes, every lamp back at base, 0 overrides).
> By area a dip is a WCAG general flash (35 % of a 10° field in L0), but ≤ 1.0/s in the 10° field and ≤ 2.0/s in a 1/4 field, so under the limit of 3.
> Pre-existing, not W1, more urgent than we said: a Stutter lamp lights a whole wall. In Office natural, Stutter 277,209 makes > 3 flashes/s over 37 % of a 1/4 field and 21 % of a 10° field (limit 25 %); the Office no-warning control flickers the same way.
> Still open, yours, after the Alpha as agreed (constants and table in report §4):
> - M2 first: the §9.5 ambient limiter (Stutter ≤ 3 flashes/s; RF ramps ≥ 0.5 s instead of one-frame steps of 0.30 Stutter / 0.17–0.21 Failing), plus no Dead strikes in the room set during an episode.
> - M1: crossfade the room's Failing lamps to Dim (0.42) and Stutter to Steady (≥ 0.3 s, ≥ 0.5 s RF) from the stage 0→1 entry, let them join the dips, restore 2–6 s after stage 0 over ≥ 1 s (burst set back to 6 / 8 / 28).
> - M3: DipAttack 0.10 → 0.05, DipHoldMin/Max 0.06/0.15 → 0.04/0.08, DipRelease 0.22 → 0.30 (exponential tail τ ≈ 0.09 s optional), depth first dip U(0.55, 0.62) then U(0.65, 0.75); keep DipSpacing 0.55.
> - M4: never wire SetMains to EXIT signs.
> - V1 hook: block.SetFloat("_FR_LampDip", level / max(baseLevel, 1e-3)) on the lens property block in both TickFixtures paths (1 when idle); the shader side is ours.
> Report: Frontrooms3D/Documentation/research/lamp_warn/10_lamp_look_check.md.

**Doc (系统设计, separately):** RELAY_PURSUIT_REDESIGN.md (bcdcef2b) §9.2's "Built on the landed layer" bullet still says the burst set is put to Steady from the first burst. That contradicts the Live-lamps bullet and b11d8f93.

## 1. Photosafety — PASS

**Method** (the verify stage's per-pixel method, run over all 26 sequences; `data/10_area_pixel.tsv`).
- **Flash rule:** WCAG 2.3.1 as in §9.5. A transition is a swing of ≥ 0.10 of full level between turning points, with the darker end < 0.80. A flash is a pair of opposing transitions, counted in every sliding 1 s window.
- **Levels measured:**
  1. the brightest 10 % of the frame (relative luminance, sRGB-decoded Rec.709). The frame mean (0.045–0.110 linear) cannot swing 0.10, so it is not a test here;
  2. per pixel, on a 480 × 270 linear-Y image (4 × 4 box mean), each pixel's own zigzag;
  3. **concurrent area:** a field flashes when ≥ 25 % of its pixels change within ±0.1 s. Each such instant gets its dominant direction, and only opposing instants pair up. Window stride 8 px;
  4. **flash density:** the share of a field whose pixels make ≥ 7 transitions (> 3 flashes) in one 1 s window. This catches fast flicker that the instants merge;
  5. each lamp's LampLevel (unchanged, verified);
  6. each lamp's rendered lens.
- **Fields:** the 1/3 × 1/3 screen (WCAG's 10° field at a standard distance), a stricter 1/4 × 1/4 (a large monitor up close), and the whole screen (ITU-R BT.1702).
- **Attribution:** an instant counts as W1 when it lies inside a dip (LampDipped −0.12 to +0.60 s RF off, to +1.30 s RF on). This counts ambient lamps that coincide with a dip as W1, so it errs against W1.

| Sequence | Brightest 10 % (flashes/1 s) | Field changing at once, worst (10° · 1/4) | Concurrent flashes/1 s, all (10° · 1/4 · screen) | of which inside W1 dips (10° · 1/4) | Share with > 3 flashes/1 s (10° · 1/4) | Burst-set lamps | Ambient Stutter/Failing (in the warning) | Worst lens on screen |
|---|---|---|---|---|---|---|---|---|
| L0_rf0 | 0 | 35 % · 55 % | 1.0 · 2.0 · 0 | 1.0 · 2.0 | 2 % · 3 % | 2.0 | 5.0 (273,199 Stutter) | 5.0 |
| L0_rf1 | 0 | 6 % · 10 % | 0 · 0 · 0 | 0 · 0 | 0 · 0 | 1.0 | 1.0 | 0 |
| Office_rf0 | 1.0 | 24 % · 41 % | 0 · **> 3** · 0 | 0 · 1.0 | **21 % · 37 %** (full res 21.5 · 38) | 2.0 | 9.0 (277,209 Stutter) | 9.0 |
| Office_rf1 | 0.5 | 15 % · 26 % | 0 · 0.5 · 0 | 0 · 0.5 | 0 · 0 | 1.0 | 1.0 (275,209 Failing) | 1.0 |
| Tall_rf0 | 0 | 19 % · 25 % | 0 · 0.5 · 0 | 0 · 0.5 | 1 % · 2 % | 2.0 | 8.0 (282,211 Stutter) | 8.0 |
| Tall_rf1 | 0 | 12 % · 18 % | 0 · 0 · 0 | 0 · 0 | 0 · 0 | 1.0 | 2.0 (281,213 Failing) | 1.0 |
| Placard_rf0 | 1.0 | 93 % · 98 % | 1.0 · 1.0 · 0 | 0.5 · 0.5 | 0 · 0 | 2.0 | – (Dead lamp, not logged) | – |
| Placard_rf1 | 0 | 0 % · 0 % | 0 · 0 · 0 | 0 · 0 | 0 · 0 | 1.0 | – | – |
| L0Pre_rf0 | 0 | 18 % · 30 % | 0 · 1.5 · 0 | 0 · 0.5 | 2 % · 5 % | 2.0 | 6.0 (276,202 Stutter) | 1.5 |
| L0Pre_rf1 | 0 | 16 % · 28 % | 0 · 1.0 · 0 | 0 · 1.0 | 0 · 0 | 1.0 | 2.0 (276,201 Failing) | 2.0 |
| OfficePre_rf0 | 0 | 22 % · 26 % | 0 · 1.0 · 0 | 0 · 1.0 | 11 % · 20 % | 2.0 | 10.0 (277,209 Stutter) | 11.0 |
| OfficePre_rf1 | 0 | 9 % · 14 % | 0 · 0 · 0 | 0 · 0 | 0 · 0 | 1.0 | 1.0 | 1.0 |
| TallPre_rf0 | 0 | 19 % · 25 % | 0 · 0.5 · 0 | 0 · 0.5 | 2 % · 3 % | 2.0 | 11.0 (285,215 Stutter) | 11.0 |
| TallPre_rf1 | 0 | 13 % · 18 % | 0 · 0 · 0 | 0 · 0 | 0 · 0 | 1.0 | 2.0 (281,213 Failing) | 1.0 |
| L0PreCtl_rf0 (no warning) | 0 | 17 % · 30 % | 0 · 1.0 · 0 | – | 4 % · 7 % | – | 6.0 (276,202 Stutter) | 1.5 |
| L0PreCtl_rf1 | 0 | 15 % · 27 % | 0 · 0.5 · 0 | – | 0 · 0 | – | 2.0 (276,201 Failing) | 2.0 |
| OfficePreCtl_rf0 | 0 | 14 % · 25 % | 0 · 0.5 · 0 | – | 11 % · 20 % | – | 14.0 (274,209 Stutter) | 14.0 |
| OfficePreCtl_rf1 | 0 | 2 % · 4 % | 0 · 0 · 0 | – | 0 · 0 | – | 1.5 (275,209 Failing) | 1.5 |
| TallPreCtl_rf0 | 0 | 4 % · 5 % | 0 · 0 · 0 | – | 2 % · 3 % | – | 11.0 (281,210 Stutter) | 11.0 |
| TallPreCtl_rf1 | 0 | 2 % · 3 % | 0 · 0 · 0 | – | 0 · 0 | – | 2.0 (281,213 Failing) | 2.0 |

Pre-fix, at the pinned viewpoints, the burst-set lamps reached 2.5 / 1.5 (L0 RF off / on), 2.5 / 1.5 (Office) and 2.0 / 1.5 (Tall). The 08:43 report's 3.0 for Office also counted the Failing lamp's own fall just before the snap. By area, pre-fix, the same method gives ≤ 1.0/s in any field and 0 % > 3 flashes in Office (the old Steady hold silenced the Stutter lamp during warnings).

**W1 itself.**
- **Count:** every lamp W1 dips peaks at exactly 2.0 flashes/s with RF off (dips 0.55 s apart, one flash each) and 1.0 with RF on: the design target, under the limit of 3. Dip starts per lamp ≤ 2 a second. A burst lasts ≤ 1.58 s, under §9.5's 5 s episode.
- **Area: a dip is a general flash, at ≤ 2 a second.** In L0 natural, the third dip of the first burst (LampDipped 2.33 s) puts 35 % of a 10° field in transition at once: 1.0 flash/s in the 10° field. Two dips 0.6 s apart (8.28–9.23 s) make 2.0/s in the 1/4 field. W1 reaches 25 % of a 1/4 field in 9 of 14 W1 sequences (L0, Office, Tall and Placard natural; L0, Office and Tall pinned), at 0.5–2.0/s, and of a 10° field in L0 natural and Placard. In Placard the second Dead-lamp strike ends on the 14.65 s dip start (1.0/s in total). 0 screen-wide flashes.
- **Frame level:** the brightest 10 % flashes 1.0/s in Office_rf0 (the in-view Failing lamp's return from a dropout at 1.75 s lands on the release of W1's second dip) and in Placard_rf0 (the Dead lamp's strikes), and 0.5/s in Office_rf1. The frame mean is not a test here (see Method).
- **Reduce Flashing:**
  - every dipping lamp makes one sag per burst to ×0.69–0.71 of its base, lasting 1.10–1.13 s. Sags start 3.9–7.8 s apart (start to start), so the quiet time between two sags is ≥ 2.7 s (2.7–6.6 s; `tools_v3/rf_quiet.py`);
  - the largest one-frame step of a dipping lamp is 0.044 (its own shimmer plus the slope; 0.032 in the control);
  - by area: the 10° field never reaches 25 % (worst 16 %); the 1/4 field does in Office_rf1 (26 %, 0.5/s) and L0Pre_rf1 (28 %, 1.0/s). That is one sag, one flash.

  The old FAIL was entirely the Stutter/Failing snap, and that is gone (`10_failing_edges_before_after.png`: pre-fix red against fixed black at both edges, all three rooms, RF off and on).

**Not W1 (pre-existing, inside warnings because they are everywhere):**
- **Stutter lamps, RF off:** one-frame 0.90–0.95 swings, 5–11 flashes/s per lamp inside warnings and 6–14 in the controls at the same views. **A Stutter lamp lights a whole wall**, so by area:
  - Office natural: Stutter 277,209 at 22.55–23.55 s, > 3 flashes/s over 37 % of a 1/4 field (38 % at full resolution, `W/lamp_warn_c10/verify_v2/office_rf0_stutter_check.jpg`) and 21 % (21.5 %) of a 10° field. It fails the 1/4-field test and passes WCAG's 10° test by 3.5 points. No dip falls in that second;
  - Office pinned (Stutter 274,209 and 277,209 in view): 20 % / 11 %, with a warning and in the no-warning control alike.
- **Failing lamps:** L0 pinned 1.5/s in a 1/4 field from Failing 276,201 at 15.4–16.4 s, not in a dip (control 1.0).
- **Under RF:** Stutter lamps still step 0.25–0.30 in one frame (1.0 ↔ 0.7) and Failing lamps 0.17–0.21. That is not the "soft dip" RF promises (same in the controls).
- **Placard view:** the Dead lamp over the door cell strikes for 0.2 s (frame mean +32 % Y′, about 90 % of a 10° field), once in stage 1 and once 0.23 s before a stage-2 burst. One isolated general flash each (1.0/s), which WCAG allows.
- All of this is §9.5's ambient limiter (M2). It is unchanged by W1 and in every build, and the Office case makes M2 the first after-Alpha item.

## 2. Readability — FLAG

Medians over a room's bursts (n = 3 per stage), RF off. Each drop is measured from the 0.5 s before the burst to its trough. The pinned rows add the pre-fix medians at the same viewpoint and the no-warning control's 95th-percentile drop on the same measure (`data/10_ctlnoise.tsv`), i.e. how much that view dims on its own. See `images/10_readability.png`, `10_follow.png`, `overview_steady_vs_trough.jpg`, `*_s1.jpg`, `*_s2.jpg` and `video/*.mp4`. The verify stage reproduced these medians from the raw JPEGs.

| Room · stage | LampLevel | Frame mean, linear | Frame mean, Y′ | Brightest 10 %, linear | Lens centre, linear |
|---|---|---|---|---|---|
| L0 natural · 1 | −45 % | −22 % | −10.8 % | −14 % | −1.3 % |
| L0 natural · 2 | −39 % | −19 % | −9.0 % | −12 % | −1.3 % |
| Office natural · 1 | −39 % | −24 % | −11.1 % | −23 % | −5.7 % |
| Office natural · 2 | −38 % | −18 % | −9.0 % | −12 % | −5.1 % |
| Tall natural · 1 | −41 % | −15 % | −6.1 % | −16 % | −3.6 % |
| Tall natural · 2 | −39 % | −16 % | −6.9 % | −16 % | −3.4 % |
| Placard (dead-lamp cell) · 1 | −40 % | −9 % | −4.4 % | −7 % | no lens on screen |
| Placard · 2 | −38 % | −14 % | −6.6 % | −12 % | no lens on screen |
| L0 pinned · 1 | −45 % | −11 % (pre-fix −14; control p95 10.0) | −5.5 % (pre-fix −6.7; control 3.9) | −11 % | −1.5 % |
| L0 pinned · 2 | −39 % | −8 % (pre-fix −13) | −3.7 % | −7 % | −1.6 % |
| Office pinned · 1 | −39 % | −14 % (pre-fix −21; control 11.1) | −6.6 % (pre-fix −10.0; control 5.8) | −14 % | −6.6 % |
| Office pinned · 2 | −38 % | −13 % (pre-fix −20) | −5.9 % | −13 % | −5.9 % |
| Tall pinned · 1 | −41 % | −15 % (pre-fix −19; control 3.0) | −6.2 % (pre-fix −8.2; control 1.3) | −14 % | −0.7 % |
| Tall pinned · 2 | −39 % | −17 % (pre-fix −18) | −6.9 % | −16 % | −0.7 % |

With RF on (one ×0.70 sag), frame mean, linear:
- natural: L0 −14 %, Office −16 %, Tall −11 %, Placard −9 %;
- pinned: L0 −5 % (control 6.6), Office −10 % (3.6), Tall −11 % (1.6).

**At a glance.**
- **Natural spots:** a 15–24 % linear (6–11 % Y′) whole-room dimming over 0.1 s reads in every lit room type. The dead-lamp cell (−4 to −7 % Y′) is subtle.
- **Smaller than before at the same viewpoints:**

  | Room (pinned) | Frame mean, linear, pre-fix → now |
  |---|---|
  | L0 | −14 → −11 % |
  | Office | −21 → −14 % |
  | Tall | −19 → −15 % |

  The hotfix took the Stutter/Failing lamps out of the burst set, and they used to dip too.
- **Lost in the noise where a broken tube is in view:** in the L0 and Office pinned views, a stage-1 dip is only 1.1–1.3 × the view's own flicker (control p95). A stage-2 dip in L0 is below it (0.8 ×). So the room's failing tube makes dips of the same size all the time. What still separates W1 is the pattern: all the lit lamps together, 2–3 times, 0.55 s apart. A player who has not learned that may read it as more of the same flicker. Tall pinned (no broken tube in view) has a clear margin: 4.9–5.5 × its control.
- **Lens:** the troffer, which is what a player looks at to see whether the lights dipped, barely changes: lens centre −0.7 to −6.6 % linear. It reads as "the picture pumped" more than "the lights sagged" (§3).
- **Too strong:** none. The largest single trough is −31 % linear (Office natural, stage 1, where the Failing lamp's own dropout adds to it). The spec range for a frame-level target is 20–35 % linear.

**Stage 1 against stage 2.** The constants did not change (Monte Carlo, `images/10_stage_rhythm.png`).

| | Dips per burst | Start-to-start period | Seen in this capture |
|---|---|---|---|
| Stage 1 | 2–3 | 4.0–8.1 s, mean 6.1 s | 4.43–7.25 s |
| Stage 2 | 2 | 3.5–5.1 s, mean 4.3 s | 3.57–5.03 s |

- 70 % of stage-2 periods also fit a 2-dip stage-1 burst.
- **Not learnable from the lamps,** by design (v2: the lamps mean "near"; W2 steps mean stage 2).
- W2 is CLONE_ONLY until after the Alpha cut (LANDINGS 10:00), so **in the Alpha playtest stage 2 has no separate signal**. The playtest form should say so. It should also note that in rooms with broken tubes, the ambient flicker can be mistaken for a warning.

## 3. Consistency — FAIL (visual side, OPEN; not a blocker)

`images/10_follow.png` shows one stage-1 burst per room, with every reader divided by its own pre-burst value. `images/10_lens_steady_vs_trough.jpg` shows the lens against its surround, and `*_curves.png` the whole sequences.

| Reader | Reads | Through a dip (RF off) | Verdict |
|---|---|---|---|
| Light.intensity | baseIntensity × LampLevel × fade (map) | equal to the formula within 5e-4 for every dipping lamp, every frame, 20 sequences | PASS |
| Lens `_EmissionColor` (property block) | authored × max(0.04, LampLevel) | within 2e-4 | PASS |
| **Rendered lens** | the above through ACES and bloom | lens centre −1.3 / −5.7 / −3.6 % (natural L0 / Office / Tall), −1.5 / −6.6 / −0.7 % pinned, while LampLevel falls 39–45 % and the frame 11–24 %. Crops round the brightest troffer: lens −7 / −18 / −5 %, surround −24 / −47 / −8 % | **FAIL** (V1) |
| Zone reflection | the zone cube + LampModeOf at the player's cell | flat: 0.50 (0.45 Tall) through every dip | FLAG (V2) |
| Ambient trilight | constants (`FrontRoomsLook.ApplyAmbient`) | flat (not a lamp reader today) | FLAG (V2) |
| G14 RT glass | each lamp's `Light.intensity` | Tall natural: window region −25 % against the lamp-lit wall −34 % (RF on −19 / −24 %), r = 0.994 / 0.996 with LampLevel, ≤ 92 lamps, 12 189 glass px | PASS |
| EXIT sign | `SetMains` (no caller on the map) | 0 `FrontRoomsExitSign` in the map scene in all 20 sequences (only RoomStream rooms build them) | N/A (guard M4) |
| Placard glow (`FrontRoomsPlacardGlow` / `FrontRoomsPhosphor`) | the cell's and 4 neighbours' LampLevel | the glow cell is the Dead door lamp (never dips). Shown −3.3 % (stage 1) / −4.1 % (stage 2) RF off, −3.8 / −3.3 % RF on, as 2 neighbours dip. Slow, no pulse. The Dead lamp's own strikes push Ls to 0.33 (pre-existing) | PASS |
| Wallpaper print | the scene's lights (lit surface; the phosphor ink is not in main) | walls, middle third: −16 / −15 / −7 % linear (natural L0 / Office / Tall, stage 1), in step with the frame | PASS |
| EXAMINE look (`FrontRoomsInspectLook`) | LampLevel of the cell + neighbours (code) | not captured here | not measured |

- **Pops: none from W1.** The largest one-frame step of a dipping lamp is 0.104, which is the first frame of the 0.10 s attack (14 such frames in all 20 sequences, each on the frame its `LampDipped` fires or the next). Stutter/Failing lamps:
  - 0 dips and 0 mode changes in 14 W1 sequences (pre-fix: every one switched mode twice);
  - their steps at the burst edges are ≤ 0.011;
  - the large steps left in `10_failing_edges_before_after.png` (Office +0.75 s, L0 stage 0 +0.95 s) are the Failing lamps' own dropouts, the same size as in the controls (0.54–0.60).
- **Lamps left lit or dark after the episode: none.** On the last frame of all 20 sequences every lamp is at its base level and its starting mode, with 0 overrides.
- **Stutter/Failing "held Steady as specified":** the specification changed with the hotfix. They are now left out, like Dead and Off, and keep their own mode (MAP_GENERATION.md 47cc5b54, RELAY §9.2 "Live lamps"). Measured: that is exactly what they do.
  - The consequence is the one §9.2 had the hold for: ambient flicker shows through the warning (`10_ambient_through_warning.png`). Example: in L0 pinned, Stutter 276,202 chatters during the third dip of the first burst (2.0–2.4 s).
  - RELAY §9.2's "Built on the landed layer" bullet still describes the old Steady hold (for 系统设计).

## 4. Look: 1990 ballasts or a picture pulse? — FLAG

**Background** (general lighting engineering, not measured here; the research chat should source it if the art direction pursues it):
- 1990 US offices mostly ran T12 tubes on magnetic ballasts, and their output tracks supply voltage within a half cycle.
- A motor-start sag falls almost at once and recovers over tenths of a second, fast at first and then with a tail. The first hit is the deepest.
- The weakest tube on the circuit drops out first, and the room's bounce falls with the troffers.

**Against that:**
- **Good:** the dips are synchronous (±40 ms), never black (≥ ×0.53), ≤ 1.8 Hz and grouped 2–3 per burst with quiet gaps. Not a strobe, not a disco effect. The Reduce Flashing sag reads as a slow brown-out.
- **Wrong way round (unchanged):** the source stays white while the walls dim. This is the main reason it reads as a post or UI pulse. Fix: V1.
- **Too regular (unchanged):** a symmetric-looking linear V every 0.55 s, with depths drawn independently. Fix: M3.
- **New with the hotfix:** in a real sag the failing tube is the first to drop. Here broken tubes ignore the brown-out and keep their own sine-and-dropout or chatter, sometimes in the middle of a dip. That does not break the fiction (they are broken), but it weakens "the circuit sags". Fix: M1 (held Dim, then dipping with the rest).
- **Not needed:** a colour shift (marginal behind a prismatic lens) and a recovery flicker (a sag that does not extinguish the arc recovers smoothly). The ballast character belongs to the WarnBurst groan (sound).

**M3, the proposed envelope** (`images/10_envelope_proposal.png`; photosafety-neutral):

| Constant (`FrontRoomsWarnLamps`) | Now | Proposed |
|---|---|---|
| `DipAttack` | 0.10 | 0.05 |
| `DipHoldMin` / `DipHoldMax` | 0.06 / 0.15 | 0.04 / 0.08 |
| `DipRelease` | 0.22 linear | 0.30 with an exponential tail (τ ≈ 0.09 s) in `TickLampOverrides`, or 0.30 linear if the code change waits |
| Depth | U(0.55, 0.70) for every dip | first dip of a burst U(0.55, 0.62), later dips U(0.65, 0.75) |
| `DipSpacing` | 0.55 | 0.55 (keep: it is the photosafety constant) |

- A dip is then ≤ 0.43 s, so dips never merge, and a stage-1 burst is ≤ 1.61 s.
- The simulated burst keeps 6 transitions and ≤ 2 flashes/s; RF is untouched.
- Do not deepen the dips for the Alpha. After V1, V2 and M1, re-measure. Only if a broken-tube room still sits under its ambient p95 should DipDepthMin go toward §9.2's allowed 0.45.

## Proposed changes, owner by owner

**Nothing is needed before the Alpha** (see the open call for Red above). All of these are the agreed after-Alpha follow-ups. The numbers are updated to this recapture.

### 关卡设计 (map; their files)

- **M2 first: ambient limiter (§9.5) and hold scope.**
  - A Stutter lamp lights a whole wall: in Office natural it makes > 3 flashes/s over 37 % of a 1/4 field and 21 % of a 10° field (limit 25 %), with or without a warning. Stutter mode 1 runs at 5–14 flashes/s per lamp RF off in every build. The limiter should hold every Stutter lamp at ≤ 3 flashes/s (≤ 2 to match W1's target).
  - With RF on, Stutter steps 0.30 and Failing 0.17–0.21 in one frame. RF's ambient dip should ramp like the overrides (≥ 0.5 s).
  - During an episode, suppress Dead-mode strikes in the room set (the Placard view: about 90 % of a 10° field, 0.23 s before a burst).
- **M1: hold and rejoin, without a pop.** Fixes the item-2 shrinkage, item-3 show-through and item-4 "broken tubes ignore the sag".
  - From the stage 0 → 1 entry (0.3–1.0 s before the first burst), crossfade the room set's Failing lamps to Dim (0.42 ± 0.03) and its Stutter lamps to Steady: ≥ 0.3 s, ≥ 0.5 s with RF.
  - Once held, they join the burst set. Each dip is then one flash on them too, still ≤ 2/s.
  - Restore at a random 2–6 s after stage 0 with a ≥ 1.0 s crossfade, never on the stage-0 frame (RESTORE stays audio-only, Q3c).
  - Implement it as a per-fixture mode crossfade in `LampTick`, which also takes the pop out of every other `SetLampMode`.
  - Expected: burst set back to 6 / 8 / 28 at the old viewpoints, so the frame dip goes back to about −14 / −21 / −19 % linear, with no ambient flicker during the episode and 0 edge steps.
- **M3:** the envelope table in §4 (constants; the release shape optional).
- **M4:** never wire `SetMains` to EXIT signs. At ×0.55 a dip crosses the sign's 0.55 `TransferLevel`, giving a black gap and a DC transfer at every deep dip. The true EXIT stays LIT-locked.
- **V1 hook:** in both TickFixtures paths, `block.SetFloat("_FR_LampDip", level / max(baseLevel, 1e-3))` on the lens property block. It is 1 when idle, so it is bit-identical outside overrides.

### 游戏视觉 (visual; ours)

- **V1: make the lens dip** (`Assets/Resources/Rendering/FrontRoomsSurface.shader`, a82fe187; needs the map's V1 hook).
  - In the troffer lens path, emission × `pow(_FR_LampDip, k)`. Start at k = 2.5 and sweep 1.5–4 on a clone lookdev capture.
  - Calibrate so that the rendered lens loses ≥ 0.8 × (1 − dip) of its display-linear luminance, i.e. ≥ 36 % at ×0.55 (today −0.7 to −6.6 %). Bloom follows by itself.
  - Desktop first; WebGL decides separately.
- **V2: make the bounce follow its lamps** (`Assets/Scripts/Rendering/FrontRoomsLook.cs` `ApplyAmbient`, `Assets/Scripts/Rendering/FrontRoomsZoneReflection.cs`).
  - r = Σ wᵢ·LampLevel / Σ wᵢ·LampBaseLevel over the lamps within lightRadius of the camera, with wᵢ = fade / max(d², 4). r = 1 when idle.
  - Scale the ambient trilight and the zone reflection intensity by 1 − 0.8·(1 − r).
  - Keep `_FR_ZoneReflNominal` steady so that FrontRooms/Glass and G14 dip with the room.
  - It reads only LampLevel and LampBaseLevel (the F7 rule). Lamps near the Relay never dip, so r stays ≈ 1 there.
- **Targets after V1 + V2 (+ M1),** RF off, every lit room type:
  - frame mean 20–35 % linear (≥ 9 % Y′);
  - rendered lens ≥ 30 % linear;
  - ≥ 2 × the view's ambient p95.
- **Re-check after V1 + V2 with the per-pixel method** (`W/lamp_warn_c10/tools_v3/area3.py`, not the retired block method): V1 makes the lenses and V2 the whole room change together, so the share of a field changing at once will grow. W1 must stay ≤ 2/s in the 10° and 1/4 fields, and RF must stay one sag.

### Others

- **系统设计:** align RELAY_PURSUIT_REDESIGN.md §9.2's "Built on the landed layer" bullet with the hotfix. It still describes the Steady hold.
- **Sound (声音设计):** the WarnBurst ballast groan and the W2 steps. Both are CLONE_ONLY until after the Alpha cut, and W2 is the only stage-2 signal.
- **Playtest form:** in the Alpha, stage 2 looks like stage 1, and a broken tube's own flicker can be mistaken for a warning.

## VL329–VL331

Rewritten with verdicts in `W/vl_pending/c10_lamps.md` (slot images largest first, by pixel area):

| VL | Verdict | Slot images |
|---|---|---|
| VL329 | FLAG | `10_readability.png`, `10_stage_rhythm.png`, `10_envelope_proposal.png` |
| VL330 | `FAIL lens, reflection / PASS light, G14, placard` | `10_lens_steady_vs_trough.jpg`, `10_follow.png` |
| VL331 | PASS | `10_ambient_through_warning.png`, `10_failing_edges_before_after.png`, `10_photosafety.png`, `10_failing_snap_frames.jpg`, `10_placard_dead_blink.jpg` |

## Files

- **This report and its outputs** (all text LF only):
  - `data/10_bursts.tsv`, `10_lamps.tsv`, `10_seq.tsv`, `10_jumps.tsv`, `10_ctlnoise.tsv`, `10_numbers.json`;
  - `data/10_area_pixel.tsv` (per-pixel concurrent area, W1 attribution and > 3 / > 2 flash density for all 26 sequences) and `10_photomatrix_pixel.json` (the cells of `10_photosafety.png`). They supersede `10_area.tsv`, `10_attribution.tsv` and `10_numbers.json`'s `photoMatrix` (block method, kept for the record);
  - `images/10_*.png|jpg` (Shot format). `10_photosafety.png` was redrawn at 10:54 with the per-pixel method and a corrected header; the block-method version is in `W/_partial/c10_lamp_warn_1022/`;
  - `video/10_L0_rf1_before_after.mp4` and `video/10_Office_rf0_before_after.mp4`: side by side, pre-fix on the left and fixed on the right, first burst −0.75…+2.0 s then stage 0 −0.5…+1.0 s, 60 fps.
- **Capture stage** (unchanged, chips PENDING): `data/*_frames.tsv`, `*_lamps.tsv`, `summary.tsv`, `pinned_*`; `images/<seq>_*`; `video/<seq>.mp4`.
- **Tools** (clone side, never merged):
  - `W/lamp_warn_c10/tools_v2/`: `analyse2.py` (bursts, lamps, jumps, control noise), `pixflash.py`, `pixblocks.py`, `attribute.py`, `plots10v2.py` (the other images); `areaflash2.py` (block method) is retired;
  - `W/lamp_warn_c10/tools_v3/`: `area3.py` (the verify stage's per-pixel zigzag, concurrent area with direction, density, W1 attribution), `run_area3.zsh`, `sum3.py`, `rf_quiet.py`, `plot_photosafety3.py`;
  - the verify stage's own scripts and decoded frames: `W/lamp_warn_c10/verify_v2/`.

  Work files are in `W/lamp_warn_c10/analysis_v2/` and `analysis_v3/`.

## 12-18 proposal: a warning that frightens, and a room that goes wrong (Red's final round; PROPOSAL, nothing built)

游戏视觉 (E, local_e781f716), 2026-12-18 23:xx. Routed by 周志 · 课程交付 (E, local_bfb187e4), `Takeover_2026-10-18/briefs/visual.md` 23:12. Same round to 教程设计, 关卡设计, 声音设计. Rules of the round: propose only; no edit to main's code, no `fr land`, no Unity build until Red says 批准落地 in this line's chat; a prototype, if any, brief and run once.

**Red, 2026-12-18 ~23:00, course chat, voice-typed (verbatim):** "在我的老师进行试玩的时候目前没有很明确的说这个 hunter 正在去追逐这个玩家，很多玩家是感受不到 hunter 正在前来的。" … "然后并且灯光的闪烁的时候也应该更加恐怖，更加比如说对应区域应该更 abnormal 一些。"

### P0. What the game does today (main, read 12-18)
- **Near (W1-B, since 12-11, the default form):** while the hunter's WarnStage is 1 or 2, every live lamp of the player's room set sags together to x0.30-0.40 (attack 0.08 s, hold 1.0-1.5 s, release 0.5 s), one sag per burst, bursts 3-6.5 s apart at stage 1, 2.5-4 s at stage 2; the hum groans with it (声音设计); the lens dims harder than the light (`_FR_LampDip`, k 2.5, `FrontRoomsSurface.shader`). Reduce flashing: one slow sag to x0.50. Code: `FrontRoomsMap/FrontRoomsWarnLamps.cs` (关卡设计's file, 系统设计's numbers: `research/relay_pursuit/50_lamp_territory.md` 3.1).
- **Its ground (the shed, landed 12-16):** where it lingers a 4 x 4-cell circuit goes fully off with a clack, and this line's 1980s twin-head emergency units lay warm hard pools (`FrontRoomsTerritoryLamps.cs`, `Rendering/Shed/FrontRoomsShedLook.cs`).
- **Around the player during a warning, everything else gets calmer:** M1 holds the room's Stutter and Failing lamps steady, M2 stops the Dead lamps' strikes, and the wallpaper's own motion stops on its K00 frame for the arrows (`FrontRoomsPrintDriver.cs`: "while any hold is set (warning stage >= 1 ...) the live mix fades to 0"). So at the moment of danger the only change is a smooth dim of the same white light.

### P1. Why it neither frightens nor reads
1. **A smooth, symmetric dim reads as a dimmer, not as a fault.** Nothing struggles; the light is the same white, only less. Ambient decay has already taught "a dim tube is an old tube".
2. **The room becomes quieter, not stranger** (M1, M2, the print held): the opposite of Red's "更 abnormal".
3. **It is a level change only:** no colour, no air, no space; on a phone screen in a lit room 30-40 % of a lamp for a second is easy to miss (Jinqi relied on captions for the steps, 07:02-07:26).
4. **Competing "clues" are brighter than the warning.** Jinqi chased the air's glinting dust motes twice ("我得研究一下这闪光是哪儿来的", 05:32, 11:04): `Lighting/FrontRoomsAir.cs` Glint (35 % of motes are flakes, gain x10). Rita asked about a stray light (20:05). Red's first learning: EVERY OBJECT LOOKED LIKE A CLUE. What did work: Rita, 11:40, "因为我看到那个规则说，如果变暗了，你就得赶紧走" (placard line 3).

### P2. The proposal (same trigger as W1 today: no new information, so no new radar)

**P2.0 The three gaps the course line found in the numbers (12-18 23:2x), answered** (films in P7):
1. *Stage 1 and stage 2 look the same today* (one sag, only the gap differs). The proposal holds the room's lamps at x0.85 at stage 1 and x0.65 at stage 2 between bursts (tint 0.25 / 0.6, grade 0.35 / 0.7), and deepens the bursts to x0.20 / x0.14: a ladder you see without waiting for a burst (film 1 B, 15.6-25.9 s; film 1b going down).
2. *The chase does nothing to the lights today* (no burst after the lock-on). The proposal holds the room at x0.45 with the full tint and grade while it is locked on, with no flashing (film 1 B from 25.9 s; the escape films).
3. *The first warning only comes at 30 m* (12.9 s to the catch for a still player in film 1, doors included). That is 系统设计's band, not a look; two options for them and Red, neither built: (a) stage 1's entry 30 -> 36 m and its exit 36 -> 42 m (about 2.3 s more at 2.6 m/s); (b) a far step at W <= 45 m with no dip at all: the hum sags (声音设计's M6) and the room takes a faint trace (x0.95, tint 0.1). (b) adds a third band to the coarse ladder rule 11 allows, so it is the riskier of the two. 声音设计's same-round proposal (steps from stage 1, briefs/system.md 12-18 23:35) is the sound side of the same gap.

**2.1 The light fights (the first burst of each warning episode; the later bursts keep 2.3's sag).**
| t (s) | lamps of the room set (x their level) | reads as |
|---|---|---|
| 0 | hard dropout to x0.08 for 0.08-0.12 s, back to x0.6 | the arc lost |
| 0.35-0.5 | sink over 0.25 s to x0.15-0.20 | the tube starving |
| to 1.6-2.4 | held, with a slow uneven wobble of ±6 % at 0.4-0.8 Hz (under the 10 % flash step) | it struggles |
| end | one restrike: up to x0.8 for 0.06 s, back to x0.2 for 0.15 s, then home over 0.35 s | it barely comes back |
- **Flashes, against the spec (50_lamp_territory.md 3.1 says: one flash pair per burst, at most one flash every 3 s).** The default keeps that rule: the stammer is the burst's one flash. The dropout recovers only to the sag's level, with no climb back to x0.6 first and no restrike at the end, so a burst is one down, one small up and the long way home. **The filmed prototype (P7) also had the restrike**: two opposing pairs within about 2 s on the episode's first burst. That is still under the 3 a second limit, but it is a change to 3.1. It is an option only on Red's word, with 系统设计's record (briefs/system.md 12-19). Either way the per-pixel method of this page (§1) measures it before landing, Reduce flashing off and on, every lit room type.
- **Reduce flashing:** no dropout, no restrike; one slow sag to x0.4 (0.6 s down, 1.2 s held, 0.8 s back), the colour of 2.2 eased over the same times.
- Never fully off (off stays the ground's, 50_ 2.1); every lamp of the set together (all or none, as W1-B).

**2.2 The tubes starve: a colour that no other light state uses.** While a burst holds (and, faintly, for the rest of the episode):
- The cast light turns from the office white to a dim, cold pink-violet (a starved discharge; SP sRGB about (0.62, 0.42, 0.78) at the sag's depth), and the lens shows it: the tube's middle goes dark, its two ends glow orange (the cathode glow a real failing fluorescent tube shows at its ends).
- Between bursts in the episode the room's lamps keep a trace of it (x0.85, 25 % of the tint, the ends faintly orange), so the room stays wrong while it is near; it clears 3-6.5 s after stage 0 (the print's quiet slot), so the clearing is never an all-clear tell.
- One meaning per light state (50_ 2.1) holds: warm amber pools = its ground (the shed); red = EXIT and Run!; a single dim or dead white tube = age; **pink-violet with orange ends, the whole room at once = it is near.** No saturated red, so the red-flash rule is not touched.

**2.3 The room goes wrong with it (the same room set, the same episode).**
- A grade on the player's view while the episode runs: saturation -25 %, shadows pushed toward a green-violet cast, blacks crushed (contrast +), exposure -0.3 EV at the sag, a slightly tighter vignette; in over 1.5 s from the first burst, out over 2 s after the quiet slot. A post volume of its own (`FrontRoomsPost_Warn`), weighted by the episode, on every platform (a weight, no new pass).
- Later, if Red wants more (not in the first build): the air thickens in the room (Lighting's haze density x1.5 in the set) and its dust stops drifting; a slow camera "breath" (0.5-1° FOV at 0.3 Hz, off under Reduce motion; `level_space/74_corridor_distortion.md` §10, the BREATH lens).
- Sound (声音设计's, coordinated): the hum cuts out on the dropout, a starved-ballast buzz rises during the sag, a tick on the restrike; positional from the room's lamps, never 2D.

**2.4 Danger here, not a clue to study.**
- Room-wide and simultaneous: every lamp and every surface of the room, never one lamp, one object or a point.
- Time-locked to the Relay: it comes only with W1's stage, leaves a few seconds after it.
- Unpleasant to stay in: darker, sick colour, the hum gone: it pushes the player out, which is placard line 3 ("IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA").
- No interactable grammar: no outline, glint, particle or object to walk up to; nothing in it takes E.
- **Fewer false clues: a decision for Red, not an ask of Lighting.** Jinqi walked toward the air's glinting motes twice ("我得研究一下这闪光是哪儿来的", 05:32, 11:04). But the glints are Red's own picks of 12-05 (Lighting's chat): only under a lamp, "按建议压暗" for the plain dust, then "闪光亮半挡". Lighting is building that half step now (ledger row lighting, air_glint_g1225). Taking them out of ordinary rooms, or back to x2, would reverse it, so Red decides; nothing is asked of Lighting.

### P3. Files and lines
| Part | Files | Line |
|---|---|---|
| 2.1 the first burst's envelope, 2.2's episode trace and quiet slot (numbers) | `research/relay_pursuit/50_lamp_territory.md` 3.1, systems.json | 系统设计 (via `briefs/system.md`) |
| the envelope in code, the starve value per lamp | `FrontRoomsMap/FrontRoomsWarnLamps.cs`; `FrontRoomsMapWorld.cs` (hot file: the lamp tick writes the light's colour and a lens value, a small hook) | 关卡设计 |
| the lens look (dark middle, orange ends) | `Resources/Rendering/FrontRoomsSurface.shader` lens path (a uniform, no new keyword: no new variants to compile) | 游戏视觉 |
| the grade | `Rendering/FrontRoomsPostStack.cs`, a new `Resources/Rendering/FrontRoomsPost_Warn.asset` | 游戏视觉 |
| the sound | the hum bed, a ballast buzz, the restrike tick | 声音设计 |
| the glints (only if Red reverses his 12-05 picks); the air later | `Lighting/FrontRoomsAir.cs` | Lighting (B), on Red's word |
| words: none needed (line 3 already says it) | | 叙事设计, 教程设计 informed |

### P4. Risks
- **Photosafety:** the envelope is built for at most 2 flashes in any second; it must pass this page's per-pixel check (Reduce flashing off and on) before it lands. If 关卡设计's answer to the same round makes bursts more frequent, only the episode's first burst carries the dropout, so the count does not grow with it.
- **A radar (rule 11):** none of it adds information; it shows W1's stage more strongly. The episode's trace clears with the print's quiet slot, not on the stage-0 frame.
- **Too much, too often:** a full struggle every 3-6.5 s would turn into noise; hence the first burst only, then sags.
- **The shader:** a FrontRoomsSurface change recompiles its variants in every clone (the 12-09 LMDB crash came during such a compile); a uniform branch keeps the variant count unchanged.
- **Comfort:** the grade and the colour are safe for motion; the camera breath is not in the first build and is off under Reduce motion.
- **Cost:** a per-lamp colour and a post weight: no new pass; the lens term is a few ALU on lens pixels only.

### P5. The test, once (rule 26), after Red's pick
In clone `proj_unlock`, the harness forces one warning episode in two rooms (a Level 0 hall and an office): today's W1-B against the proposal, desktop and iPhone, Reduce flashing off and on; a 6-second film and a sheet for Red; the per-pixel flash check on the same frames. Nothing lands until Red's 批准落地.

### P6. The decision for Red
Should the warning **change colour** (A, recommended: the room's tubes starve to a dim pink-violet with orange ends, and the room's grade goes sick with them) or **stay white** (B: only darker and struggling, no colour, no grade)?

### P7. The test films (Red's 12-18 23:2x add-on: "录制测试视频…距离玩家多远对应的灯光将会发生变化…玩家会需要多久来跑多远"), 12-19 00:1x
Clone `proj_unlock` synced to main 12-18 23:33; the stronger look is a clone-only prototype (`W/structures_assets/warn_look/FrontRoomsWarnLookProto.cs`: held level x0.85 / x0.65 / x0.45 by stage 1 / 2 / chase, the first burst's stammer to x0.08 and a failed restart, bursts deepened to x0.20 / x0.14, the light and lenses tinted toward a dim pink-violet, a grade volume by stage; same trigger as W1, nothing landed). Seed 516574485, desktop, films 1280 x 720 at 30 fps, every film once, each with a data strip under the picture (W, straight line, path, stage, Relay state and speed, player speed, lamp level). The Relay is put on the map through the director (DebugPlaceOnMap) and sent with a noise, or locked on (DebugLockOn); the rest is the game's own. Films and their TSVs: `W/structures_assets/warn_look/films/`; sheets `warn_ladder_ab.jpg`, `warn_situations.jpg`.

| Film | What it shows | Numbers |
|---|---|---|
| 1 ladder, A today / B stronger (identical runs) | the Relay from 45 m down a 75 m pillar hall at 2.6 m/s, the player still | it broke two doors on the way (4.3-7.1 s, 13.1-15.9 s); stage 1 at 15.6 s, W 28.2 m; stage 2 at 19.7 s, W 16.2 m; lock-on at 25.9 s **3.3 m away**; caught at 28.5 s: **12.9 s from the first warning to the catch**. Today: **two dims in those 12.9 s** (16.4 s to x0.30, 23.0 s to x0.33), nothing at the lock-on or the chase. B: the stammer at 16.3 s, then the room held darker and sicker by stage; frame mean down to 0.013 (A 0.045) |
| 1, Reduce flashing on (B) | the same run | the stammer and restart become slow sags (the map's 0.5 s floor); frame-wide flashes at most 1 a second (A, B and B with RF alike; a coarse mean-luminance check, the per-pixel check comes before any landing) |
| 1b retreat | from 16 m (stage 2) it searches its way out at 1.82 m/s | stage 1 at 9.2 s (W 27 m), stage 0 at 15.9 s (W 39 m); three circuits shed behind it |
| 2 behind you | film 1 with the player looking the other way | the room's change is the only sign before the catch (the clone is silent; its steps are 声音设计's) |
| 2b through a wall | the Relay put 9.5 m (straight line) behind a wall, then 6.7 m | W = 3 x the straight line there: 9.5 m gives W 28.5 (stage 1 at once); stage 2 only once it came to 5.9 m (W 17.9) |
| 3 40 m (a clear 69 m corridor, marks every 5 m) | walk, slow walk, sprint then walk | walk 12.5 s (3.2 m/s); slow 27.8 s (1.44 m/s); sprint 27.5 m in 5.0 s, then walk with one 1 s re-sprint, 40 m in 8.2 s. The chase (4.2 m/s) would need 9.5 s |
| 4 escape, lock-on at 9 m and 18 m | the player sprints down the clear corridor at the lock-on | 9 m: the lock-on's hold 1.7 s, it gave up at 4.7 s (path past 24 m for 1 s), the player reached 68 m at 15.1 s, not caught. 18 m: it gave up at 3.3 s. **In an open corridor a sprint at the lock-on always got away**; the danger is doors, dead ends and mazes |
| 5 its ground | it searches 21 m down the hall | its circuit shed at 8.5 s; it withdrew (Away at 10.9 s); the circuit relit at 38.6 s (30 s after the shed) |

What the films say about the strengthening:
1. The warning is sparse, not weak: two dims in 12.9 s. A state that holds (darker and sicker by stage) reads; a dim every 3-6.5 s does not.
2. The chase has no light sign today; the prototype's chase state (x0.45, full tint, full grade) reads at once.
3. Standing still, it locked on only 3.3 m away (the hunter's perception; 关卡设计 / 系统设计), and through a wall the warning starts at 10 m straight, stage 2 at 6 m.
4. Most of what the prototype makes readable comes from the grade on the whole view: the lamps that change are the player's room set, often overhead or out of frame. A view grade is not diegetic: Red's call.
5. Not filmed (later, if wanted): 6 patrol against chase, 7 from a closet, 9 the blue office and a Tall hall, 10 the start area and the EXIT never shedding, 11 the iPad, and the per-pixel flash check.

Found on the way (not this line's): the desktop caught card throws IndexOutOfRangeException every frame since TR15 (FrontRooms3DGame.cs:4800, cardX / cardA / cardX0 / cardA0 are new float[5] while the caught card can have 6 cards); for 交互设计 (its session and 总控's are archived; told to Red).

### P8. v2: every lamp by its distance to the Relay, no ambient flicker, the arrows glow (Red 12-19 00:4x; a clone prototype and films, nothing landed)

Red, after the 12-18 films (his chat with this line, voice-typed): the escape film is "正在接近我想要的效果", but "如果是正排的灯光一起灭掉的话可能会看起来没有那么有阶段感，同时灯这边灭掉的特别生硬"; "越靠近怪物的部分，灯光闪烁约严重，同时越接近完全关灯的状态。因此把普通状态下，灯光闪烁的那个逻辑给静默掉，这样玩家就能够把灯光完全读作一个危险到来的sign了"; and "在昏暗的环境下，墙上的sign 如何能够易读这件事也应该也有对应的处理…墙上的箭头会有颜色变换类似于荧光，可以apply 这个逻辑然后优化之前灯光变暗的逻辑，从新录制视频给我".

**What v2 does** (clone only: `FrontRoomsWarnLookProto.cs`, look "v2"; `proto_v2_patch.py` on the clone's `FrontRoomsMapWorld.cs` and `FrontRooms/Surface`; all in `W/structures_assets/warn_look/`):

| | Today (W1-B, A97) | v2 |
|---|---|---|
| Which lamps | the player's room set, all together ("all or none", 50_lamp_territory.md §3.1) | every lamp, by its own straight distance d to the Relay while it is on the map (not Away, Arrive or Dormant) |
| How dark | one sag per burst, x0.30-0.40 for 1.0-1.5 s | held at 1 - 0.96 s^2.2, s = smoothstep from 34 m (0) to 3 m (1); it follows d with tau 0.35 s down and 1.2 s back up, so the dark comes and goes with the Relay, never as one step |
| Flicker | none between bursts | each lamp on its own clock, out of phase with its neighbours: dips of 0.05-0.16 s, 0.20 + 0.70 s deep, started each frame at the current rate 0.08 + 1.6 s^2 a second, 0.45 s at least apart, a double now and then (0.35 s); nearer than s 0.85 the lamp is out and only tries to strike (x0.22-0.45 for 0.04-0.12 s); at most two starts a second per lamp |
| Ambient (no Relay near) | stutter, failing and dead lamps blink anywhere (A97's tiers, §3.2) | none: stutter and failing lamps steady, a dead lamp dark |
| Colour | (12-18 prototype: the room set by stage, a violet that kept half the light on the yellow paper) | per lamp by s (none below 0.1, all of it from 0.8), a lighter violet (light (0.85, 0.66, 1.0), keeping about 0.72 of it) |
| View grade | (12-18 prototype: by stage, up to 1) | by s where the player stands, 0.8 while locked on, capped at 0.55 |
| Wall arrows | the print's ink: in the dark they go with the wall | the placard's phosphor rules (FrontRoomsPhosphor / FrontRoomsPhosphorCell) on the cue's ink: charged while lit, glowing pale yellow-green as the cell's lamps fail; cue cells only, so only the arrows; peak 0.30, about twice the placard's 0.158 (at 0.158 they were barely there) |
| Reduce flashing | one slow sag to x0.50 | the held level alone (tau 1.0 / 1.5 s): no dips, no strikes |

The level a lamp is held at, before its flicker: 24 m x0.96 · 18 m x0.77 · 12 m x0.42 · 8 m x0.18 · 5 m x0.06. W1 still runs underneath (its bursts, its sound, the arrows' wait for its first burst); only its lamp overrides are ignored.

Three passes were needed (all clone, all filmed): v2.0 went black from 12 m (the violet halved the light on the yellow paper, then the grade's exposure); v2.1 drew each lamp's next flicker once, at the rate of the moment, so lamps the Relay came toward kept waiting and did not flicker; v2.2 (below) is the one shown.

**The films** (12-19 01:3x-02:0x, one pass each; `W/structures_assets/warn_look/films/*_v2*.mp4` with their `.tsv`; frames under `~/FrontRooms_Internal/visual/films/filmsV22a-e`; sheets `warn_look/sheets/warn_v2_ladder_ab.jpg`, `warn_v2_arrows.jpg`):

| Film | What it shows (v2) |
|---|---|
| `ladder_A_today_vs_v2.mp4` (1, the ladder: a still player, the Relay from 45 m; the same run, seed and timeline as today's: stage 1 at 15.6 s, stage 2 at 19.7 s, lock-on 25.9 s at 3 m, caught 28.5 s) | today: two short dims, otherwise nothing until the catch. v2: the room's lamps x0.97 at 16 s (W 28), x0.68 at 19 s (W 19), x0.51 at 21 s (W 13), x0.26 at 23 s (W 10), x0.08 at 25 s (W 6); the arrows glow from 21 s (0.09), 0.54 at 23 s, 0.64 at 25 s |
| `arrows_v2.mp4` (6: the same approach; at 18.4 s the view turns to the nearest wall whose arrows have turned and holds there until the Relay is within 6 m, at 24.2 s) | the wall's arrows in the room's light at 19.7 s (x0.69), glowing faintly at 21.4 s (x0.45, 0.13), clearly at 22.9 s (x0.27, 0.52) and brightest at 23.9 s (x0.20, 0.66); the wall across the route (the door's) never glows; back down the hall, a row of glowing arrows to the catch |
| `escape9_v2.mp4` (4: locked on at 9 m, the player sprints) | the room x0.47 at 9 m, x0.58 at 14.5 m, x0.87 at 19.6 m, all back by 29 m: running away is running into the light. The chase is lost at 4.7 s, as on 12-18 |
| `retreat_v2.mp4` (1b: it walks off from 16 m) | x0.52 at 16 m, x0.80 at 22 m, x0.91 at 29 m, all back past 32 m |
| `ladder_v2_rf.mp4` (1 with Reduce flashing) | no dips and no strikes; the held level alone (x0.83 at 19 s, x0.60 at 21 s, x0.32 at 23 s, x0.13 at 25 s); the arrows still glow (0.61 at 25 s) |

What the films say:
1. The ladder now has stages you can see: the same timeline as today's, where today nothing changes between the two dims, v2 goes pink-violet at 19 s (W 19), the near lamps flicker 1-2 times a second, the arrows light at 21 s (W 13), and from 23 s (W 10) only the glowing arrows are left.
2. Flicker grows toward it (flicker_report.py, the ladder's doorway lamp): none before 12 s, 1 dip at 12 s (W 40), 1 a second at 16-18 s, 2 a second at 19-21 s, then out with a strike about once a second (23.8, 25.0, 25.7, 26.9, 27.7 s).
3. Within about 6 m the Relay itself is hard to see in v2 (today it shows at 6 m, on the left): the dark hides it. If that is not wanted, the lamps nearest it keep a floor (x0.12), or its own lens shows it.
4. The retreat gives an all-clear: the lamps come back as it walks off (x0.52 at 16 m, x0.91 at 29 m, all back past 32 m). 12-18's quiet slot (the trace held 3-6.5 s after) is gone in v2 and could come back.

**Flash check** (`flash_check.py`, 12-19: linear luminance in tiles a third of the frame wide and high on a half-tile stride; a flash is two opposing changes of at least 0.10 with the darker under 0.80; the worst second of any tile):

| Film | Worst second, at 0.10 / at 0.05 |
|---|---|
| ladder_v2, arrows_v2, retreat_v2, ladder_v2_rf | 0 / 0 |
| escape9_v2 | 1 / 1 (7.5 s and 3.6 s, while the player runs past lamps) |
| 12-18: today's ladder / the strong ladder / the strong escape | 1 / 1 (the catch) · 0 / 0 · 1 / 1 |

Under the general limit (3 a second) in every film: the flicker is one lamp at a time, out of phase, in dark rooms. This is a tile approximation, not the per-pixel 25 % area rule: the per-pixel measurement still comes before anything lands.

**What it changes, and whose it is** (Red decides each; nothing is asked of another line until he does):
1. **Rule 11 ("cues are never a radar") and §2.7 / §3.1 ("all or none", so a lit patch never points at it; 系统设计, A97-A98, Red's "全部按推荐" of 12-09):** v2 points at the Relay on purpose. The dark side is where it is, live, in line of sight only (no HUD, no map, never through a wall). That is what Red asked for, and it reverses 系统设计's ruling. Softer forms if he wants one: coarse (the severity by room set or 12 m block, not per lamp), or lagged (the dark follows where it was 2-3 s ago).
2. **A97's ambient tiers (§3.2, `FrontRoomsLevel0.asset`; the map's lamp modes):** silenced. Stutter and failing lamps steady; dead lamps dark, never blinking.
3. **A24 ("walls never glow", Red 10-22 in 叙事设计's chat):** the arrows glow. The forged arrows (C29) glow too, as outlines (the same ink rule), which keeps the outline-against-filled tell in the dark; whether a forged set may glow is Red's call.
4. **§3.1's photosafety ("one flash pair per burst, at most one flash every 3 s"):** per-lamp flicker replaces it; the tile check passes, but it is an approximation, so the per-pixel measurement still comes before anything lands.
5. **Files, if Red takes it:** the field in `FrontRoomsWarnLamps.cs` (关卡设计) or the map's lamp tick (`FrontRoomsMapWorld.cs`); the numbers in 50_lamp_territory.md (系统设计); the cue's glow in `FrontRooms/Surface` and the phosphor cells (this line; the cue's art is 平面视觉's); the sound (声音设计: each fixture's hum already follows its level). 一楼遭遇's reception set piece (SetPieceWarnStage, W1's path) would need the staged Relay's position as the field's source.

**P8.1 After the reviews (12-19 02:1x-02:4x: 教程设计 local_484f72f6, the course line local_bfb187e4; systems.json A106 recast):**
1. **Rule 11 needs Red's ruling, not a look pick.** Its 12-09 amendment allows circuits dark where the Relay lingered, and says "anything that shows its live position is still a radar" (RELAY §9.7, A97). v2's field is exactly that, so A106 now asks him the rule first.
2. **The Relay must not hide in its own dark.** Within about 6 m v2.2 lost it (today's ladder shows it at 6 m on the left). That breaks two things: S3's first sighting behind the reception glass (the teaching closet faces that pane) and §7's fair catch (on screen at least 1 s in the 5 s before a catch; Rita's "你没看见它，它在你后边" of 12-06). **Default fix, as 教程设计 prefers: its lens fill.** A light just in front of its lens (FrontRoomsRelayBody.LensWorld / LensDirWorld) lights its hood, shoulders and the floor at its feet. It is set by the darkness of its own cell only, as A97 item 7's InShed, and low-passed over 1 s so a neighbour's strike never flickers it. The lit lens is the identity cue learned behind the glass; it shows only in line of sight. **Option for Red:** a x0.12 floor on the lamps nearest it (which at 13.5 m through glass may still not read as a shape). Prototyped and filmed 02:2x (`films/ladder_v2_lensfill.mp4`, `sheets/warn_v2_lensfill.jpg`, the same run as the v2.2 ladder). In this shot it comes round the doorway's left side, not down the hall. With the fill, its light reaches the left wall from 24.5 s and lights the near panel as it comes round at 26.5 s (W 3), so the light announces it before its body is in frame (today's film shows only its edge, at 25 s). The flash check gives 1 a second, at the catch card only. At 1.6 within 2.4 m the fill is the brightest thing in the last two seconds; if taken, about 1.0 is likely enough. §7's fair catch (its body on screen at least 1 s) is measured by the bot test in the build, not by one film.
3. **The set piece needs no new hook.** W1's Tick already gets the staged Relay's feet when the hunter is not Released (`FrontRooms3DGame.cs:2919/2921`, `SetPieceWarnFrom(relay.Position)`). The field should read Tick's position argument; the prototype reads `relay.Position` and so shows nothing there yet. S3 under v2 is filmed once Red picks v2.
4. **The forged (hollow) arrows: unlit, decided on purpose.** The phosphor lives in the building's printed ink layers, which the hollow sets lack. In the dark only the building's arrows glow: the tell between them and the forger's that TR20 still lacks. The forger still misleads in the light (a lost player's lean), never in the dark of a chase. The prototype glows their outlines; none were on screen on floor 1.
5. **Words, if v2 is taken:** the placard's line 3 ("IF ALL THE LIGHTS DIM AT ONCE…") no longer describes the sign. 叙事设计 rewords it in the same reprint as the pending "… OR HIDE"; 教程设计's S3 line becomes "when the lights around you flicker and go out, hide".
