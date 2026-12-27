#!/bin/bash
# b20-run.sh: the two tries of b20 (the gated EDRAM training, decision 8; plan log, entry of 2026-12-07 07:05: criteria).
# Each try is one load on a fresh start of the default rfsh1 in base state, released to gpu by the lead, on the owner's
# word for that start. No restart.
#   b20-run.sh stage          claim; stage b20 (db18457a, from the G5's gpu-b20) as /Library/OSX360Dev/xenos-b20 with b11's
#                             keys (CACHED=1) plus XenosGPUEdramInit; plist b11's plus that key; Tiger's link check (a look).
#   b20-run.sh run aurora     try (ii), a start through Aurora: the gate must stay closed (no stream pass, no training); load, dumps, health, then b11's sheet
#                             (short seed paced vblank sweep drawn, health after each). The pointer moves by program ~4 min.
#   b20-run.sh run eject      try (i), an eject start: the gate must train; load, dumps, health, dock-burst 300 private,
#                             dock-burst 300, health (the strip at the Dock's place ~20 s twice).
#   b20-run.sh --dry          prints this and the desk.
# Results in gpu-work/b20/<route>. XenosGPU stays loaded until the next restart (one start per boot).
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")/../.." && pwd); top=$(cd "$here/.." && pwd); work=$top/gpu-work/b20
desk=$top/coordination/xbox/desk.sh
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
KEXT_MD5=db18457a9e579a81a5f0f0ec645b5a69; BURST_MD5=e6cd8d9cd522da624b088a3539a0d95b; KEY=XenosGPUEdramInit
K=/Library/OSX360Dev/xenos-b20/XenosGPU.kext; K11=/Library/OSX360Dev/xenos-b11/XenosGPU.kext
mode=${1:-}
claimed=0
release() {
  [ $claimed = 1 ] || return 0
  local loaded; loaded=$($S -n xbox 'kextstat | grep -c XenosGPU' 2>/dev/null)
  "$desk" release gpu "b20 $mode ended: $1; XenosGPU loaded: ${loaded:-unknown}${2:-}; stick and /System untouched" | tail -1
}
stop() { echo "b20: STOPPED at $1"; release "stopped at $1"; exit 1; }
claim() {
  "$desk" status | head -1 | grep -q '^free' || { echo "b20: the desk is not free, nothing done"; "$desk" status | head -4; exit 1; }
  "$desk" claim gpu "$1" | tail -1 || exit 1
  claimed=1
}
mkdir -p "$work"
case "$mode" in
--dry)
  sed -n 2,13p "$0"; "$desk" status | head -2; exit 0 ;;
stage)
  claim "b20 stage: copy b20 (db18457a) into /Library/OSX360Dev/xenos-b20 with key $KEY, Tiger's link check; loads nothing"
  # b01-run.sh stage takes the kext from gpu-build: put the kept b20 back there first and check it
  $S -n g5 'cd ~/osx360-build && rm -rf gpu-build/XenosGPU/build_kext_tiger/XenosGPU.kext && cp -Rp gpu-b20/XenosGPU.kext gpu-build/XenosGPU/build_kext_tiger/ && md5 -q gpu-build/XenosGPU/build_kext_tiger/XenosGPU.kext/Contents/MacOS/XenosGPU' | grep -qx $KEXT_MD5 || stop "b20 on the G5"
  BUILD=b20 G5OUT=osx360-build/tools-out/b07 CACHED=1 KEYS=$KEY "$here/tools/host/b01-run.sh" stage 2>&1 | tee "$work/stage.out" | tail -2
  grep -q '^staged:' "$work/stage.out" && ! grep -q STOPPED "$work/stage.out" || stop "stage"
  $S -n xbox "md5 -q $K/Contents/MacOS/XenosGPU" | grep -qx $KEXT_MD5 || stop "b20's MD5 on the Xbox"
  $S -n xbox "cat $K11/Contents/Info.plist" > "$work/plist-b11"; $S -n xbox "cat $K/Contents/Info.plist" > "$work/plist-b20"
  python3 -I - "$work/plist-b11" "$work/plist-b20" "$KEY" <<'EOF' || stop "plist: not b11's plus the key"
import plistlib, sys
a = plistlib.load(open(sys.argv[1], 'rb')); b = plistlib.load(open(sys.argv[2], 'rb'))
pa, pb = a['IOKitPersonalities']['XenosGPU'], b['IOKitPersonalities']['XenosGPU']
assert pb.pop(sys.argv[3]) is True
del a['IOKitPersonalities']['XenosGPU'], b['IOKitPersonalities']['XenosGPU']
assert pa == pb and a == b
print('plist: b11\'s plus', sys.argv[3])
EOF
  $S -n xbox "sudo kextload -n -t $K 2>&1" | grep -v "sudo:" | tee "$work/link-check.txt" | tail -3
  grep -qi "valid\|no problems\|appears to be loadable" "$work/link-check.txt" && ! grep -qi "error\|undefined\|not valid" "$work/link-check.txt" || stop "Tiger's link check (gpu-work/b20/link-check.txt)"
  release "staged b20 $KEXT_MD5 with $KEY; link check valid"
  exit 0 ;;
run) ;;
*) sed -n 2,13p "$0"; exit 2 ;;
esac

