#!/bin/bash
# dm1-run.sh --dry | --run   (2026-12-29, gpusys; the default candidate's step 5, entry dm1, decision 120; firmware's row
# 279 has the start, the memory counts, XenonPlatform's map check, the touch and health): the GPU reading on the dm1 boot,
# FIRST after firmware's look, before any play or GL client. dm1 is dc2 (XDC2.MKE 4b0ddf8b, the same archive) with the
# firmware DM1.ELF giving Tiger its third RAM bank: 366 MiB (hw.memsize 383,778,816) instead of 272. dc2-run.sh's reading
# (row 280) word for word, with three changes:
#   - D1 names the boot: kboot.conf's default dm1 and hw.memsize 383,778,816 (a cache boot, as dc2's: rule 12, two boots
#     are compared only when they are of the same kind);
#   - D13 the GPU heap and where XenosGPU's DMA memory lies: XenosGPUHeapBase 136,314,880 (0x08200000) and
#     XenosGPUHeapSize 132,120,576 published, 0 lines "overlaps Tiger's memory" in this boot's log, XenosGPUTigerMemory
#     absent, and XenosGPU's heap as health reads it: 120,704 KiB, all free, 0 allocations (dc1's number: 126 MiB less the
#     128 KiB reserved for the ring, the marker, the vertices and the fences, less the 8 MiB second screen buffer; by
#     XenosGPU_Memory.cpp 19 to 35 that puts the ring at 0x08200000 and the screen buffer at 0x0F800000, as on dc2);
#   - D9 and D10 judge dm1's five against dc2's five from row 280's record (it must say "dc2 run: PASS"): the median at
#     most 1.5 times dc2's median, the maximum at most 1.5 times dc2's maximum, the controls' maxima at most 1.5 times
#     dc2's. Where the other drivers' DMA buffers lie (XenonEthernet, XenonAudio, XenonCoreGraphics) is not read here.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies the same four tools to /tmp/osx360-gpusys-dm1; removed at the end. Loads nothing, unloads nothing, restarts nothing.
# - The verdict "dm1 run: PASS" or "dm1 run: FAIL" (D1 to D13).
# Results in gpu-work/gpusys-dm1-run (never committed). Fakes for the dry tests: DM1_SSH, DM1_DESK, DM1_OUT, DM1_HEALTH,
# DM1_BASE (the accel values' baseline), DM1_REF (row 280's record).
# Corrected at 10:23 on 12-29, before row 281's run (the lead's message of 10:22): D1 no longer judges kboot.conf's
# default (the stick's default is dc2 again since the owner's "Yes, put the default back to dc2" of 10:10:12; dm1 is
# named by hw.memsize 383,778,816 with D2's kexts: XDC2's drivers with 366 MiB are dm1's only); the limits printed to
# two decimals (1.5 times 210.1 is 315.15, printed 315.1 before); at the first command the Xbox does not answer the
# script stops and sends nothing more (no clean-up), and a session that stops answering ends after about 15 s.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${DM1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${DM1_SSH:-ssh}
OUT=${DM1_OUT:-$top/gpu-work/gpusys-dm1-run}
REF=${DM1_REF:-$top/gpu-work/gpusys-dc2-run/boot.txt}
HEALTH=${DM1_HEALTH:-$here/../../tools/host/xbox-health.sh}
BASE=${DM1_BASE:-$top/gpu-work/gpusys-accel-values-gs1.txt}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=5 -o ServerAliveCountMax=3"
C=/tmp/osx360-gpusys-dm1
G5=osx360-build/gpusys
PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
VALUES=781283fa411b34446e3ec5498f943cc4
SIZES=1,4096,7680
RUNS=5
# The archive's nine project kexts and their versions (XDC2.MKE: XDC1's with XAK1's XenosAccel, by mkextunpack on the G5).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5d1)
fish.goldfish64.osx360.XenosGPU (0.0.6d15)'
# The keys read back from the registry, as dc1-run.sh reads them (XDC1's XenosGPU plist, unchanged in XDC2).
KEYS="XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly XenosGPUFullScreenWatchdogMS XenosGPUPresentPriority XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPUTigerMemory"
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"
# Row 258's st1 run (rate a second per size; D8: at least three quarters of it).
CTRL="1 66.0
4096 64.0
7680 17.6"
# Row 280's five on dc2 (D9, D10, reported), from its record; the run refuses without a passed one.
REFOK=no; DC2GAPS=""; DC2C1=""; DC2C4=""
if [ -f "$REF" ] && grep -q '^dc2 run: PASS$' "$REF"; then
  DC2GAPS=$(sed -n 's/^gaps at 7680 words (runs 1 to 5)://p' "$REF" | head -1)
  DC2C1=$(sed -n 's/^controls (recorded): 1 word:\(.*\); 4096 words:.*$/\1/p' "$REF" | head -1)
  DC2C4=$(sed -n 's/^controls (recorded): 1 word:.*; 4096 words:\(.*\)$/\1/p' "$REF" | head -1)
  [ "$(echo $DC2GAPS | wc -w)" = 5 ] && [ "$(echo $DC2C1 | wc -w)" = 5 ] && [ "$(echo $DC2C4 | wc -w)" = 5 ] && REFOK=yes
