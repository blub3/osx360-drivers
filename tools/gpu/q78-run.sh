#!/bin/bash
# q78-run.sh: queue 78, one l2b start: the Dock with GLD r14b under 77's line plus `texlog layers` (the misses by kind, item 1's
# measurement; the layer limit 640, item 2), then A1 with r13b's App GLD (part c). Criteria in the queue row and
# docs/gpu-driver-plan.md, written before the run. One phase per call, in this order, all under gpu's claim:
#   install   before the l2b start: l2-install.sh install with GLD r14b and XenosNull2D, 57's line (the login: GLD start 1)
#   (the l2b start by eject, the owner's go)
#   on        the line LINE78, a GUI restart (GLD start 2), its 'display: layers (r14)' line awaited
#   check     the direct check by hand (l2-scene's background step reads the stale CPU surface under lazy at the full cap)
#   markers   the marker loop for the owner's Dock action (use-markers.sh, in the background)
#   stop      the marker loop stopped, the display log copied (no line change, no GUI restart)
#   a1        part (c): a1.sh with r13b's App GLD into gpu-work/a1-q78 (GPU-OFF + GUI restart: no GLD start; its way back is a GUI
#             restart with GPU-OFF removed: GLD start 3, LINE78 still)
#   remove    l2-install.sh remove, verify, next-boot.sh, xbox-health.sh --no-gpu-suite (WindowServer holds the GLD until the next start)
#   cut LOG MARKS name=HH:MM:SS ... end=HH:MM:SS   (this computer only) dock-cut.py, and the texlog lines
#   q78-run.sh [--dry] PHASE      --dry prints every step and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
phase=${1:?usage: q78-run.sh [--dry] install|on|check|markers|stop|a1|remove|cut}
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; work=$top/gpu-work/q78
D=; [ $DRY = 1 ] && D=--dry
GLD=osx360-build/gpu/r14b-out/GLDriverXenos-direct; GLDMD5=65e286cb4e0b0179ad333db6541b8dbf
PLUG=osx360-build/tools-out/null2d/XenosNull2D.plugin; PLUGMD5=9ebd189035ec3f384871720f9d1a2270
LINE57='direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick'
LINE78='direct 2147483647 2073600 3 paced cache lazy private pictures alphazero texlog reuse quick filter frac warp layers'
APP=osx360-build/gpu/r13b-out/GLDriverXenosApp; APPMD5=27cbddaddf2790f6abbab37727d3c8ca
CONF=/Library/OSX360/XenosGLD.conf; OFF=/Library/OSX360/GPU-OFF
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
case $phase in cut) ;; install|on|check|markers|stop|a1|remove)
  [ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q78-run: the desk is not held by gpu; nothing done"; exit 1; } ;;
  *) echo "q78-run: unknown phase $phase"; exit 2;; esac
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1"; else timeout 120 ssh $S -n xbox "$1"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else "$@"; fi; }
stop() { echo "q78-run $phase: FAIL $*"; exit 1; }
setline() {   # the conf line as l2-install.sh writes it (root:wheel 644), then checked
  case "$1" in direct\ *) ;; *) stop "not a direct line";; esac
  [ ${#1} -lt 120 ] || stop "the line is too long"
  xbox "echo '$1' > /tmp/q78-conf && sudo cp /tmp/q78-conf $CONF && rm /tmp/q78-conf && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" || stop "conf"
  [ $DRY = 1 ] || [ "$(xbox "cat $CONF")" = "$1" ] || stop "the conf line did not take"
}
server_log() { [ $DRY = 1 ] && { echo /var/tmp/xenos-display.PID.log; return; }; xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1' | sed 's|^\([0-9]*\)$|/var/tmp/xenos-display.\1.log|'; }
date
[ $DRY = 1 ] || mkdir -p "$work"
case $phase in
install)
  "$here/tools/host/l2-install.sh" $D install "$GLD" $GLDMD5 "$PLUG" $PLUGMD5 "$LINE57" || stop "install"
  tool "$top/coordination/xbox/next-boot.sh" ;;
on)
  setline "$LINE78"
  xbox "ls $OFF 2>&1 | grep -q 'No such' && echo 'GPU-OFF absent'" || stop "GPU-OFF is there"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart"
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] || xbox "for i in \$(jot 30); do grep -m1 'display: layers (r14)' $log && grep -m1 'display: texlog' $log && exit 0; sleep 1; done; exit 1" ||
    stop "the GLD did not take the line (no 'display: layers (r14)' and texlog lines in 30 s)" ;;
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
  sleep 3; mkdir -p "$work"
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
    grep -a "display: texlog\|display: texture cache" "$work/$(basename "$log")" | tail -4
  fi ;;
a1)
  A1_APP=$APP A1_APP_MD5=$APPMD5 A1_OUT=a1-q78 "$here/tools/gpu/a1.sh" $D ;;
remove)
  "$here/tools/host/l2-install.sh" $D remove || stop "remove"
  tool "$here/tools/host/l2-install.sh" verify
  tool "$top/coordination/xbox/next-boot.sh"
  tool "$here/tools/host/xbox-health.sh" --no-gpu-suite "$work/health.txt" | tail -1 ;;
cut)
  shift; python3 -I "$here/tools/gpu/dock-cut.py" "$@"; grep -a "display: texlog" "$1" ;;
esac
date
