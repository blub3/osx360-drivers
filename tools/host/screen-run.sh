#!/bin/bash
# Step 4.3, g2d: one update of the screen the whole way in a program of its own on the Xbox (docs/gpu-driver-plan.md). On the
# owner's OK only, the owner at the Xbox, hands off mouse and keyboard (programs that were open are closed without saving at
# the way back: one GUI restart). One load of XenosAccel; the way back always runs (Ctrl-C too, once the running step has ended).
# WindowServer gets no plug-in, no revision, no AccelCaps and no GLD, so it has no reason to ask for a surface.
#
#   screen-run.sh [--dry] KEXT_MD5 QUERY_MD5 DRAW_MD5 GLD_MD5 RESULT_DIR
# Needs on the Xbox: /Library/OSX360Dev/XenosAccel.kext, ~/accel-probe, ~/g2d/query-probe, ~/g2d/screen-draw,
# ~/g2d/f/GLDriverXenosDisplay.bundle, XenosGPU loaded and the GPU running. Stops at the first failure. Last line: VERDICT.
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
USAGE="usage: screen-run.sh [--dry] KEXT_MD5 QUERY_MD5 DRAW_MD5 GLD_MD5 RESULT_DIR"
KEXT=${1:?$USAGE}; QUERY=${2:?$USAGE}; DRAW=${3:?$USAGE}; GLD=${4:?$USAGE}; OUT=${5:?$USAGE}
DIR=/Library/OSX360Dev/XenosAccel.kext
ID=fish.goldfish64.osx360.XenosAccel
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else $shield timeout 90 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else $shield timeout 120 "$@"; fi; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }
desk='ps -axwwo pid,command | grep -E "Resources/WindowServer -d|MacOS/Finder|MacOS/Dock" | grep -v grep | awk "{print \$1}" | tr "\n" " "; echo'

loaded=0; ending=0; interrupted=0; shield=""; verdict="NOT FINISHED"; mode=run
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
xbox "date; cd; ls -d ./accel-probe ./g2d/query-probe ./g2d/screen-draw || exit 1; kextstat | grep -i XenosAccel && exit 1; kextstat | grep -q XenosGPU || exit 1
  k=\$(md5 -q $DIR/Contents/MacOS/XenosAccel); q=\$(md5 -q ./g2d/query-probe); d=\$(md5 -q ./g2d/screen-draw); g=\$(md5 -q ./g2d/f/GLDriverXenosDisplay.bundle/GLDriverXenosDisplay); echo \"kext \$k query \$q draw \$d gld \$g\"
  [ \$k = $KEXT ] && [ \$q = $QUERY ] && [ \$d = $DRAW ] && [ \$g = $GLD ] || exit 1
  ./xenos-test status | grep -q running || exit 1
  ls -d /System/Library/Extensions/XenosNull2D.plugin /System/Library/Extensions/GLDriverXenosLog.bundle 2>/dev/null && exit 1
  ps -axww -o command | grep -i screensaver | grep -v grep && exit 1
  ./accel-probe --keys > probe-before
  ps -axww -o pid,lstart,command | grep -E '\.app/Contents|WindowServer -d' | grep -v grep | cut -c1-110; ls /var/tmp; exit 0" || { verdict="NOT STARTED: state not as expected"; exit 1; }
crashes=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')

step "link check (writes symbol files, loads nothing)"
xbox "sudo rm -rf /tmp/xs-sym; mkdir /tmp/xs-sym
  a=\$(kextstat | awk '/com.apple.iokit.IOPCIFamily/{print \$3}'); g=\$(kextstat | awk '/com.apple.iokit.IOGraphicsFamily/{print \$3}')
  sudo kextload -t -a com.apple.iokit.IOPCIFamily@\$a -a com.apple.iokit.IOGraphicsFamily@\$g -a $ID@0x1e200000 -s /tmp/xs-sym $DIR < /dev/null > /tmp/xs-link.txt 2>&1
  tail -4 /tmp/xs-link.txt; n=\$(ls /tmp/xs-sym | grep -c XenosAccel); echo \"symbol files of XenosAccel: \$n\"; u=\$(grep -ci undefined /tmp/xs-link.txt)
  sudo rm -rf /tmp/xs-sym /tmp/xs-link.txt; kextstat | grep XenosAccel && exit 1; [ \$n -ge 1 ] && [ \$u = 0 ]" || stopped "link check"

