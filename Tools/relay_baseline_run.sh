#!/bin/zsh
# Run one Relay Pursuit v2 Step 0 baseline case.
# Usage: relay_baseline_run.sh <seed> <mode> <tier> [minutes]
# The game stays on the legacy hunter; this only drives the editor-only bot. Minutes count from the
# Relay's release. Extra -autopilot* flags can be passed in EXTRA (e.g. EXTRA="-autopilotTierFree").
# Run it in a private clone, never on the project Red has open.

set -u

ROOT="${0:A:h:h}"
# The editor the project asks for (ProjectSettings/ProjectVersion.txt; 6000.6.3f1 since 10-29), unless UNITY is set.
UNITY="${UNITY:-/Applications/Unity/Hub/Editor/$(awk '/^m_EditorVersion:/ {print $2}' "$ROOT/ProjectSettings/ProjectVersion.txt")/Unity.app/Contents/MacOS/Unity}"
SEED="${1:-}"
MODE="${2:-}"
TIER="${3:-}"
MINUTES="${4:-}"

case "$MODE" in
  quiet|noisy|evader03|evader06|evaderv2|staller|shiftholder|doorspammer|edgerunner|closedzone|follower|relaxsprinter|walkaway|bodydoors|bodydoorchase|dive) ;;
  *) echo "usage: $0 <seed> <mode> <tier> [minutes]" >&2; exit 2 ;;
esac

# Level0 ships bodyDoors: 1 (since 10-31), so every editor autopilot without -autopilotBodyDoors gets zero leaf input and
# the start door never opens (11-04: the flagged run opened it 8.78 s after Space; the unflagged ones never did).
# Floor 1's reception gate (11-22, RG9): -readGateOff skips only the read, so no unscaled-time count enters a seeded run;
# the bot still takes the door key and unlocks E1 (AutoReceptionTick), and the onboarding clock starts at that unlock.
EXTRA="${EXTRA:-} -autopilotBodyDoors -readGateOff -audioCapture"

if [[ ! -d "$ROOT/Assets" || ! -x "$UNITY" ]]; then
  echo "Unity project or editor not found: $ROOT / $UNITY" >&2
  exit 2
fi

# A baseline must own the project editor because it enters Play Mode.
if pgrep -f "[Uu]nity.*-[pP]roject[Pp]ath[ =]$ROOT([ /]|$)" >/dev/null 2>&1; then
  echo "busy: a Unity editor already has $ROOT open" >&2
  exit 2
fi

OUT="$ROOT/Verification/relay-baseline"
LOGS="$OUT/logs"
mkdir -p "$LOGS"
# A gait rule other than walk, the old early send (-autopilotOnboardOff), a bot from B1 (-autopilotBotAfterExit) and a lure (-autopilotEvadeLure) name their own report (as Baseline.cs does).
SUFFIX=""
if [[ " ${EXTRA:-} " =~ "-autopilotGait (slow|warnslow) " ]]; then SUFFIX="-${match[1]}"; fi
if [[ " ${(L)EXTRA:-} " == *" -autopilotonboardoff "* ]]; then SUFFIX="$SUFFIX-onboardoff"; fi
if [[ " ${(L)EXTRA:-} " == *" -autopilotbotafterexit "* ]]; then SUFFIX="$SUFFIX-b1"; fi
if [[ " ${(L)EXTRA:-} " == *" -autopilotevadelure "* && "$MODE" == evader* ]]; then SUFFIX="$SUFFIX-lure"; fi
NAME="$SEED-$MODE$SUFFIX-T$TIER"
JSON="$OUT/$NAME.json"
rm -f "$JSON"
LOG="$LOGS/$NAME${MINUTES:+-${MINUTES}min}.log"

if [[ -n "$MINUTES" ]]; then
  "$UNITY" -batchmode -projectPath "$ROOT" -executeMethod FrontRoomsMainScenePlaytest.RunBatch \
    -autopilotSeed "$SEED" -autopilotBot "$MODE" -autopilotTier "$TIER" -autopilotMinutes "$MINUTES" ${=EXTRA:-} -logFile "$LOG"
else
  "$UNITY" -batchmode -projectPath "$ROOT" -executeMethod FrontRoomsMainScenePlaytest.RunBatch \
    -autopilotSeed "$SEED" -autopilotBot "$MODE" -autopilotTier "$TIER" ${=EXTRA:-} -logFile "$LOG"
fi
RC=$?

if [[ ! -f "$JSON" ]]; then
  echo "$NAME rc=$RC · no JSON written; see $LOG" >&2
  exit 1
fi

VERDICT=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["verdict"])' "$JSON" 2>/dev/null || echo "unreadable report")
echo "$NAME rc=$RC · $VERDICT"
[[ "$VERDICT" == PASS* && $RC -eq 0 ]]
