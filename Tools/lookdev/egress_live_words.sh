#!/bin/sh
# EGRESS live sheet (game visual line, 2026-11-12): A.12's generator functions (tutorial_placard.swift up to its own
# command line, read only) + egress_live_words.swift -> the word atlas, swatch and layout FrontRoomsEgressSheet draws with.
#   sh Tools/lookdev/egress_live_words.sh [outdir]      (default Assets/Resources/Surfaces/Textures)
# Writes Prop_EvacPlan_Live_Words.png (R8 coverage), Prop_EvacPlan_Live_Swatch.png (RGBA), Prop_EvacPlan_Live_Layout.json.
# The build happens in a temporary folder; nothing else is written.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${1:-$ROOT/Assets/Resources/Surfaces/Textures}"
TMP="$(mktemp -d)"
sed '/^let out = CommandLine.arguments\[1\]/,$d' "$ROOT/Tools/print/ink/art_from_graphic/placard/tutorial_placard.swift" > "$TMP/egress_live_words.swift"
cat "$ROOT/Tools/lookdev/egress_live_words.swift" >> "$TMP/egress_live_words.swift"
swiftc -O "$TMP/egress_live_words.swift" -o "$TMP/egress_live_words"
"$TMP/egress_live_words" "$OUT"
