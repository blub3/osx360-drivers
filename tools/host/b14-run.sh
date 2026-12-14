#!/bin/bash
# b14-run.sh: b14's program run on the Xbox in one command (plan log, entries b14 and b15; queue entry 15). No restart, no
# eyes; a strip at the bottom of the screen for about 20 s. Stops at the first failure and releases the desk with the state.
#   1. The desk must be free (else nothing is done); claimed for gpu.
#   2. The state into gpu-work/b14/state-before.txt; the kind of boot; ScreenSaverEngine named.
#   3. dock-burst e6cd8d9c… from the G5 (tools-out/b14gld) into ~/b01, its MD5 and b11's (51cac18e…) checked.
#   4. BUILD=b11 b01-run.sh load (no XenosGPU loaded yet; one start per boot), health.
#   5. dock-burst 300 private, dock-burst 300, health. The kernel's XenosGPU lines of the runs kept.
#   6. Release, with what is loaded.
#   b14-run.sh [--dry]
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
here=$(cd "$(dirname "$0")/../.." && pwd); top=$(cd "$here/.." && pwd); work=$top/gpu-work/b14
desk=$top/coordination/xbox/desk.sh
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
DRY=0; [ "${1:-}" = --dry ] && DRY=1
BURST_MD5=e6cd8d9cd522da624b088a3539a0d95b; KEXT_MD5=51cac18e2e68694e913d33b27b94a439
claimed=0
release() {
  [ $claimed = 1 ] || return 0
  local loaded; loaded=$($S -n xbox 'kextstat | grep -c XenosGPU' 2>/dev/null)
  "$desk" release gpu "b14 program run ended: $1; XenosGPU loaded: ${loaded:-unknown} (b11 by hand, stays until the next restart); stick and /System untouched" | tail -1
}
stop() { echo "b14: STOPPED at $1"; release "stopped at $1"; exit 1; }
if [ $DRY = 1 ]; then sed -n '3,10p' "$0"; "$desk" status | head -2; exit 0; fi
"$desk" status | head -1 | grep -q '^free' || { echo "b14: the desk is not free, nothing done"; "$desk" status | head -4; exit 1; }
"$desk" claim gpu "b14 program run: load b11 by hand (XenosGPU), health, dock-burst 300 private, dock-burst 300, health; a strip at the bottom of the screen ~20 s; no restart; XenosGPU stays loaded" | tail -1 || exit 1
claimed=1
mkdir -p "$work" || stop "work folder"
"$desk" state gpu > "$work/state-before.txt" 2>&1; tail -1 "$work/state-before.txt"
$S -n xbox 'kextstat | grep -q XenosGPU' && stop "a XenosGPU is already loaded on this boot"
$S -n xbox "echo screen saver: \$(ps -axc | grep -c ScreenSaverEngine)" | tee "$work/screensaver.txt"
"$desk" note gpu "b14: next kextload of b11 (/Library/OSX360Dev/xenos-b11) by hand; state before in gpu-work/b14/state-before.txt" | tail -1
$S -n g5 'cat osx360-build/tools-out/b14gld/dock-burst' > "$work/dock-burst" && [ "$(md5sum < "$work/dock-burst" | cut -c1-32)" = $BURST_MD5 ] || stop "dock-burst from the G5"
$S xbox 'cat > ~/b01/dock-burst && chmod 755 ~/b01/dock-burst' < "$work/dock-burst" || stop "dock-burst to the Xbox"
md5s=$($S -n xbox 'md5 -q ~/b01/dock-burst /Library/OSX360Dev/xenos-b11/XenosGPU.kext/Contents/MacOS/XenosGPU' | tr '\n' ' ')
echo "md5: $md5s"; [ "$md5s" = "$BURST_MD5 $KEXT_MD5 " ] || stop "MD5s"
mkdir -p "$top/gpu-work/b11"; for f in boot.out load.out; do [ -e "$top/gpu-work/b11/$f" ] && mv "$top/gpu-work/b11/$f" "$top/gpu-work/b11/$f.before-b14"; done
BUILD=b11 "$here/tools/host/b01-run.sh" load 2>&1 | tee "$work/load.txt" | tail -4
grep -q 'all steps passed' "$work/load.txt" || stop "load"
"$here/tools/host/xbox-health.sh" "$work/health-load.out" | tail -1; grep -q 'HEALTH PASS' "$work/health-load.out" || stop "health after the load"
for mode in private plain; do
  arg=; [ $mode = private ] && arg=private
  start=$($S -n xbox 'sudo wc -l < /var/log/system.log')
  $S -n xbox "cd ~/b01 && uptime && sudo ./dock-burst 300 $arg" > "$work/dock-burst-$mode.out" 2>&1; echo "dock-burst $mode: exit $?"
  grep -v '^update [12]:' "$work/dock-burst-$mode.out"
  $S -n xbox "sudo tail -n +$((start + 1)) /var/log/system.log | grep XenosGPU | grep -v 'regs '" > "$work/kernel-$mode.txt"
  $S -n xbox 'cd ~/b01 && ./xenos-test status | head -1; ./xenos-gpu mem | head -1' | tee "$work/after-$mode.txt"
  grep -q 'GPU running' "$work/after-$mode.txt" || stop "GPU not running after dock-burst $mode"
done
"$here/tools/host/xbox-health.sh" "$work/health-after.out" | tail -1; grep -q 'HEALTH PASS' "$work/health-after.out" || stop "health after the runs"
release "done ($(grep -h '^dock-burst: [PF]' "$work"/dock-burst-*.out | tr '\n' ' '))"
echo "b14: done; results in $work"