fi
# The limits: 1.5 times dc2's median and maximum at 7,680 words, 1.5 times dc2's maxima of the controls.
lim() { echo "$1" | LC_ALL=C awk -v k="$2" '{ n = 0; for (i = 1; i <= NF; i++) { if ($i !~ /^[0-9.]+$/) { print "none"; exit } a[++n] = $i + 0 }
    if (n != 5) { print "none"; exit }
    for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (a[j] < a[i]) { t = a[i]; a[i] = a[j]; a[j] = t }
    printf "%.2f\n", 1.5 * (k == "median" ? a[3] : a[5]) }'; }
LMED=$(lim "$DC2GAPS" median); LMAX=$(lim "$DC2GAPS" max); LC1=$(lim "$DC2C1" max); LC4=$(lim "$DC2C4" max)

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: row 280's record $REF: passed $REFOK; dc2's gaps at 7680:${DC2GAPS:- none}; the limits: median $LMED, maximum $LMAX, controls $LC1 (1 word) and $LC4 (4096 words)"
    echo "DRY: desk.sh state (recorded): processors running 3, a cache boot (kboot.conf's default recorded, not judged); hw.memsize 383778816"
    echo "DRY: copy g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU), g5:~/$G5/accel/accel-values ($VALUES) to xbox:$C"
    echo "DRY: the looks (uptime, the boot, hw.tbfrequency, hw.memsize, the desktop, kextstat, the log's reach), the published heap (fs-props --platform), the overlap lines, this boot's XenosGPU and XenosAccel lines, the keys, accel-values against $BASE, the rate at rest over 20 s, fs-props $NUMS"
    echo "DRY: $RUNS times the sizes as row 274's: gs1-submit --sizes $SIZES 1000 (600 s watchdog each, as the login user)"
    echo "DRY: health ($HEALTH with its out file); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: dm1-run.sh --dry | --run   (--run only on the dm1 boot, first after firmware's look)"; exit 2;;
