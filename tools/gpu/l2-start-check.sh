#!/bin/bash
# l2-start-check.sh: one start of the level-2 sitting judged against docs/gpu-c05-boot-plan.md, section 4, criteria 1 to 3
# (and 7's direct check with --check). Run after the start, with the desktop up and the owner's login done, under gpu's
# claim. Reads system.log since this boot, kextstat, the GLD's display log and start count; with --check it asks the GLD
# for one direct check (touches /var/tmp/xenos-direct-check) and waits for the answer. Changes nothing else.
#   l2-start-check.sh eject|aurora N [--check]     N = the start's number in the sitting (1 to 5); results in gpu-work/l2/startN
set -u
#   l2-start-check.sh --dry eject|aurora N [--check]   prints what it would do; touches nothing
# It refuses to run unless the desk is held by gpu (2026-12-12: "--dry" given last was taken for nothing and two checks ran
# during another thread's run), on any argument it does not know, and if startN exists.
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
route=${1:?eject|aurora}; n=${2:?N}; ask=${3:-}
case "$route" in eject|aurora) ;; *) echo "l2-start-check: route must be eject or aurora"; exit 2;; esac
case "$n" in [1-5]) ;; *) echo "l2-start-check: N must be 1 to 5"; exit 2;; esac
case "$ask" in ''|--check) ;; *) echo "l2-start-check: unknown argument $ask (--dry goes first)"; exit 2;; esac
[ $# -le 3 ] || { echo "l2-start-check: too many arguments"; exit 2; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/l2/start$n
if [ $DRY = 1 ]; then
  echo "DRY l2-start-check $route $n${ask:+ $ask}: under gpu's claim, read system.log since the boot, kextstat, qe-probe, the GLD's display log and start count, xbox-health.sh${ask:+, one direct check}; results in $out"; exit 0
fi
"$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "l2-start-check: the desk is not held by gpu; nothing done"; exit 1; }
[ ! -e "$out" ] || { echo "l2-start-check: $out exists; nothing done"; exit 1; }
mkdir -p "$out"
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 -n xbox"
verdict=PASS; fail() { echo "FAIL: $*"; verdict=FAIL; }
unknown=""; notshown() { echo "NOT SHOWN: $*"; unknown="$unknown; $*"; }
date | tee "$out/when.txt"
# This boot's lines: from the first line stamped in the boot's minute or one of the 4 after it. (2026-12-12, start 1: on a
# level-2 boot XenosAccel's lines push the early kernel lines, vm_page_bootstrap among them, out of the kernel buffer before
# syslogd reads it; the last vm_page_bootstrap then belonged to the boot before.)
$S 'L=/var/log/system.log; b=$(sysctl -n kern.boottime | grep -o "[0-9]\{9,\}" | head -1); n=""
    for m in 0 1 2 3 4; do p=$(date -r $((b + 60 * m)) "+%b %e %H:%M"); n=$(grep -n -m1 "^$p" $L | cut -d: -f1); [ -n "$n" ] && break; done
    [ -n "$n" ] && tail -n +$n $L' > "$out/boot-log.txt"
$S 'echo "uptime: $(uptime)"; echo "cpus: $(sysctl -n hw.availcpu)"; kextstat | grep -i xenos | sed "s/^/kext: /"
    echo "panic: $(ls /Library/Logs/panic.log 2>&1)"; echo "starts: $(sudo cat /var/tmp/xenos-gld-starts 2>&1)"
    echo "boot: $(sysctl -n kern.boottime | grep -o "[0-9]\{9,\}" | head -1)"; echo "displaylog: $(ls -t /var/tmp/xenos-display.*.log | head -1)"
    ps -axo pid,command | grep "[W]indowServer" | sed "s/^/windowserver: /"' > "$out/state.txt"
cat "$out/state.txt"
head -1 "$out/boot-log.txt" | cut -c1-80
# criterion 1
[ -s "$out/boot-log.txt" ] || fail "no line of this boot found in system.log"
[ "$(sed -n "s/^cpus: //p" "$out/state.txt" | head -1)" = 1 ] || fail "not one processor"
grep -q "^kext: .*XenosGPU" "$out/state.txt" && grep -q "^kext: .*XenosAccel" "$out/state.txt" || fail "XenosGPU or XenosAccel not loaded"
grep -q "kextload.*OSX360Dev\|sudo.*kextload" "$out/boot-log.txt" && fail "a kextload by hand on this boot"
grep -q "^panic: .*No such file" "$out/state.txt" || fail "panic.log present"
gate=$(grep -m1 "XenosGPU: edram: gate\|XenosGPU: \[again at frame 50\] edram: gate" "$out/boot-log.txt" | cut -c17-)
echo "gate: ${gate:-none}"
early=yes; grep -q "vm_page_bootstrap" "$out/boot-log.txt" || early=no   # no: the boot's first kernel lines were lost
if [ -z "$gate" ] && [ $early = no ]; then
  notshown "the gate and training lines (this boot's first kernel lines are not in system.log)"
else case $route in
  eject)  echo "$gate" | grep -q ": all 0" || fail "eject start without the gate all 0"
          grep -q "XenosGPU.*edram: trained:" "$out/boot-log.txt" || fail "eject start not trained" ;;
  aurora) echo "$gate" | grep -q ": all 0" && fail "Aurora start with the gate all 0"
          grep -q "XenosGPU.*edram: trained:" "$out/boot-log.txt" && fail "Aurora start trained" ;;