step "load"
xbox "wc -l < /var/log/system.log | tr -d ' ' > /tmp/surface-run.mark" || stopped "mark"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load --key XenosAccelPublish --key XenosAccelSurface --key XenosAccelSurfaceShape --key XenosAccelSurfaceQuery --wait 1 || stopped "load"
xbox 'kextstat | grep XenosAccel || exit 1; cd; ./accel-probe | head -8' || stopped "not loaded"
before=$(xbox "$desk")

# One run of a program: its output is kept, the result must be 0, and the desktop, the crash logs and the GPU as before.
run() {
  local name=$1 command=$2 result
  step "$name"
  if [ $DRY = 1 ]; then echo "DRY $command"; return 0; fi
  timeout 85 ssh $S xbox "cd; $command" > "$OUT/$name.log" 2>&1; result=$?
  grep -E 'FAIL|ERROR|EXPECTED|differ|updates,|update [0-9]|^display:|^gpu:' "$OUT/$name.log" | tail -16; echo "exit $result"
  [ $result = 0 ] || stopped "$name"
  local after now
  after=$(xbox "$desk")
  [ -n "$before" ] && [ "$before" = "$after" ] || stopped "a desktop process changed ($name)"
  now=$(xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash')
  [ "$now" = "$crashes" ] || stopped "crash logs: $crashes before, $now now"
  xbox 'cd; ./xenos-test status | grep -q running; s=$?; ./xenos-test status; [ $s = 0 ]' || stopped "the GPU ($name)"
  [ $interrupted = 0 ] || { verdict="STOPPED by Ctrl-C"; exit 130; }
}
draw() { echo "GL_RESOURCES=\$HOME/g2d/f/ ./g2d/screen-draw $*"; }
same() { cmp <(grep -v '^display: update\|^display: seconds' "$OUT/$1.log") <(grep -v '^display: update\|^display: seconds' "$OUT/$2.log") > /dev/null; }

run query "./g2d/query-probe --go"
for kind in refuse check show; do
  for i in 1 2 3; do run "$kind.$i" "$(draw $kind 20 1)"; done
  if [ $DRY = 0 ]; then for i in 2 3; do same "$kind.1" "$kind.$i" || stopped "the text of $kind run $i differs"; done; fi
done
for seed in 2 3; do run "check.seed$seed" "$(draw check 20 $seed)"; run "show.seed$seed" "$(draw show 20 $seed)"; done
for fault in withdrawn changed offscreen late refused limit; do run "fault.$fault" "$(draw show 6 4 $fault)"; done

wayback || stopped "the way back"
if [ $DRY = 0 ]; then
  grep -E 'surface clients opened|query clients opened' "$OUT/kernel.run.log" | cut -c17-
  set -- $(sed -n 's/.*surface clients opened \([0-9]*\), closed \([0-9]*\).*/\1 \2/p' "$OUT/kernel.run.log"); [ "${1:-x}" = "${2:-y}" ] || stopped "surface clients opened and closed differ"
  set -- $(sed -n 's/.*query clients opened \([0-9]*\), closed \([0-9]*\).*/\1 \2/p' "$OUT/kernel.run.log"); [ "${1:-x}" = "${2:-y}" ] || stopped "query clients opened and closed differ"
  grep -q 'panic' "$OUT/kernel.run.log" && stopped "panic in the kernel log"
fi
if [ $DRY = 1 ]; then verdict="DRY, nothing done"; else verdict="PASS of what this script checks"; fi
