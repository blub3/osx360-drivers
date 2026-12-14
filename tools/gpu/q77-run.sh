#!/bin/bash
# q77-run.sh: queue 77 (b), the Dock with GLD r13 under `filter frac warp` (criteria in the queue row and docs/gpu-driver-plan.md 2026-12-13,
# written before the run). One phase per call, in this order, all under gpu's claim and part (a) first (warp-run.sh with r13c's warp-test, seeds 69 and 77):
#   install   before the l2b start: l2-install.sh install with GLD r13 and XenosNull2D, 57's line (no filter, frac, warp)
#   (the l2b start by eject, the owner's go; queue 77 (a) on it: warp-run.sh)
#   off       GPU-OFF and a GUI restart, then l2-scene.sh off (the GL-off references); old scene folders moved aside first.
#             A start with GPU-OFF takes none of the GLD's three starts (xenos_limits_take_conf checks it first).
#   (queue 77 (a) here: warp-run.sh, with the desktop on software, so the self-test is alone on the GPU)
#   on        the warp line, GPU-OFF removed, a GUI restart (the GLD's start 2), then l2-scene.sh on (scene + direct check)
#   again     only after a KNOWN FRAME FAULT in 'on': scene-on moved aside, l2-scene.sh on once more (the same start)
#   markers   the marker loop for the owner's actions on the same start (use-markers.sh, in the background)
#   back      the marker loop stopped, the display log copied, 57's line and a GUI restart (start 3)
#   remove    l2-install.sh remove, verify, next-boot.sh, xbox-health.sh
#   cut LOG MARKS name=HH:MM:SS ... end=HH:MM:SS   (this computer only) the numbers against the criteria (dock-cut.py)
#   q77-run.sh [--dry] PHASE      --dry prints every step and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
phase=${1:?usage: q77-run.sh [--dry] install|off|on|again|markers|back|remove|cut}
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; work=$top/gpu-work/q77
D=; [ $DRY = 1 ] && D=--dry
GLD=osx360-build/gpu/r13-out/GLDriverXenos-direct; GLDMD5=5a8f9c338c2e22277a263030f125b946
PLUG=osx360-build/tools-out/null2d/XenosNull2D.plugin; PLUGMD5=9ebd189035ec3f384871720f9d1a2270
LINE57='direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick'
LINEWARP='direct 2147483647 2073600 3 paced cache lazy private pictures alphazero reuse quick filter frac warp'
CONF=/Library/OSX360/XenosGLD.conf; OFF=/Library/OSX360/GPU-OFF
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
case $phase in cut) ;; install|off|on|again|markers|back|remove)
  [ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q77-run: the desk is not held by gpu; nothing done"; exit 1; } ;;
  *) echo "q77-run: unknown phase $phase"; exit 2;; esac
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1"; else timeout 120 ssh $S -n xbox "$1"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else "$@"; fi; }
stop() { echo "q77-run $phase: FAIL $*"; exit 1; }
setline() {   # the conf line as l2-install.sh writes it (root:wheel 644), then checked
  case "$1" in direct\ *) ;; *) stop "not a direct line";; esac
  [ ${#1} -lt 120 ] || stop "the line is too long"
  xbox "echo '$1' > /tmp/q77-conf && sudo cp /tmp/q77-conf $CONF && rm /tmp/q77-conf && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" || stop "conf"
  [ $DRY = 1 ] || [ "$(xbox "cat $CONF")" = "$1" ] || stop "the conf line did not take"
}
server_log() { [ $DRY = 1 ] && { echo /var/tmp/xenos-display.PID.log; return; }; xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1' | sed 's|^\([0-9]*\)$|/var/tmp/xenos-display.\1.log|'; }
date
[ $DRY = 1 ] || mkdir -p "$work"
case $phase in
install)
  "$here/tools/host/l2-install.sh" $D install "$GLD" $GLDMD5 "$PLUG" $PLUGMD5 "$LINE57" || stop "install"
  tool "$top/coordination/xbox/next-boot.sh" ;;
off)
  for d in scene-ref scene-on; do
    [ -e "$top/gpu-work/l2/$d" ] && tool mv "$top/gpu-work/l2/$d" "$top/gpu-work/l2/$d.before-q77-$(date +%H%M%S)"
  done
  xbox "sudo touch $OFF && ls -l $OFF" || stop "GPU-OFF"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart"
  "$here/tools/gpu/l2-scene.sh" $D off || stop "l2-scene off" ;;
on)
  setline "$LINEWARP"
  xbox "sudo rm -f $OFF; ls $OFF 2>&1 | grep -q 'No such' && echo 'GPU-OFF removed'" || stop "GPU-OFF still there"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart"
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] || xbox "for i in \$(jot 30); do grep -m1 'display: warp (r12)' $log && exit 0; sleep 1; done; exit 1" || stop "the GLD did not take warp (no 'display: warp (r12)' line in 30 s)"
  "$here/tools/gpu/l2-scene.sh" $D on; s=$?
  echo "l2-scene on exit $s (0: PASS). A FAIL whose only differing pixels are the known 96 on the moved window's frame at step 1: KNOWN FRAME FAULT, run 'on' once more (queue row 77); any other: FAIL, go to 'back'" ;;
again)
  [ $DRY = 1 ] || [ -d "$top/gpu-work/l2/scene-on" ] || stop "no scene-on to move aside"
  tool mv "$top/gpu-work/l2/scene-on" "$top/gpu-work/l2/scene-on.run1-$(date +%H%M%S)"
  "$here/tools/gpu/l2-scene.sh" $D on; echo "l2-scene on (run 2) exit $?" ;;
markers)
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] && { echo "DRY $here/tools/gpu/use-markers.sh $log $work/markers.txt & (pid into $work/markers.pid)"; exit 0; }
  [ -e "$work/markers.txt" ] && stop "$work/markers.txt exists"
  echo "$log" > "$work/display-log-name"
  nohup "$here/tools/gpu/use-markers.sh" "$log" "$work/markers.txt" > "$work/markers.out" 2>&1 & echo $! > "$work/markers.pid"
  sleep 6; tail -1 "$work/markers.txt" || stop "no marker line" ;;
back)
  if [ $DRY = 1 ]; then echo "DRY kill \$(cat $work/markers.pid); copy the display log to $work"; else
    [ -f "$work/markers.pid" ] && kill "$(cat "$work/markers.pid")" 2>/dev/null; rm -f "$work/markers.pid"
    log=$(cat "$work/display-log-name" 2>/dev/null || server_log)
    xbox "sudo cat $log" > "$work/$(basename "$log")" || echo "the display log could not be copied"
    ls -l "$work"
  fi
  setline "$LINE57"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart" ;;
remove)
  "$here/tools/host/l2-install.sh" $D remove || stop "remove"
  tool "$here/tools/host/l2-install.sh" verify
  tool "$top/coordination/xbox/next-boot.sh"
  tool "$here/tools/host/xbox-health.sh" "$work/health.txt" | tail -1 ;;
cut)
  shift; python3 -I "$here/tools/gpu/dock-cut.py" "$@" ;;
esac
date
