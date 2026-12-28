#!/bin/bash
# h13-boot.sh --dry | --run   (2026-12-28, gpusys; queue row 237, as mf3-boot.sh): the reading after one boot of XH13.MKE
# (the default's archive XL3S.MKE with only XenosGPU 0.0.6d13: the race fix K3 and K10's fix, and XMF3's keys), its queue
# row's criteria in numbers. --run only when the desk is free, after the boot (the lead's restart, the owner's eject start).
# Looks, two small read-only tools (fs-props reads the registry, fs-test reads the keys and refuses) and P9's k10-attach,
# which opens one GPU client as root and asks one full-screen attach (refused by 0.0.6d13; on the old path it would have
# been taken, and the tool detaches at once, before any present); loads nothing, leaves no GPU client open.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: processors running, the boot kind (BootXCacheHits), kboot.conf.
# - Copies fs-test (G5 fs4/fs-test), fs-props (G5 fo11/tools/fs-props) and k10-attach (G5 h13/tools/k10-attach) to
#   /tmp/osx360-gpusys-h13boot; removed at the end.
# - On the Xbox: uptime, hw.tbfrequency, WindowServer, loginwindow, Finder and Dock, kextstat's project kexts, the keys
#   (fs-test --property; fs-test short as root and fs-test user as the login user, each refused before any client),
#   the six registry numbers (fs-props) before and after the health suite, and the XenosGPU lines of this boot in
#   system.log.0.gz and system.log (the lines from the boot's time on), read before P9 and again at the end.
# - P9 (K10): sudo k10-attach; the system.log lines "full screen attach refused for pid" and "screen surface attached"
#   counted before and after it, the refusal line for k10-attach's pid looked for for up to 10 s.
# - tools/host/xbox-health.sh after P9 (its 31 runs of xenos-test submit through the hold: P8), then the numbers again.
# Results in gpu-work/gpusys-h13-boot (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
# P7 (from 0.0.6d11): the registry without the keys (fs-props: XenosGPUSubmitWords 7680, the other three absent), no line
# of the two keys in this boot's log, and the submission line if it reached the log.
# H13_KIND: the boot kind next-boot.sh predicted ("cache", the default, or "onebyone").
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-h13-boot}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
KIND=${H13_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-h13boot
G5=osx360-build/gpusys
TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d; PROPS=00463bb14df774d866d32faa9da6d800; K10=9d2482255f43997039f5e7bf72c982bd
# The archive's nine project kexts and their versions (XH13.MKE, unpacked by mkextunpack on the G5, 2026-12-28).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5)
fish.goldfish64.osx360.XenosGPU (0.0.6d13)'
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (processors running, the boot kind, kboot.conf); expected kind: $KIND"
    echo "DRY: copy g5:~/$G5/fs4/fs-test ($TOOL), g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/h13/tools/k10-attach ($K10) to xbox:$C"
    echo "DRY: uptime, hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (9 project kexts, XenosGPU 0.0.6d13)"
    echo "DRY: fs-test --property, sudo fs-test short, fs-test user: each refused; fs-props $NUMS; this boot's XenosGPU lines"
    echo "DRY: P9: sudo k10-attach (one full-screen attach as root: refused with 0xe00002e2), the refusal line for its pid"
    echo "DRY: health ($HEALTH); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: h13-boot.sh --dry | --run   (--run only when the desk is free, after the boot)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "H13 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "H13 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== h13 boot, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "h13 boot: the reading after XH13's boot, XenosGPU 0.0.6d13 (looks, fs-test's key read, fs-props, one refused full-screen attach by k10-attach, health); loads nothing; about 5 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "h13 boot reading done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "H13 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fs4/fs-test fo11/tools/fs-props h13/tools/k10-attach; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "H13 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done

