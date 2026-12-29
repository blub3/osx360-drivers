#!/bin/bash
# dc1-run.sh --dry | --run   (2026-12-29, gpusys; the default candidate's step 3, entry dc1, decisions 116 and 117): the reading on
# the dc1 boot, FIRST after the lead's desk.sh state, before any play. XDC1.MKE is XST1.MKE's content (row 258, PASS) with
# only XenosGPU's Info.plist changed: XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPURing64K and
# XenosGPUSubmitWordsFullScreenOnly true (fo11's tested play keys) and XenosGPUFullScreenWatchdogMS 25000 (decision 117).
# The desktop WITHOUT a full-screen client: the st1 run's reading word for word (st1-run.sh 918fb41f: the looks, the
# sizes gs1-submit --sizes 1,4096,7680 1000 as the login user, health), judged against st1's numbers, plus the keys read
# back from the registry and the desktop's frame rate at rest over 20 s. Nothing of the play: the owner's play and gpu's
# profiled live map are rows of their own on that boot.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: processors running, the boot kind (DC1_KIND: cache or onebyone, from next-boot.sh), kboot.conf.
# - Copies fs-props (G5 fo11/tools/fs-props), gs1-submit and xenos-gpu (G5 r64t2/) to /tmp/osx360-gpusys-dc1; removed at
#   the end.
# - The verdict "dc1 run: PASS" or "dc1 run: FAIL" (S1 to S12).
# Results in gpu-work/gpusys-dc1-run (never committed). Fakes for the dry tests: DC1_SSH, DC1_DESK, DC1_OUT, DC1_HEALTH.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${DC1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${DC1_SSH:-ssh}
OUT=${DC1_OUT:-$top/gpu-work/gpusys-dc1-run}
HEALTH=${DC1_HEALTH:-$here/../../tools/host/xbox-health.sh}
KIND=${DC1_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-dc1
G5=osx360-build/gpusys
PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
SIZES=1,4096,7680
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
    echo "DRY: desk.sh state (recorded); expected boot kind: $KIND"
    echo "DRY: copy g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU) to xbox:$C"
    echo "DRY: uptime, the boot, hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (XenosGPU 0.0.6d15), fs-props $KEYS, the rate at rest over 20 s, fs-props $NUMS"
    echo "DRY: the sizes as st1's: fs-props, xenos-gpu status, gs1-submit --sizes $SIZES 1000 (600 s watchdog, as the login user), xenos-gpu status, fs-props"
    echo "DRY: health ($HEALTH with its out file); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: dc1-run.sh --dry | --run   (--run only on the dc1 boot, first after the boot)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DC1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DC1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== dc1 run, host $(date '+%Y-%m-%d %H:%M:%S'); expected boot kind $KIND" > "$R"
"$DESK" claim gpusys "dc1 run (the default candidate's step 3: XST1 with the play's keys): the reading on the dc1 boot (looks, the keys, the rate at rest, gs1-submit --sizes $SIZES 1000 as the login user, health); loads nothing; about 1 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "dc1 run done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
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
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
reading sizes || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
reading again || { echo "DC1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "S1 the desktop: WindowServer, loginwindow, Finder, Dock" \
     "( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $R || exit 1; done )"
crit "S1 three processors" "grep -q '^state: .*processors running 3;' $R"
crit "S1 the clock: hw.tbfrequency 49875000" "grep -q '^tbfrequency: 49875000\$' $R"
if [ "$KIND" = cache ]; then crit "S1 a boot with the cache (as predicted)" "grep -q '^state: .*driver cache used' $R"
else crit "S1 drivers one by one (as predicted)" "grep -q '^state: .*drivers loaded one by one' $R"; fi
crit "S2 the nine project kexts at XDC1's versions, XST1's (XenosGPU 0.0.6d15)" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ]"
crit "S2 the tools copied" "grep -q '^tools: fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU\$' $R"
crit "S3 the present priority off: its key and counter absent, no present priority line" \
     "grep -q '^keys counter: XenosGPUPresentPriority absent\$' $R && grep -q '^first counter: XenosGPUPriorityPresents absent\$' $R && grep -qE '^this boot.s XenosGPU lines: [1-9][0-9]*, stall [0-9]+, hang [0-9]+, priority 0\$' $R"
sz() { sed -n "s/^sizes: *$1 words: \([0-9]*\) of \([0-9]*\) accepted, \([0-9]*\) completed within [0-9]* ms, lost \([0-9]*\)\$/\1 \2 \3 \4/p" "$R" | head -1; }
frt() { awk -v w="$1" '$1 == "sizes:" && $2 == w && $3 == "words:" {on = 1; next} on && $1 == "sizes:" && $2 == "frames" {print $7, $(NF - 1), $5; exit} on && $1 == "sizes:" && $3 == "words:" {exit}' "$R" | tr -d '('; }
while read -r w crate cgap; do
  read -r acc cnt cmp lost <<< "$(sz $w)"
  crit "S4 $w words: 1000 of 1000 accepted and completed, lost 0" "[ '${acc:-x}' = 1000 ] && [ '${cnt:-x}' = 1000 ] && [ '${cmp:-x}' = 1000 ] && [ '${lost:-x}' = 0 ]"
  read -r rate gap tim <<< "$(frt $w)"
  crit "S7 $w words: rate ${rate:-none} a second (at least 3/4 of st1's $crate), longest gap ${gap:-none} ms (at most 1.5 times st1's $cgap)" \
       "awk -v r='${rate:-x}' -v g='${gap:-x}' -v cr=$crate -v cg=$cgap 'BEGIN { exit !(r ~ /^[0-9.]+\$/ && g ~ /^[0-9.]+\$/ && r * 4 >= cr * 3 && g * 2 <= cg * 3) }'"
done <<< "$CTRL"
crit "S5 the sizes ended by themselves; their log window: no refusal, no hang, not rotated" \
     "grep -q '^sizes exit: 0\$' $R && [ \"\$(grep '^sizes: ' $R | tail -1)\" = 'sizes: gs1-submit: PASS' ] && ! grep -q '^sizes: WATCHDOG:' $R && grep -qE '^sizes log: [0-9]+ lines, rotated 0, refused 0, stall [0-9]+, hang 0\$' $R"
crit "S6 no stall line in the sizes' log window (st1: 0)" "grep -qE '^sizes log: [0-9]+ lines, rotated 0, refused [0-9]+, stall 0, hang [0-9]+\$' $R"
crit "S6 no stall line in this boot's log, before and after" \
     "grep -qE '^this boot.s XenosGPU lines: [0-9]+, stall 0, ' $R && grep -qE '^again this boot.s XenosGPU lines: [0-9]+, stall 0, hang 0\$' $R"
crit "S8 health" "grep -q '^HEALTH PASS' $R"
crit "S9 the same desktop after (by pid)" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); b=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$b\" ] || exit 1; done )"
crit "S10 the keys read back: XL3S's five and the play's four true, the watchdog 25000, the submit sizes 7680 and 15360" \
     "( for k in XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do grep -q \"^keys counter: \$k true\$\" $R || exit 1; done ) && grep -q '^keys counter: XenosGPUFullScreenWatchdogMS 25000\$' $R && grep -q '^keys counter: XenosGPUSubmitWords 7680\$' $R && grep -q '^keys counter: XenosGPUSubmitWordsFullScreen 15360\$' $R"
read -r r1 r2 <<< "$(sed -n 's/^rest: frames \([0-9]*\) to \([0-9]*\) in 20 s$/\1 \2/p' "$R" | head -1)"
crit "S11 the desktop's rate at rest: $(LC_ALL=C awk -v a="${r1:-x}" -v b="${r2:-x}" 'BEGIN { if (a ~ /^[0-9]+$/ && b ~ /^[0-9]+$/) printf "%.1f", (b - a) / 20; else printf "none" }') a second over 20 s (at least 3/4 of st1's 66.0 at 1 word: 49.5)" \
     "awk -v a='${r1:-x}' -v b='${r2:-x}' 'BEGIN { exit !(a ~ /^[0-9]+\$/ && b ~ /^[0-9]+\$/ && (b - a) >= 990) }'"
crit "S12 no full-screen client on this boot: XenosGPUFullScreenAttaches 0 first and again" \
     "grep -q '^first counter: XenosGPUFullScreenAttaches 0\$' $R && grep -q '^again counter: XenosGPUFullScreenAttaches 0\$' $R"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
if [ $fail = 0 ]; then echo "dc1 run: PASS" | tee -a "$R"; else echo "dc1 run: FAIL" | tee -a "$R"; fi
exit $fail
