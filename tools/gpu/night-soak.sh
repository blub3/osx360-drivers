#!/bin/bash
# night-soak.sh (2026-12-14, gpu's night proposal; runs only with the owner's go quoted by the lead, under gpu's claim):
# a cycle every NS_PERIOD seconds until NS_UNTIL, each:
#   the lead's watch file fresh (NS_WATCH no older than 60 s) and the desk held by gpu; the screen saver ended by
#   saver-wake v2 if it runs; variant chess: one chess.sh run under App GLD r35 (two guarded GUI restarts, Chess 30 s on
#   Apple's renderer, 30 s on the GPU); variant gui: one guarded GUI restart; then health and vm_stat.
# Stops at the first of: a step with no answer (no output, a timeout), a GLD failure line, Chess still running, conf or
# GPU-OFF left, a restart without "desktop after", HEALTH FAIL, wired pages more than NS_WIRED_MAX above the first cycle,
# the watch file stale. A stop writes one desk note (HANG for no answer) and sends nothing more to the Xbox.
# Records: $out/record.txt, one line per cycle (cycle, time, both restart lines, vm_stat free inactive wired, GPU and Apple
# frames, health); each cycle's chess.sh output in $out/cNNN/.
#   night-soak.sh [--dry]   --dry: one cycle, chess.sh --dry, nothing sent to the Xbox
# Run from a frozen copy (never edit this file while it runs).
set -u
DRY=0; [ "${1:-}" = --dry ] && DRY=1
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers
out=${NS_OUT:-$top/gpu-work/night-soak}
UNTIL=${NS_UNTIL:-07:00}; PERIOD=${NS_PERIOD:-360}; VARIANT=${NS_VARIANT:-chess}
WATCH=${NS_WATCH:-$top/session-baseline/2026-12-14-l3s-stall/night/disk.txt}
WIRED_MAX=${NS_WIRED_MAX:-3000}
DESK=${NS_DESK:-$top/coordination/xbox/desk.sh}
GUI=${NS_GUI:-$here/tools/host/xbox-gui.sh}
HEALTH=${NS_HEALTH:-$here/tools/host/xbox-health.sh}
CHESS=${NS_CHESS:-$here/tools/gpu/chess.sh}
WAKE_BIN=osx360-build/gpu/wake/saver-wake; WAKE_MD5=310a660e6e441394530be4fbfd6ec07c
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
case $VARIANT in chess|gui) ;; *) echo "night-soak: NS_VARIANT chess or gui"; exit 2;; esac
case $UNTIL in [0-2][0-9]:[0-5][0-9]) ;; *) echo "night-soak: NS_UNTIL HH:MM"; exit 2;; esac
mkdir -p "$out"; rm -f "$out/STOPPED"
MAX=${NS_MAX_CYCLES:-0}   # tests only: stop after MAX cycles (0: none)
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
# A stop: one desk note, nothing more to the Xbox.
stop() { touch "$out/STOPPED"; log "STOP: $*"; [ $DRY = 1 ] || "$DESK" note gpu "$(date +%H:%M:%S): night-soak stopped after cycle ${cycle:-0}: $*" >/dev/null; exit 1; }
hang() { touch "$out/STOPPED"; log "HANG: $*"; [ $DRY = 1 ] || "$DESK" note gpu "HANG $(date +%H:%M:%S): night-soak cycle ${cycle:-0}: $* (nothing more sent)" >/dev/null; exit 1; }
# One command on the Xbox; an empty answer or a timeout is a hang.
x() { local a; if [ $DRY = 1 ]; then echo "DRY xbox: $1" >&2; echo 0; return 0; fi
      a=$(timeout 60 ssh $S -n xbox "$1" 2>/dev/null); [ -n "$a" ] || hang "no answer to: $1"; echo "$a"; }
fresh() { [ $DRY = 1 ] && return 0; [ -f "$WATCH" ] || stop "the lead's watch file $WATCH is missing"
          local age=$(( $(date +%s) - $(stat -c %Y "$WATCH") )); [ $age -le 60 ] || stop "the lead's watch file is $age s old"; }
held() { [ $DRY = 1 ] && return 0; "$DESK" status | grep -q '^ *thread=gpu$' || stop "the desk is not held by gpu"; }
vm() { x vm_stat | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "%s %s %s\n", f, i, w}' | tr -d .; }
past() { [ "$(date +%H:%M)" \> "$UNTIL" ] || [ "$(date +%H:%M)" = "$UNTIL" ]; }
# a stop inside $(...) ends only that subshell: the marker ends the script too
chk() { [ ! -f "$out/STOPPED" ] || exit 1; }
end_time() { [ $DRY = 1 ] && return 1; past; }

log "night-soak: variant $VARIANT, every $PERIOD s until $UNTIL, wired limit +$WIRED_MAX pages, watch $WATCH"
# until 07:00 from an evening start: the clock must first pass midnight
[ $DRY = 1 ] || ! past || [ "$(date +%H)" -ge 12 ] || stop "NS_UNTIL $UNTIL has already passed"
evening=0; [ "$(date +%H)" -ge 12 ] && evening=1
fresh; held
if [ $DRY = 1 ]; then log "DRY stage /tmp/sw/saver-wake ($WAKE_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $WAKE_BIN" | timeout 60 ssh $S xbox "mkdir -p /tmp/sw && cat > /tmp/sw/saver-wake && chmod 755 /tmp/sw/saver-wake && [ \"\$(md5 -q /tmp/sw/saver-wake)\" = $WAKE_MD5 ]") ||
    hang "staging saver-wake returned no answer or a wrong checksum"
