#!/bin/bash
# step-state.sh h1|h2a|hw14 OUTFILE: platform's check of the state before six processors with rfsh1's drivers
# (XRF1.MKE, or XH2A.MKE = XRF1 with XenonGPUHeap and XenonGPUInterrupt off; criteria in docs/platform-log.md,
# entry "H1 and H2a") or on entry hw14 (XH14.MKE = rfsen's XRSN.MKE with XenonPlatform d14 and the key
# XenonHangWatch on; entry "hw14"). One read-only look; needs the desk claimed by platform.
# Exit 0: every precondition met. 1: one failed: start no processor, tell the lead.
#   P1  a fresh boot (uptime under 60 min), hw.ncpu 6, hw.availcpu 1
#   P2  the project drivers are exactly the archive's 7 (no XenonCoreGraphics, no XenosGPU; XenonSMC 0.0.5d2 on hw14)
#   P3  the CPU copy runs in bands with interrupts on: XenonPE's keys as the step's archive sets them, no
#       XenosController, and this boot's log has the copy's timing lines (one per 16 screens)
#   P4  WindowServer, Finder, Dock, loginwindow run; no panic.log
#   P5  (hw14 only) the hang watch: Enabled and Installed Yes, Fires 0, Checks up by 2 or more in 5 s
#   recorded: vm_page_bootstrap (64684 is rfsh1's cache boot), kernel_task's %CPU, the last timing line
export LC_ALL=C; set -u
step=${1:?usage: step-state.sh h1|h2a|hw14 OUTFILE}; out=${2:?usage: step-state.sh h1|h2a|hw14 OUTFILE}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
want='XenonAudio(0.0.5) XenonEthernet(0.0.6d1) XenonFramebufferTest(0.0.5d3) XenonPCI(0.0.5) XenonPlatform(0.0.5) XenonSATA(0.0.5) XenonSMC(0.0.5d1)'
case $step in
  h1)  keys='XenonFBRefreshBand16=Yes XenonFBRefreshFastLoop=Yes XenonFBRefreshInterrupts=Yes XenonFBRefreshTiming=Yes XenonGPUHeap=Yes XenonGPUInterrupt=Yes XenonPanicScreen=Yes' ;;
  h2a) keys='XenonFBRefreshBand16=Yes XenonFBRefreshFastLoop=Yes XenonFBRefreshInterrupts=Yes XenonFBRefreshTiming=Yes XenonGPUHeap=No XenonGPUInterrupt=No XenonPanicScreen=Yes' ;;
  hw14) keys='XenonFBRefreshBand16=Yes XenonFBRefreshFastLoop=Yes XenonFBRefreshInterrupts=Yes XenonFBRefreshTiming=Yes XenonGPUHeap=Yes XenonGPUInterrupt=Yes XenonHangWatch=Yes XenonPanicScreen=Yes'
        want='XenonAudio(0.0.5) XenonEthernet(0.0.6d1) XenonFramebufferTest(0.0.5d3) XenonPCI(0.0.5) XenonPlatform(0.0.5) XenonSATA(0.0.5) XenonSMC(0.0.5d2)' ;;
  *) echo "unknown step $step"; exit 2 ;;
