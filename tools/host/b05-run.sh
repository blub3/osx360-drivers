#!/bin/bash
# b05-run.sh: B-05 (2026-12-04), drawings the compositor does not understand as copies of the CPU picture (criteria in
# docs/gpu-driver-plan.md).
# As c3c-run.sh: on the running Xbox boot with the opt-in XenosGPU loaded, stages the pretend build and cpu-probe from the
# G5's ~/osx360-build/tools-out/BUILD into ~/g3 (the ones there before kept in ~/g3/old by their md5), then as root through
# the pretend build:
#   (a) cpu-probe compare 300 1, limits "show 300 32768 1"                     (c2c (a) again with this build)
#   (b) the same, limits "show 300 32768 1 pictures"                           (B-05: no update refused for a drawing alone)
# after cpu-probe selftest, stopping after the first that is not as expected. Logs to gpu-work/BUILD-a, -b; our logs removed
# from the Xbox, the limits file back to "refuse 0 0 0". No GUI restart, no kext change, nothing in WindowServer.
#   b05-run.sh PRETEND_MD5 PROBE_MD5 [BUILD]   (BUILD: the G5's tools-out/BUILD, default b05gld; not b05, the kernel build's tools)
set -u
want_gld=$1; want_probe=$2; build=${3:-b05gld}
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
run() {   # run NAME ENV MINIMUM_GPU MINIMUM_STRETCHED PICTURES (1: limits word "pictures", the log must say so; 0: neither)
  local name=$1 envs=$2 w=$work/$1 f g verdict=0 limit="show 300 32768 1"
  [ "$5" = 1 ] && limit="show 300 32768 1 pictures"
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
  local gpu; gpu=$(grep -c ': GPU shown (' "$w/display.log")
  [ "$gpu" -ge "$3" ] || { echo "$name: $gpu shown by the GPU, fewer than $3"; verdict=1; }
  echo "$name: $([ $verdict = 0 ] && echo AS EXPECTED || echo NOT AS EXPECTED)"
  return $verdict
}
result=0
run "$build-a" "" 84 0 0 && run "$build-b" "" 200 0 1 || result=1
echo "== after"; state
rm -rf "$tmp"
echo "$build: $([ $result = 0 ] && echo 'AS EXPECTED' || echo 'NOT AS EXPECTED')"
exit $result