esac
[ $REFOK = yes ] && [ "$LMED" != none ] && [ "$LMAX" != none ] && [ "$LC1" != none ] && [ "$LC4" != none ] ||
  { echo "DM1 STOP: no passed dc2 run with five gaps and five controls of each size in $REF"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DM1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DM1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== dm1 run, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "dm1 run (the default candidate's step 5: dc2 with 366 MiB): the GPU reading on the dm1 boot (looks, the keys, accel-values, the rate at rest, gs1-submit --sizes $SIZES 1000 five times as the login user, health); loads nothing; about 3 min" | tail -1
done_=0; noanswer=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  if [ $noanswer = 1 ]; then   # nothing more to the Xbox after a command without an answer (the lead, 10:22)
    "$DESK" release gpusys "dm1 run stopped: the Xbox did not answer; nothing loaded or unloaded; $C may be left" | tail -1
    return
  fi
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "dm1 run done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "DM1 STOP: no answer from the Xbox" | tee -a "$R"; noanswer=1; exit 1; }
for f in fo11/tools/fs-props r64t2/gs1-submit r64t2/xenos-gpu accel/accel-values; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "DM1 STOP: copy of $f failed" | tee -a "$R"; noanswer=1; exit 1; }
done
reading() {   # $1: first (the looks), sizes (as dc1-spread.sh's) or again (the processes, the numbers and the log)
  { printf 'C=%s\nNUMS="%s"\nKEYS="%s"\nWHAT=%s\nSIZES=%s\n' "$C" "$NUMS" "$KEYS" "$1" "$SIZES"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-props gs1-submit xenos-gpu accel-values
bootlines() {   # this boot's lines into boot-all.txt, its XenosGPU lines into boot-lines.txt, XenosAccel's into accel-lines.txt
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')
  # This boot's lines: from the first line at or after the boot's time (syslog's "Mon dd hh:mm:ss"), in the last rotated
  # log and system.log (Tiger's daily job rotates system.log at about 03:15: seen on 12-27).
  { [ -f /var/log/system.log.0.gz ] && gzip -dc /var/log/system.log.0.gz; cat /var/log/system.log; } > all-log.txt
  echo "logs read: system.log $(wc -l < /var/log/system.log | tr -d ' ') lines, with system.log.0.gz $(wc -l < all-log.txt | tr -d ' ')"
  awk -v b="$(date -r $b '+%m %d %H %M %S')" '
    function key(mo, d, h, mi, se) { return (((mo * 100 + d) * 100 + h) * 100 + mi) * 100 + se }
    BEGIN { split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); for (i = 1; i <= 12; i++) n[m[i]] = i
            split(b, x, " "); bm = x[1] + 0; bk = key(bm, x[2], x[3], x[4], x[5]) }
    !on && ($1 in n) && split($3, t, ":") == 3 { mo = n[$1]; if (mo < bm - 6) mo += 12; if (mo > bm + 6) mo -= 12   # across the end of a year
                                                 if (key(mo, $2, t[1], t[2], t[3]) >= bk) on = 1 }
    on' all-log.txt > boot-all.txt; grep 'XenosGPU' boot-all.txt > boot-lines.txt; grep 'XenosAccel' boot-all.txt > accel-lines.txt
}
if [ "$WHAT" = first ]; then
  echo "uptime: $(uptime)"
  b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/'); echo "boot: $b $(date -r $b '+%Y-%m-%d %H:%M:%S')"
  echo "tbfrequency: $(sysctl -n hw.tbfrequency)"
  echo "memsize: $(sysctl -n hw.memsize)"
  for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
  kextstat | awk '/fish.goldfish64.osx360/ {print "kext: " $6 " " $7}'
  echo "tools: fs-props $(md5 -q fs-props) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu) accel-values $(md5 -q accel-values)"
  bootlines
  if [ "$(wc -l < boot-all.txt)" -lt "$(wc -l < all-log.txt)" ]; then echo "the log reaches back before the boot: yes"
  else echo "the log reaches back before the boot: no"; fi
  echo "this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt), priority $(grep -c 'present priority' boot-lines.txt)"
  echo "this boot's XenosAccel lines: $(wc -l < accel-lines.txt | tr -d ' '), surface log $(grep -c 'XenosAccel: surface log' accel-lines.txt)"
  # Section 5's numbers to measure again (reported, not judged): the kernel lines lost to the message buffer on l3s.
  echo "kernel lines: SMP enabled for thread mask $(grep -c 'SMP enabled for thread mask' boot-all.txt), vm_page_bootstrap $(grep -c 'vm_page_bootstrap' boot-all.txt)"
  grep -E 'SMP enabled for thread mask|vm_page_bootstrap' boot-all.txt | sed 's/^.*kernel\[0\]: /kernel line: /' | head -3
  ./fs-props $KEYS | sed 's/^/keys /'
  ./fs-props --platform XenosGPUHeapBase XenosGPUHeapSize | sed 's/^/platform /'
  echo "overlap lines: $(grep -c "overlaps Tiger's memory" boot-all.txt)"
  grep -E 'ring: |command submission: ' boot-lines.txt | sed 's/^.*XenosGPU: /start line: /' | head -4   # read, not judged
  ./accel-values > values.txt 2>&1; echo "accel-values: exit $?"
  sed 's/^/values: /' values.txt
  # The desktop's frame rate at rest: the present's frame count over 20 s, no client of ours running.
  f1=$(./xenos-gpu status | sed -n 's/.* \([0-9][0-9]*\) frames,.*/\1/p' | head -1); sleep 20
  f2=$(./xenos-gpu status | sed -n 's/.* \([0-9][0-9]*\) frames,.*/\1/p' | head -1)
  echo "rest: frames ${f1:-none} to ${f2:-none} in 20 s"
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
  echo "again this boot's XenosAccel lines: $(wc -l < accel-lines.txt | tr -d ' '), surface log $(grep -c 'XenosAccel: surface log' accel-lines.txt)"
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "DM1 STOP: no answer from the Xbox" | tee -a "$R"; noanswer=1; exit 1; }
for n in $(seq 1 $RUNS); do
  # Each run as row 276's sizes block, word for word; its lines renamed sizesN in the record.
  RR=$R; R=$OUT/sizes$n.txt; : > "$R"
  reading sizes; e=$?; R=$RR
  [ $e = 0 ] || { echo "DM1 STOP: no answer from the Xbox (sizes run $n)" | tee -a "$R"; noanswer=1; exit 1; }
  sed -e "s/^sizes: /sizes$n: /" -e "s/^sizes exit: /sizes$n exit: /" -e "s/^sizes log: /sizes$n log: /" \
      -e "s/^sizes stall line: /sizes$n stall line: /" -e "s/^before sizes /before sizes$n /" -e "s/^after sizes /after sizes$n /" \
      "$OUT/sizes$n.txt" >> "$R"
