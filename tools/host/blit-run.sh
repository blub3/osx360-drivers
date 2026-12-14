#!/bin/bash
# Step 4.2d, d3: the null 2D plug-in in a program of its own on the Xbox (docs/gpu-driver-plan.md). On the owner's
# OK, the owner at the Xbox. Like gld-ws.sh: the way back always runs.
#
#   blit-run.sh [--dry] PLUGIN_DIR RESULT_DIR
#     PLUGIN_DIR   XenosNull2D.plugin on the G5 (a path there); goes to /System/Library/Extensions
#     RESULT_DIR   new folder on this computer for the logs
# Needs on the Xbox: accel-probe, blit-probe (home folder), XenosAccel with the plug-in keys in /Library/OSX360Dev.
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
PLUGIN=${1:?usage: blit-run.sh [--dry] PLUGIN_DIR RESULT_DIR}
OUT=${2:?usage: blit-run.sh [--dry] PLUGIN_DIR RESULT_DIR}
TARGET=/System/Library/Extensions/XenosNull2D.plugin
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else timeout 90 ssh $S xbox "$1"; fi; }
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
    xbox "sudo rm -rf $TARGET; ls -d $TARGET 2>/dev/null && echo 'FAIL plug-in still there' || echo 'plug-in removed'"
  fi
  if [ $loaded = 1 ]; then
    xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)" || diff probe-b probe-a; rm -f probe-a probe-b'
    tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"
    tool "$HERE/tools/host/xbox-gui.sh" status
  fi
  xbox 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter; ls /Library/Logs/panic.log 2>&1'
}
trap back EXIT
trap 'exit 130' INT TERM          # the way back runs once, when the current step has ended

step "state before"
xbox 'date; cd; ls -d ./accel-probe ./blit-probe || exit 1; kextstat | grep -i XenosAccel && exit 1; ls -d '$TARGET' 2>/dev/null && exit 1; ./accel-probe --keys > probe-before; ps -axww -o pid,lstart,command | grep -E "\.app/Contents|WindowServer -d|ScreenSaver" | grep -v grep | cut -c1-110; ls /var/tmp; exit 0' || { echo "FAIL state: not as expected, nothing changed"; exit 1; }

step "install the plug-in"
if [ $DRY = 1 ]; then echo "DRY copy $PLUGIN from the G5"; else
  installed=1
  ssh $S g5 "cd '$PLUGIN/..' && tar cf - XenosNull2D.plugin" | timeout 60 ssh $S xbox "cd /tmp && tar xf - 2>/dev/null &&
    sudo cp -R XenosNull2D.plugin /System/Library/Extensions/ && rm -rf XenosNull2D.plugin && sudo chown -R root:wheel $TARGET &&
    sudo chmod -R go-w $TARGET && md5 $TARGET/Contents/MacOS/XenosNull2D" || { echo "FAIL install"; exit 1; }
  ssh $S g5 "md5 '$PLUGIN/Contents/MacOS/XenosNull2D'"
fi

step "publish: accelerator, plug-in, revision; no AccelCaps, no GLD"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load --key XenosAccelPublish --key XenosAccelPlugIn --key XenosAccelRevision --wait 1
xbox 'cd; ./accel-probe | head -8; ps -axwwo pid,command | grep -E "WindowServer -d|Finder.app|Dock.app" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo'

step "the program"
xbox 'cd; date; ./blit-probe --go; echo "exit $?"; ls -la /var/tmp; ps -axwwo pid,command | grep -E "WindowServer -d|Finder.app|Dock.app" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo; tail -3 /var/log/windowserver.log'

step "collect"
if [ $DRY = 1 ]; then echo "DRY copy the logs to $OUT"; else
  ssh $S xbox 'cat /var/tmp/xenos-2d.*.log' > "$OUT/blit.log" 2>/dev/null; ls -la "$OUT"; cut -c1-100 "$OUT/blit.log" | head -60; xbox 'sudo rm -f /var/tmp/xenos-2d.*.log'
fi
