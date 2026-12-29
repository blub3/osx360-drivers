#!/bin/bash
# dc2-run.sh --dry | --run   (2026-12-29, gpusys; the default candidate's step 4, entry dc2, decisions 119 and 120): the
# reading on the dc2 boot, FIRST after the lead's desk.sh state, before any play or GL client. XDC2.MKE (4b0ddf8b,
# 512,512 bytes) is XDC1.MKE's content (row 274: XenosGPU 0.0.6d15 with the play's four keys and the watchdog at 25000)
# with only XenosAccel replaced as XAK1 carries it (0.0.5d1: executable 633a9d6d, plist 1bdb6181; rows 249 and 255),
# written without unreferenced payloads (mkext-compact.py; decision 120). One cache boot of the desktop without a
# full-screen client:
#   - dc1-run.sh's looks, the keys read back, the present priority off, the rate at rest over 20 s, no full-screen client;
#   - ak1-run.sh's XenosAccel checks: accel-values against the reading of 12-15, no surface log line;
#   - dc1-spread.sh's sizes test five times (gs1-submit --sizes 1,4096,7680 1000 as the login user, the same tools), the
#     longest gap at 7,680 words judged five against row 276's five on dc1 (section 5a of docs/gpusys-default-candidate.md,
#     accepted by decision 120): the median at most 290 ms, the maximum at most 484 ms; the controls' maxima at most 26 ms
#     (1 word) and 68 ms (4,096 words);
#   - the default's regressions (tools/host/xbox-health.sh: SSH, the four desktop processes, the GPU suite, Ethernet,
#     audio by `say`), and the same desktop after, by pid.
# Reported, not judged: the ten gaps sorted together, how many of dc2's five lie above row 276's maximum and below its
# minimum; the boot's kernel lines that section 5 asks for ("SMP enabled for thread mask", vm_page_bootstrap); the counters.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: the boot, kboot.conf's default dc2, three processors, the boot kind (a cache boot: this row's kind;
#   the boot one by one is a row of its own).
# - Copies fs-props (G5 fo11/tools/), gs1-submit and xenos-gpu (G5 r64t2/) and accel-values (G5 accel/) to
#   /tmp/osx360-gpusys-dc2; removed at the end. Loads nothing, unloads nothing, restarts nothing.
# - The verdict "dc2 run: PASS" or "dc2 run: FAIL" (D1 to D12).
# Results in gpu-work/gpusys-dc2-run (never committed). Fakes for the dry tests: DC2_SSH, DC2_DESK, DC2_OUT, DC2_HEALTH,
# DC2_BASE (the accel values' baseline).
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${DC2_DESK:-$top/coordination/xbox/desk.sh}
SSH=${DC2_SSH:-ssh}
OUT=${DC2_OUT:-$top/gpu-work/gpusys-dc2-run}
HEALTH=${DC2_HEALTH:-$here/../../tools/host/xbox-health.sh}
BASE=${DC2_BASE:-$top/gpu-work/gpusys-accel-values-gs1.txt}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-dc2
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
KEYS="XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly XenosGPUFullScreenWatchdogMS XenosGPUPresentPriority XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen"
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"
# Row 258's st1 run (rate a second per size; D8: at least three quarters of it). Row 276's five on dc1 (D9, D10, reported).
CTRL="1 66.0
4096 64.0
7680 17.6"
DC1GAPS="177.5 193.4 193.5 242.2 322.4"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (recorded): kboot.conf default=dc2, processors running 3, a cache boot"
    echo "DRY: copy g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU), g5:~/$G5/accel/accel-values ($VALUES) to xbox:$C"
    echo "DRY: the looks (uptime, the boot, hw.tbfrequency, the desktop, kextstat, the log's reach), this boot's XenosGPU and XenosAccel lines, the keys, accel-values against $BASE, the rate at rest over 20 s, fs-props $NUMS"
    echo "DRY: $RUNS times the sizes as row 274's: gs1-submit --sizes $SIZES 1000 (600 s watchdog each, as the login user)"
    echo "DRY: health ($HEALTH with its out file); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: dc2-run.sh --dry | --run   (--run only on the dc2 boot, first after the boot)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DC2 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DC2 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== dc2 run, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "dc2 run (the default candidate's step 4: XDC1 with XenosAccel 0.0.5d1): the reading on the dc2 boot (looks, the keys, accel-values, the rate at rest, gs1-submit --sizes $SIZES 1000 five times as the login user, health); loads nothing; about 3 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "dc2 run done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "DC2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fo11/tools/fs-props r64t2/gs1-submit r64t2/xenos-gpu accel/accel-values; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "DC2 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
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
reading first || { echo "DC2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for n in $(seq 1 $RUNS); do
  # Each run as row 276's sizes block, word for word; its lines renamed sizesN in the record.
  RR=$R; R=$OUT/sizes$n.txt; : > "$R"
  reading sizes; e=$?; R=$RR
  [ $e = 0 ] || { echo "DC2 STOP: no answer from the Xbox (sizes run $n)" | tee -a "$R"; exit 1; }
  sed -e "s/^sizes: /sizes$n: /" -e "s/^sizes exit: /sizes$n exit: /" -e "s/^sizes log: /sizes$n log: /" \
      -e "s/^sizes stall line: /sizes$n stall line: /" -e "s/^before sizes /before sizes$n /" -e "s/^after sizes /after sizes$n /" \
      "$OUT/sizes$n.txt" >> "$R"
done
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
reading again || { echo "DC2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "D1 the dc2 boot: kboot.conf's default dc2, three processors, the cache, hw.tbfrequency 49875000" \
     "grep -q '^state: .*default=dc2;' $R && grep -q '^state: .*processors running 3;' $R && grep -q '^state: .*driver cache used' $R && grep -q '^tbfrequency: 49875000\$' $R"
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
crit "D9 the longest gap at 7,680 words, five against row 276's five: median ${md:-none} ms (at most 290), maximum ${mx:-none} ms (at most 484)" \
     "LC_ALL=C awk -v m='${md:-x}' -v x='${mx:-x}' 'BEGIN { exit !(m ~ /^[0-9.]+\$/ && x ~ /^[0-9.]+\$/ && m <= 290 && x <= 484) }'"
read -r _ _ c1 <<< "$(stat5 "$g1")"; read -r _ _ c4 <<< "$(stat5 "$g4096")"
crit "D10 the controls' longest gaps: the maximum ${c1:-none} ms at 1 word (at most 26), ${c4:-none} ms at 4,096 words (at most 68)" \
     "LC_ALL=C awk -v a='${c1:-x}' -v b='${c4:-x}' 'BEGIN { exit !(a ~ /^[0-9.]+\$/ && b ~ /^[0-9.]+\$/ && a <= 26 && b <= 68) }'"
crit "D11 health (the default's regressions)" "grep -q '^HEALTH PASS' $R"
crit "D12 the same desktop after (by pid)" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); b=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$b\" ] || exit 1; done )"
# Reported, not judged (section 5a): the ten together, and how many of dc2's five lie outside row 276's range.
echo "gaps at 7680 words (runs 1 to $RUNS):$g7680" | tee -a "$R"
LC_ALL=C awk -v g="$g7680" -v d="$DC1GAPS" 'BEGIN { n = split(g, a, " "); m = split(d, b, " "); ok = (n == 5)
    for (i = 1; i <= n; i++) if (a[i] !~ /^[0-9.]+$/) ok = 0
    if (!ok) { print "ten sorted: none (not five numbers)"; exit }
    k = 0; for (i = 1; i <= n; i++) { v[++k] = a[i] + 0; s[k] = "dc2" } for (i = 1; i <= m; i++) { v[++k] = b[i] + 0; s[k] = "dc1" }
    for (i = 1; i <= k; i++) for (j = i + 1; j <= k; j++) if (v[j] < v[i]) { t = v[i]; v[i] = v[j]; v[j] = t; t = s[i]; s[i] = s[j]; s[j] = t }
    line = ""; for (i = 1; i <= k; i++) line = line sprintf(" %s(%s)", v[i], s[i]); print "ten sorted:" line
    above = 0; below = 0; for (i = 1; i <= n; i++) { if (a[i] + 0 > 322.4) above++; if (a[i] + 0 < 177.5) below++ }
    printf "dc2 above row 276 maximum 322.4: %d of 5; below its minimum 177.5: %d of 5\n", above, below }' | tee -a "$R"
echo "controls (recorded): 1 word:$g1; 4096 words:$g4096" | tee -a "$R"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
echo "kernel lines (recorded): $(sed -n 's/^kernel lines: //p' "$R" | head -1)" | tee -a "$R"
if [ $fail = 0 ]; then echo "dc2 run: PASS" | tee -a "$R"; else echo "dc2 run: FAIL" | tee -a "$R"; fi
exit $fail
