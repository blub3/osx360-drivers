#!/bin/bash
# dc1-spread.sh --dry | --run   (2026-12-29, gpusys; decision 118, queue row 276): the spread of row 274's sizes reading
# on the same dc1 boot (the boot of 08:35:59; XDC1.MKE 2ae80195, XenosGPU 0.0.6d15 with the play's keys and the watchdog
# at 25000). Row 274 failed S7 alone: the longest gap at 7,680 words 275.6 ms against 1.5 times st1's single 161.9.
# Here row 274's sizes test, word for word (gs1-submit --sizes 1,4096,7680 1000 as the login user, the same tools), runs
# five times in a row: five readings at 7,680 words, and five at 1 and 4,096 as controls. Pass criteria R1 to R9 from
# what is on record (every batch completed, 0 stall lines, the rate at least 3/4 of st1's, health, the same pids); the
# five longest gaps at 7,680 words are reported with no pass limit, and the outcome A, B or C is written below, before
# the run. From dc1-run.sh (470c9786): the copy, the looks and the sizes block unchanged; the rest reading left out.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# Results in gpu-work/gpusys-dc1-spread (never committed). Fakes for the dry tests: DC1_SSH, DC1_DESK, DC1_OUT, DC1_HEALTH.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${DC1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${DC1_SSH:-ssh}
OUT=${DC1_OUT:-$top/gpu-work/gpusys-dc1-spread}
HEALTH=${DC1_HEALTH:-$here/../../tools/host/xbox-health.sh}
KIND=${DC1_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-dc1s
G5=osx360-build/gpusys
PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
SIZES=1,4096,7680
RUNS=5
# The archive's nine project kexts and their versions (XDC1.MKE: XST1's, unpacked by mkextunpack on the G5, 2026-12-29).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5)
fish.goldfish64.osx360.XenosGPU (0.0.6d15)'
# The keys read back from the registry (fs-props: "counter: KEY true", a number, or absent): XL3S's five, the four of
# fo11's play and the watchdog's time (XDC1's plist), the present priority (absent), and the two submit sizes the kernel
# publishes with XenosGPURing64K and XenosGPUSubmitWordsFullScreenOnly (fo11's readings: 7680 and 15360).
KEYS="XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly XenosGPUFullScreenWatchdogMS XenosGPUPresentPriority XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen"
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"

# Row 258's st1 run of 12-29 08:08 (gpu-work/gpusys-st1-run/boot.txt, PASS): rate a second and the longest gap (ms) per
# size. S7: the rate at least three quarters of it, the gap at most one and a half times it.
CTRL="1 66.0 15.1
4096 64.0 30.6
7680 17.6 161.9"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (recorded); expected boot kind: $KIND; the boot must be dc1's of 2026-12-29 08:35:59"
    echo "DRY: copy g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU) to xbox:$C"
    echo "DRY: the looks and the keys as dc1-run.sh (no rest reading); then $RUNS times the sizes as row 274's: gs1-submit --sizes $SIZES 1000"
    echo "DRY: health ($HEALTH with its out file); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: dc1-spread.sh --dry | --run   (--run only on the dc1 boot of 08:35:59, decision 118)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DC1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DC1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== dc1 spread, host $(date '+%Y-%m-%d %H:%M:%S'); expected boot kind $KIND" > "$R"
"$DESK" claim gpusys "dc1 spread (decision 118, queue row 276): row 274's sizes test $RUNS times on the dc1 boot (gs1-submit --sizes $SIZES 1000 as the login user, health); loads nothing; about 2 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "dc1 spread done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fo11/tools/fs-props r64t2/gs1-submit r64t2/xenos-gpu; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "DC1 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done
reading() {   # $1: first (the looks), sizes (as pp2-run.sh's P10) or again (the processes, the numbers and the log)
  { printf 'C=%s\nNUMS="%s"\nKEYS="%s"\nWHAT=%s\nSIZES=%s\n' "$C" "$NUMS" "$KEYS" "$1" "$SIZES"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-props gs1-submit xenos-gpu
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
  echo "tools: fs-props $(md5 -q fs-props) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu)"
  bootlines
  echo "this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt), priority $(grep -c 'present priority' boot-lines.txt)"
  ./fs-props $KEYS | sed 's/^/keys /'
  grep -E 'ring: |command submission: ' boot-lines.txt | sed 's/^.*XenosGPU: /start line: /' | head -4   # read, not judged
fi
if [ "$WHAT" = sizes ]; then
  ./fs-props XenosGPUPriorityPresents XenosGPUDrainSubmits | sed 's/^/before sizes /'
  ./xenos-gpu status | sed 's/^/before sizes /'
  L=/var/log/system.log; off=$(wc -c < $L | tr -d ' ')
  ./gs1-submit --sizes $SIZES 1000 > sizes.out 2>&1 &
  p=$!
  ( sleep 600; kill $p 2>/dev/null && echo "WATCHDOG: sizes killed after 600 s" >> sizes.out ) > /dev/null 2>&1 &
  w=$!
  wait $p; e=$?
  { kill $w; wait $w; } 2>/dev/null   # no "Terminated" line from bash for the killed watchdog
  sleep 3
  now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' | sed 's/^.*kernel\[0\]: //' > sizes.log; else echo "LOG ROTATED" > sizes.log; fi
  sed 's/^/sizes: /' sizes.out; echo "sizes exit: $e"
  echo "sizes log: $(wc -l < sizes.log | tr -d ' ') lines, rotated $(grep -c 'LOG ROTATED' sizes.log), refused $(grep -c 'refused a batch' sizes.log), stall $(grep -c 'stall after' sizes.log), hang $(grep -c 'GPU hang' sizes.log)"
  grep 'stall after' sizes.log | head -3 | sed 's/^/sizes stall line: /'   # the pointers of any (read, not judged)
  ./xenos-gpu status | sed 's/^/after sizes /'
  ./fs-props XenosGPUPriorityPresents XenosGPUDrainSubmits | sed 's/^/after sizes /'
  exit 0
fi
if [ "$WHAT" = again ]; then
  for p in WindowServer loginwindow Finder Dock; do echo "again process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  bootlines
  echo "again this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt)"
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for n in $(seq 1 $RUNS); do
  # Each run as row 274's sizes block, word for word; its lines renamed sizesN in the record.
  RR=$R; R=$OUT/sizes$n.txt; : > "$R"
  reading sizes; e=$?; R=$RR
  [ $e = 0 ] || { echo "DC1 STOP: no answer from the Xbox (sizes run $n)" | tee -a "$R"; exit 1; }
  sed -e "s/^sizes: /sizes$n: /" -e "s/^sizes exit: /sizes$n exit: /" -e "s/^sizes log: /sizes$n log: /" \
      -e "s/^sizes stall line: /sizes$n stall line: /" -e "s/^before sizes /before sizes$n /" -e "s/^after sizes /after sizes$n /" \
      "$OUT/sizes$n.txt" >> "$R"
done
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
reading again || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "R1 the dc1 boot of 08:35:59, three processors, the cache, the desktop" \
     "grep -q '^boot: [0-9]* 2026-12-29 08:35:59\$' $R && grep -q '^state: .*processors running 3;' $R && grep -q '^state: .*driver cache used' $R && ( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $R || exit 1; done )"
crit "R2 the nine project kexts at XDC1's versions (XenosGPU 0.0.6d15), the tools copied, the watchdog key 25000" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ] && grep -q '^tools: fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU\$' $R && grep -q '^keys counter: XenosGPUFullScreenWatchdogMS 25000\$' $R"
sz() { sed -n "s/^sizes$1: *$2 words: \([0-9]*\) of \([0-9]*\) accepted, \([0-9]*\) completed within [0-9]* ms, lost \([0-9]*\)\$/\1 \2 \3 \4/p" "$R" | head -1; }
frt() { awk -v p="sizes$1:" -v w="$2" '$1 == p && $2 == w && $3 == "words:" {on = 1; next} on && $1 == p && $2 == "frames" {print $7, $(NF - 1); exit} on && $1 == p && $3 == "words:" {exit}' "$R" | tr -d '('; }
gaps=""
for n in $(seq 1 $RUNS); do
  for wr in "1 66.0" "4096 64.0" "7680 17.6"; do
    read -r w crate <<< "$wr"
    read -r acc cnt cmp lost <<< "$(sz $n $w)"
    read -r rate gap <<< "$(frt $n $w)"
    crit "R3 run $n, $w words: 1000 of 1000 accepted and completed, lost 0" "[ '${acc:-x}' = 1000 ] && [ '${cnt:-x}' = 1000 ] && [ '${cmp:-x}' = 1000 ] && [ '${lost:-x}' = 0 ]"
    crit "R6 run $n, $w words: rate ${rate:-none} a second (at least 3/4 of st1's $crate); longest gap ${gap:-none} ms (reported)" \
         "awk -v r='${rate:-x}' -v cr=$crate 'BEGIN { exit !(r ~ /^[0-9.]+\$/ && r * 4 >= cr * 3) }'"
    echo "gap: run $n, $w words: ${gap:-none} ms" >> "$R"
    [ $w = 7680 ] && gaps="$gaps ${gap:-none}"
  done
  crit "R4 run $n ended by itself; its log window: no refusal, no hang, not rotated" \
       "grep -q '^sizes$n exit: 0\$' $R && [ \"\$(grep '^sizes$n: ' $R | tail -1)\" = 'sizes$n: gs1-submit: PASS' ] && ! grep -q '^sizes$n: WATCHDOG:' $R && grep -qE '^sizes$n log: [0-9]+ lines, rotated 0, refused 0, stall [0-9]+, hang 0\$' $R"
  crit "R5 run $n: no stall line in its log window" "grep -qE '^sizes$n log: [0-9]+ lines, rotated 0, refused [0-9]+, stall 0, hang [0-9]+\$' $R"
done
crit "R5 no stall line in this boot's log, before and after" \
     "grep -qE '^this boot.s XenosGPU lines: [0-9]+, stall 0, ' $R && grep -qE '^again this boot.s XenosGPU lines: [0-9]+, stall 0, hang 0\$' $R"
crit "R7 health" "grep -q '^HEALTH PASS' $R"
crit "R8 the same desktop after (by pid)" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); b=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$b\" ] || exit 1; done )"
crit "R9 the five longest gaps at 7,680 words read" "echo '$gaps' | LC_ALL=C awk '{ n = 0; for (i = 1; i <= NF; i++) if (\$i ~ /^[0-9.]+\$/) n++; exit !(NF == 5 && n == 5) }'"
# The five longest gaps at 7,680 words: reported, no pass limit (decision 118). The outcome rule, written before the run:
# A: st1's 161.9 and row 274's 275.6 both inside the five's range (min <= 161.9 and max >= 275.6): the spread explains
#    row 274, the limit of 1.5 times one reading was too tight, a corrected step-4 criterion is proposed with its reason.
# B: all five above 242.9: dc1's keys are the suspect (the 64 KiB ring first); a boot with st1's keys goes to the owner.
# C: neither: not decided by this row; the numbers go to the lead as they are.
echo "gaps at 7680 words (runs 1 to $RUNS):$gaps" | tee -a "$R"
LC_ALL=C awk -v g="$gaps" 'BEGIN { n = split(g, a, " "); ok = (n == 5)
    for (i = 1; i <= n; i++) if (a[i] !~ /^[0-9.]+$/) ok = 0
    if (!ok) { print "outcome: none (not five numbers)"; exit }
    for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (a[j] + 0 < a[i] + 0) { t = a[i]; a[i] = a[j]; a[j] = t }
    above = 0; for (i = 1; i <= n; i++) if (a[i] + 0 > 242.9) above++
    printf "gaps sorted: %s %s %s %s %s; min %s median %s max %s; above 242.9: %d of 5\n", a[1], a[2], a[3], a[4], a[5], a[1], a[3], a[5], above
    if (a[1] + 0 <= 161.9 && a[5] + 0 >= 275.6) print "outcome: A (161.9 and 275.6 inside the range: the spread explains row 274)"
    else if (above == 5) print "outcome: B (all five above 242.9: the keys are the suspect, the 64 KiB ring first)"
    else print "outcome: C (neither: not decided by this row)" }' | tee -a "$R"
echo "controls (recorded): $(grep '^gap: run [0-9]*, \(1\|4096\) words:' "$R" | sed 's/^gap: //' | tr '\n' ';' | sed 's/;$//; s/;/; /g')" | tee -a "$R"
if [ $fail = 0 ]; then echo "dc1 spread: PASS" | tee -a "$R"; else echo "dc1 spread: FAIL" | tee -a "$R"; fi
exit $fail
