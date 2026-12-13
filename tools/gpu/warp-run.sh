#!/bin/bash
# warp-run.sh: queue 75, r12's warp self-test on the Xbox (criteria in docs/gpu-driver-plan.md, 2026-12-13 09:16, and the
# queue row, written before the run). On a running start with XenosGPU loaded (e.g. l2b; the level-2 install may be in or
# out), under gpu's claim, hands off:
#   stages warp-test from the G5's ~/osx360-build/gpu/r12-out (md5 checked here and on the Xbox) into ~/warp, runs
#   `sudo ~/warp/warp-test --gpu ~/warp/RUN` (40 cases, one chunk per submission, each fence waited for up to 1 s),
#   copies summary.txt and the pictures of any failed case into gpu-work/warp/RUN, then xbox-health.sh.
# Loads nothing, changes no kext, no GUI restart, no restart. The pictures stay on the Xbox in ~/warp/RUN as well.
#   warp-run.sh [--dry] RUN [SEED] (RUN: a new name, e.g. q75-1; --dry prints the steps and touches nothing; SEED: warp-test's
#                                   third word, r13's warp-test and later; default none, 69 inside)
# Queue 77 and later: WARP_BIN (a path on the G5 under ~) and WARP_MD5 name another build; the defaults are 75's.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
run=${1:?usage: warp-run.sh [--dry] RUN [SEED]}; seed=${2:-}
case $seed in *[!0-9]*) echo "warp-run: SEED is a number"; exit 2;; esac
case $run in *[!A-Za-z0-9._-]*|'') echo "warp-run: RUN may have letters, digits, . _ - only"; exit 2;; esac
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/warp/$run
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "warp-run: the desk is not held by gpu; nothing done"; exit 1; }
[ -e "$out" ] && { echo "warp-run: $out exists; choose a new RUN"; exit 2; }
WANT=${WARP_MD5:-f11c92bc8df72b108a6d954943543e4e}; G5BIN=${WARP_BIN:-osx360-build/gpu/r12-out/warp-test}
case $G5BIN in *[!A-Za-z0-9._/-]*|/*) echo "warp-run: WARP_BIN is a plain path under ~"; exit 2;; esac
case $WANT in *[!0-9a-f]*) echo "warp-run: WARP_MD5 is an md5"; exit 2;; esac
[ ${#WANT} = 32 ] || { echo "warp-run: WARP_MD5 is an md5"; exit 2; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1"; else timeout "${2:-120}" ssh $S -n xbox "$1"; fi; }
stop() { echo "warp-run $run: FAIL $*"; exit 1; }
date
[ $DRY = 1 ] && echo "DRY mkdir $out" || mkdir -p "$out"
echo "== before"
before=$(xbox 'date; cd; ./xenos-test status | head -1; ./xenos-gpu mem | head -2; echo "crash logs: $(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"; kextstat | grep -c fish.goldfish64.osx360.XenosGPU') || stop "SSH"
echo "$before"
if [ $DRY = 0 ]; then
  echo "$before" | grep -q 'GPU running' || stop "XenosGPU is not running"
  crashes=$(echo "$before" | sed -n 's/^crash logs: //p')
fi
echo "== staging warp-test"
if [ $DRY = 1 ]; then echo "DRY g5: cat ~/$G5BIN > TEMP (md5 $WANT)"; echo "DRY xbox: mkdir -p ~/warp; cat > ~/warp/warp-test; chmod 755"; else
  tmp=$(mktemp -d)
  timeout 120 ssh $S -n g5 "cat ~/$G5BIN" > "$tmp/warp-test" || stop "copy from the G5"
  [ "$(md5sum < "$tmp/warp-test" | cut -c1-32)" = $WANT ] || { rm -rf "$tmp"; stop "md5 differs on this computer"; }
  timeout 120 ssh $S xbox 'mkdir -p ~/warp && cat > ~/warp/warp-test.new && chmod 755 ~/warp/warp-test.new && mv ~/warp/warp-test.new ~/warp/warp-test' < "$tmp/warp-test" || { rm -rf "$tmp"; stop "copy to the Xbox"; }
  rm -rf "$tmp"
fi
got=$(xbox 'md5 -q ~/warp/warp-test')
[ $DRY = 1 ] || [ "$got" = $WANT ] || stop "md5 on the Xbox $got"
echo "staged: warp-test $WANT"
echo "== warp-test --gpu ~/warp/$run $seed"
cmd="test -e ~/warp/$run && { echo 'exists'; exit 3; }; mkdir ~/warp/$run && cd ~/warp && date && sudo ./warp-test --gpu ~/warp/$run $seed; echo \"exit \$?\"; sudo chown -R \$(id -un) ~/warp/$run; date"
if [ $DRY = 1 ]; then xbox "$cmd"; else xbox "$cmd" 600 > "$out/run.txt" 2>&1; cat "$out/run.txt"; fi
if [ $DRY = 1 ]; then echo "DRY xbox: cat ~/warp/$run/summary.txt > $out/summary.txt; the failed cases' .raw files into $out"; else
  xbox "cat ~/warp/$run/summary.txt" > "$out/summary.txt" || stop "no summary.txt"
  for f in $(xbox "cd ~/warp/$run && ls | grep '\\.raw\$'"); do xbox "cat ~/warp/$run/$f" > "$out/$f"; done
  tail -3 "$out/summary.txt"
fi
echo "== health"
if [ $DRY = 1 ]; then echo "DRY $here/tools/host/xbox-health.sh --crashes N $out/health.txt"; else
  "$here/tools/host/xbox-health.sh" --crashes "$crashes" "$out/health.txt" | tail -1
fi
[ $DRY = 1 ] && { echo "DRY verdict: PASS if summary.txt says 'warp-test (GPU): PASS (0 of 40', every case 'one warp' (no 'not taken'), the coverage cases exact, and HEALTH PASS"; exit 0; }
verdict=0
grep -q '^warp-test (GPU): PASS (0 of 40 cases failed' "$out/summary.txt" || { echo "warp-run: warp-test did not pass"; verdict=1; }
grep -q 'not taken as one warp\|the GPU draw failed\|coverage WRONG' "$out/summary.txt" && { echo "warp-run: a case not taken, a draw failed, or coverage wrong"; verdict=1; }
[ "$(grep -c '^case [0-9]* (' "$out/summary.txt")" = 40 ] || { echo "warp-run: not 40 cases drawn"; verdict=1; }
grep -q '^HEALTH PASS' "$out/health.txt" || { echo "warp-run: health"; verdict=1; }
date
echo "warp-run $run: $([ $verdict = 0 ] && echo PASS || echo FAIL); $out"
exit $verdict