done
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' -e '^heap: ' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
grep -q '^HEALTH FAIL: SSH' "$OUT/health.out" && { echo "DM1 STOP: no answer from the Xbox (health)" | tee -a "$R"; noanswer=1; exit 1; }
reading again || { echo "DM1 STOP: no answer from the Xbox" | tee -a "$R"; noanswer=1; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "D1 the dm1 boot: hw.memsize 383778816, three processors, the cache, hw.tbfrequency 49875000 (kboot.conf's default recorded: $(sed -n 's/^state: .*kboot.conf [0-9a-f]* \(default=[a-z0-9]*\);.*/\1/p' "$R" | head -1))" \
     "grep -q '^memsize: 383778816\$' $R && grep -q '^state: .*processors running 3;' $R && grep -q '^state: .*driver cache used' $R && grep -q '^tbfrequency: 49875000\$' $R"
crit "D1 the desktop: WindowServer, loginwindow, Finder, Dock; the log reaches back before the boot" \
     "( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $R || exit 1; done ) && grep -q '^the log reaches back before the boot: yes\$' $R"
crit "D2 the nine project kexts at XDC2's versions (XenosAccel 0.0.5d1, XenosGPU 0.0.6d15), the tools copied" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ] && grep -q '^tools: fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU accel-values $VALUES\$' $R"
crit "D3 the keys read back: XL3S's five and the play's four true, the watchdog 25000, the submit sizes 7680 and 15360" \
     "( for k in XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do grep -q \"^keys counter: \$k true\$\" $R || exit 1; done ) && grep -q '^keys counter: XenosGPUFullScreenWatchdogMS 25000\$' $R && grep -q '^keys counter: XenosGPUSubmitWords 7680\$' $R && grep -q '^keys counter: XenosGPUSubmitWordsFullScreen 15360\$' $R"
crit "D3 the present priority off: its key and counter absent, no present priority line" \
     "grep -q '^keys counter: XenosGPUPresentPriority absent\$' $R && grep -q '^first counter: XenosGPUPriorityPresents absent\$' $R && grep -qE '^this boot.s XenosGPU lines: [1-9][0-9]*, stall [0-9]+, hang [0-9]+, priority 0\$' $R"
grep '^values: ' "$R" | sed 's/^values: //' | grep -vE 'Power Management private data|XenosWindowServerFramebufferPID' > "$OUT/values-cmp.txt"
grep -vE 'Power Management private data|XenosWindowServerFramebufferPID' "$BASE" > "$OUT/base-cmp.txt"
diff "$OUT/base-cmp.txt" "$OUT/values-cmp.txt" > "$OUT/values.diff"
crit "D4 the accel values as on 12-15 (row 249's A4) but the two per-boot lines ($(grep -c '^[<>]' "$OUT/values.diff") lines differ; values.diff)" \
     "grep -q '^accel-values: exit 0\$' $R && [ -s $OUT/values-cmp.txt ] && [ ! -s $OUT/values.diff ]"
crit "D4 no XenosAccel surface log line in this boot's log, before and after" \
     "grep -qE '^this boot.s XenosAccel lines: [0-9]+, surface log 0\$' $R && grep -qE '^again this boot.s XenosAccel lines: [0-9]+, surface log 0\$' $R"
