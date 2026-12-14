#!/bin/bash
# Step 4.4, s2: XenosAccel's surface client asked by a program of its own on the Xbox (docs/gpu-driver-plan.md). On
# the owner's OK only, the owner at the Xbox. Two loads (shapes refused, shapes accepted), each with a GUI restart in
# its way back, which always runs (Ctrl-C too, once the running step has ended). WindowServer gets no plug-in, no
# revision, no AccelCaps and no GLD, so it has no reason to ask for a surface.
#
#   surface-run.sh [--dry] KEXT_MD5 PROBE_MD5 RESULT_DIR
#     KEXT_MD5, PROBE_MD5   what must be installed on the Xbox (/Library/OSX360Dev/XenosAccel.kext, ~/surface-probe)
#     RESULT_DIR            new folder on this computer for the logs
# Needs on the Xbox: accel-probe, surface-probe (home folder). Stops at the first failure. Last line: VERDICT.
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
USAGE="usage: surface-run.sh [--dry] KEXT_MD5 PROBE_MD5 RESULT_DIR"
KEXT=${1:?$USAGE}; PROBE=${2:?$USAGE}; OUT=${3:?$USAGE}
DIR=/Library/OSX360Dev/XenosAccel.kext
ID=fish.goldfish64.osx360.XenosAccel
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else $shield timeout 90 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else $shield timeout 120 "$@"; fi; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }
desk='ps -axwwo pid,command | grep -E "Resources/WindowServer -d|MacOS/Finder|MacOS/Dock" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo'

loaded=0; ending=0; interrupted=0; shield=""; verdict="NOT FINISHED"; mode=none
# Ends the GUI, unloads, compares, starts the GUI. False if anything of it was not as it should be.
wayback() {
  local good=0
  trap 'interrupted=1' INT TERM         # not to be broken off half way: what it starts has its own session, so that
  shield="setsid -w"                    # Ctrl-C does not reach it; the run stops after the way back instead
  step "way back ($mode)"
  tool "$HERE/tools/host/xbox-gui.sh" stop || { echo "FAIL GUI stop"; good=1; }
  if ! xbox "sudo kextunload -b $ID; s=\$?; echo \"kextunload at once: exit \$s\"; exit \$s"; then
    echo "FAIL the kext did not unload at once"; good=1
    tool "$HERE/tools/host/gpu-dev.sh" XenosAccel unload | tail -3
  fi
  xbox 'kextstat | grep -q XenosAccel && { echo "FAIL XenosAccel still loaded"; exit 1; }; echo "XenosAccel not loaded"' || good=1
  if [ $DRY = 0 ]; then
    sleep 3                             # syslogd
    $shield ssh $S xbox "tail -n +\$((\$(cat /tmp/surface-run.mark) + 1)) /var/log/system.log | grep -E 'kernel.*(XenosAccel|panic|kmod|kld)'" > "$OUT/kernel.$mode.log"
    echo "kernel log: $(wc -l < "$OUT/kernel.$mode.log") lines"
    grep -E 'clients opened|withdrawn|panic' "$OUT/kernel.$mode.log" | cut -c17-
  fi
  xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)"; s=$?; [ $s = 0 ] || diff probe-b probe-a; rm -f probe-a probe-b; exit $s' || { echo "FAIL state differs"; good=1; }
  tool "$HERE/tools/host/xbox-gui.sh" start || { echo "FAIL GUI start, once more"; good=1; tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"; }
  tool "$HERE/tools/host/xbox-gui.sh" status
  loaded=0
  shield=""
  [ $ending = 1 ] || trap 'exit 130' INT TERM
  return $good
}
back() {
  ending=1
  trap - EXIT
  trap 'interrupted=1' INT TERM
  [ $loaded = 0 ] || wayback || verdict="$verdict, and the way back was not clean"
  xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep crash; ls /Library/Logs/panic.log 2>&1; ls /var/tmp; rm -f /tmp/surface-run.mark'
  echo "VERDICT $verdict"
}
trap back EXIT
trap 'exit 130' INT TERM
stopped() { verdict="FAIL $1"; echo "$verdict"; exit 1; }

