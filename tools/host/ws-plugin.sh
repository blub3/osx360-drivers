#!/bin/bash
# Step 4.2d, d4: WindowServer started with the null 2D plug-in (docs/gpu-driver-plan.md). From the computer, on the
# owner's OK only, the owner at the Xbox. Open programs close without saving (two GUI restarts).
#
#   ws-plugin.sh [--dry] PLUGIN_DIR RESULT_DIR
#     PLUGIN_DIR   XenosNull2D.plugin on the G5 (a path there); goes to /System/Library/Extensions
#     RESULT_DIR   new folder on this computer for the logs
#
# Publishes the accelerator, the plug-in and the revision (no AccelCaps, no GLD), restarts the GUI, looks at
# WindowServer for a while, makes a window come and go, collects the logs. ALWAYS the way back: GUI stop, unload,
# remove the plug-in, compare the state, GUI start (Ctrl-C too, once the running step has ended). It comes early if the desktop is not there after 60 s or if
# WindowServer changed its process number in the watch. SSH does not depend on WindowServer.
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
PLUGIN=${1:?usage: ws-plugin.sh [--dry] PLUGIN_DIR RESULT_DIR}
OUT=${2:?usage: ws-plugin.sh [--dry] PLUGIN_DIR RESULT_DIR}
TARGET=/System/Library/Extensions/XenosNull2D.plugin
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else timeout 90 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else timeout 120 "$@"; fi; }
ws() { timeout 30 ssh $S xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1'; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }

installed=0; loaded=0; verdict="NOT FINISHED"
back() {
  trap - EXIT INT TERM
  step "way back"
  if [ $loaded = 1 ]; then
    tool "$HERE/tools/host/xbox-gui.sh" stop || echo "FAIL GUI stop"
    tool "$HERE/tools/host/gpu-dev.sh" XenosAccel unload | tail -3
    xbox 'kextstat | grep -q XenosAccel && echo "FAIL XenosAccel still loaded" || echo "XenosAccel unloaded"'
  fi
  if [ $installed = 1 ]; then
    xbox "sudo rm -rf $TARGET; ls -d $TARGET 2>/dev/null && echo 'FAIL plug-in still there' || echo 'plug-in removed'"
  fi
  if [ $loaded = 1 ]; then
    xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)" || diff probe-b probe-a; rm -f probe-a probe-b'
    tool "$HERE/tools/host/xbox-gui.sh" start || { echo "FAIL GUI start, once more"; tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"; }
    tool "$HERE/tools/host/xbox-gui.sh" status
  fi
  xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep crash; ls /Library/Logs/panic.log 2>&1'
  echo "VERDICT $verdict"
}
trap back EXIT
trap 'exit 130' INT TERM          # the way back runs once, when the current step has ended

step "state before"
xbox 'date; cd; ls -d ./accel-probe ./ws-transition ./qe-probe || exit 1; kextstat | grep -i XenosAccel && exit 1; ls -d '$TARGET' 2>/dev/null && exit 1; ./accel-probe --keys > probe-before; ./qe-probe; ps -axww -o pid,lstart,command | grep -E "\.app/Contents|WindowServer -d|ScreenSaver" | grep -v grep | cut -c1-110; ls /var/tmp; exit 0' || { verdict="NOT STARTED: state not as expected"; echo "FAIL state: not as expected, nothing changed"; exit 1; }
crashes=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')

step "install the plug-in"
if [ $DRY = 1 ]; then echo "DRY copy $PLUGIN from the G5"; else
  installed=1
  ssh $S g5 "cd '$PLUGIN/..' && tar cf - XenosNull2D.plugin" | timeout 60 ssh $S xbox "cd /tmp && tar xf - 2>/dev/null &&
    sudo cp -R XenosNull2D.plugin /System/Library/Extensions/ && rm -rf XenosNull2D.plugin && sudo chown -R root:wheel $TARGET &&
    sudo chmod -R go-w $TARGET && md5 $TARGET/Contents/MacOS/XenosNull2D" || { verdict="FAIL install"; echo "$verdict"; exit 1; }
fi

step "publish: accelerator, plug-in, revision; no AccelCaps, no GLD"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load --key XenosAccelPublish --key XenosAccelPlugIn --key XenosAccelRevision --wait 1 || { verdict="FAIL publish"; exit 1; }
xbox 'cd; ./accel-probe | head -8'

step "GUI restart with the plug-in published"
tool "$HERE/tools/host/xbox-gui.sh" restart || { verdict="FAIL the desktop did not come up"; echo "$verdict"; exit 1; }
tool "$HERE/tools/host/xbox-gui.sh" status

step "watch"
if [ $DRY = 0 ]; then
  one=$(ws); sleep 10; two=$(ws); sleep 10; three=$(ws)
  echo "WindowServer $one, $two, $three"
  if [ -z "$one" ] || [ "$one" != "$two" ] || [ "$two" != "$three" ]; then verdict="FAIL WindowServer is not stable"; echo "$verdict"; exit 1; fi
  now=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')
  echo "crash logs before $crashes, now $now"
fi
xbox 'cd; ./qe-probe; ./ws-transition --dry; ls -la /var/tmp; grep -c . /var/log/windowserver.log; tail -5 /var/log/windowserver.log'
verdict="finished"

step "collect"
if [ $DRY = 1 ]; then echo "DRY copy the logs to $OUT"; else
  ssh $S xbox 'cat /var/tmp/xenos-2d.*.log' > "$OUT/plugin.log" 2>/dev/null; ls -la "$OUT"; cut -c1-110 "$OUT/plugin.log" | head -80; xbox 'sudo rm -f /var/tmp/xenos-2d.*.log'
fi