read -r r1 r2 <<< "$(sed -n 's/^rest: frames \([0-9]*\) to \([0-9]*\) in 20 s$/\1 \2/p' "$R" | head -1)"
crit "D5 the desktop's rate at rest: $(LC_ALL=C awk -v a="${r1:-x}" -v b="${r2:-x}" 'BEGIN { if (a ~ /^[0-9]+$/ && b ~ /^[0-9]+$/) printf "%.1f", (b - a) / 20; else printf "none" }') a second over 20 s (at least 49.5, as row 274's S11)" \
     "awk -v a='${r1:-x}' -v b='${r2:-x}' 'BEGIN { exit !(a ~ /^[0-9]+\$/ && b ~ /^[0-9]+\$/ && (b - a) >= 990) }'"
crit "D5 no full-screen client on this boot: XenosGPUFullScreenAttaches 0 first and again" \
     "grep -q '^first counter: XenosGPUFullScreenAttaches 0\$' $R && grep -q '^again counter: XenosGPUFullScreenAttaches 0\$' $R"
sz() { sed -n "s/^sizes$1: *$2 words: \([0-9]*\) of \([0-9]*\) accepted, \([0-9]*\) completed within [0-9]* ms, lost \([0-9]*\)\$/\1 \2 \3 \4/p" "$R" | head -1; }
frt() { awk -v p="sizes$1:" -v w="$2" '$1 == p && $2 == w && $3 == "words:" {on = 1; next} on && $1 == p && $2 == "frames" {print $7, $(NF - 1); exit} on && $1 == p && $3 == "words:" {exit}' "$R" | tr -d '('; }
g1=""; g4096=""; g7680=""
for n in $(seq 1 $RUNS); do
  while read -r w crate; do
    read -r acc cnt cmp lost <<< "$(sz $n $w)"
    read -r rate gap <<< "$(frt $n $w)"
    crit "D6 run $n, $w words: 1000 of 1000 accepted and completed, lost 0" "[ '${acc:-x}' = 1000 ] && [ '${cnt:-x}' = 1000 ] && [ '${cmp:-x}' = 1000 ] && [ '${lost:-x}' = 0 ]"
    crit "D8 run $n, $w words: rate ${rate:-none} a second (at least 3/4 of st1's $crate); longest gap ${gap:-none} ms" \
         "awk -v r='${rate:-x}' -v cr=$crate 'BEGIN { exit !(r ~ /^[0-9.]+\$/ && r * 4 >= cr * 3) }'"
    echo "gap: run $n, $w words: ${gap:-none} ms" >> "$R"
    case $w in 1) g1="$g1 ${gap:-none}";; 4096) g4096="$g4096 ${gap:-none}";; 7680) g7680="$g7680 ${gap:-none}";; esac
  done <<< "$CTRL"
  crit "D6 run $n ended by itself; its log window: no refusal, no hang, not rotated" \
       "grep -q '^sizes$n exit: 0\$' $R && [ \"\$(grep '^sizes$n: ' $R | tail -1)\" = 'sizes$n: gs1-submit: PASS' ] && ! grep -q '^sizes$n: WATCHDOG:' $R && grep -qE '^sizes$n log: [0-9]+ lines, rotated 0, refused 0, stall [0-9]+, hang 0\$' $R"
  crit "D7 run $n: no stall line in its log window" "grep -qE '^sizes$n log: [0-9]+ lines, rotated 0, refused [0-9]+, stall 0, hang [0-9]+\$' $R"
done
crit "D7 no stall line in this boot's log, before and after" \
     "grep -qE '^this boot.s XenosGPU lines: [0-9]+, stall 0, ' $R && grep -qE '^again this boot.s XenosGPU lines: [0-9]+, stall 0, hang 0\$' $R"
# Five numbers sorted: "min median max" or "none".
stat5() { echo "$1" | LC_ALL=C awk '{ n = 0; for (i = 1; i <= NF; i++) { if ($i !~ /^[0-9.]+$/) { print "none"; exit } a[++n] = $i + 0 }
    if (n != 5) { print "none"; exit }
    for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (a[j] < a[i]) { t = a[i]; a[i] = a[j]; a[j] = t }
    printf "%s %s %s\n", a[1], a[3], a[5] }'; }
