#!/bin/bash
# b18-run.sh: b18's first try (decision 7; plan log, the first entry of 2026-12-06 22:10: criteria 1 to 5). No restart.
# The owner's word, quoted by the lead (22:39): to "Do you want b18's try tonight after the clock hour", at 22:38: "Tonight
# after the hour". Only on an eject start of the default rfsh1 in base state, released to gpu by the lead.
#   b18-run.sh stage   claim; stage b18 (8ba11408, from the G5's gpu-b18) as /Library/OSX360Dev/xenos-b18 with b11's keys (CACHED=1) plus
#                      XenosGPUEdramInit; the staged plist must be b11's plus that one key; Tiger's kextload -n -t (a look,
#                      no load); release. Loads nothing.
#   b18-run.sh run     the try, only on the owner's go: claim; state; nothing loaded, 1920x1080, rfsh1's refresh lines
#                      present; MD5s; b18 loaded once (b01-run.sh load), health; dock-burst 300 private, dock-burst 300,
#                      health; the kernel lines judged for criteria 1 to 4; release with what is loaded.
#   b18-run.sh --dry   prints this and the desk.
# Results in gpu-work/b18. XenosGPU stays loaded until the next restart (one start per boot).
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")/../.." && pwd); top=$(cd "$here/.." && pwd); work=$top/gpu-work/b18
desk=$top/coordination/xbox/desk.sh
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
KEXT_MD5=8ba1140879967bfd1d48e507f567a15c; BURST_MD5=e6cd8d9cd522da624b088a3539a0d95b; KEY=XenosGPUEdramInit
K=/Library/OSX360Dev/xenos-b18/XenosGPU.kext; K11=/Library/OSX360Dev/xenos-b11/XenosGPU.kext
mode=${1:-}
claimed=0
release() {
  [ $claimed = 1 ] || return 0
  local loaded; loaded=$($S -n xbox 'kextstat | grep -c XenosGPU' 2>/dev/null)
  "$desk" release gpu "b18 $mode ended: $1; XenosGPU loaded: ${loaded:-unknown}${2:-}; stick and /System untouched" | tail -1
}
stop() { echo "b18: STOPPED at $1"; release "stopped at $1"; exit 1; }
claim() {
  "$desk" status | head -1 | grep -q '^free' || { echo "b18: the desk is not free, nothing done"; "$desk" status | head -4; exit 1; }
  "$desk" claim gpu "$1" | tail -1 || exit 1
  claimed=1
}
mkdir -p "$work"
case "$mode" in
--dry)
  sed -n 2,9p "$0"; "$desk" status | head -2; exit 0 ;;
stage)
  claim "b18 stage: copy b18 (8ba11408) into /Library/OSX360Dev/xenos-b18 with key $KEY, Tiger's link check; loads nothing"
  # b01-run.sh stage takes the kext from gpu-build: put the kept b18 back there first and check it
  $S -n g5 'cd ~/osx360-build && rm -rf gpu-build/XenosGPU/build_kext_tiger/XenosGPU.kext && cp -Rp gpu-b18/XenosGPU.kext gpu-build/XenosGPU/build_kext_tiger/ && md5 -q gpu-build/XenosGPU/build_kext_tiger/XenosGPU.kext/Contents/MacOS/XenosGPU' | grep -qx $KEXT_MD5 || stop "b18 on the G5"
  BUILD=b18 G5OUT=osx360-build/tools-out/b07 CACHED=1 KEYS=$KEY "$here/tools/host/b01-run.sh" stage 2>&1 | tee "$work/stage.out" | tail -2
  grep -q '^staged:' "$work/stage.out" && ! grep -q STOPPED "$work/stage.out" || stop "stage"
  $S -n xbox "md5 -q $K/Contents/MacOS/XenosGPU" | grep -qx $KEXT_MD5 || stop "b18's MD5 on the Xbox"
  $S -n xbox "cat $K11/Contents/Info.plist" > "$work/plist-b11"; $S -n xbox "cat $K/Contents/Info.plist" > "$work/plist-b18"
  python3 -I - "$work/plist-b11" "$work/plist-b18" "$KEY" <<'EOF' || stop "plist: not b11's plus the key"
import plistlib, sys
a = plistlib.load(open(sys.argv[1], 'rb')); b = plistlib.load(open(sys.argv[2], 'rb'))
pa, pb = a['IOKitPersonalities']['XenosGPU'], b['IOKitPersonalities']['XenosGPU']
assert pb.pop(sys.argv[3]) is True
del a['IOKitPersonalities']['XenosGPU'], b['IOKitPersonalities']['XenosGPU']
assert pa == pb and a == b
print('plist: b11\'s plus', sys.argv[3])
EOF
  $S -n xbox "sudo kextload -n -t $K 2>&1" | grep -v "sudo:" | tee "$work/link-check.txt" | tail -3
  grep -qi "valid\|no problems\|appears to be loadable" "$work/link-check.txt" && ! grep -qi "error\|undefined\|not valid" "$work/link-check.txt" || stop "Tiger's link check (gpu-work/b18/link-check.txt)"
  release "staged b18 $KEXT_MD5 with $KEY; link check valid"
  exit 0 ;;
