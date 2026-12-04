#!/bin/bash
# xbox-health.sh: the health checks after every hardware run (GPU-DRIVER-ROADMAP.md section 1), as ws-g3.sh does them:
# SSH, WindowServer/Finder/Dock/loginwindow, crash and panic logs, XenosGPU status and heap, the GPU regression suite
# (`xenos-test run all`, 31 runs), an Ethernet round trip (8 MiB, MD5) and audio (`say`, a command the owner may hear).
#   xbox-health.sh [--no-gpu-suite] [--crashes N] OUT_FILE
#     --crashes N: the crash-log count before the run (fails if it changed); without it the count is only printed.
#     --no-gpu-suite: skip `xenos-test run all` (when XenosGPU is not loaded or the GPU is lost).
# Exit 0 when every check passes; prints "HEALTH PASS" or "HEALTH FAIL: <first failure>".
set -u
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
suite=1; crashes=
while [ $# -gt 1 ]; do
  case $1 in --no-gpu-suite) suite=0; shift ;; --crashes) crashes=$2; shift 2 ;; *) break ;; esac
done
out=${1:?usage: xbox-health.sh [--no-gpu-suite] [--crashes N] OUT_FILE}
fail() { echo "HEALTH FAIL: $1" | tee -a "$out"; exit 1; }
: > "$out"
$S -n xbox 'date; uptime' >> "$out" 2>&1 || fail "SSH"
procs=$($S -n xbox 'ps -axc -o command' 2>&1) || fail "SSH (ps)"
for p in WindowServer Finder Dock loginwindow; do echo "$procs" | grep -qx "$p" || fail "$p not running"; done
echo "desktop processes: WindowServer Finder Dock loginwindow" >> "$out"
n=$($S -n xbox 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash') || true
echo "crash logs: $n" >> "$out"
[ -z "$crashes" ] || [ "$n" = "$crashes" ] || fail "crash logs $crashes before, $n now"
$S -n xbox 'ls /Library/Logs/panic.log' >/dev/null 2>&1 && fail "panic log present"
echo "panic log: none" >> "$out"
if [ $suite = 1 ]; then
  $S -n xbox 'cd; ./xenos-test status && ./xenos-gpu mem stats' >> "$out" 2>&1 || fail "XenosGPU status"
  grep -q 'GPU running' "$out" || fail "GPU not running"
  grep -q ', 0 allocations,' "$out" || fail "GPU heap not empty"
  $S -n xbox 'cd; ./xenos-test run all' > "$out.run-all" 2>&1
  tail -1 "$out.run-all" >> "$out"
  # 31 runs: the installed xenos-test; 37: a xenos-test with C-07's Compositor group. Each exactly.
  grep -Fxq -e 'run: 31 runs, 0 failed, fence went backwards 0 times' -e 'run: 37 runs, 0 failed, fence went backwards 0 times' \
    "$out.run-all" || fail "GPU regression suite"
fi
probe=$(mktemp) || fail "temp file"
dd if=/dev/urandom of="$probe" bs=1M count=8 status=none
want=$(md5sum < "$probe"); got=$($S xbox 'cat' < "$probe" | md5sum); rm -f "$probe"
[ "$want" = "$got" ] || fail "Ethernet checksum"
echo "Ethernet 8 MiB round trip: ${got%% *}" >> "$out"
$S -n xbox 'say "Health check done."' >> "$out" 2>&1 || fail "audio playback command"
echo "audio: say returned 0" >> "$out"
echo "HEALTH PASS" | tee -a "$out"