read -r mn md mx <<< "$(stat5 "$g7680")"
crit "D9 the longest gap at 7,680 words, five against row 280's five on dc2: median ${md:-none} ms (at most $LMED), maximum ${mx:-none} ms (at most $LMAX)" \
     "LC_ALL=C awk -v m='${md:-x}' -v x='${mx:-x}' -v lm=$LMED -v lx=$LMAX 'BEGIN { exit !(m ~ /^[0-9.]+\$/ && x ~ /^[0-9.]+\$/ && m <= lm && x <= lx) }'"
read -r _ _ c1 <<< "$(stat5 "$g1")"; read -r _ _ c4 <<< "$(stat5 "$g4096")"
crit "D10 the controls' longest gaps: the maximum ${c1:-none} ms at 1 word (at most $LC1), ${c4:-none} ms at 4,096 words (at most $LC4)" \
     "LC_ALL=C awk -v a='${c1:-x}' -v b='${c4:-x}' -v la=$LC1 -v lb=$LC4 'BEGIN { exit !(a ~ /^[0-9.]+\$/ && b ~ /^[0-9.]+\$/ && a <= la && b <= lb) }'"
crit "D11 health (the default's regressions)" "grep -q '^HEALTH PASS' $R"
crit "D12 the same desktop after (by pid)" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); b=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$b\" ] || exit 1; done )"
crit "D13 the GPU heap published (XenosGPUHeapBase 136314880, XenosGPUHeapSize 132120576), 0 overlap lines, XenosGPUTigerMemory absent" \
     "grep -q '^platform counter: XenosGPUHeapBase 136314880\$' $R && grep -q '^platform counter: XenosGPUHeapSize 132120576\$' $R && grep -q '^overlap lines: 0\$' $R && grep -q '^keys counter: XenosGPUTigerMemory absent\$' $R"
crit "D13 XenosGPU's heap as on dc1: 120704 KiB, all free, 0 allocations (the ring at 0x08200000, the screen buffer at 0x0F800000)" \
     "grep -q '^heap: heap 120704 KiB, free 120704 KiB, 0 allocations, largest free 120704 KiB\$' $R"
# Reported, not judged: the ten together, and how many of dm1's five lie outside dc2's range.
echo "gaps at 7680 words (runs 1 to $RUNS):$g7680" | tee -a "$R"
LC_ALL=C awk -v g="$g7680" -v d="$DC2GAPS" 'BEGIN { n = split(g, a, " "); m = split(d, b, " "); ok = (n == 5)
    for (i = 1; i <= n; i++) if (a[i] !~ /^[0-9.]+$/) ok = 0
    if (!ok) { print "ten sorted: none (not five numbers)"; exit }
    k = 0; for (i = 1; i <= n; i++) { v[++k] = a[i] + 0; s[k] = "dm1" } for (i = 1; i <= m; i++) { v[++k] = b[i] + 0; s[k] = "dc2" }
    for (i = 1; i <= k; i++) for (j = i + 1; j <= k; j++) if (v[j] < v[i]) { t = v[i]; v[i] = v[j]; v[j] = t; t = s[i]; s[i] = s[j]; s[j] = t }
    line = ""; for (i = 1; i <= k; i++) line = line sprintf(" %s(%s)", v[i], s[i]); print "ten sorted:" line
    lo = b[1] + 0; hi = b[1] + 0; for (i = 1; i <= m; i++) { if (b[i] + 0 < lo) lo = b[i] + 0; if (b[i] + 0 > hi) hi = b[i] + 0 }
    above = 0; below = 0; for (i = 1; i <= n; i++) { if (a[i] + 0 > hi) above++; if (a[i] + 0 < lo) below++ }
    printf "dm1 above row 280 maximum %s: %d of 5; below its minimum %s: %d of 5\n", hi, above, lo, below }' | tee -a "$R"
echo "controls (recorded): 1 word:$g1; 4096 words:$g4096" | tee -a "$R"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
echo "kernel lines (recorded): $(sed -n 's/^kernel lines: //p' "$R" | head -1)" | tee -a "$R"
echo "platform (recorded): $(sed -n 's/^platform //p' "$R" | tr '\n' ';' | sed 's/;$//; s/;/; /g')" | tee -a "$R"
if [ $fail = 0 ]; then echo "dm1 run: PASS" | tee -a "$R"; else echo "dm1 run: FAIL" | tee -a "$R"; fi
exit $fail
