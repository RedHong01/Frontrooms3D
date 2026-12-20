#!/bin/zsh
# L11 lens maps and depth lens, rebuilt from the whole-fixture bakes (lamp_square, 2026-12-19; v2 order, v2b checks). ASCII only.
# 1 bakes -> painter inputs, 2 paint L03 + L11 into kit/tex_bake (L03 and L11 N/S/soil must stay byte for byte),
# 3 depth texture + level curve, rank-matched to the approved painted map kit/tex (v2 D3, not the staged map),
# 4 the L11 Lens_E plate painted from the depth model at zero offset over the generator's plate (sim_l11.py paint),
# 5 measure, 6 stage the two L11 maps, 7 the D8 view gain table (sim_l11.py gain), 8 depth assets into the stage, and the tools that
# made it all (kit/ and depth/ -> Tools/lookdev/troffer: the owner review of 12-19 23:00 found the 16:01 versions staged there, which
# would have undone the texture fixes at the next rebuild from main),
# 9 after 20 s (the drive drops writes) the STAGED files re-read: the shader, hlsl, layer texture and gain table byte for
# byte against depth/; the importer settings and material fields the v2b shader needs (layer and gain textures: no mips,
# bilinear; gain: linear, NPOT kept; material: _LensFarMM 16 32, _LensGainMap the gain table's GUID); the parity of the staged
# depth texture, curve and Lens_E (rel rms < 0.02, with depth_params.json, then with the staged material's own knots); the
# staged Lens_E plate's levels against the approved map (mean and p50 within 1 %: catches a lost depth_params.json, whose
# stale knots would still pass parity); the walk (the staged gain table read with the staged material, every visible lens /
# flat within 1 +- .05); the staged tools byte for byte; the staged files' hashes (a missing file fails). Any failure exits 1.
# Its paths point into Work, not into the repo: the bakes and the interior layers (build_square_full.py views bake_e, bake_a,
# layer_mid, layer_back) are too big for it. Elsewhere, set L and pass the two folders.
set -e
setopt pipefail                     # a failing python before | tail stops the script too
L=/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsVisualWork/zone_lamps/lamp_square
K=$L/kit; D=$L/depth; ST=$L/stage/files; T=$ST/Assets/Resources/Props/Troffer/Textures
M=$ST/Assets/Resources/Props/Troffer/Materials; R=$ST/Assets/Resources/Rendering
BAKE=${1:-$L/full/bake2}
LAYERS=${2:-/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRooms_Internal/lamp_square/full/layers}
PY=/usr/bin/python3
$PY $K/l11_bake_maps.py $BAKE $K/l11_bake
$PY $K/gen_lamp_textures.py $K/out $K/tex_bake L03 L11 --l11-bake=$K/l11_bake
for f in L03_Lens_A L03_Lens_E L03_Lens_N L03_Lens_S L03_Soil_A L11_Lens_N L11_Lens_S L11_Soil_A; do
  cmp -s $K/tex/LampOpt_$f.png $K/tex_bake/LampOpt_$f.png || { echo "CHANGED $f (must not)"; exit 1; }
done
echo "L03 maps and L11 N/S/soil byte for byte"
$PY $D/make_depth_tex.py $LAYERS $BAKE $K/tex/LampOpt_L11_Lens_E.png $D | tail -3
$PY $D/sim_l11.py paint $D/Troffer_L11_LensDepth.png $D/depth_params.json $K/tex_bake/LampOpt_L11_Lens_E.png \
  $K/tex_bake/LampOpt_L11_Lens_E.png
# model_new: the new L11 Lens_E, its plate painted from the depth model (columns 792..1023 the generator's)
$PY $D/measure_l11_maps.py painted $K/tex/LampOpt_L11_Lens_E.png $K/tex/LampOpt_L11_Lens_A.png \
  bake_1600 $K/tex_bake_1600/LampOpt_L11_Lens_E.png $K/tex_bake_1600/LampOpt_L11_Lens_A.png \
  model_new $K/tex_bake/LampOpt_L11_Lens_E.png $K/tex_bake/LampOpt_L11_Lens_A.png
