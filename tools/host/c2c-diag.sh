#!/bin/bash
# c2c-diag.sh: GPU plan step 4.3, diagnosis of c2c (b) (only with the owner's OK; the runs are fixed in docs/gpu-driver-plan.md).
# With what c2c-run.sh staged in ~/g3: cpu-probe as in c2c (b), limits "show 300 32768 1", with CPU_PROBE_SHOW=299 and one
# CPU_PROBE_OFF setting per run (none, scissor, scaled). Logs to gpu-work/c2c-d-NAME; our logs removed afterwards, the limits
# file back to "refuse 0 0 0". Stops when a run has a GL error or the GPU is not running afterwards.
#   c2c-diag.sh
set -u
here=$(cd "$(dirname "$0")/../.." && pwd); work=$here/../gpu-work
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes"
state() {
  $S -n xbox 'date; ./xenos-test status | head -1; ./xenos-gpu mem | head -3; echo "crash logs: $(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"; ls /Library/Logs/panic.log 2>&1; echo "WindowServer: $(ps -axc -o pid,command | grep -w WindowServer)"; md5 ~/g3/a/GLDriverXenosAlone.bundle/GLDriverXenosAlone ~/g3/cpu-probe'
}
echo "== before"; state
for off in none scissor scaled; do
  name=c2c-d-$off; w=$work/$name; mkdir -p "$w"
  envs="CPU_PROBE_STRETCH=1 CPU_PROBE_SHOW=299 CPU_PROBE_ALL=200"; [ $off != none ] && envs="$envs CPU_PROBE_OFF=$off"
  echo "== $name ($envs)"
  $S -n xbox "cd ~/g3; sudo sh -c 'echo \"show 300 32768 1\" > limit'; sudo env GL_RESOURCES=\$HOME/g3/a/ CPU_PROBE_GPU=1 $envs ./cpu-probe compare 300 1 > /tmp/$name.txt 2>&1; echo \"exit \$?\""
  f=$($S -n xbox 'ls /var/tmp | grep "^xenos-display"'); g=$($S -n xbox 'ls /var/tmp | grep "^xenos-gld"')
  $S -n xbox "cat /tmp/$name.txt" > "$w/probe.txt"
  [ -n "$f" ] && $S -n xbox "sudo cat /var/tmp/$f" > "$w/display.log"
  [ -n "$g" ] && $S -n xbox "sudo cat /var/tmp/$g" > "$w/gld.log"
  $S -n xbox "sudo rm -f /tmp/$name.txt${f:+ /var/tmp/$f}${g:+ /var/tmp/$g}; sudo sh -c 'echo \"refuse 0 0 0\" > ~/g3/limit'; sudo chown bblankenhagen ~/g3/limit; echo \"limits: \$(cat ~/g3/limit)\""
  grep '^update 299' "$w/probe.txt" | grep -v '^update 299 layer\|^  (' ; grep '^update 299 layer' "$w/probe.txt"
  grep 'GL errors\|^red' "$w/probe.txt"
  awk '/shape 300:/{p=1} p && /^display: (drawing|update 300)/' "$w/display.log" | cut -c1-330
  grep -q 'GL errors 0' "$w/probe.txt" || { echo "GL errors: stopped"; break; }
  $S -n xbox './xenos-test status | head -1' | grep -q 'GPU running' || { echo "GPU not running: stopped"; break; }
done
echo "== after"; state
