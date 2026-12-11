#!/bin/bash
# c2c-run.sh: GPU plan step 4.3, c2c (only with the owner's OK; criteria in docs/gpu-driver-plan.md).
# On the running Xbox boot with the opt-in XenosGPU loaded: stages the pretend build and cpu-probe from the G5's
# ~/osx360-build/tools-out/BUILD into ~/g3 (the ones from before c2c kept in ~/g3/old), then as root through the pretend build:
#   (a) cpu-probe compare 300 1, limits "show 300 32768 1" (h7 (a) again with the new build)
#   (b) the same with CPU_PROBE_STRETCH=1 (nearest stretched layers)
# stopping after the first that is not as expected. Logs to gpu-work/BUILD-a and BUILD-b; our logs removed from the Xbox, the
# limits file back to "refuse 0 0 0". No GUI restart, no kext change.
#   c2c-run.sh PRETEND_MD5 PROBE_MD5 [BUILD]   (BUILD: the G5's tools-out/BUILD, default c2c)
set -u
want_gld=$1; want_probe=$2; build=${3:-c2c}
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
$S -n xbox 'mkdir -p ~/g3/old; [ -f ~/g3/old/GLDriverXenosAlone-e8f60390 ] || cp ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone ~/g3/old/GLDriverXenosAlone-e8f60390; [ -f ~/g3/old/cpu-probe-40470d9b ] || cp ~/g3/cpu-probe ~/g3/old/cpu-probe-40470d9b'
$S xbox 'cat > ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone' < "$tmp/gld"
$S xbox 'cat > ~/g3/cpu-probe' < "$tmp/probe"
staged=$($S -n xbox 'md5 ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone ~/g3/cpu-probe' | sed 's/.* = //' | tr '\n' ' ')
echo "staged: $staged"
[ "$staged" = "$want_gld $want_probe " ] || { echo "md5 differs on the Xbox; stopped"; exit 2; }
run() {   # run NAME ENV MINIMUM_GPU MINIMUM_STRETCHED
  local name=$1 envs=$2 w=$work/$1 f g verdict=0
  mkdir -p "$w"
  echo "== $name ($envs)"
  $S -n xbox "cd ~/g3; sudo sh -c 'echo \"show 300 32768 1\" > limit'; date; sudo env GL_RESOURCES=\$HOME/g3/a/ CPU_PROBE_GPU=1 $envs ./cpu-probe compare 300 1 > /tmp/$name.txt 2>&1; echo \"exit \$?\"; date"
  f=$($S -n xbox 'ls /var/tmp | grep "^xenos-display"'); g=$($S -n xbox 'ls /var/tmp | grep "^xenos-gld"')
  $S -n xbox "cat /tmp/$name.txt" > "$w/probe.txt"
  [ -n "$f" ] && $S -n xbox "sudo cat /var/tmp/$f" > "$w/display.log"
  [ -n "$g" ] && $S -n xbox "sudo cat /var/tmp/$g" > "$w/gld.log"
  $S -n xbox "sudo rm -f /tmp/$name.txt${f:+ /var/tmp/$f}${g:+ /var/tmp/$g}; sudo sh -c 'echo \"refuse 0 0 0\" > ~/g3/limit'; sudo chown bblankenhagen ~/g3/limit; echo \"limits: \$(cat ~/g3/limit)\"; echo \"/var/tmp: \$(ls /var/tmp | tr '\n' ' ')\""
  grep -v '^update' "$w/probe.txt" | grep -v '^display' | tail -6
  grep -q '^red, green and blue only: 0 beyond their limit' "$w/probe.txt" || { echo "$name: red, green or blue beyond their limit"; verdict=1; }
  grep -q 'GL errors 0$' "$w/probe.txt" || { echo "$name: GL errors"; verdict=1; }
  python3 "$here/tools/gpu/c2c-log.py" "$w/display.log" "$4" || verdict=1
  local gpu; gpu=$(grep -c ': GPU shown (' "$w/display.log")
  [ "$gpu" -ge "$3" ] || { echo "$name: $gpu shown by the GPU, fewer than $3"; verdict=1; }
  echo "$name: $([ $verdict = 0 ] && echo AS EXPECTED || echo NOT AS EXPECTED)"
  return $verdict
}
result=0
run "$build-a" "" 84 0 && run "$build-b" "CPU_PROBE_STRETCH=1" 0 10 || result=1
echo "== after"; state
rm -rf "$tmp"
echo "$build: $([ $result = 0 ] && echo 'AS EXPECTED' || echo 'NOT AS EXPECTED')"
exit $result