cp $K/tex_bake/LampOpt_L11_Lens_E.png $T/Troffer_L11_Lens_E.png
cp $K/tex_bake/LampOpt_L11_Lens_A.png $T/Troffer_L11_Lens_A.png
$PY $D/sim_l11.py gain $D/Troffer_L11_LensDepth.png $D/depth_params.json $D/Troffer_L11_LensGain.png   # D8: the view gain table
$PY $D/make_depth_assets.py $ST | tail -1
TL=$ST/Tools/lookdev/troffer; mkdir -p $TL/depth $TL/l11_bake
KT=(build_lamps.py build_square_full.py gen_lamp_textures.py l11_bake_maps.py l11_bake/L11_bake_A.png l11_bake/L11_bake_E.png)
DT=(fit_layers.py fit_oblique.py make_depth_assets.py make_depth_tex.py measure_l11_maps.py rebuild_l11_maps.zsh sim_l11.py)
for f in $KT; do cp -p $K/$f $TL/$f; done
for f in $DT; do cp -p $D/$f $TL/depth/$f; done
sleep 20
# 9: every check below reads the STAGED files after the pause
same() { cmp -s "$1" "$2" || { echo "STAGED FILE DIFFERS: $2 is not $1"; exit 1; } }
same $D/FrontRoomsTrofferLensDepth.shader $R/FrontRoomsTrofferLensDepth.shader
same $D/FrontRoomsTrofferLensDepth.hlsl $R/FrontRoomsTrofferLensDepth.hlsl
same $D/Troffer_L11_LensDepth.png $T/Troffer_L11_LensDepth.png
same $D/Troffer_L11_LensGain.png $T/Troffer_L11_LensGain.png
echo "staged shader, hlsl, layer texture and gain table byte for byte as depth/"
for f in $KT; do same $K/$f $TL/$f; done
for f in $DT; do same $D/$f $TL/depth/$f; done
echo "staged tools byte for byte as kit/ and depth/ (${#KT} + ${#DT} files)"
has() { grep -qxF -- "$2" "$1" || { echo "MISSING in $1: the line '$2'"; exit 1; } }
has $T/Troffer_L11_LensDepth.png.meta "    enableMipMap: 0"
has $T/Troffer_L11_LensDepth.png.meta "    filterMode: 1"
GG=$($PY -c 'import json, sys; print(json.load(open(sys.argv[1]))["gain"])' $D/depth_guids.json)
has $T/Troffer_L11_LensGain.png.meta "guid: $GG"
has $T/Troffer_L11_LensGain.png.meta "    enableMipMap: 0"
has $T/Troffer_L11_LensGain.png.meta "    sRGBTexture: 0"
has $T/Troffer_L11_LensGain.png.meta "    filterMode: 1"
has $T/Troffer_L11_LensGain.png.meta "  nPOTScale: 0"
has $M/Troffer_L11_LensDepth.mat "    - _LensFarMM: {r: 16, g: 32, b: 0, a: 0}"
gb=$(grep -A1 -F -- "- _LensGainMap:" $M/Troffer_L11_LensDepth.mat) \
  || { echo "MISSING in $M/Troffer_L11_LensDepth.mat: _LensGainMap"; exit 1; }
[[ $gb == *"m_Texture: {fileID: 2800000, guid: $GG, type: 3}"* ]] \
  || { echo "WRONG in $M/Troffer_L11_LensDepth.mat: _LensGainMap is not Troffer_L11_LensGain.png ($GG)"; exit 1; }
echo "staged importer settings and material fields as the v2b shader needs them"
$PY $D/sim_l11.py parity $T/Troffer_L11_LensDepth.png $D/depth_params.json $T/Troffer_L11_Lens_E.png --max-rel=0.02 \
  || { echo "PARITY FAIL: staged Lens_E against the staged depth texture and depth_params.json"; exit 1; }
$PY $D/sim_l11.py parity $T/Troffer_L11_LensDepth.png $M/Troffer_L11_LensDepth.mat $T/Troffer_L11_Lens_E.png --max-rel=0.02 \
  | tail -1 || { echo "PARITY FAIL: staged Lens_E against the staged depth texture and material"; exit 1; }
$PY $D/sim_l11.py levels $T/Troffer_L11_Lens_E.png $K/tex/LampOpt_L11_Lens_E.png \
  || { echo "LEVELS FAIL: the staged Lens_E's plate against the approved map kit/tex"; exit 1; }
$PY $D/sim_l11.py walk $T/Troffer_L11_LensDepth.png $M/Troffer_L11_LensDepth.mat $T/Troffer_L11_LensGain.png | tail -4 \
  || { echo "WALK FAIL: the staged gain table with the staged material"; exit 1; }
for f in $T/Troffer_L11_Lens_E.png $T/Troffer_L11_Lens_A.png $T/Troffer_L11_LensDepth.png $T/Troffer_L11_LensDepth.png.meta \
  $T/Troffer_L11_LensGain.png $T/Troffer_L11_LensGain.png.meta $M/Troffer_L11_LensDepth.mat \
  $R/FrontRoomsTrofferLensDepth.shader $R/FrontRoomsTrofferLensDepth.hlsl; do
  h=$(shasum $f) || { echo "MISSING $f"; exit 1; }
  echo "${h[1,8]} $f"
done