esac; fi
hang=$(grep -ci "XenosGPU.*\(hang\|stall\)" "$out/boot-log.txt"); echo "hang or stall lines: $hang"; [ "$hang" = 0 ] || fail "hang or stall"
grep "vm_page_bootstrap" "$out/boot-log.txt" | head -1 | cut -c17- | grep . || notshown "vm_page_bootstrap (the boot's kind)"
# criterion 2
log=$(sed -n "s/^displaylog: //p" "$out/state.txt" | head -1)
$S "cat $log" > "$out/display.log"
# 2026-12-12 start 2: WindowServer got the PID of the boot before, whose display log existed, so this boot had none and
# the counts were the old boot's. Use the log only if its configuration line names this boot (within 10 s).
bootnow=$(sed -n "s/^boot: //p" "$out/state.txt" | head -1)
logboot=$(grep -a -m1 "display: configuration" "$out/display.log" | grep -o "boot [0-9]*" | grep -o "[0-9]*")
if [ -z "$logboot" ] || [ $(( logboot - bootnow )) -gt 10 ] || [ $(( bootnow - logboot )) -gt 10 ]; then
  notshown "this boot's display log ($log is from boot ${logboot:-?}, this boot is $bootnow): no update counts"
  : > "$out/display.log"
fi
[ ! -s "$out/display.log" ] || grep -m1 "display: configuration /Library/OSX360/XenosGLD.conf" "$out/display.log" || fail "the GLD did not take XenosGLD.conf"
grep -m1 "display: limits:" "$out/display.log"
[ ! -s "$out/display.log" ] || grep -q "display: limits: ok, mode 3" "$out/display.log" || fail "limits not ok, mode 3 (direct)"
boot=$(sed -n "s/^boot: //p" "$out/state.txt" | head -1); starts="$(sed -n "s/^starts: //p" "$out/state.txt" | head -1)"   # the GLD's boot time can be a few seconds off kern.boottime's (start 1: 2 s)
echo "start count: '$starts' (kern.boottime $boot)"
set -- $starts; { [ "${2:-}" = 1 ] && [ $(( ${1:-0} - boot )) -le 10 ] && [ $(( boot - ${1:-0} )) -le 10 ]; } || echo "note: start count not '1' for this boot (a GUI restart counts too)"
shown=$(grep "^display: paced update:" "$out/display.log" | grep -vc "surface not shown yet")
over=$(grep "^display: paced update:" "$out/display.log" | grep -o "drawn [0-9]* us after" | awk '$2 > 16700' | wc -l)
echo "paced updates on the shown surface: $shown, over one refresh: $over"
[ "$shown" -gt 0 ] || [ ! -s "$out/display.log" ] || fail "no update shown by the GPU"; [ "$over" = 0 ] || fail "updates over one refresh"
$S 'cd; ./qe-probe 2>&1' | tee "$out/qe-probe.txt"
grep -q 'Quartz Extreme on$' "$out/qe-probe.txt" || fail "qe-probe does not say Quartz Extreme on"
# criterion 7, the direct check
if [ "$ask" = --check ]; then
  before=$(grep -c "^display: direct check" "$out/display.log")
  $S 'sudo touch /var/tmp/xenos-direct-check && sudo chown windowserver:windowserver /var/tmp/xenos-direct-check'   # the GLD, as windowserver, removes it from the sticky /var/tmp
  for i in $(seq 1 30); do sleep 2; $S "cat $log" > "$out/display.log"; [ "$(grep -c '^display: direct check' "$out/display.log")" -gt "$before" ] && break; done
  grep "^display: direct check" "$out/display.log" | tail -n +$((before + 1)) | tee "$out/direct-check.txt"
  grep -q "by more than 2" "$out/direct-check.txt" || echo "note: no answer yet (a stale framebuffer waits for the next GPU update: move a window)"
  grep -o "[0-9]* by more than 2" "$out/direct-check.txt" | grep -qv "^0 " && fail "direct check: pixels over 2"
fi
# criterion 3
"$top/osx360-drivers/tools/host/xbox-health.sh" --no-gpu-suite "$out/health.out" 2>&1 | tail -1 | tee "$out/health-line.txt"
grep -q "HEALTH PASS" "$out/health-line.txt" || fail "health"
[ -z "$unknown" ] || echo "not shown on this start:$unknown"
echo "l2 start $n ($route): $verdict${unknown:+ (with what was not shown)} (the owner's eye for the desktop is criterion 3's other half)"
