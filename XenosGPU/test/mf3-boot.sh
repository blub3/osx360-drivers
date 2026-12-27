#!/bin/bash
# mf3-boot.sh --dry | --run   (2026-12-27, gpusys): the reading after one boot of the main candidate XMF3.MKE (the default's
# archive XL3S.MKE with only XenosGPU 0.0.6d11 and none of the full-screen, ring and submission keys), its queue row's criteria in numbers.
# --run only when the desk is free, after the boot (the lead's restart, the owner's eject start). Looks and two small
# read-only tools (fs-props reads the registry, fs-test reads the keys and refuses); loads nothing, opens no GPU client.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: processors running, the boot kind (BootXCacheHits), kboot.conf.
# - Copies fs-test (G5 fs4/fs-test) and fs-props (G5 fo11/tools/fs-props) to /tmp/osx360-gpusys-mf3boot; removed at the end.
# - On the Xbox: uptime, hw.tbfrequency, WindowServer, loginwindow, Finder and Dock, kextstat's project kexts, the keys
#   (fs-test --property; fs-test short as root and fs-test user as the login user, each refused before any client),
#   the six registry numbers (fs-props) before and after the health suite, and the XenosGPU lines of this boot in
#   system.log.0.gz and system.log (the lines from the boot's time on).
# - tools/host/xbox-health.sh between the two registry reads.
# Results in gpu-work/gpusys-mf3-boot (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
# P7 (0.0.6d11): the registry without the keys (fs-props: XenosGPUSubmitWords 7680, the other three absent), no line of
# the two keys in this boot's log, and the submission line if it reached the log.
# MF3_KIND: the boot kind next-boot.sh predicted ("cache", the default, or "onebyone").
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-mf3-boot}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
KIND=${MF3_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-mf3boot
G5=osx360-build/gpusys
TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d; PROPS=00463bb14df774d866d32faa9da6d800
# The archive's nine project kexts and their versions (XMF3.MKE, unpacked by mkextunpack on the G5, 2026-12-27).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5)
fish.goldfish64.osx360.XenosGPU (0.0.6d11)'
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (processors running, the boot kind, kboot.conf); expected kind: $KIND"
    echo "DRY: copy g5:~/$G5/fs4/fs-test ($TOOL) and g5:~/$G5/fo11/tools/fs-props ($PROPS) to xbox:$C"
    echo "DRY: uptime, hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (9 project kexts, XenosGPU 0.0.6d11)"
    echo "DRY: fs-test --property, sudo fs-test short, fs-test user: each refused; fs-props $NUMS"
    echo "DRY: XenosGPU's lines of this boot in system.log; health ($HEALTH); fs-props again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: mf3-boot.sh --dry | --run   (--run only when the desk is free, after the boot)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "MF3 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "MF3 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== mf3 boot, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "mf3 boot: the reading after the main candidate's boot (looks, fs-test's key read, fs-props, health); loads nothing; about 4 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "mf3 boot reading done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "MF3 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fs4/fs-test fo11/tools/fs-props; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "MF3 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done

