#!/bin/bash
# pp2-control.sh --dry | --run   (2026-12-28, gpusys; queue row 241, decision 98): the control of row 241's P10 on the h13
# Fixed after decision 101 (a new commit; row 241's control ran the frozen copy): C6 reads gs1-submit's own end (exit 0,
# its last line "gs1-submit: PASS", no line beginning "sizes: WATCHDOG:"), and the watchdog is killed and waited for with
# stderr closed, as in pp2-run.sh. The stall diagnostic in C6 and C8 is unchanged (decision 99 is applied by reading).
# boot (row 237's XH13.MKE: XenosGPU 0.0.6d13, the same code as 0.0.6d14 without the present priority rule). A RECORDED
# step: it runs only after h13-boot.sh has judged row 237 PASS on this same boot, so it cannot touch row 237's result.
# The same sizes reading as pp2-run.sh's P10, word for word: gs1-submit --sizes 1,4096,7680 1000 as the login user (NOP
# batches back to back, each after its fence; its own lines give the desktop's frames a second, the longest time without
# a frame and the size's time); loads nothing, leaves no GPU client open.
# - Refuses unless gpu-work/gpusys-h13-boot/boot.txt ends "h13 boot: PASS"; stops before the sizes unless that record's
#   boot is this boot (kern.boottime).
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: processors running, the boot kind, kboot.conf (recorded).
# - Copies fs-props (G5 fo11/tools/fs-props), gs1-submit and xenos-gpu (G5 r64t2/, row 215's and pp2-run.sh's) to
#   /tmp/osx360-gpusys-pp2ctl; removed at the end.
# - On the Xbox: uptime, the boot, hw.tbfrequency, WindowServer, loginwindow, Finder and Dock, kextstat's project kexts,
#   the rule's key and counter (both absent on 0.0.6d13), the registry numbers before and after, this boot's XenosGPU
#   lines read first and again at the end; then the sizes as pp2-run.sh; tools/host/xbox-health.sh after them.
# - The verdict "pp2 control: VALID" or "NOT VALID"; the numbers per size as CONTROL lines for pp2-judge.sh.
# Results in gpu-work/gpusys-pp2-control (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT,
# FS1_HEALTH, PP2C_H13 (the h13 record).
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-pp2-control}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
H13R=${PP2C_H13:-$top/gpu-work/gpusys-h13-boot/boot.txt}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-pp2ctl
G5=osx360-build/gpusys
PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
SIZES=1,4096,7680
# The archive's nine project kexts and their versions (XH13.MKE, as h13-boot.sh).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5)
fish.goldfish64.osx360.XenosGPU (0.0.6d13)'
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"

case $mode in
  --dry)
    echo "DRY: refuse unless $H13R ends 'h13 boot: PASS'"
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (recorded)"
    echo "DRY: copy g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU) to xbox:$C"
    echo "DRY: uptime, the boot (stop unless the h13 record's), hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (XenosGPU 0.0.6d13), the rule's key and counter, fs-props $NUMS"
    echo "DRY: the sizes as pp2-run.sh: fs-props, xenos-gpu status, gs1-submit --sizes $SIZES 1000 (600 s watchdog, as the login user), xenos-gpu status, fs-props"
    echo "DRY: health ($HEALTH); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: pp2-control.sh --dry | --run   (--run only on the h13 boot, after h13-boot.sh judged row 237 PASS)"; exit 2;;
esac
[ -f "$H13R" ] && [ "$(grep -E '^h13 boot: (PASS|FAIL)$' "$H13R" | tail -1)" = "h13 boot: PASS" ] \
  || { echo "PP2C STOP: row 237 is not judged PASS ($H13R): the control does not run"; exit 1; }
