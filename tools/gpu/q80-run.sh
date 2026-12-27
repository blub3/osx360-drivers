#!/bin/bash
# q80-run.sh: queue 80, one l2b start, GLD r16: the owner's Dock twice on one boot, (a) under 78's line (texlog layers), then
# (b) the same line plus `shear` (r16, decision 36: the refused drawings inside large updates drawn as warps). Criteria in the queue row and docs/gpu-driver-plan.md,
# written before the run. One phase per call, in this order, all under gpu's claim:
#   install          before the l2b start: l2-install.sh install with GLD r16 and XenosNull2D, 57's line (the login: GLD start 1)
#   (the l2b start by eject, the owner's go)
#   on PART          PART a: LINEA, b: LINEB; a GUI restart (GLD start 2 or 3), its r14/r16 lines awaited
#   check PART       the direct check by hand (l2-scene's background step reads the stale CPU surface under lazy at the full cap)
#   markers PART     the marker loop for the owner's Dock action (use-markers.sh, in the background)
#   stop PART        the marker loop stopped, the display log copied to gpu-work/q80/PART
#   remove           l2-install.sh remove, verify, next-boot.sh, xbox-health.sh --no-gpu-suite
#   cut LOG MARKS name=HH:MM:SS ... end=HH:MM:SS   (this computer only) dock-cut.py, and the texlog and shear lines
#   q80-run.sh [--dry] PHASE [PART]      --dry prints every step and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
phase=${1:?usage: q80-run.sh [--dry] install|on|check|markers|stop|remove|cut [a|b]}
PART=${2:-}
case $phase in on|check|markers|stop) case $PART in a|b) ;; *) echo "q80-run: $phase needs a or b"; exit 2;; esac;; esac
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; work=$top/gpu-work/q80/${PART:-none}
D=; [ $DRY = 1 ] && D=--dry
GLD=osx360-build/gpu/r16-out/GLDriverXenos-direct; GLDMD5=381e1642537298dca1f8b131daa5e240
PLUG=osx360-build/tools-out/null2d/XenosNull2D.plugin; PLUGMD5=9ebd189035ec3f384871720f9d1a2270
LINE57='direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick'
LINEA='direct 2147483647 2073600 3 paced cache lazy private pictures alphazero texlog reuse quick filter frac warp layers'
LINEB="$LINEA shear"   # 120 characters: the GLD takes up to 125 and a newline
CONF=/Library/OSX360/XenosGLD.conf; OFF=/Library/OSX360/GPU-OFF
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
case $phase in cut) ;; install|on|check|markers|stop|remove)
  [ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q80-run: the desk is not held by gpu; nothing done"; exit 1; } ;;
  *) echo "q80-run: unknown phase $phase"; exit 2;; esac
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1"; else timeout 120 ssh $S -n xbox "$1"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else "$@"; fi; }
stop() { echo "q80-run $phase: FAIL $*"; exit 1; }
setline() {   # the conf line as l2-install.sh writes it (root:wheel 644), then checked
  case "$1" in direct\ *) ;; *) stop "not a direct line";; esac
  [ ${#1} -le 125 ] || stop "the line is too long"
  xbox "echo '$1' > /tmp/q80-conf && sudo cp /tmp/q80-conf $CONF && rm /tmp/q80-conf && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" || stop "conf"
  [ $DRY = 1 ] || [ "$(xbox "cat $CONF")" = "$1" ] || stop "the conf line did not take"
}
server_log() { [ $DRY = 1 ] && { echo /var/tmp/xenos-display.PID.log; return; }; xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1' | { read p; xbox "ls -t /var/tmp/xenos-display.$p.log /var/tmp/xenos-display.$p.[0-9]*.log 2>/dev/null | head -1"; }; }   # 79: the newest log of that PID (a taken name gets .1)
date
[ $DRY = 1 ] || mkdir -p "$work"
case $phase in
install)
  "$here/tools/host/l2-install.sh" $D install "$GLD" $GLDMD5 "$PLUG" $PLUGMD5 "$LINE57" || stop "install"
  tool "$top/coordination/xbox/next-boot.sh" ;;
on)
  if [ $PART = a ]; then setline "$LINEA"; else setline "$LINEB"; fi
  xbox "ls $OFF 2>&1 | grep -q 'No such' && echo 'GPU-OFF absent'" || stop "GPU-OFF is there"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart"
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] || xbox "for i in \$(jot 30); do grep -m1 'display: layers (r14)' $log && grep -m1 'display: texlog' $log && { [ $PART = a ] || grep -m1 'display: shear (r16)' $log; } && exit 0; sleep 1; done; exit 1" ||
    stop "the GLD did not take the line (no r14, texlog or r16 lines in 30 s)" ;;