run) ;;
*) sed -n 2,9p "$0"; exit 2 ;;
esac

claim "b18 first try (decision 7, owner's word 22:38 via the lead): load b18 by hand with $KEY, health, dock-burst 300 private, dock-burst 300, health; a strip at the bottom of the screen ~20 s twice; no restart; XenosGPU stays loaded"
"$desk" state gpu > "$work/state-before.txt" 2>&1; tail -1 "$work/state-before.txt"
$S -n xbox 'kextstat | grep -q XenosGPU' && stop "a XenosGPU is already loaded on this boot"
# The screen size from XenonPE's last timing line of this boot (system_profiler shows none on this machine).
res=$($S -n xbox 'sudo grep -a "kernel\[0\]: XenonPE.*refresh: 16 screens" /var/log/system.log | tail -1' | grep -v 'sudo:' | grep -o 'screens [0-9]*x[0-9]*'); echo "screen: $res"
[ "$res" = "screens 1920x1080" ] || stop "the screen is not 1920x1080 (dock-burst is 1080p only)"
$S -n g5 'cat osx360-build/tools-out/b14gld/dock-burst' > "$work/dock-burst" && [ "$(md5sum < "$work/dock-burst" | cut -c1-32)" = $BURST_MD5 ] || stop "dock-burst from the G5"
$S xbox 'cat > ~/b01/dock-burst && chmod 755 ~/b01/dock-burst' < "$work/dock-burst" || stop "dock-burst to the Xbox"
md5s=$($S -n xbox "md5 -q ~/b01/dock-burst $K/Contents/MacOS/XenosGPU" | tr '\n' ' '); echo "md5: $md5s"
[ "$md5s" = "$BURST_MD5 $KEXT_MD5 " ] || stop "MD5s"
start=$($S -n xbox 'sudo wc -l < /var/log/system.log')
"$desk" note gpu "b18: next kextload of b18 ($K, key $KEY) by hand; state before in gpu-work/b18/state-before.txt" | tail -1
BUILD=b18 "$here/tools/host/b01-run.sh" load 2>&1 | tee "$work/load.txt" | tail -6
loadok=0; grep -q 'all steps passed' "$work/load.txt" && loadok=1
kernel() { $S -n xbox "sudo tail -n +$((start + 1)) /var/log/system.log" | grep -a 'XenosGPU\|XenonPE.*refresh' | grep -v 'sudo:' > "$work/kernel.txt"; }
kernel
[ $loadok = 1 ] || stop "load (criterion 1; kernel lines in gpu-work/b18/kernel.txt)"
"$here/tools/host/xbox-health.sh" "$work/health-load.out" | tail -1; grep -q 'HEALTH PASS' "$work/health-load.out" || stop "health after the load"
for m in private plain; do
  arg=; [ $m = private ] && arg=private
  $S -n xbox "cd ~/b01 && uptime && sudo ./dock-burst 300 $arg" > "$work/dock-burst-$m.out" 2>&1; echo "dock-burst $m: exit $?"
  grep -v '^update [12]:' "$work/dock-burst-$m.out" | tail -3
  $S -n xbox 'cd ~/b01 && ./xenos-test status | head -1' | tee "$work/after-$m.txt"
  grep -q 'GPU running' "$work/after-$m.txt" || { kernel; stop "GPU not running after dock-burst $m"; }
done
"$here/tools/host/xbox-health.sh" "$work/health-after.out" | tail -1; grep -q 'HEALTH PASS' "$work/health-after.out" || { kernel; stop "health after the runs"; }
kernel
echo "== criteria (plan log, first entry of 22:10), from gpu-work/b18/kernel.txt"
grep -a 'edram\|libxenon Xe_pGInit\|part regs\|command processor\|refresh stopped\|at a stall\|hang\|stall' "$work/kernel.txt" | sed 's/^.*kernel\[0\]: //' | cut -c1-230
frames=$(sed -n 's/.*GPU running, \([0-9]*\) frames.*/\1/p' "$work/after-plain.txt")
echo "frames: ${frames:-?} (criterion 3: more than 1000, no stall or hang line above)"
echo "refresh lines after the stop: $(awk '/refresh stopped/{f=1; next} f && /XenonPE.*refresh:/' "$work/kernel.txt" | wc -l)"
release "done; criteria 1 to 5 to be judged from gpu-work/b18/kernel.txt" " (b18 by hand, stays until the next restart)"
echo "b18: done; results in $work"