hb=$(sed -n 's/^boot: \([0-9][0-9]*\) .*/\1/p' "$H13R" | head -1)
[ -n "$hb" ] || { echo "PP2C STOP: no boot line in $H13R"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "PP2C STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "PP2C STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== pp2 control, host $(date '+%Y-%m-%d %H:%M:%S'); the h13 record's boot $hb" > "$R"
"$DESK" claim gpusys "pp2 control (row 241, decision 98): the sizes reading on the h13 boot after row 237's PASS (looks, fs-props, gs1-submit --sizes $SIZES 1000 as the login user, health); loads nothing; about 6 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "pp2 control done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "PP2C STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fo11/tools/fs-props r64t2/gs1-submit r64t2/xenos-gpu; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "PP2C STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done
reading() {   # $1: first (the looks), sizes (as pp2-run.sh's P10) or again (the processes, the numbers and the log)
  { printf 'C=%s\nNUMS="%s"\nWHAT=%s\nSIZES=%s\n' "$C" "$NUMS" "$1" "$SIZES"; cat <<'EOT'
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
  ./fs-props XenosGPUPresentPriority XenosGPUSubmitWords | sed 's/^/keys /'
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
reading first || { echo "PP2C STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
nb=$(sed -n 's/^boot: \([0-9][0-9]*\) .*/\1/p' "$R" | head -1)
[ "$nb" = "$hb" ] || { echo "PP2C STOP: this boot ($nb) is not the h13 record's ($hb): no sizes" | tee -a "$R"; exit 1; }
reading sizes || { echo "PP2C STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
reading again || { echo "PP2C STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "C0 row 237 judged PASS on this boot ($hb)" "[ '$nb' = '$hb' ]"
crit "C1 the desktop: WindowServer, loginwindow, Finder, Dock" \
     "( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $R || exit 1; done )"
crit "C1 three processors" "grep -q '^state: .*processors running 3;' $R"
crit "C1 the clock: hw.tbfrequency 49875000" "grep -q '^tbfrequency: 49875000\$' $R"
crit "C2 the nine project kexts at XH13's versions (XenosGPU 0.0.6d13)" \
     "[ \"\$(sed -n 's/^kext: //p' $R | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ]"
crit "C3 the tools copied" "grep -q '^tools: fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU\$' $R"
crit "C4 the rule is off: XenosGPUPresentPriority and XenosGPUPriorityPresents absent, no present priority line" \
     "grep -q '^keys counter: XenosGPUPresentPriority absent\$' $R && grep -q '^first counter: XenosGPUPriorityPresents absent\$' $R && grep -qE '^this boot.s XenosGPU lines: [1-9][0-9]*, stall [0-9]+, hang [0-9]+, priority 0\$' $R"
sz() { sed -n "s/^sizes: *$1 words: \([0-9]*\) of \([0-9]*\) accepted, \([0-9]*\) completed within [0-9]* ms, lost \([0-9]*\)\$/\1 \2 \3 \4/p" "$R" | head -1; }
frt() { awk -v w="$1" '$1 == "sizes:" && $2 == w && $3 == "words:" {on = 1; next} on && $1 == "sizes:" && $2 == "frames" {print $7, $(NF - 1), $5; exit} on && $1 == "sizes:" && $3 == "words:" {exit}' "$R" | tr -d '('; }
for w in $(echo $SIZES | tr ',' ' '); do
  read -r acc cnt cmp lost <<< "$(sz $w)"
  crit "C5 $w words: 1000 of 1000 accepted and completed, lost 0" "[ '${acc:-x}' = 1000 ] && [ '${cnt:-x}' = 1000 ] && [ '${cmp:-x}' = 1000 ] && [ '${lost:-x}' = 0 ]"
  read -r rate gap tim <<< "$(frt $w)"
  echo "CONTROL $w words: rate ${rate:-none} a second, gap ${gap:-none} ms, time ${tim:-none} s" | tee -a "$R"
done
crit "C6 the sizes ended by themselves, their log window: no refusal, stall or hang" \
     "grep -q '^sizes exit: 0\$' $R && [ \"\$(grep '^sizes: ' $R | tail -1)\" = 'sizes: gs1-submit: PASS' ] && ! grep -q '^sizes: WATCHDOG:' $R && grep -qE '^sizes log: [0-9]+ lines, rotated 0, refused 0, stall 0, hang 0\$' $R"
crit "C7 health" "grep -q 'HEALTH PASS' $R"
crit "C8 the same desktop after (by pid), no stall or hang line in this boot's log" \
     "( for p in WindowServer loginwindow Finder Dock; do a=\$(sed -n \"s/^process \$p: //p\" $R); b=\$(sed -n \"s/^again process \$p: //p\" $R); [ -n \"\$a\" ] && [ \"\$a\" = \"\$b\" ] || exit 1; done ) && grep -qE '^again this boot.s XenosGPU lines: [1-9][0-9]*, stall 0, hang 0\$' $R"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
if [ $fail = 0 ]; then echo "pp2 control: VALID" | tee -a "$R"
else echo "pp2 control: NOT VALID (row 241's P10 is then judged against the written line alone, against an older base (row 215))" | tee -a "$R"; fi
exit $fail
