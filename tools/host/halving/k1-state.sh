#!/bin/bash
# k1-state.sh OUTFILE: platform's check of the state before six processors on smp6c (K1 of the halving,
# 2026-12-08; criteria P1 to P5 in docs/platform-log.md, entry "K1"). One read-only look; needs the desk
# claimed by platform. Exit 0: every precondition met. 1: one failed: start no processor, tell the lead.
#   P1  a fresh boot (uptime under 60 min), hw.ncpu 6, hw.availcpu 1
#   P2  the project drivers are exactly smp6c's (XS6C.MKE): the 8 below, XenonCoreGraphics among them, nothing else
#   P3  the CPU screen copy is stopped: XenosController's start() publishes XenosRingStartupReady = Yes, and
#       sets IOUserClientClass = XenosQuadClient only after its PlatformStopFB call succeeded; this boot's
#       log has neither "software framebuffer retained" nor "Failed to stop platform framebuffer". Without
#       P3 the old whole-screen copy with interrupts off runs: gpudev's six-processor panics of 2026-12-05.
#   P4  WindowServer, Finder, Dock, loginwindow run; no panic.log
#   recorded: vm_page_bootstrap (kind of boot), kernel_task's %CPU, ScreenSaverEngine, HIDIdleTime
export LC_ALL=C; set -u
out=${1:?usage: k1-state.sh OUTFILE}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
want='XenonAudio(0.0.5) XenonCoreGraphics(0.0.5d48) XenonEthernet(0.0.6d1) XenonFramebufferTest(0.0.5d3) XenonPCI(0.0.5) XenonPlatform(0.0.5) XenonSATA(0.0.5) XenonSMC(0.0.5d1)'
timeout 90 ssh $S -n xbox 'export LC_ALL=C
echo "TIME $(date "+%F %T")"
echo "UPTIME_S $(( $(date +%s) - $(sysctl -n kern.boottime | sed "s/.*sec = \([0-9]*\).*/\1/") ))"
echo "BOOT $(sysctl -n kern.boottime | sed "s/.*} //")"
echo "CPUS $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
echo "KEXTS $(kextstat | grep -v com.apple | awk "NR>1{print \$6 \$7}" | sed "s/fish.goldfish64.osx360.//" | sort | tr "\n" " ")"
ioreg -c XenosController -w0 | sed -n "/+-o XenosController /,/+-o XenosDisplayAccelerator/p" | grep -E "\"(XenosRingStartupReady|IOUserClientClass)\"" | sed "s/^[ |]*/IOREG /"
echo "XENOSCONTROLLER $(ioreg -c XenosController -w0 | grep -c "<class XenosController")"
tail -4000 /var/log/system.log | awk "/kernel\[0\]: vm_page_bootstrap/{n=NR} {a[NR]=\$0} END{for(i=n;i<=NR;i++)print a[i]}" > /tmp/osx360-platform-k1-boot.log
echo "BOOTLOG_LINES $(wc -l < /tmp/osx360-platform-k1-boot.log | tr -d " ")"
echo "PAGES $(grep -a "vm_page_bootstrap" /tmp/osx360-platform-k1-boot.log | head -1 | sed "s/.*vm_page_bootstrap/vm_page_bootstrap/")"
echo "RETAINED $(grep -a -c "software framebuffer retained" /tmp/osx360-platform-k1-boot.log)"
echo "STOPFAIL $(grep -a -c "Failed to stop platform framebuffer" /tmp/osx360-platform-k1-boot.log)"
grep -a -i -e xenos -e "framebuffer" /tmp/osx360-platform-k1-boot.log | cut -c1-200 | sed "s/^/LOG /" | head -20
rm -f /tmp/osx360-platform-k1-boot.log
echo "DESKTOP $(ps -axc -o command | egrep -x "WindowServer|Finder|Dock|loginwindow" | sort | tr "\n" " ")"
echo "PANICLOG $(ls /Library/Logs/panic.log 2>&1 | tail -1)"
echo "SSE $(ps -axco pid,ppid,stat,command | grep ScreenSaverEngi | tr -s " " | tr "\n" ";")"
echo "IDLE_MS $(( $(ioreg -c IOHIDSystem -w0 | sed -n "s/.*\"HIDIdleTime\" = \([0-9]*\).*/\1/p" | head -1) / 1000000 ))"
echo "KTASK $(top -l 2 -s 3 | grep " kernel_tas" | tail -1 | awk "{print \$3}")"
' > "$out" 2>&1
echo "ssh exit $?" >> "$out"
v=0; g() { sed -n "s/^$1 //p" "$out" | head -1; }
up=$(g UPTIME_S); cpus=$(g CPUS); kexts=$(g KEXTS | sed 's/ $//')
[ -n "$up" ] && [ "$up" -lt 3600 ] && [ "$cpus" = "6 1" ] || { echo "P1 FAIL: uptime '$up' s, cpus '$cpus'" >> "$out"; v=1; }
[ "$kexts" = "$want" ] || { echo "P2 FAIL: drivers '$kexts'" >> "$out"; v=1; }
grep -q '^IOREG "XenosRingStartupReady" = Yes' "$out" && grep -q '^IOREG "IOUserClientClass" = "XenosQuadClient"' "$out" \
  && [ "$(g RETAINED)" = 0 ] && [ "$(g STOPFAIL)" = 0 ] && [ "$(g XENOSCONTROLLER)" = 1 ] \
  || { echo "P3 FAIL: the CPU screen copy is not shown stopped: start no processor" >> "$out"; v=1; }
d=$(g DESKTOP); case "$d" in "Dock Finder WindowServer loginwindow"*) ;; *) echo "P4 FAIL: desktop '$d'" >> "$out"; v=1 ;; esac
g PANICLOG | grep -q 'No such file' || { echo "P4 FAIL: panic.log '$(g PANICLOG)'" >> "$out"; v=1; }
[ $v = 0 ] && echo "STATE PASS (P1 to P4)" >> "$out" || echo "STATE FAIL" >> "$out"
cat "$out"
exit $v
