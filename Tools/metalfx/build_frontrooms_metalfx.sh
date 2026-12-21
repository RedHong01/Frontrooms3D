#!/bin/sh
# Build libFrontRoomsMetalFX.dylib, the Mac's SUPER RESOLUTION (Apple MetalFX temporal upscaling), universal arm64 + x86_64,
# minimum macOS 12.0 (the app's macOSTargetOSVersion): MetalFX is weak-linked and every MetalFX call sits behind
# @available(macOS 13.0), enforced by -Werror=unguarded-availability(-new), so macOS 12 loads the dylib and reports no support.
#
#   usage: Tools/metalfx/build_frontrooms_metalfx.sh [output dir]   (default: this project's Assets/Plugins/macOS)
#   FrontRooms agents: build into a clone or a staging folder and land the dylib with fr land; never into main directly.
#   tools/metalfx_probe.mm: a build-host check that this Mac's GPU makes and runs a temporal scaler with URP's formats.
#
# Unity imports the dylib for the Editor (macOS, ARM64) and Standalone macOS (AnyCPU = universal) only (its .meta).
# Rebuild only while no Unity has the project open: the Editor keeps a loaded dylib for its lifetime.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
UNITY_EDITOR_VERSION=${UNITY_EDITOR_VERSION:-6000.6.3f1}
UNITY_APP=${UNITY_APP:-/Applications/Unity/Hub/Editor/${UNITY_EDITOR_VERSION}/Unity.app}
PLUGIN_API="$UNITY_APP/Contents/Resources/PluginAPI"
[ -f "$PLUGIN_API/IUnityGraphicsMetal.h" ] || PLUGIN_API="$UNITY_APP/Contents/PluginAPI"
OUTPUT_DIR=${1:-"$SCRIPT_DIR/../../Assets/Plugins/macOS"}
NAME=libFrontRoomsMetalFX.dylib
BUILD_DIR="$SCRIPT_DIR/build"
ARCHS="arm64 x86_64"

if [ ! -f "$PLUGIN_API/IUnityGraphicsMetal.h" ]; then
  echo "Unity PluginAPI not found under $UNITY_APP" >&2
  exit 1
fi
mkdir -p "$OUTPUT_DIR" "$BUILD_DIR"

SLICES=""
for ARCH in $ARCHS; do
  mkdir -p "$BUILD_DIR/$ARCH"
  xcrun clang++ -std=c++17 -fobjc-arc -O2 -dynamiclib \
    -arch "$ARCH" -mmacosx-version-min=12.0 \
    -Wall -Wno-unused-function -Werror=unguarded-availability -Werror=unguarded-availability-new \
    -install_name @rpath/$NAME \
    -isystem "$PLUGIN_API" \
    -framework Metal -framework Foundation -weak_framework MetalFX \
    -o "$BUILD_DIR/$ARCH/$NAME" "$SCRIPT_DIR/FrontRoomsMetalFX.mm"
  # the linker ad-hoc signs arm64 only; give the x86_64 slice the same ad-hoc signature (local, no identity, no network)
  if ! codesign -d "$BUILD_DIR/$ARCH/$NAME" 2>/dev/null; then
    codesign -s - -i "$NAME" "$BUILD_DIR/$ARCH/$NAME"
  fi
  SLICES="$SLICES $BUILD_DIR/$ARCH/$NAME"
done
# shellcheck disable=SC2086
lipo -create $SLICES -output "$OUTPUT_DIR/$NAME"
for ARCH in $ARCHS; do lipo "$OUTPUT_DIR/$NAME" -verify_arch "$ARCH"; done

echo "Built $OUTPUT_DIR/$NAME"
lipo -info "$OUTPUT_DIR/$NAME"
for ARCH in $ARCHS; do
  echo "$ARCH: minos $(otool -arch "$ARCH" -l "$OUTPUT_DIR/$NAME" | awk '/LC_BUILD_VERSION/{b=1} b&&/minos/{print $2; exit}') | MetalFX $(otool -arch "$ARCH" -L "$OUTPUT_DIR/$NAME" | grep -c 'MetalFX.framework') weak-linked"
done
nm -gU "$OUTPUT_DIR/$NAME" | grep -E ' _(UnityPlugin|FRMetalFX_)' | awk '{print $3}' | sort -u | tr '\n' ' '; echo
shasum "$OUTPUT_DIR/$NAME"
