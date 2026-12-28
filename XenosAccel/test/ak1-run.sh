#!/bin/bash
# ak1-run.sh --dry | --run   (2026-12-28, gpusys; queue row 249, the lead's order after the proposal of
# gpusys/accel-surface-log): the reading after one boot of XAK1.MKE, the default's XL3S.MKE (e50f827d) with only
# XenosAccel replaced: the executable 633a9d6d (0.0.5d1, built from gpusys/accel-surface-log db78d43, byte for byte
# row 170's) and XL3S's own XenosAccel plist with only CFBundleVersion 0.0.5d1. So the surface log's key is absent
# (off), as a default archive would carry it. Run once, first on the fresh boot, before any client of level 2.
# Criteria (written before the run, row 249):
#   A1 the boot: three processors, hw.tbfrequency 49875000, the boot kind as predicted (AK1_KIND), the log reaching
#      back before the boot.
#   A2 the nine project kexts at XAK1's versions (XL3S's, with XenosAccel 0.0.5d1).
#   A3 the desktop: WindowServer, loginwindow, Finder and Dock running, the same pids after the steps.
#   A4 the accel values: accel-values' output equal, line for line, to the recorded reading of 12-15 (the gs1 boot,
#      XL3S's XenosAccel 2b786aec), but for the two lines that change with every boot (the framebuffer's power
#      management data with its object address, and XenosWindowServerFramebufferPID).
#   A5 the log silent: no "XenosAccel: surface log" line in this boot's log (before and after the steps), and no
#      budget line before the refusal step.
#   A6 health (tools/host/xbox-health.sh): HEALTH PASS.
#   B1 accel-refuse 0x58414b31 10: 10 of 10 opens refused, none opened; the code recorded.
#   B2 the budget: in the step's log window, k lines "XenosAccel: open N refused, type 1480674097" (0x58414b31) with 1 <= k <= 8,
#      then exactly one line "XenosAccel: 8 per-client lines written, the rest left out (XenosAccelLogLines)", and no
#      refusal line after it. main's XenosAccel (no budget) writes all 10 while N <= 32.
#   B3 the logged refusals' N consecutive and at most 32 (so the budget, not the 32-open limit, left the rest out).
#   k = 0 is NOT SHOWN (the budget used up earlier in the boot), not a failure of A.
# - Refuses unless the desk is free (and no claim says quiet=yes); claims it for gpusys; releases at the end in every case.
# - Copies accel-values (G5 accel/, 781283fa) and accel-refuse (G5 xak1/, ccf81394) to /tmp/osx360-gpusys-ak1.
# - Loads nothing, unloads nothing, writes nothing outside /tmp/osx360-gpusys-ak1 (removed at the end), restarts nothing.
# Results in gpu-work/gpusys-ak1-run (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH,
# AK1_BASE (the baseline reading).
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-ak1-run}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
BASE=${AK1_BASE:-$top/gpu-work/gpusys-accel-values-gs1.txt}
KIND=${AK1_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-ak1
G5=osx360-build/gpusys
VALUES=781283fa411b34446e3ec5498f943cc4; REFUSE=ccf813944d67bd905f37720a1ac6deeb
TYPE=0x58414b31; TYPEDEC=1480674097; COUNT=10
# The archive's nine project kexts and their versions (XAK1.MKE, unpacked by mkextunpack on the G5, 2026-12-28).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5d1)
fish.goldfish64.osx360.XenosGPU (0.0.5)'
PERCLIENT='XenosAccel: (open [0-9]+ refused|open [0-9]+, surface client|query client for process|query of process|surface of process|surface call)'
BUDGET='XenosAccel: 8 per-client lines written, the rest left out (XenosAccelLogLines)'

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (processors running, the boot kind, kboot.conf); expected kind: $KIND"
    echo "DRY: copy g5:~/$G5/accel/accel-values ($VALUES), g5:~/$G5/xak1/accel-refuse ($REFUSE) to xbox:$C"
    echo "DRY: uptime, hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (9 project kexts, XenosAccel 0.0.5d1)"
    echo "DRY: this boot's XenosAccel lines (surface log, per-client, budget); accel-values against $BASE"
    echo "DRY: B: accel-refuse $TYPE $COUNT, its log window (refusal lines of type $TYPEDEC, the budget line)"
    echo "DRY: health ($HEALTH); the processes and this boot's XenosAccel lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: ak1-run.sh --dry | --run   (--run only when the desk is free, first after the boot)"; exit 2;;
esac
[ -f "$BASE" ] || { echo "AK1 STOP: no baseline reading $BASE"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "AK1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "AK1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== ak1 run (row 249), host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
echo "baseline: $BASE $(md5sum < "$BASE" | cut -c1-32)" >> "$R"
"$DESK" claim gpusys "ak1 run (row 249): the reading after XAK1's boot, XenosAccel 0.0.5d1 with the surface log's key absent (looks, accel-values, accel-refuse $TYPE $COUNT, health); loads nothing; about 5 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "ak1 run done; nothing loaded or unloaded; no XenosAccel client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "AK1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in accel/accel-values xak1/accel-refuse; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "AK1 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done

reading() {   # $1: first, refuse or again
  { printf 'C=%s\nWHAT=%s\nTYPE=%s\nCOUNT=%s\nPERCLIENT="%s"\nBUDGET="%s"\n' "$C" "$1" "$TYPE" "$COUNT" "$PERCLIENT" "$BUDGET"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 accel-values accel-refuse
bootlines() {   # this boot's lines into boot-all.txt, its XenosAccel lines into accel-lines.txt
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')
  { [ -f /var/log/system.log.0.gz ] && gzip -dc /var/log/system.log.0.gz; cat /var/log/system.log; } > all-log.txt
  awk -v b="$(date -r $b '+%m %d %H %M %S')" '
    function key(mo, d, h, mi, se) { return (((mo * 100 + d) * 100 + h) * 100 + mi) * 100 + se }
    BEGIN { split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); for (i = 1; i <= 12; i++) n[m[i]] = i
            split(b, x, " "); bm = x[1] + 0; bk = key(bm, x[2], x[3], x[4], x[5]) }
    !on && ($1 in n) && split($3, t, ":") == 3 { mo = n[$1]; if (mo < bm - 6) mo += 12; if (mo > bm + 6) mo -= 12
                                                 if (key(mo, $2, t[1], t[2], t[3]) >= bk) on = 1 }
    on' all-log.txt > boot-all.txt; grep 'XenosAccel' boot-all.txt > accel-lines.txt
}
counts() {   # $1: the prefix of the counts line
  echo "$1 XenosAccel lines: $(wc -l < accel-lines.txt | tr -d ' '), surface log $(grep -c 'XenosAccel: surface log' accel-lines.txt), per-client $(grep -cE "$PERCLIENT" accel-lines.txt), budget $(grep -cF "$BUDGET" accel-lines.txt)"
}
if [ "$WHAT" = first ]; then
  echo "uptime: $(uptime)"
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/'); echo "boot: $b $(date -r $b '+%Y-%m-%d %H:%M:%S')"
  echo "tbfrequency: $(sysctl -n hw.tbfrequency)"
  for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  kextstat | awk '/fish.goldfish64.osx360/ {print "kext: " $6 " " $7}'
  echo "tools: accel-values $(md5 -q accel-values) accel-refuse $(md5 -q accel-refuse)"
  bootlines
  if [ "$(wc -l < boot-all.txt)" -lt "$(wc -l < all-log.txt)" ]; then echo "the log reaches back before the boot: yes"
  else echo "the log reaches back before the boot: no"; fi
  counts "first"
  sed 's/^.*kernel\[0\]: /first line: /' accel-lines.txt | head -40
  ./accel-values > values.txt 2>&1; echo "accel-values: exit $?"
  sed 's/^/values: /' values.txt
  exit 0
fi
if [ "$WHAT" = refuse ]; then
  L=/var/log/system.log; off=$(wc -c < $L | tr -d ' ')
  ./accel-refuse $TYPE $COUNT > refuse.out 2>&1; e=$?
  sleep 3
  now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosAccel' | sed 's/^.*kernel\[0\]: //' > window.txt; else echo "LOG ROTATED" > window.txt; fi
  sed 's/^/refuse: /' refuse.out; echo "refuse exit: $e"
  echo "window: $(wc -l < window.txt | tr -d ' ') lines, rotated $(grep -c 'LOG ROTATED' window.txt)"
  sed 's/^/window line: /' window.txt | head -40
  exit 0
fi
if [ "$WHAT" = again ]; then
  for p in WindowServer loginwindow Finder Dock; do echo "again process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  bootlines
  counts "again"
  exit 0
fi
echo "REMOTE STOP: no step $WHAT"; exit 1
EOT
  } | $S xbox 'bash -s'
}
reading first >> "$R" 2>&1
reading refuse >> "$R" 2>&1
# The health check writes its record to its OUT_FILE argument (health.txt) and its verdict also to stdout (row 249 ran
# on 12-28 19:50 without the argument: the check stopped at its usage line and A6 failed).
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h '^HEALTH' "$OUT/health.out" | tail -1 | sed 's/^/health: /' >> "$R"
reading again >> "$R" 2>&1

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
num() { sed -n "s/^$1\$/\\1/p" "$R" | head -1; }
crit "A1 three processors" "grep -q '^state: .*processors running 3;' $R"
crit "A1 the clock: hw.tbfrequency 49875000" "grep -q '^tbfrequency: 49875000\$' $R"
if [ "$KIND" = cache ]; then crit "A1 a boot with the cache (as predicted)" "grep -q '^state: .*driver cache used' $R"
else crit "A1 drivers one by one (as predicted)" "grep -q '^state: .*drivers loaded one by one' $R"; fi
crit "A1 the log reaches back before the boot" "grep -q '^the log reaches back before the boot: yes\$' $R"
crit "A2 the nine project kexts at XAK1's versions (XenosAccel 0.0.5d1)" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(printf '%s\n' \"\$KEXTS\" | sort)\" ]"
crit "A2 the tools copied" "grep -q '^tools: accel-values $VALUES accel-refuse $REFUSE\$' $R"
for p in WindowServer loginwindow Finder Dock; do
  a=$(num "process $p: \([0-9][0-9]*\)"); b=$(num "again process $p: \([0-9][0-9]*\)")
  crit "A3 $p running, the same pid after (${a:-none} -> ${b:-none})" "[ -n '$a' ] && [ '$a' = '$b' ]"
done
grep '^values: ' "$R" | sed 's/^values: //' | grep -vE 'Power Management private data|XenosWindowServerFramebufferPID' > "$OUT/values-cmp.txt"
grep -vE 'Power Management private data|XenosWindowServerFramebufferPID' "$BASE" > "$OUT/base-cmp.txt"
diff "$OUT/base-cmp.txt" "$OUT/values-cmp.txt" > "$OUT/values.diff"
crit "A4 the accel values as on 12-15 but the two per-boot lines ($(grep -c '^[<>]' "$OUT/values.diff") lines differ; values.diff)" \
     "grep -q '^accel-values: exit 0\$' $R && [ -s $OUT/values-cmp.txt ] && [ ! -s $OUT/values.diff ]"
crit "A5 no surface log line in this boot's log, before and after the steps" \
     "grep -qE '^first XenosAccel lines: [0-9]+, surface log 0, ' $R && grep -qE '^again XenosAccel lines: [0-9]+, surface log 0, ' $R"
crit "A5 no budget line before the refusal step" "grep -qE '^first XenosAccel lines: .*, budget 0\$' $R"
crit "A6 health" "grep -q '^health: HEALTH PASS' $R"
crit "B1 accel-refuse: $COUNT of $COUNT opens refused, none opened" \
     "grep -q '^refuse: accel-refuse: $COUNT of $COUNT refused\$' $R && grep -q '^refuse exit: 0\$' $R && ! grep -q '^refuse: open .*OPENED' $R"
echo "RECORDED B1 the code: $(sed -n 's/^refuse: open 1: refused //p' $R | head -1) ($(grep -c '^refuse: open [0-9]*: refused ' $R) refusals)" | tee -a "$R"
# B2 and B3 from the window: the refusal lines of this type, then the budget line, nothing of this type after it.
grep '^window line: ' "$R" | sed 's/^window line: //' > "$OUT/window.txt"
k=$(grep -cE "^XenosAccel: open [0-9]+ refused, type $TYPEDEC," "$OUT/window.txt")
bl=$(grep -nF "$BUDGET" "$OUT/window.txt" | cut -d: -f1 | tr '\n' ' ')
lastr=$(grep -nE "^XenosAccel: open [0-9]+ refused, type $TYPEDEC," "$OUT/window.txt" | tail -1 | cut -d: -f1)
ns=$(sed -n "s/^XenosAccel: open \([0-9][0-9]*\) refused, type $TYPEDEC,.*/\1/p" "$OUT/window.txt" | tr '\n' ' ')
p=$(sed -n 's/^first XenosAccel lines: .*, per-client \([0-9][0-9]*\), budget .*/\1/p' "$R" | head -1)
echo "RECORDED B the window: $k refusal lines of type $TYPEDEC (N: ${ns:-none}), the budget line at window line(s) ${bl:-none}; per-client lines before the step in this boot's log: ${p:-?}" | tee -a "$R"
if [ "$k" = 0 ]; then
  echo "NOT SHOWN B2 the budget: no refusal line of this type in the window (the budget used up earlier in the boot?)" | tee -a "$R"
  shown=0
else
  shown=1
  crit "B2 the budget: $k refusal lines (1 to 8), then exactly one budget line, no refusal line after it" \
       "[ $k -ge 1 ] && [ $k -le 8 ] && [ \$(echo '$bl' | wc -w) = 1 ] && [ ${bl:-0} -gt ${lastr:-0} ] && grep -q '^window: [0-9]* lines, rotated 0\$' $R"
  b3=1; prev=''; for n in $ns; do { [ -z "$prev" ] || [ $n -eq $((prev + 1)) ]; } && [ $n -le 32 ] || b3=0; prev=$n; done
  crit "B3 the logged refusals' N consecutive and at most 32 (${ns% })" "[ $b3 = 1 ]"
fi
if [ $fail = 0 ] && [ $shown = 1 ]; then echo "ak1 run: PASS" | tee -a "$R"
elif [ $fail = 0 ]; then echo "ak1 run: A PASS, B NOT SHOWN" | tee -a "$R"
else echo "ak1 run: FAIL" | tee -a "$R"; fi
