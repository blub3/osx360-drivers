#!/bin/bash
# b04t-run.sh: B-04 (2026-12-04), window shadows and wrap modes in stretched copies, by program (criteria in
# docs/gpu-driver-plan.md). Made from b05-run.sh.
# As c3c-run.sh: on the running Xbox boot with the opt-in XenosGPU loaded, stages the pretend build and cpu-probe from the
# G5's ~/osx360-build/tools-out/BUILD into ~/g3 (the ones there before kept in ~/g3/old by their md5), then as root through
# the pretend build:
#   (a) cpu-probe compare 300 1, limits "show 300 32768 1"                     (c2c (a) again with this build)
#   (b) the same with CPU_PROBE_SHADOW=1, limits "show 300 32768 1"            (B-04: shadows and GL_CLAMP copies stretched)
#   (c) (b) again with limits "check 300 32768 1"                                (check mode is never lazy: the GPU's picture of
#       every update it understands compared with the CPU path's; b05-1 (b) showed that show mode compares only after a
#       catch-up)
#   (d) after them, diagnosis only: b05-1 (b) again with update 86's layers printed
# after cpu-probe selftest, stopping after the first that is not as expected. Logs to gpu-work/BUILD-a, -b; our logs removed
# from the Xbox, the limits file back to "refuse 0 0 0". No GUI restart, no kext change, nothing in WindowServer.
#   b04t-run.sh PRETEND_MD5 PROBE_MD5 [BUILD]   (BUILD: the G5's tools-out/BUILD, default b04t)
set -u
want_gld=$1; want_probe=$2; build=${3:-b04t}
here=$(cd "$(dirname "$0")/../.." && pwd); work=$here/../gpu-work; tmp=$(mktemp -d)
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes"
state() {
  $S -n xbox 'date; ./xenos-test status | head -1; ./xenos-gpu mem | head -3; echo "crash logs: $(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"; ls /Library/Logs/panic.log 2>&1; echo "WindowServer: $(ps -axc -o pid,command | grep -w WindowServer)"'
}
echo "== before"; state
echo "== staging"
$S -n g5 "cat ~/osx360-build/tools-out/$build/GLDriverXenos-alonepretend" > "$tmp/gld"
$S -n g5 "cat ~/osx360-build/tools-out/$build/cpu-probe" > "$tmp/probe"
[ "$(md5sum < "$tmp/gld" | cut -c1-32)" = "$want_gld" ] && [ "$(md5sum < "$tmp/probe" | cut -c1-32)" = "$want_probe" ] || { echo "md5 differs on this computer; stopped"; exit 2; }
$S -n xbox 'mkdir -p ~/g3/old; g=$(md5 -q ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone | cut -c1-8); p=$(md5 -q ~/g3/cpu-probe | cut -c1-8); [ -f ~/g3/old/GLDriverXenosAlone-$g ] || cp ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone ~/g3/old/GLDriverXenosAlone-$g; [ -f ~/g3/old/cpu-probe-$p ] || cp ~/g3/cpu-probe ~/g3/old/cpu-probe-$p; ls ~/g3/old'
$S xbox 'cat > ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone' < "$tmp/gld"
$S xbox 'cat > ~/g3/cpu-probe' < "$tmp/probe"
staged=$($S -n xbox 'md5 ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone ~/g3/cpu-probe' | sed 's/.* = //' | tr '\n' ' ')
echo "staged: $staged"
[ "$staged" = "$want_gld $want_probe " ] || { echo "md5 differs on the Xbox; stopped"; exit 2; }
echo "== the probe's limit rule (cpu-probe selftest, no GL)"
$S -n xbox 'cd ~/g3 && ./cpu-probe selftest' | tee "$work/$build-selftest.txt" | tail -3
grep -q '^cpu-probe selftest: PASS' "$work/$build-selftest.txt" || { echo "the probe's selftest did not pass; stopped"; exit 2; }
run() {   # run NAME ENV MINIMUM_GPU MINIMUM_STRETCHED PICTURES [MINIMUM_SHADOWS [MODE]] (PICTURES 1: limits word "pictures")
  local name=$1 envs=$2 w=$work/$1 f g verdict=0 limit="${7:-show} 300 32768 1"
  [ "$5" = 1 ] && limit="$limit pictures"
  mkdir -p "$w"
  echo "== $name ($envs)"
  $S -n xbox "ls /var/tmp > /tmp/$name.before; echo >> /tmp/$name.before"
  $S -n xbox "cd ~/g3; sudo sh -c 'echo \"$limit\" > limit'; date; sudo env GL_RESOURCES=\$HOME/g3/a/ CPU_PROBE_GPU=1 $envs ./cpu-probe compare 300 1 > /tmp/$name.txt 2>&1; echo \"exit \$?\"; date"
  # only the logs this run made (WindowServer's GLD leaves its own xenos-gld.*.log there; they are not ours)
  f=$($S -n xbox "ls /var/tmp | grep '^xenos-display' | grep -vxF -f /tmp/$name.before"); g=$($S -n xbox "ls /var/tmp | grep '^xenos-gld' | grep -vxF -f /tmp/$name.before")
  [ "$(printf '%s\n' "$f" | grep -c .)" -le 1 ] && [ "$(printf '%s\n' "$g" | grep -c .)" -le 1 ] || { echo "$name: more than one new log"; verdict=1; }
  $S -n xbox "cat /tmp/$name.txt" > "$w/probe.txt"
  [ -n "$f" ] && $S -n xbox "sudo cat /var/tmp/$f" > "$w/display.log"
  [ -n "$g" ] && $S -n xbox "sudo cat /var/tmp/$g" > "$w/gld.log"
  $S -n xbox "sudo rm -f /tmp/$name.txt /tmp/$name.before${f:+ /var/tmp/$f}${g:+ /var/tmp/$g}; sudo sh -c 'echo \"refuse 0 0 0\" > ~/g3/limit'; sudo chown bblankenhagen ~/g3/limit; echo \"limits: \$(cat ~/g3/limit)\"; echo \"/var/tmp: \$(ls /var/tmp | tr '\n' ' ')\""
  grep -v '^update' "$w/probe.txt" | grep -v '^display' | tail -6
  grep -q '^red, green and blue only: 0 beyond their limit' "$w/probe.txt" || { echo "$name: red, green or blue beyond their limit"; verdict=1; }
  grep -q 'GL errors 0$' "$w/probe.txt" || { echo "$name: GL errors"; verdict=1; }
  python3 "$here/tools/gpu/c2c-log.py" --uncached-ok "$w/display.log" "$4" || verdict=1     # b04: no cached target on this boot
  grep -q 'shader filter on' "$w/display.log" && { echo "$name: the shader filter was on"; verdict=1; }
  local pictures notUnderstood; pictures=$(grep -c ': picture layer for ' "$w/display.log"); notUnderstood=$(grep -c 'software shown (not understood' "$w/display.log")
  if [ "$5" = 1 ]; then
    grep -q '^display: pictures (B-05): drawings not understood become copies of the CPU picture$' "$w/display.log" || { echo "$name: pictures was not on"; verdict=1; }
    [ "$pictures" -ge 50 ] || { echo "$name: $pictures drawings taken as pictures, fewer than 50"; verdict=1; }
    [ "$notUnderstood" = 0 ] || { echo "$name: $notUnderstood updates still refused as not understood"; verdict=1; }
  else
    grep -q '^display: pictures' "$w/display.log" && { echo "$name: pictures was on"; verdict=1; }
    [ "$pictures" = 0 ] || { echo "$name: picture layers without the word"; verdict=1; }
  fi
  echo "$name: drawings taken as pictures: $pictures; updates refused as not understood: $notUnderstood"
  # the GPU's picture against the CPU path's (check mode; in show mode only after a catch-up): no pixel beyond its limit.
  # b05-1 (b) had 75 in one update (open, see docs/gpu-driver-plan.md); the log's "wrong within" lines say where
  local compared wrong; compared=$(grep -c '^display: comparison [0-9]*: [0-9]* pixels' "$w/display.log")
  wrong=$(awk '/^display: comparison [0-9]+: [0-9]+ pixels/ { w += $6 } END { print w + 0 }' "$w/display.log")
  echo "$name: comparisons $compared, pixels beyond their limit $wrong"
  grep '^display: comparison [0-9]*: wrong within' "$w/display.log" | head -5
  [ "$wrong" = 0 ] || { echo "$name: pixels beyond their limit in the comparisons"; verdict=1; }
  if [ -n "${6:-}" ]; then   # the shadow run (b04t): shadows and GL_CLAMP copies taken as stretched layers
    local shadows clamps refusedTc made
    made=$(sed -n 's/^shadow mode: \([0-9]*\) shadows.*/\1/p' "$w/probe.txt")
    shadows=$(grep -c 'format 1906 1401 wrap [0-9a-f]* [0-9a-f]* filter 2600 2600: ok, stretched$' "$w/display.log")
    clamps=$(grep -c 'wrap 2900 2900 filter 2600 2600: ok, stretched$' "$w/display.log")
    refusedTc=$(grep -c 'wrap 2900 2900 filter 2600 2600: texture coordinates$' "$w/display.log")
    [ "${7:-show}" = check ] && { [ "$(grep -c '^display: comparison [0-9]*: [0-9]* pixels' "$w/display.log")" -ge 50 ] || { echo "$name: fewer than 50 comparisons"; verdict=1; }; }
    echo "$name: probe: $(grep '^shadow mode:' "$w/probe.txt"); log: shadows taken stretched $shadows, GL_CLAMP copies taken stretched $clamps, GL_CLAMP copies refused for texture coordinates $refusedTc"
    [ "${made:-0}" -ge 60 ] || { echo "$name: the probe drew ${made:-0} shadows, fewer than 60"; verdict=1; }
    [ "$shadows" -ge "$6" ] || { echo "$name: $shadows shadows taken, fewer than $6"; verdict=1; }
    [ "$clamps" -ge 10 ] || { echo "$name: $clamps GL_CLAMP copies taken, fewer than 10"; verdict=1; }
  fi
  local gpu; gpu=$(grep -c ': GPU shown (' "$w/display.log")
  [ "$gpu" -ge "$3" ] || { echo "$name: $gpu shown by the GPU, fewer than $3"; verdict=1; }
  echo "$name: $([ $verdict = 0 ] && echo AS EXPECTED || echo NOT AS EXPECTED)"
  return $verdict
}
result=0
run "$build-a" "" 84 0 0 && run "$build-b" "CPU_PROBE_SHADOW=1" 50 20 0 30 && run "$build-c" "CPU_PROBE_SHADOW=1" 0 0 0 30 check || result=1
# (d) diagnosis only, not part of the verdict: b05-1 (b) again (same seed, same updates), with update 86's layers printed:
#     b05-1 (b) had 75 wrong pixels in check comparison 86, not explained yet; this build's log names each drawing's filter
[ $result = 0 ] && { run "$build-d" "CPU_PROBE_SHOW=86" 200 0 1 || echo "$build-d: diagnosis only, not part of the verdict"; }
echo "== after"; state
rm -rf "$tmp"
echo "$build: $([ $result = 0 ] && echo 'AS EXPECTED' || echo 'NOT AS EXPECTED')"
exit $result