route=${2:-}
case "$route" in aurora|eject) ;; *) sed -n 2,13p "$0"; exit 2 ;; esac
out=$work/$route; mkdir -p "$out"; [ -e "$out/load.txt" ] && { echo "b20: $out already holds a run; nothing done"; exit 1; }
claim "b20 try on the $route route (decision 8; owner's word via the lead): one load of b20 with $KEY, then its program; no restart; XenosGPU stays loaded"
"$desk" state gpu > "$out/state-before.txt" 2>&1; tail -1 "$out/state-before.txt"
$S -n xbox 'kextstat | grep -q XenosGPU' && stop "a XenosGPU is already loaded on this boot"
res=$($S -n xbox 'sudo grep -a "kernel\[0\]: XenonPE.*refresh: 16 screens" /var/log/system.log | tail -1' | grep -v 'sudo:' | grep -o 'screens [0-9]*x[0-9]*'); echo "screen: $res"
if [ $route = eject ]; then
  [ "$res" = "screens 1920x1080" ] || stop "the screen is not 1920x1080 (dock-burst is 1080p only)"
  $S -n g5 'cat osx360-build/tools-out/b14gld/dock-burst' > "$out/dock-burst" && [ "$(md5sum < "$out/dock-burst" | cut -c1-32)" = $BURST_MD5 ] || stop "dock-burst from the G5"
  $S xbox 'cat > ~/b01/dock-burst && chmod 755 ~/b01/dock-burst' < "$out/dock-burst" || stop "dock-burst to the Xbox"
fi
$S -n xbox "md5 -q $K/Contents/MacOS/XenosGPU" | grep -qx $KEXT_MD5 || stop "b20's MD5 on the Xbox"
start=$($S -n xbox 'sudo wc -l < /var/log/system.log')
kernel() { $S -n xbox "sudo tail -n +$((start + 1)) /var/log/system.log" | grep -a 'XenosGPU\|XenonPE.*refresh' | grep -v 'sudo:' > "$out/kernel.txt"; }
keep() { cp "$work"/*.out "$out/" 2>/dev/null; }   # b01-run.sh writes into gpu-work/b20
"$desk" note gpu "b20 ($route): next kextload of b20 ($K, key $KEY) by hand" | tail -1
BUILD=b20 "$here/tools/host/b01-run.sh" load dumps 2>&1 | tee "$out/load.txt" | tail -4
kernel; keep
grep -q 'all steps passed' "$out/load.txt" || stop "load or dumps (kernel lines in $out/kernel.txt)"
gate=$(grep -a 'again at frame 50\] edram: gate' "$out/kernel.txt" | sed 's/^.*kernel\[0\]: //'); echo "$gate"
if [ $route = aurora ]; then
  echo "$gate" | grep -q 'not all 0, not trained' || stop "criterion 1 (aurora): the gate line"
  grep -aq 'edram: trained\|edram regs' "$out/kernel.txt" && stop "criterion 1 (aurora): the training ran"
else
  echo "$gate" | grep -q 'gate 3c40=00000000 3c44=00000000 3c48=00000000: all 0' || stop "criterion 1 (eject): the gate line"
  grep -a 'again at frame 50\] edram: trained' "$out/kernel.txt" | sed 's/^.*kernel\[0\]: //' | grep . || stop "criterion 2 (eject): trained"
  grep -a 'again at frame 50\] edram regs after the training' "$out/kernel.txt" | grep -q '3c44=00001041' || stop "criterion 2 (eject): 0x3c44 after the training"
fi
"$here/tools/host/xbox-health.sh" "$out/health-load.out" | tail -1; grep -q 'HEALTH PASS' "$out/health-load.out" || stop "health after the load"
if [ $route = aurora ]; then
  BUILD=b20 "$here/tools/host/b01-run.sh" short seed paced vblank sweep drawn 2>&1 | grep -v '^update ' > "$out/sheet.txt"; keep
  tail -2 "$out/sheet.txt"; grep -q 'all steps passed' "$out/sheet.txt" || { kernel; stop "the sheet ($out/sheet.txt)"; }
else
  for m in private plain; do
    arg=; [ $m = private ] && arg=private
    $S -n xbox "cd ~/b01 && uptime && sudo ./dock-burst 300 $arg" > "$out/dock-burst-$m.out" 2>&1; echo "dock-burst $m: exit $?"
    grep -v '^update [0-9]*:' "$out/dock-burst-$m.out" | tail -2
  done
  "$here/tools/host/xbox-health.sh" "$out/health-after.out" | tail -1; grep -q 'HEALTH PASS' "$out/health-after.out" || { kernel; stop "health after the runs"; }
fi
$S -n xbox 'cd ~/b01 && ./xenos-test status | head -1' | tee "$out/status-end.txt"
kernel
echo "== criteria (plan log 07:05), from $out/kernel.txt"
grep -a 'again at frame 50\|command processor\|refresh stopped\|hang\|stall' "$out/kernel.txt" | sed 's/^.*kernel\[0\]: //' | cut -c1-230
echo "frames: $(sed -n 's/.*GPU running, \([0-9]*\) frames.*/\1/p' "$out/status-end.txt") (more than 1000, no stall or hang line above)"
release "done; criteria to be judged from $out/kernel.txt" " (b20 by hand, stays until the next restart)"
echo "b20: done; results in $out"