step "state before"
xbox "date; cd; ls -d ./accel-probe ./surface-probe || exit 1; kextstat | grep -i XenosAccel && exit 1
  k=\$(md5 -q $DIR/Contents/MacOS/XenosAccel); p=\$(md5 -q ./surface-probe); echo \"kext \$k, probe \$p\"
  [ \$k = $KEXT ] && [ \$p = $PROBE ] || exit 1
  ls -d /System/Library/Extensions/XenosNull2D.plugin /System/Library/Extensions/GLDriverXenosLog.bundle 2>/dev/null && exit 1
  ./accel-probe --keys > probe-before
  ps -axww -o pid,lstart,command | grep -E '\.app/Contents|WindowServer -d|ScreenSaver' | grep -v grep | cut -c1-110; ls /var/tmp; exit 0" || { verdict="NOT STARTED: state not as expected"; exit 1; }
crashes=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')

step "link check (writes symbol files, loads nothing)"
xbox "sudo rm -rf /tmp/xs-sym; mkdir /tmp/xs-sym
  a=\$(kextstat | awk '/com.apple.iokit.IOPCIFamily/{print \$3}'); g=\$(kextstat | awk '/com.apple.iokit.IOGraphicsFamily/{print \$3}')
  sudo kextload -t -a com.apple.iokit.IOPCIFamily@\$a -a com.apple.iokit.IOGraphicsFamily@\$g -a $ID@0x1e200000 -s /tmp/xs-sym $DIR < /dev/null > /tmp/xs-link.txt 2>&1
  tail -4 /tmp/xs-link.txt; n=\$(ls /tmp/xs-sym | grep -c XenosAccel); echo \"symbol files of XenosAccel: \$n\"; u=\$(grep -ci undefined /tmp/xs-link.txt)
  sudo rm -rf /tmp/xs-sym /tmp/xs-link.txt; kextstat | grep XenosAccel && exit 1; [ \$n -ge 1 ] && [ \$u = 0 ]" || stopped "link check"

for mode in refuse accept; do
  keys="--key XenosAccelPublish --key XenosAccelSurface"
  [ $mode = refuse ] || keys="$keys --key XenosAccelSurfaceShape"
  step "load, shapes: $mode"
  xbox "wc -l < /var/log/system.log | tr -d ' ' > /tmp/surface-run.mark" || stopped "mark"
  loaded=1
  tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load $keys --wait 1 || stopped "load"
  xbox 'kextstat | grep XenosAccel || exit 1; cd; ./accel-probe | head -8' || stopped "not loaded"
  before=$(xbox "$desk")
  step "the program ($mode)"
  if [ $DRY = 1 ]; then echo "DRY ./surface-probe --go $mode"; else
    timeout 90 ssh $S xbox "cd; ./surface-probe --go $mode" > "$OUT/probe.$mode.log" 2>&1; result=$?
    grep -E 'FAIL|ERROR|EXPECTED|given out|after the kill' "$OUT/probe.$mode.log"; echo "exit $result"
    [ $result = 0 ] || stopped "the program ($mode)"
  fi
  after=$(xbox "$desk")
  echo "WindowServer, Finder, Dock before: $before after: $after"
  [ -n "$before" ] && [ "$before" = "$after" ] || stopped "a desktop process changed ($mode)"
  now=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')
  [ "$now" = "$crashes" ] || stopped "crash logs: $crashes before, $now now"
  wayback || stopped "the way back ($mode)"
  [ $interrupted = 0 ] || { verdict="STOPPED by Ctrl-C, after the way back ($mode)"; exit 130; }
  if [ $DRY = 0 ]; then
    given=$(sed -n 's/^surface clients given out: \([0-9]*\)$/\1/p' "$OUT/probe.$mode.log")
    counted=$(sed -n 's/.*surface clients opened \([0-9]*\), closed \([0-9]*\).*/\1 \2/p' "$OUT/kernel.$mode.log")
    echo "clients: the program says $given, the kext says opened and closed: $counted"
    [ -n "$given" ] && [ "$counted" = "$given $given" ] || stopped "client counts ($mode)"
    grep -q 'panic' "$OUT/kernel.$mode.log" && stopped "panic in the kernel log"
  fi
done
if [ $DRY = 1 ]; then verdict="DRY, nothing done"; else verdict="PASS of what this script checks"; fi
