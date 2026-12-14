#!/bin/bash
# c3b-run.sh: GPU plan step 4.3, c3b (only with the owner's OK and presence; criteria in docs/gpu-driver-plan.md).
# On the running Xbox boot with the opt-in XenosGPU loaded, as a program (no GUI restart, no kext change, nothing in
# WindowServer): stages c2b-filter from the G5's ~/osx360-build/tools-out/BUILD into ~/c3b and checks its md5, then
#   (sel) ./c2b-filter --shader --selftest ~/c3b/sel        as the desktop user (GLRendererFloat only, no GPU)
#   (one) sudo ./c2b-filter --shader --gpu ~/c3b/one 5      the single drawing: case 5, the 64 x 48 copy 1:1 at fractions
#   (gpu) sudo ./c2b-filter --shader --gpu ~/c3b/gpu        all cases
# stopping after the first step that is not as expected (a step's program failing, the GPU not running afterwards, its
# analysis on this computer not "AS EXPECTED"). Copies to gpu-work/c3b, then removes ~/c3b from the Xbox.
#   c3b-run.sh [--load] MD5 [BUILD]   (BUILD: the G5's tools-out/BUILD, default c3b)
#     --load: first load the opt-in XenosGPU of h7 once on this boot (/Library/OSX360Dev/xenos-h7, binary 775f2370…, plist
#     299e2ad6…, checked), as on the boot of 3 December: the markers and the command processor PASS, the GPU running, the
#     heap 120,768 KiB free with 0 allocations; stops otherwise. It stays loaded (as before; never unloaded by this script).
#   c3b-run.sh --dry MD5 [BUILD] (stages and checks nothing on the Xbox: prints the steps, builds the analysis, analyses
#                                 the G5's own --shader --selftest pictures)
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
dry=0; load=0; [ "${1:-}" = --dry ] && { dry=1; shift; }; [ "${1:-}" = --load ] && { load=1; shift; }
want=$1; build=${2:-c3b}
here=$(cd "$(dirname "$0")/../.." && pwd); work=$here/../gpu-work/c3b; tmp=$(mktemp -d)
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes"
trap 'rm -rf "$tmp"' EXIT
echo "== the analysis, built here"
gcc -std=gnu99 -O2 -DC2B_HOST -I "$here/libxenos" -I "$here/XenosGPU/src" -o "$tmp/c2b-filter" "$here/tools/gpu/c2b-filter.c" \
  "$here"/libxenos/{xenos_2d,xenos_2d_probe,xenos_cmd,xenos_state,xenos_shader,xenos_vertex_tests,xenos_edram}.c "$here/XenosGPU/src/XenosCommandCheck.c" -lm || exit 2
analyse() {   # analyse NAME: copies ~/c3b/NAME here and judges it
  mkdir -p "$work/$1"
  $S -n xbox "cd ~/c3b/$1 && tar cf - ." | (cd "$work/$1" && tar xf -)
  "$tmp/c2b-filter" --analyse "$work/$1" > "$work/analysis-$1.txt"; local r=$?
  grep -v '^  ' "$work/analysis-$1.txt"; grep 'beyond GL' "$work/analysis-$1.txt"
  return $r
}
state() {
  $S -n xbox 'date; ./xenos-test status | head -1; echo "crash logs: $(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"; ls /Library/Logs/panic.log 2>&1; echo "WindowServer: $(ps -axc -o pid,command | grep -w WindowServer)"'
}
running() { $S -n xbox './xenos-test status | head -1' | grep -q 'GPU running'; }
if [ $dry = 1 ]; then
  echo "== dry: the G5's own --shader --selftest pictures"
  $S -n g5 "rm -rf /tmp/c3b-sel && mkdir /tmp/c3b-sel && ~/osx360-build/tools-out/$build/c2b-filter --shader --selftest /tmp/c3b-sel | tail -2"
  mkdir -p "$tmp/sel"; $S -n g5 'cd /tmp/c3b-sel && tar cf - .' | (cd "$tmp/sel" && tar xf -); $S -n g5 'rm -rf /tmp/c3b-sel'
  "$tmp/c2b-filter" --analyse "$tmp/sel" | grep -v '^  '
  echo "== dry: the steps on the Xbox would be: before; stage ~/c3b/c2b-filter (md5 $want); sel; one (case 5); gpu; after; remove ~/c3b"
  exit 0
