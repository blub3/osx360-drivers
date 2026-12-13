#!/bin/bash
# a3p-boot-check.sh [--dry] OUT_FILE (platform, 2026-12-13): the boot check of an a3p start (XA3P.MKE: the default au11
# with XenonPE's thread mask 0x15, PIR 2 and PIR 4 started during boot), to run right after the start by the holder of
# the sitting. Reads only, except HEALTH (xbox-health.sh: an Ethernet round trip and `say`). Criteria, written before
# the first a3p start (docs/platform-log.md, 2026-12-13 "a3p"):
#   B1 SSH answers within 300 s of this script's start (run it at the eject press, or say so with SSH_WAIT)
#   B2 hw.ncpu 3 and hw.availcpu 3
#   B3 system.log of this boot: "SMP enabled for thread mask 0x15" and "XenonSMP: release routine installed",
#      0 to 600 s after the boot; no "Failed to start CPU" and no "is not enabled" line after the boot. The mask in the
#      release-routine line is not judged: it is printed before setupSMP() sets the requested mask (XenonSMP.cpp l. 21
#      and 153, XenonPE.cpp setupSMP), so it reads 0x1 on every boot (72 of 72 lines in the records). Corrected
#      2026-12-13 after the first a3p start, whose check failed B3 on that criterion alone (boot1.txt).
#   B4 the XenonPE keys of an a3p boot (XenonSMPThread2 and 4 Yes; 1, 3, 5 and XenonSMPDeferStart No)
#   B5 HEALTH PASS (xbox-health.sh --no-gpu-suite; XenosGPU is not loaded on a3p)
# Also printed, not judged: the boot kind (vm_page_bootstrap: with the cache or one by one), kextstat's non-Apple
# kexts, the desktop processes, panic.log.
# Prints "A3P BOOT PASS" or "A3P BOOT FAIL: <first failure>"; exit 0 or 1.
# HEALTH=path of xbox-health.sh (default: main's, in the lead's working folder). Dry run: --dry, or a fake ssh first in
# PATH with HEALTH set to a stub.
export LC_ALL=C; set -u
here=$(cd "$(dirname "$0")" && pwd)
dry=0; [ "${1:-}" = --dry ] && { dry=1; shift; }
out=${1:?usage: a3p-boot-check.sh [--dry] OUT_FILE}
HEALTH=${HEALTH:-$here/../../../../drivers-lead/tools/host/xbox-health.sh}
wait=${SSH_WAIT:-300}
if [ $dry = 1 ]; then
  echo "DRY: would wait up to $wait s for SSH, read hw.ncpu/hw.availcpu, this boot's SMP lines in system.log,"
  echo "DRY: the XenonPE SMP keys, vm_page_bootstrap, kextstat, the desktop processes and panic.log, then run"
  echo "DRY: $HEALTH --no-gpu-suite $out.health ($( [ -x "$HEALTH" ] && echo found || echo NOT FOUND))"
  exit 0
fi
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5"
: > "$out"; t0=$(date +%s); ok=1; first=
res() { echo "$1: $2 ($3)" | tee -a "$out"; if [ "$2" != PASS ] && [ $ok = 1 ]; then ok=0; first="$1 $3"; fi; }
echo "$(date '+%F %T') a3p boot check; SSH wait up to $wait s" | tee -a "$out"
up=
while [ $(( $(date +%s) - t0 )) -lt "$wait" ]; do
  if timeout 15 ssh $S xbox true > /dev/null 2>&1; then up=$(( $(date +%s) - t0 )); break; fi
  sleep 5
done
if [ -z "$up" ]; then
  res B1 FAIL "no SSH within $wait s: a boot hang? the owner's photo of the whole screen first, nothing else"
  echo "A3P BOOT FAIL: $first" | tee -a "$out"; exit 1
