#!/bin/bash
# l2-scene.sh: criterion 7 of the level-2 sitting (docs/gpu-c05-boot-plan.md, sections 4 and 7) with the installed pieces:
# the tiny scene against GL-off references, and one direct check. ws-g3.sh's steps (capture_background, capture_scene,
# run_scene, direct_check, ws-scene.py) without its install, its hand load or its way back, since on an l2a start everything
# is already in place. Same scene program and options as queue 51 (r7's ws-scene, lazy direct with the wide settle band).
# Start 5 of the sitting, under gpu's claim, hands off, the pointer at the edge of the screen:
#   l2-scene.sh off      with /Library/OSX360/GPU-OFF and a GUI restart done (qe-probe off): stage ws-scene, capture the
#                        GL-off background and the reference scene into gpu-work/l2/scene-ref
#   l2-scene.sh on       with GPU-OFF removed and a GUI restart done (qe-probe on): the background checked against the
#                        reference, the scene run and compared (ws-scene.py), one direct check (0 pixels over 2)
#   l2-scene.sh --dry off|on   prints the commands
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
desk_held() {   # 2026-12-12: no Xbox step without gpu's claim (a dry run is the only exception)
  [ $DRY = 1 ] || "$(cd "$(dirname "$0")/../../.." && pwd)/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "$(basename "$0"): the desk is not held by gpu; nothing done"; exit 1; }
}
phase=${1:?off|on}
case $phase in off|on) desk_held;; esac
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; base=$top/gpu-work/l2
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
SCENE_G5=osx360-build/gpu/r7-out/ws-scene; SCENE_MD5=6afc56807484b62dd057cccc3a2615b1; BIN=/tmp/l2-ws-scene
DIRECT_CHECK=/var/tmp/xenos-direct-check
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -3; else timeout 90 ssh $S xbox "$1"; fi; }
stop() { echo "l2-scene $phase: FAIL $*"; exit 1; }
qe() { xbox 'cd; ./qe-probe'; }
capture() {   # DEST PROGRAM_OPTIONS [DISPLAY_LOG]
  local dir status n
  [ $DRY = 1 ] && { xbox "$BIN $2 TEMP_DIR ${3:-}"; return 0; }
  dir=$(xbox 'mktemp -d /tmp/l2-scene.XXXXXX') || return 2
  xbox "$BIN $2 '$dir' ${3:-}"; status=$?
  if [ "$status" = 0 ]; then mkdir -p "$1"; for n in 0 1 2 3 4; do xbox "cat '$dir/step$n'" > "$1/step$n" || return 2; done; fi
  xbox "rm -f '$dir'/step[0-4]; rmdir '$dir'"
  return "$status"
}
early_in_minute() {   # ws-g3.sh, b07-4b: the menu bar clock's minute update must not fall into the scene
  local sec; [ $DRY = 1 ] && return 0; sec=$(xbox 'date +%S'); sec=$((10#${sec:-0}))
  if [ "$sec" -gt 5 ]; then echo "waiting $((61 - sec)) s for the start of a minute"; sleep $((61 - sec)); fi
}
date
case $phase in
off)
  [ $DRY = 1 ] || [ ! -e "$base/scene-ref" ] || stop "$base/scene-ref exists"
  state=$(qe); echo "$state"
  [ $DRY = 1 ] || { grep -q 'Quartz Extreme off$' <<< "$state" && grep -q '^server states: GL compositor (7) 0,' <<< "$state"; } || stop "the references need GL off (GPU-OFF and a GUI restart first)"
  if [ $DRY = 1 ]; then echo "DRY copy $SCENE_G5 ($SCENE_MD5) to $BIN"; else
    (set -o pipefail; timeout 60 ssh $S g5 "cat $SCENE_G5" | timeout 60 ssh $S xbox "cat > $BIN && chmod 700 $BIN && [ \$(md5 -q $BIN) = $SCENE_MD5 ]") || stop "ws-scene copy"
    mkdir -p "$base/scene-ref"
  fi
  if [ $DRY = 1 ]; then xbox "$BIN --tiny-background"; else xbox "$BIN --tiny-background" > "$base/scene-ref/background" || stop "GL-off background"; fi
  capture "$base/scene-ref/scene" --tiny || stop "GL-off reference scene"
  echo "l2-scene off: references in $base/scene-ref" ;;
on)
  [ $DRY = 1 ] || [ -d "$base/scene-ref/scene" ] || stop "no references (run l2-scene.sh off first)"
  [ $DRY = 1 ] || [ ! -e "$base/scene-on" ] || stop "$base/scene-on exists"
  [ $DRY = 1 ] || mkdir -p "$base/scene-on"
  state=$(qe); echo "$state"
  [ $DRY = 1 ] || { grep -q 'Quartz Extreme on$' <<< "$state" && grep -q '^server states: GL compositor (7) 1,' <<< "$state"; } || stop "GL is not on"
  server=$(xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1')
  log=/var/tmp/xenos-display.$server.log; echo "WindowServer $server, display log $log"
  if [ $DRY = 1 ]; then xbox "$BIN --tiny-background-settle-wide"; else
    xbox "$BIN --tiny-background-settle-wide" > "$base/scene-on/background" || stop "background"
    python3 -I "$here/tools/gpu/ws-scene.py" --background "$base/scene-ref/background" "$base/scene-on/background" ||
      stop "the background differs from the GL-off reference (a window or the pointer in the area)"
  fi
  xbox "sudo rm -f $DIRECT_CHECK"
  early_in_minute
  steps=$base/scene-on/scene-steps.log; [ $DRY = 1 ] && steps=/dev/null
  capture "$base/scene-on/scene" --tiny-settle-wide "$log" | tee "$steps"
  [ "${PIPESTATUS[0]}" = 0 ] || stop "the scene (3: the window covered or the pointer in the way)"
  # 2026-12-12 start 3: PIPESTATUS was read after the separate "[ $DRY = 1 ]" test, so every real run stopped here
  if [ $DRY = 0 ]; then
    python3 -I "$here/tools/gpu/ws-scene.py" "$base/scene-ref/scene" "$base/scene-on/scene" | tee "$base/scene-on/compare.txt"
    [ "${PIPESTATUS[0]}" = 0 ] || stop "the scene differs from the GL-off reference"
  fi
  before=0; [ $DRY = 1 ] || before=$(xbox "grep -c '^display: direct check' $log")
  xbox "sudo touch $DIRECT_CHECK && sudo chown windowserver:windowserver $DIRECT_CHECK"
  early_in_minute
  capture "$base/scene-on/scene-direct-check" --tiny-settle-wide "$log" > /dev/null || echo "the scene for the direct check ended with $?"
  [ $DRY = 1 ] && exit 0
  xbox "for i in 1 2 3 4 5 6 7 8 9 10; do [ -e $DIRECT_CHECK ] || exit 0; sleep 1; done; exit 1" || stop "no update took the direct check"
  sleep 3
  xbox "grep '^display: direct check' $log" | tail -n +$((before + 1)) | tee "$base/scene-on/direct-check.txt"
  grep -q "by more than 2" "$base/scene-on/direct-check.txt" || stop "no direct check result"
  grep -o "[0-9]* by more than 2" "$base/scene-on/direct-check.txt" | grep -qv "^0 " && stop "direct check: pixels over 2"
  xbox "grep -c '^display: given up' $log" | sed 's/^/given up lines: /'
  echo "l2-scene on: PASS (scene as the GL-off reference, direct check 0 pixels over 2)" ;;
*) sed -n 2,13p "$0"; exit 2 ;;
esac
