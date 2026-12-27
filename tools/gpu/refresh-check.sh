#!/bin/bash
# refresh-check.sh: the numbers for XenonPE's refresh candidates on the running boot (plan log, entry of 2026-12-06
# 17:05). No restart, no load, nothing on the stick; claims the desk for the health check's sound and transfer.
#   1. The desk must be free; claimed for gpu.
#   2. State; the screen size; XenonPE's "refresh candidates" line and its last "refresh:" lines of this boot.
#   3. 300 pings from this PC, 20 ms apart: answered, longest reply.
#   4. kernel_task's share (top, the last of 3 samples, 2 s apart); the fixed perl loop (2,500,000 additions) 3 times.
#   5. xbox-health.sh --no-gpu-suite. 6. Release.
# Results in gpu-work/refresh/check-LABEL. The criteria are in the plan log; this script prints the numbers only.
#   refresh-check.sh LABEL        (LABEL: e.g. base-1080p, rfsh1-1080p)
set -u
export LC_ALL=C   # this PC has LC_NUMERIC=de_DE.UTF-8: decimals must keep the point (network thread, 12-06)
label=${1:?usage: refresh-check.sh LABEL}
here=$(cd "$(dirname "$0")/../.." && pwd); top=$(cd "$here/.." && pwd); work=$top/gpu-work/refresh/check-$label
desk=$top/coordination/xbox/desk.sh
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
claimed=0
release() { [ $claimed = 1 ] && "$desk" release gpu "refresh check $label: $1; nothing loaded or changed by it; stick untouched" | tail -1; }
stop() { echo "refresh-check: STOPPED at $1"; release "stopped at $1"; exit 1; }
"$desk" status | head -1 | grep -q '^free' || { echo "refresh-check: the desk is not free, nothing done"; "$desk" status | head -4; exit 1; }
"$desk" claim gpu "refresh check $label: ping 300 x 20 ms, top, perl loop x3, health (one sound, one transfer); no load, no restart" | tail -1 || exit 1
claimed=1
mkdir -p "$work" || stop "work folder"
"$desk" state gpu > "$work/state.txt" 2>&1; tail -1 "$work/state.txt"
$S -n xbox 'sudo awk "/kernel\\[0\\]: vm_page_bootstrap/ {delete L; n=0} /XenonPE.*refresh|XenosGPU: display|xbox360-inherited-scanout|CPU framebuffer refresh/ {L[n++]=\$0} END {for (i=0;i<n;i++) print L[i]}" /var/log/system.log; system_profiler SPDisplaysDataType 2>/dev/null | grep -i resolution' | grep -v 'sudo:' > "$work/kernel.txt"
grep -i 'candidates\|resolution\|display ' "$work/kernel.txt"; grep 'refresh:' "$work/kernel.txt" | tail -3
ip=$(ssh -o IgnoreUnknown=UseKeychain -G xbox | awk '/^hostname /{print $2}')
ping -i 0.02 -c 300 "$ip" > "$work/ping.txt" 2>&1
answered=$(grep -c 'bytes from' "$work/ping.txt"); longest=$(sed -n 's|^rtt min/avg/max/mdev = [0-9.]*/[0-9.]*/\([0-9.]*\)/.*|\1|p' "$work/ping.txt")
echo "ping: $answered of 300 answered, longest ${longest:-none} ms"
$S -n xbox 'top -l 3 -s 2 | grep kernel_tas | tail -1' | tee "$work/top.txt"
for i in 1 2 3; do
  $S -n xbox "perl -MTime::HiRes=time -e 'my \$s=time; my \$x=0; \$x+=\$_ for 1..2500000; printf q{%.2f}, time-\$s'"; echo
done | tee "$work/loop.txt" | tr '\n' ' '; echo "s (loop)"
"$here/tools/host/xbox-health.sh" --no-gpu-suite "$work/health.out" | tail -1
grep -q 'HEALTH PASS' "$work/health.out" || stop "health"
release "done: ping $answered/300 longest ${longest:-none} ms, kernel_task $(awk '{print $3}' "$work/top.txt"), loop $(tr '\n' ' ' < "$work/loop.txt")s, HEALTH PASS"
echo "refresh-check: done; results in $work"