fi
export XBOX_GUI_WAKE=/tmp/sw/saver-wake
base=""; cycle=0
while :; do
  cycle=$((cycle + 1)); start=$(date +%s); c=$(printf 'c%03d' $cycle)
  log "== cycle $cycle"
  fresh; held
  ss=$(x 'ps -axco command | grep -c "^ScreenSaverEngine$"'); chk
  if [ "$ss" != 0 ]; then
    x '/tmp/sw/saver-wake; sleep 1; ps -axco command | grep -c "^ScreenSaverEngine$" | sed "s/^/saver after wake: /"' | tee -a "$out/steps.txt" |
      grep -q 'saver after wake: 0' || { chk; stop "the screen saver did not end"; }
  fi
  if [ $VARIANT = chess ]; then
    o=$( { [ $DRY = 1 ] && d=--dry || d=; ONE_CPU_OK=1 CH_QUIT=1 CH_REDRAW_MS=500 CH_OUT=night-soak/$c CH_LEFT=GLDriver.bundle \
      CH_EXTRA="zscale 1073741824;homogeneous on" CH_APP=osx360-build/gpu/r35-out/GLDriverXenosAppG \
      CH_APP_MD5=acf774c7e40489272d1779ce33158b3b CH_SWAP=osx360-build/gpu/swapfinish/swap-finish.dylib \
      CH_SWAP_MD5=df63b0ebc19c2802f3cdfd47d742540b timeout 400 "$CHESS" $d; echo "chess exit $?"; } 2>&1 )
    printf '%s\n' "$o" > "$out/$c.txt"
    restarts=$(printf '%s\n' "$o" | grep -E '^(desktop after|FAIL)' | tr '\n' '|')
    if [ $DRY = 0 ]; then
      printf '%s\n' "$o" | grep -q '^chess exit 0$' || hang "chess.sh ended without exit 0 ($(printf '%s\n' "$o" | tail -1))"
      [ "$(printf '%s\n' "$o" | grep -c '^desktop after')" = 2 ] || stop "a GUI restart without 'desktop after': $restarts"
      [ "$(printf '%s\n' "$o" | grep -c '^still running: 0$')" = 2 ] || stop "Chess still running"
      printf '%s\n' "$o" | grep -q '^absent: 2$' || stop "conf or GPU-OFF left"
      [ "$(printf '%s\n' "$o" | grep -c 'failures 0;')" = 2 ] || stop "a GLD failure line"
    fi
    frames=$(printf '%s\n' "$o" | sed -n 's/^app: .*GPU frames \([0-9]*\), Apple frames \([0-9]*\).*/gpu \1 apple \2/p')
  else
    o=$( { [ $DRY = 1 ] && echo "DRY xbox-gui.sh restart" || timeout 300 "$GUI" restart; echo "gui exit $?"; } 2>&1 )
    printf '%s\n' "$o" > "$out/$c.txt"
    restarts=$(printf '%s\n' "$o" | grep -E '^(down after|desktop after|FAIL)' | tr '\n' '|')
    [ $DRY = 1 ] || printf '%s\n' "$o" | grep -q '^desktop after' || stop "no 'desktop after': $restarts"
    frames="-"
  fi
  [ $DRY = 1 ] && h="DRY health" || h=$(timeout 300 "$HEALTH" --no-gpu-suite "$out/$c-health.txt" 2>&1 | tail -1)
  [ -n "$h" ] || hang "the health check returned nothing"; chk
  v=$(vm); chk; set -- $v; [ -z "$base" ] && base=${3:-0}
  echo "$cycle $(date +%H:%M:%S) restarts: $restarts vm free ${1:-?} inactive ${2:-?} wired ${3:-?} frames: ${frames:-none} health: $h" | tee -a "$out/record.txt"
  case $h in "HEALTH PASS"|"DRY health") ;; *) stop "$h";; esac
  [ $DRY = 1 ] || [ $(( ${3:-0} - base )) -le $WIRED_MAX ] || stop "wired pages ${3} are more than $WIRED_MAX above the first cycle's $base"
  [ $DRY = 1 ] && { log "DRY: one cycle done"; exit 0; }
  [ "$MAX" -gt 0 ] && [ $cycle -ge "$MAX" ] && break
  [ $evening = 1 ] && [ "$(date +%H)" -lt 12 ] && evening=0
  [ $evening = 0 ] && end_time && break
  rest=$(( PERIOD - ($(date +%s) - start) )); [ $rest -gt 0 ] && sleep $rest
done
x 'rm -rf /tmp/sw; echo removed' >/dev/null; chk
log "night-soak: ended by the time limit after $cycle cycles"
"$DESK" note gpu "$(date +%H:%M:%S): night-soak ended by its time limit after $cycle cycles, every one HEALTH PASS; /tmp/sw removed" >/dev/null
