#!/bin/bash
# l2-start3.sh: level 2's start 3 extras as one block (docs/gpu-c05-boot-plan.md, section 7, step 4: criteria 5, 7 and 8),
# on an eject start of l2b after l2-start-check.sh eject 3, under gpu's claim, hands off, the pointer at the screen's edge:
#   a) /Library/OSX360/GPU-OFF + GUI restart: qe-probe off, the new display log says "off switch"     (5, first half)
#   b) l2-scene.sh off: the GL-off references                                                          (7)
#   c) GPU-OFF removed + GUI restart: qe-probe on                                                      (5, second half)
#   d) l2-scene.sh on: the scene against the references and one direct check                           (7)
#   e) GUI restart: qe-probe on (the boot's third counted start)                                       (8)
#   f) GUI restart: qe-probe off, "limits: no start left", the start count still 3, health PASS        (8)
# Stops at the first failure and says what is left (GPU-OFF may still be there). Each restart's display log is found as
# the one newer than a mark made before the restart; without one, its lines are NOT SHOWN (qe-probe still decides).
#   l2-start3.sh [--dry]
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
[ $# = 0 ] || { echo "l2-start3: unknown argument $1"; exit 2; }
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/l2/start3-extras
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 -n xbox"
if [ $DRY = 1 ]; then
  echo "DRY l2-start3: under gpu's claim: a) touch GPU-OFF, xbox-gui.sh restart, qe-probe off, 'off switch'; b) l2-scene.sh off;"
  echo "DRY   c) rm GPU-OFF, restart, qe-probe on; d) l2-scene.sh on; e) restart, qe-probe on; f) restart, qe-probe off,"
  echo "DRY   'no start left', the count 3, xbox-health.sh --no-gpu-suite; results in $out"
  "$here/tools/gpu/l2-scene.sh" --dry off | head -3; "$here/tools/gpu/l2-scene.sh" --dry on | head -3
  exit 0
fi
"$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "l2-start3: the desk is not held by gpu; nothing done"; exit 1; }
[ ! -e "$out" ] || { echo "l2-start3: $out exists; nothing done"; exit 1; }
mkdir -p "$out"
step() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
stop() { echo "STOP $(date +%H:%M:%S): $* (GPU-OFF: $($S 'ls /Library/OSX360/GPU-OFF 2>/dev/null || echo absent'))" | tee -a "$out/steps.txt"; exit 1; }
saver() { [ "$($S 'ps -ax | grep "[S]creenSaverEngine" | wc -l' | tr -d ' ')" = 0 ] || stop "the screen saver runs"; }
restart() {   # NAME: a GUI restart, then wait for the desktop and read qe-probe and the new display log
  saver
  $S 'touch /tmp/l2-mark'
  "$here/tools/host/xbox-gui.sh" restart > "$out/$1-gui.txt" 2>&1 || stop "$1: xbox-gui.sh restart failed"
  sleep 20
  $S 'cd; ./qe-probe 2>&1' > "$out/$1-qe.txt"
  log=$($S 'ls -t $(find /var/tmp -name "xenos-display.*.log" -newer /tmp/l2-mark 2>/dev/null) 2>/dev/null | head -1')
  if [ -n "$log" ]; then $S "cat $log" > "$out/$1-display.log"; else : > "$out/$1-display.log"; echo "NOT SHOWN: $1's display log (none newer than the restart)" | tee -a "$out/steps.txt"; fi
  echo "$1: $(grep -o 'Quartz Extreme o[nf]*' "$out/$1-qe.txt" | head -1); log ${log:-none}" | tee -a "$out/steps.txt"
}
qe() { grep -q "Quartz Extreme $2\$" "$out/$1-qe.txt" || stop "$1: qe-probe is not '$2'"; }
logsays() { [ ! -s "$out/$1-display.log" ] || grep -q "$2" "$out/$1-display.log" || stop "$1: the display log does not say '$2'"; }

step "a) GPU-OFF + GUI restart"
$S 'sudo touch /Library/OSX360/GPU-OFF' || stop "a: touch GPU-OFF"
restart a; qe a off; logsays a "off switch"
step "b) l2-scene.sh off"
saver; "$here/tools/gpu/l2-scene.sh" off > "$out/b-scene.txt" 2>&1 || { tail -5 "$out/b-scene.txt"; stop "b: l2-scene.sh off"; }
tail -3 "$out/b-scene.txt"
step "c) GPU-OFF removed + GUI restart"
$S 'sudo rm /Library/OSX360/GPU-OFF' || stop "c: rm GPU-OFF"
restart c; qe c on
step "d) l2-scene.sh on"
saver; "$here/tools/gpu/l2-scene.sh" on > "$out/d-scene.txt" 2>&1 || { tail -8 "$out/d-scene.txt"; stop "d: l2-scene.sh on"; }
tail -8 "$out/d-scene.txt"
step "e) GUI restart (the third counted start)"
restart e; qe e on
step "f) GUI restart (the guard must refuse)"
restart f; qe f off; logsays f "no start left"
$S 'sudo cat /var/tmp/xenos-gld-starts' | tee "$out/f-starts.txt"
grep -q " 3$" "$out/f-starts.txt" || stop "f: the start count is not 3"
"$here/tools/host/xbox-health.sh" --no-gpu-suite "$out/health.out" 2>&1 | tail -1 | tee "$out/health-line.txt"
grep -q "HEALTH PASS" "$out/health-line.txt" || stop "f: health"
step "l2 start 3 extras: PASS (criteria 5, 7 and 8; the owner's eye for each desktop)"