fi
res B1 PASS "SSH after $up s"
timeout 60 ssh $S xbox "sh -s" >> "$out" 2>&1 <<'EOF'
bt=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/; s/[^0-9].*//')
echo "BOOT $bt"
echo "NCPU $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
m=$(grep 'SMP enabled for thread mask' /var/log/system.log | tail -1)
echo "MASKT $(echo "$m" | cut -c1-15)"
echo "MASK $(echo "$m" | sed 's/.*thread mask //')"
r=$(grep 'XenonSMP: release routine installed' /var/log/system.log | tail -1)
echo "RELT $(echo "$r" | cut -c1-15)"
echo "REL $(echo "$r" | sed 's/.*thread mask //; s/,.*//')"
echo "BADCPU $(grep -e 'Failed to start CPU' -e 'is not enabled' /var/log/system.log | tail -3 | cut -c1-15 | tr '\n' '|')"
echo "KEYS $(ioreg -c XenonPE -w0 | grep -E '"XenonSMP(Thread[1-5]|DeferStart)"' | sed 's/^[ |]*//' | tr -d '"' | sed 's/^XenonSMP//; s/ = /=/' | sort | tr '\n' ' ')"
echo "VMPB $(grep 'vm_page_bootstrap' /var/log/system.log | tail -1 | cut -c1-15) $(grep 'vm_page_bootstrap' /var/log/system.log | tail -1 | sed 's/.*vm_page_bootstrap: //')"
echo "KEXTS $(kextstat | grep -v com.apple | tail -n +2 | tr -s ' ' | cut -d' ' -f7,8 | tr '\n' ' ')"
echo "PANIC $(ls /Library/Logs/panic.log 2>/dev/null | wc -l | tr -d ' ')"
echo "PIDS $(ps -axco pid,command | egrep ' (WindowServer|loginwindow|Dock|Finder|ScreenSaverEngine)$' | sed 's/^ *//' | tr ' \n' '= ')"
EOF
v() { grep "^$1 " "$out" | tail -1 | cut -d' ' -f2- | sed 's/ *$//'; }
bt=$(v BOOT); bt=${bt:-0}
since() { local t; [ -n "$1" ] || { echo -1; return; }; t=$(date -d "$1" +%s 2>/dev/null) || { echo -1; return; }; echo $(( t - bt )); }
[ "$(v NCPU)" = "3 3" ] && res B2 PASS "hw.ncpu 3, hw.availcpu 3" || res B2 FAIL "hw.ncpu and hw.availcpu '$(v NCPU)', want 3 3"
dm=$(since "$(v MASKT)"); dr=$(since "$(v RELT)"); bad=no
for t in $(v BADCPU | tr '|' '\n' | tr ' ' '_'); do [ "$(since "$(echo "$t" | tr '_' ' ')")" -ge 0 ] && bad=yes; done
[ "$(v MASK)" = 0x15 ] && [ -n "$(v RELT)" ] && [ "$dm" -ge 0 ] && [ "$dm" -le 600 ] && [ "$dr" -ge 0 ] && [ "$dr" -le 600 ] && [ $bad = no ] \
  && res B3 PASS "mask 0x15 ${dm} s and the release routine ${dr} s after the boot (its line's mask $(v REL), not judged); no CPU start failure" \
  || res B3 FAIL "mask '$(v MASK)' at ${dm} s (0x15 wanted), release routine at ${dr} s after the boot (both 0 to 600 s wanted); a CPU start failure in this boot: $bad"
k=$(v KEYS)
[ "$k" = "DeferStart=No Thread1=No Thread2=Yes Thread3=No Thread4=Yes Thread5=No" ] && res B4 PASS "XenonSMP $k" \
  || res B4 FAIL "XenonSMP '$k'"
dv=$(since "$(v VMPB | cut -c1-15)")
echo "boot kind: $(v VMPB | cut -c17-) (${dv} s after the boot time; with the cache about 64,670 on au11, one by one about 2,860 fewer)" | tee -a "$out"
echo "kexts: $(v KEXTS)" | tee -a "$out"
echo "desktop: $(v PIDS); panic.log: $(v PANIC)" | tee -a "$out"
if [ -x "$HEALTH" ]; then
  "$HEALTH" --no-gpu-suite "$out.health" > /dev/null 2>&1
  h=$(grep -e 'HEALTH PASS' -e 'HEALTH FAIL' "$out.health" | tail -1)
  [ "$h" = "HEALTH PASS" ] && res B5 PASS "$h" || res B5 FAIL "${h:-no HEALTH line} (read $out.health)"
else
  res B5 FAIL "no xbox-health.sh at $HEALTH; set HEALTH"
fi
[ $ok = 1 ] && echo "A3P BOOT PASS" | tee -a "$out" || echo "A3P BOOT FAIL: $first" | tee -a "$out"
[ $ok = 1 ]