esac
timeout 90 ssh $S -n xbox 'export LC_ALL=C
echo "TIME $(date "+%F %T")"
echo "UPTIME_S $(( $(date +%s) - $(sysctl -n kern.boottime | sed "s/.*sec = \([0-9]*\).*/\1/") ))"
echo "CPUS $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
echo "KEXTS $(kextstat | grep -v com.apple | awk "NR>1{print \$6 \$7}" | sed "s/fish.goldfish64.osx360.//" | sort | tr "\n" " ")"
echo "KEYS $(ioreg -c XenonPE -w0 | sed -n -E "s/^[ |]*\"(XenonFBRefresh[A-Za-z0-9]*|XenonPanicScreen|XenonGPUHeap|XenonGPUInterrupt|XenonHangWatch)\" = ([A-Za-z]*)\$/\1=\2/p" | sort | tr "\n" " ")"
hw() { ioreg -c XenonPE -w0 | sed -n -E "s/^[ |]*\"XenonHangWatch(Enabled|Installed|Checks|Fires)\" = ([A-Za-z0-9]*)\$/\1=\2/p" | sort | tr "\n" " "; }
echo "HW1 $(hw)"; sleep 5; echo "HW2 $(hw)"
echo "XENOSCONTROLLER $(ioreg -c XenosController -w0 | grep -c "<class XenosController")"
tail -4000 /var/log/system.log | awk "/kernel\[0\]: vm_page_bootstrap/{n=NR} {a[NR]=\$0} END{for(i=n;i<=NR;i++)print a[i]}" > /tmp/osx360-platform-step-boot.log
echo "PAGES $(grep -a "vm_page_bootstrap" /tmp/osx360-platform-step-boot.log | head -1 | sed "s/.*vm_page_bootstrap/vm_page_bootstrap/")"
echo "TIMING $(grep -a -c "handleFramebufferTimer" /tmp/osx360-platform-step-boot.log)"
echo "LASTTIMING $(grep -a "handleFramebufferTimer" /tmp/osx360-platform-step-boot.log | tail -1 | cut -c1-220)"
rm -f /tmp/osx360-platform-step-boot.log
echo "DESKTOP $(ps -axc -o command | egrep -x "WindowServer|Finder|Dock|loginwindow" | sort | tr "\n" " ")"
echo "PANICLOG $(ls /Library/Logs/panic.log 2>&1 | tail -1)"
echo "KTASK $(top -l 2 -s 3 | grep " kernel_tas" | tail -1 | awk "{print \$3}")"
' > "$out" 2>&1
echo "ssh exit $?" >> "$out"
v=0; g() { sed -n "s/^$1 //p" "$out" | head -1; }
up=$(g UPTIME_S); cpus=$(g CPUS); kexts=$(g KEXTS | sed 's/ $//'); k=$(g KEYS | sed 's/ $//')
[ -n "$up" ] && [ "$up" -lt 3600 ] && [ "$cpus" = "6 1" ] || { echo "P1 FAIL: uptime '$up' s, cpus '$cpus'" >> "$out"; v=1; }
[ "$kexts" = "$want" ] || { echo "P2 FAIL: drivers '$kexts'" >> "$out"; v=1; }
[ "$k" = "$keys" ] && [ "$(g XENOSCONTROLLER)" = 0 ] && [ "$(g TIMING)" -ge 1 ] 2>/dev/null \
  || { echo "P3 FAIL: keys '$k' (want '$keys'), XenosController $(g XENOSCONTROLLER), timing lines $(g TIMING)" >> "$out"; v=1; }
d=$(g DESKTOP); case "$d" in "Dock Finder WindowServer loginwindow"*) ;; *) echo "P4 FAIL: desktop '$d'" >> "$out"; v=1 ;; esac
if [ $step = hw14 ]; then
  h1=$(g HW1); h2=$(g HW2); c1=$(echo "$h1" | sed -n 's/.*Checks=\([0-9]*\).*/\1/p'); c2=$(echo "$h2" | sed -n 's/.*Checks=\([0-9]*\).*/\1/p')
  case "$h2" in *Enabled=Yes*Fires=0*Installed=Yes*) ;; *) c2= ;; esac
  [ -n "$c1" ] && [ -n "$c2" ] && [ "$c2" -ge $((c1 + 2)) ] || { echo "P5 FAIL: hang watch '$h1' then '$h2' (want Enabled=Yes, Installed=Yes, Fires=0, Checks +2 or more in 5 s)" >> "$out"; v=1; }
fi
g PANICLOG | grep -q 'No such file' || { echo "P4 FAIL: panic.log '$(g PANICLOG)'" >> "$out"; v=1; }
[ $v = 0 ] && echo "STATE PASS ($step, P1 to $([ $step = hw14 ] && echo P5 || echo P4))" >> "$out" || echo "STATE FAIL ($step)" >> "$out"
cat "$out"
exit $v