reading() {   # $1: first (everything), p9 (k10-attach) or again (the processes, the numbers and the log)
  { printf 'C=%s\nNUMS="%s"\nWHAT=%s\n' "$C" "$NUMS" "$1"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-test fs-props k10-attach
bootlines() {   # this boot's lines into boot-all.txt, its XenosGPU lines into boot-lines.txt
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')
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
}
if [ "$WHAT" = first ]; then
  echo "uptime: $(uptime)"
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/'); echo "boot: $b $(date -r $b '+%Y-%m-%d %H:%M:%S')"
  echo "tbfrequency: $(sysctl -n hw.tbfrequency)"
  for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  kextstat | awk '/fish.goldfish64.osx360/ {print "kext: " $6 " " $7}'
  echo "tools: fs-test $(md5 -q fs-test) fs-props $(md5 -q fs-props) k10-attach $(md5 -q k10-attach)"
  ./fs-test --property; echo "fs-test --property: exit $?"
  sudo ./fs-test short 2>&1 | grep -v sudo:; echo "fs-test short (root): exit ${PIPESTATUS[0]}"
  ./fs-test user; echo "fs-test user (login user): exit $?"
  bootlines
  if [ "$(wc -l < boot-all.txt)" -lt "$(wc -l < all-log.txt)" ]; then echo "the log reaches back before the boot: yes"
  else echo "the log reaches back before the boot: no"; fi
  echo "first line read: $(head -1 all-log.txt | cut -c1-15); the boot: $(date -r $b '+%b %e %H:%M:%S')"
  echo "this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), full screen $(grep -c -i 'full screen' boot-lines.txt), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt), refused batch $(grep -c 'refused a batch' boot-lines.txt)"
  grep -i -e 'full screen' -e 'stall after' -e 'GPU hang' boot-lines.txt | head -20 | sed 's/^.*kernel\[0\]: /line: /'
  echo "key lines: $(grep -c -e XenosGPURing64K -e XenosGPUSubmitWordsFullScreenOnly boot-lines.txt)"
  grep -m1 'command submission: up to' boot-lines.txt | sed 's/^.*kernel\[0\]: /submission line: /'
  ./fs-props XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly | sed 's/^/keys /'
fi
if [ "$WHAT" = p9 ]; then
  n0=$(grep -c 'XenosGPU: full screen attach refused for pid' /var/log/system.log); a0=$(grep -c 'XenosGPU: screen surface attached' /var/log/system.log)
  sudo ./k10-attach > k10.out 2>&1; e=$?; grep -v sudo: k10.out; echo "k10-attach: exit $e"
  pid=$(sed -n 's/^k10-attach: pid \([0-9]*\)$/\1/p' k10.out)
  for i in 1 2 3 4 5 6 7 8 9 10; do grep -q "for pid $pid: " /var/log/system.log && break; sleep 1; done
  echo "p9 waited: $i s"
  grep "XenosGPU: full screen attach refused for pid $pid: " /var/log/system.log | sed 's/^.*kernel\[0\]: /p9 line: /'
  echo "p9 counts: refused $n0 -> $(grep -c 'XenosGPU: full screen attach refused for pid' /var/log/system.log), screen surface attached $a0 -> $(grep -c 'XenosGPU: screen surface attached' /var/log/system.log)"
  exit 0
fi
if [ "$WHAT" = again ]; then
  for p in WindowServer loginwindow Finder Dock; do echo "again process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  bootlines
  echo "again this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), freed or closed $(grep -c 'was freed or closed during the submission' boot-lines.txt), full screen attach refused $(grep -c 'full screen attach refused for pid' boot-lines.txt), screen surface attached $(grep -c 'screen surface attached' boot-lines.txt), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt)"
  grep -e 'was freed or closed' -e 'full screen attach refused' boot-lines.txt | head -10 | sed 's/^.*kernel\[0\]: /again line: /'
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "H13 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
reading p9 || { echo "H13 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
reading again || { echo "H13 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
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
crit "P3 the tools copied" "grep -q '^tools: fs-test $TOOL fs-props $PROPS k10-attach $K10\$' $R"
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
crit "P8 no batch refused for a freed or closed allocation in this boot's log, read after the health suite" \
     "grep -q '^again this boot.s XenosGPU lines: [1-9][0-9]*, freed or closed 0, ' $R"
crit "P8 the health suite's 31 runs through the hold (HEALTH PASS) and its submits counted" \
     "grep -q 'HEALTH PASS' $R && [ -n '$(num again XenosGPUDrainSubmits)' ] && [ '$(num again XenosGPUDrainSubmits)' -gt '$(num first XenosGPUDrainSubmits)' ]"
pid=$(sed -n 's/^k10-attach: pid \([0-9][0-9]*\)$/\1/p' "$R" | head -1)
crit "P9 k10-attach ran as root on a boot without XenosGPUFullScreenTest, the screen surface free before" \
     "[ -n '$pid' ] && grep -q '^k10-attach: XenosGPUFullScreenTest absent, XenosGPUScreenTest true\$' $R && grep -q '^k10-attach: status before 0\$' $R"
crit "P9 the full-screen attach refused with kIOReturnNotPermitted, value 0" \
     "grep -q '^k10-attach: attach 0xe00002e2 value 0 ' $R && grep -q '^k10-attach: PASS\$' $R && grep -q '^k10-attach: exit 0\$' $R"
crit "P9 the refusal line for its pid" \
     "grep -qx 'p9 line: XenosGPU: full screen attach refused for pid $pid: XenosGPUFullScreenTest is not true' $R"
p9=$(sed -nE 's/^p9 counts: refused ([0-9]+) -> ([0-9]+), screen surface attached ([0-9]+) -> ([0-9]+)$/\1 \2 \3 \4/p' "$R" | head -1)
read -r r0 r1 a0 a1 <<< "${p9:-x}"
crit "P9 one refusal line more, no screen surface attached (counts: ${p9:-none})" \
     "[ -n '${a1:-}' ] && [ \$(($r1 - $r0)) = 1 ] && [ $a0 = $a1 ]"
crit "P9 the screen surface unattached after it (ScreenStatus 0 by its client and by a new one)" \
     "grep -q '^k10-attach: status after 0 (this client), after its close 0 (a new client)\$' $R"
crit "P9 this boot's log after the health suite: one full-screen attach refusal, no screen surface attached, no stall or hang" \
     "grep -qE '^again this boot.s XenosGPU lines: [1-9][0-9]*, freed or closed [0-9]+, full screen attach refused 1, screen surface attached 0, stall 0, hang 0\$' $R"
crit "P9 the desktop went on: the same WindowServer, loginwindow, Finder and Dock after P9 and the health suite" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); z=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$z\" ] || exit 1; done )"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
echo "h13 boot: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