fi
mkdir -p "$work"
if [ $load = 1 ]; then
  echo "== loading the opt-in XenosGPU (h7)"
  k=/Library/OSX360Dev/xenos-h7/XenosGPU.kext
  [ "$($S -n xbox "md5 $k/Contents/MacOS/XenosGPU $k/Contents/Info.plist" | sed 's/.* = //' | tr '\n' ' ')" = "775f2370c701002584dd1858dd7c8b1f 299e2ad60c825091e03bed6560e0111f " ] ||
    { echo "the staged XenosGPU is not h7's; stopped"; exit 2; }
  $S -n xbox 'kextstat | grep -q XenosGPU' && { echo "a XenosGPU is already loaded; stopped"; exit 2; }
  $S -n xbox "n=\$(sudo wc -l < /var/log/system.log); sudo kextload $k 2>&1 | tail -2; sleep 3; sudo tail -n +\$((n + 1)) /var/log/system.log | grep 'XenosGPU' | tail -8; ./xenos-test status | head -1; ./xenos-gpu mem | head -3" > "$work/load.out" 2>&1
  cat "$work/load.out"
  [ "$(grep -c 'PASS' "$work/load.out")" -ge 4 ] && grep -q 'GPU running' "$work/load.out" && grep -q 'free 120768 KiB, 0 allocations' "$work/load.out" ||
    { echo "XenosGPU not as on 3 December; stopped"; exit 2; }
fi
echo "== before"; state
running || { echo "the GPU is not running: stopped"; exit 2; }
echo "== staging"
$S -n g5 "cat ~/osx360-build/tools-out/$build/c2b-filter" > "$tmp/prog"
[ "$(md5sum < "$tmp/prog" | cut -c1-32)" = "$want" ] || { echo "md5 differs on this computer; stopped"; exit 2; }
$S -n xbox 'rm -rf ~/c3b && mkdir -p ~/c3b/sel ~/c3b/one ~/c3b/gpu'
$S xbox 'cat > ~/c3b/c2b-filter && chmod +x ~/c3b/c2b-filter' < "$tmp/prog"
[ "$($S -n xbox 'md5 ~/c3b/c2b-filter' | sed 's/.* = //')" = "$want" ] || { echo "md5 differs on the Xbox; stopped"; exit 2; }
result=1
while :; do
  echo "== sel (the desktop user, GLRendererFloat only)"
  $S -n xbox 'cd ~/c3b && ./c2b-filter --shader --selftest ~/c3b/sel' > "$work/sel.out" 2>&1 || { tail -3 "$work/sel.out"; echo "sel: the program failed; stopped"; break; }
  tail -1 "$work/sel.out"
  analyse sel || { echo "sel: NOT AS EXPECTED (GL against the model); stopped"; break; }
  echo "== one (the single drawing, case 5)"
  $S -n xbox 'cd ~/c3b && date && sudo ./c2b-filter --shader --gpu ~/c3b/one 5; echo "exit $?"; date' > "$work/one.out" 2>&1
  cat "$work/one.out"
  running || { echo "one: the GPU is not running afterwards; stopped (a restart with the owner at the Xbox brings it back)"; break; }
  grep -q '^exit 0$' "$work/one.out" || { echo "one: the program failed; stopped"; break; }
  analyse one || { echo "one: NOT AS EXPECTED; stopped"; break; }
  echo "== gpu (all cases)"
  $S -n xbox 'cd ~/c3b && date && sudo ./c2b-filter --shader --gpu ~/c3b/gpu; echo "exit $?"; date' > "$work/gpu.out" 2>&1
  grep -v '^ *[0-9]* ' "$work/gpu.out"
  running || { echo "gpu: the GPU is not running afterwards; stopped"; break; }
  grep -q '^exit 0$' "$work/gpu.out" || { echo "gpu: the program failed; stopped"; break; }
  analyse gpu || { echo "gpu: NOT AS EXPECTED"; break; }
  result=0; break
done
echo "== after"; state
$S -n xbox 'sudo rm -rf ~/c3b; ls -d ~/c3b 2>&1 | tail -1'
echo "c3b: $([ $result = 0 ] && echo 'AS EXPECTED' || echo 'NOT AS EXPECTED')"
exit $result