reading() {   # $1: first (everything) or again (the numbers only)
  { printf 'C=%s\nNUMS="%s"\nWHAT=%s\n' "$C" "$NUMS" "$1"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-test fs-props
if [ "$WHAT" = first ]; then
  echo "uptime: $(uptime)"
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/'); echo "boot: $b $(date -r $b '+%Y-%m-%d %H:%M:%S')"
  echo "tbfrequency: $(sysctl -n hw.tbfrequency)"
  for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  kextstat | awk '/fish.goldfish64.osx360/ {print "kext: " $6 " " $7}'
  echo "tools: fs-test $(md5 -q fs-test) fs-props $(md5 -q fs-props)"
  ./fs-test --property; echo "fs-test --property: exit $?"
  sudo ./fs-test short 2>&1 | grep -v sudo:; echo "fs-test short (root): exit ${PIPESTATUS[0]}"
  ./fs-test user; echo "fs-test user (login user): exit $?"
  # This boot's XenosGPU lines: from the first line at or after the boot's time (syslog's "Mon dd hh:mm:ss"), in the
  # last rotated log and system.log (Tiger's daily job rotates system.log at about 03:15: seen on 12-27).
  { [ -f /var/log/system.log.0.gz ] && gzip -dc /var/log/system.log.0.gz; cat /var/log/system.log; } > all-log.txt
  echo "logs read: system.log $(wc -l < /var/log/system.log | tr -d ' ') lines, with system.log.0.gz $(wc -l < all-log.txt | tr -d ' ')"
  awk -v b="$(date -r $b '+%m %d %H %M %S')" '
    function key(mo, d, h, mi, se) { return (((mo * 100 + d) * 100 + h) * 100 + mi) * 100 + se }
    BEGIN { split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); for (i = 1; i <= 12; i++) n[m[i]] = i
            split(b, x, " "); bm = x[1] + 0; bk = key(bm, x[2], x[3], x[4], x[5]) }
    !on && ($1 in n) && split($3, t, ":") == 3 { mo = n[$1]; if (mo < bm - 6) mo += 12; if (mo > bm + 6) mo -= 12   # across the end of a year
                                                 if (key(mo, $2, t[1], t[2], t[3]) >= bk) on = 1 }
    on' all-log.txt > boot-all.txt; grep 'XenosGPU' boot-all.txt > boot-lines.txt
  if [ "$(wc -l < boot-all.txt)" -lt "$(wc -l < all-log.txt)" ]; then echo "the log reaches back before the boot: yes"
  else echo "the log reaches back before the boot: no"; fi
  echo "first line read: $(head -1 all-log.txt | cut -c1-15); the boot: $(date -r $b '+%b %e %H:%M:%S')"
  echo "this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), full screen $(grep -c -i 'full screen' boot-lines.txt), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt), refused batch $(grep -c 'refused a batch' boot-lines.txt)"
  grep -i -e 'full screen' -e 'stall after' -e 'GPU hang' boot-lines.txt | head -20 | sed 's/^.*kernel\[0\]: /line: /'
  echo "key lines: $(grep -c -e XenosGPURing64K -e XenosGPUSubmitWordsFullScreenOnly boot-lines.txt)"
  grep -m1 'command submission: up to' boot-lines.txt | sed 's/^.*kernel\[0\]: /submission line: /'
  ./fs-props XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly | sed 's/^/keys /'
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "MF3 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
reading again || { echo "MF3 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
num() { sed -n "s/^$1 counter: $2 \([0-9][0-9]*\)\$/\1/p" "$R" | head -1; }
crit "P1 the desktop: WindowServer, loginwindow, Finder, Dock" \
     "( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $R || exit 1; done )"
crit "P1 three processors" "grep -q '^state: .*processors running 3;' $R"
crit "P1 the clock: hw.tbfrequency 49875000" "grep -q '^tbfrequency: 49875000\$' $R"
if [ "$KIND" = cache ]; then crit "P1 a boot with the cache (as predicted)" "grep -q '^state: .*driver cache used' $R"
else crit "P1 drivers one by one (as predicted)" "grep -q '^state: .*drivers loaded one by one' $R"; fi
crit "P2 the nine project kexts at the archive's versions" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ]"
crit "P3 the tools copied" "grep -q '^tools: fs-test $TOOL fs-props $PROPS\$' $R"
crit "P3 no full-screen key: fs-test --property" "grep -q 'fs-test --property: exit 2' $R && grep -q 'XenosGPUFullScreenTest absent' $R"
crit "P3 refused as root before any client" "grep -q 'fs-test short (root): exit 2' $R && grep -q 'REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $R"
crit "P3 refused as the login user" "grep -q 'fs-test user (login user): exit 2' $R && grep -q 'fs-test user: REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $R"
crit "P4 the six numbers, twice" "[ \$(grep -c '^first counter: XenosGPU[A-Za-z]* [0-9][0-9]*\$' $R) = 6 ] && [ \$(grep -c '^again counter: XenosGPU[A-Za-z]* [0-9][0-9]*\$' $R) = 6 ]"
crit "P4 no full-screen attach or refusal" "[ '$(num again XenosGPUFullScreenAttaches)' = 0 ] && [ '$(num again XenosGPUFullScreenRefusals)' = 0 ]"
crit "P4 no submit waited or refused busy" "[ '$(num again XenosGPUDrainWaited)' = 0 ] && [ '$(num again XenosGPUDrainBusy)' = 0 ]"
crit "P4 the health suite's submits counted" "[ -n '$(num first XenosGPUDrainSubmits)' ] && [ -n '$(num again XenosGPUDrainSubmits)' ] && [ '$(num again XenosGPUDrainSubmits)' -gt '$(num first XenosGPUDrainSubmits)' ]"
crit "P5 the log reaches back before the boot" "grep -q '^the log reaches back before the boot: yes\$' $R"
crit "P5 this boot's log: no full-screen, stall or hang line" "grep -q '^this boot.s XenosGPU lines: [1-9][0-9]*, full screen 0, stall 0, hang 0, ' $R"
crit "P7 the registry without the keys: XenosGPUSubmitWords 7680; XenosGPUSubmitWordsFullScreen, XenosGPURing64K and XenosGPUSubmitWordsFullScreenOnly absent" \
     "grep -q '^keys counter: XenosGPUSubmitWords 7680\$' $R && ( for k in XenosGPUSubmitWordsFullScreen XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do grep -q \"^keys counter: \$k absent\$\" $R || exit 1; done )"
crit "P7 no line of the two keys in this boot's log" "grep -q '^key lines: 0\$' $R"
sub=$(sed -n 's/^submission line: //p' "$R" | head -1)
if [ -n "$sub" ]; then
  crit "P7 the submission line: up to 7680 words, no key named ($sub)" "echo \"\$sub\" | grep -qE '^XenosGPU: (\[again at frame [0-9]+\] )?command submission: up to 7680 words \(display state [0-9]+ ring words\)\$'"
else echo "NOT SHOWN P7 the submission line: not in this boot's log (the registry above stands)" | tee -a "$R"; fi
crit "P6 health" "grep -q 'HEALTH PASS' $R"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
echo "mf3 boot: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
