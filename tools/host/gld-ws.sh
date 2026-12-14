#!/bin/bash
# One transition request in WindowServer with a GLD of ours, and the way back (GPU plan steps 4.1c and 4.2b,
# docs/gpu-driver-plan.md). From the computer, on the owner's OK only, the owner at the Xbox.
#
#   gld-ws.sh [--dry] GLD_BINARY RESULT_DIR
#
#   GLD_BINARY   the GLD's Mach-O on the G5 (a path there); installed as GLDriverXenosLog in /System/Library/
#                Extensions (the name XenosAccel publishes), whatever it is called
#   RESULT_DIR   where the log and the state lists are copied to on this computer (new, empty)
#   --dry        prints the steps and changes nothing
#
# Steps: state; install the bundle; publish XenosAccel with three keys; probe; one request (ws-transition --go);
# collect. Then ALWAYS, also after a failure or Ctrl-C: stop the GUI, unload XenosAccel, remove the bundle,
# compare the state, start the GUI. Open programs on the Xbox close without saving.
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
BINARY=${1:?usage: gld-ws.sh [--dry] GLD_BINARY RESULT_DIR}
OUT=${2:?usage: gld-ws.sh [--dry] GLD_BINARY RESULT_DIR}
BUNDLE=/System/Library/Extensions/GLDriverXenosLog.bundle
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -3; else timeout 60 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else timeout 110 "$@"; fi; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }

installed=0; loaded=0
back() {
  trap - EXIT INT TERM
  step "way back"
  if [ $loaded = 1 ]; then
    tool "$HERE/tools/host/xbox-gui.sh" stop || echo "FAIL GUI stop"
    tool "$HERE/tools/host/gpu-dev.sh" XenosAccel unload | tail -3
    xbox 'kextstat | grep -q XenosAccel && echo "FAIL XenosAccel still loaded" || echo "XenosAccel unloaded"'
  fi
  if [ $installed = 1 ]; then
    xbox "sudo rm -rf $BUNDLE; ls -d $BUNDLE 2>/dev/null && echo 'FAIL bundle still there' || echo 'bundle removed'"
  fi
  if [ $loaded = 1 ]; then
    xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)" || diff probe-b probe-a; rm -f probe-a probe-b'
    tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"
    tool "$HERE/tools/host/xbox-gui.sh" status
  fi
  xbox 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter; ls /Library/Logs/panic.log 2>&1; cd; ./qe-probe'
}
trap back EXIT
trap 'exit 130' INT TERM          # the way back runs once, when the current step has ended

step "state before"
xbox 'date; cd; ls -d ./accel-probe ./ws-transition ./qe-probe || exit 1; kextstat | grep -i XenosAccel && exit 1; ls -d '$BUNDLE' 2>/dev/null && exit 1; ./accel-probe --keys > probe-before; ./qe-probe; ps -axww -o pid,lstart,command | grep -E "\.app/Contents|WindowServer -d|ScreenSaver" | grep -v grep | cut -c1-110; ls /var/tmp; exit 0' || { echo "FAIL state: not as expected, nothing changed"; exit 1; }

step "install $BINARY as GLDriverXenosLog"
if [ $DRY = 1 ]; then echo "DRY copy $BINARY from the G5"; else
  installed=1
  ssh $S g5 "cat '$BINARY'" | timeout 60 ssh $S xbox "cat > /tmp/gld-binary && sudo mkdir -p $BUNDLE/Contents/MacOS &&
    sudo cp /tmp/gld-binary $BUNDLE/Contents/MacOS/GLDriverXenosLog && sudo chown -R root:wheel $BUNDLE &&
    sudo chmod -R go-w $BUNDLE && sudo chmod 755 $BUNDLE/Contents/MacOS/GLDriverXenosLog && rm /tmp/gld-binary &&
    md5 $BUNDLE/Contents/MacOS/GLDriverXenosLog" || { echo "FAIL install"; exit 1; }
  ssh $S g5 "md5 '$BINARY'"
fi

step "publish"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load --key XenosAccelPublish --key XenosAccelLogGLD --key XenosAccelCaps --wait 1
xbox 'cd; ./accel-probe | tail -4; ps -axwwo pid,command | grep -E "WindowServer -d|Finder.app|Dock.app" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo'

step "one request"
xbox 'cd; date; ./ws-transition --go; echo "exit $?"; sleep 2; date; ps -axwwo pid,command | grep -E "WindowServer -d|Finder.app|Dock.app|loginwindow.app" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo; ./qe-probe; ls -la /var/tmp; tail -4 /var/log/windowserver.log'

step "collect"
if [ $DRY = 1 ]; then echo "DRY copy the log to $OUT"; else
  ssh $S xbox 'cat /var/tmp/xenos-gld.*.log' > "$OUT/ws.log" 2>/dev/null; ls -la "$OUT"; xbox 'sudo rm -f /var/tmp/xenos-gld.*.log'
fi