check)
  log=$(server_log); DC=/var/tmp/xenos-direct-check; echo "display log $log"
  before=0; [ $DRY = 1 ] || before=$(xbox "grep -c '^display: direct check' $log")
  if [ $DRY = 1 ]; then echo "DRY copy osx360-build/gpu/r7-out/ws-scene (6afc5680...) to /tmp/l2-ws-scene unless there"; else
    xbox "[ \$(md5 -q /tmp/l2-ws-scene 2>/dev/null) = 6afc56807484b62dd057cccc3a2615b1 ]" ||
      (set -o pipefail; timeout 60 ssh $S -n g5 "cat osx360-build/gpu/r7-out/ws-scene" |
        timeout 60 ssh $S xbox "cat > /tmp/l2-ws-scene && chmod 700 /tmp/l2-ws-scene && [ \$(md5 -q /tmp/l2-ws-scene) = 6afc56807484b62dd057cccc3a2615b1 ]") ||
      stop "ws-scene copy"
  fi
  xbox "sudo touch $DC && sudo chown windowserver:windowserver $DC"
  dir=$(xbox 'mktemp -d /tmp/l2-scene.XXXXXX'); [ $DRY = 1 ] && dir=TEMP
  xbox "/tmp/l2-ws-scene --tiny-settle-wide '$dir' $log" | tail -2   # its scene may not start; any update takes the check
  xbox "rm -f '$dir'/step[0-4]; rmdir '$dir'"
  xbox "for i in 1 2 3 4 5 6 7 8 9 10; do [ -e $DC ] || exit 0; sleep 1; done; exit 1" || stop "no update took the direct check"
  [ $DRY = 1 ] && exit 0
  mkdir -p "$work"   # 79a: the result line can come seconds after the file is taken; wait up to 20 s for it
  xbox "for i in \$(jot 20); do [ \$(grep -c '^display: direct check' $log) -ge $((before + 2)) ] && exit 0; sleep 1; done; exit 0"
  xbox "grep '^display: direct check' $log" | tail -n +$((before + 1)) | tee "$work/direct-check.txt"
  xbox "grep -c '^display: given up' $log" | sed 's/^/given up lines: /'
  grep -q "0 pixels differ\|, 0 by more than 2" "$work/direct-check.txt" && echo "direct check: PASS (0 over 2)" || stop "direct check not exact" ;;
markers)
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] && { echo "DRY $here/tools/gpu/use-markers.sh $log $work/markers.txt & (pid into $work/markers.pid)"; exit 0; }
  [ -e "$work/markers.txt" ] && stop "$work/markers.txt exists"
  echo "$log" > "$work/display-log-name"
  nohup "$here/tools/gpu/use-markers.sh" "$log" "$work/markers.txt" > "$work/markers.out" 2>&1 & echo $! > "$work/markers.pid"
  sleep 6; tail -1 "$work/markers.txt" || stop "no marker line" ;;
stop)
  if [ $DRY = 1 ]; then echo "DRY kill \$(cat $work/markers.pid); copy the display log to $work"; else
    [ -f "$work/markers.pid" ] && kill "$(cat "$work/markers.pid")" 2>/dev/null; rm -f "$work/markers.pid"
    log=$(cat "$work/display-log-name" 2>/dev/null || server_log)
    xbox "sudo cat $log" > "$work/$(basename "$log")" || echo "the display log could not be copied"
    grep -a "display: texlog\|display: texture cache\|display: shear" "$work/$(basename "$log")" | tail -5
  fi ;;
remove)
  "$here/tools/host/l2-install.sh" $D remove || stop "remove"
  tool "$here/tools/host/l2-install.sh" verify
  tool "$top/coordination/xbox/next-boot.sh"
  tool "$here/tools/host/xbox-health.sh" --no-gpu-suite "$work/health.txt" | tail -1 ;;
cut)
  shift; python3 -I "$here/tools/gpu/dock-cut.py" "$@"; grep -a "display: texlog\|display: shear" "$1" | tail -4 ;;
esac
date
