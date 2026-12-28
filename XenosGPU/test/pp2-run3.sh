#!/bin/bash
# pp2-run3.sh --dry | --run   (2026-12-28, gpusys; queue row 248, decision 101): pp2-run2.sh (row 247) with only the
# record folder and the row's name changed, for a FRESH pp2 boot: part 1 first, before any client of the GLD.
# From pp2-run2.sh (2026-12-28, gpusys; queue row 247, decision 100): row 241's part 1 once more on the same
# pp2 boot, after gpu's part 2, with two checks written out before the run and nothing else changed:
#   (a) "the sizes ended by themselves": gs1-submit's own exit status 0, its last line "gs1-submit: PASS", and no line
#       of the sizes' output that begins with "WATCHDOG:" (bash's "Terminated" message for the killed watchdog does not
#       count); the log window's refusal, stall and hang counts as before;
#   (b) the start line: PASS when it is in this boot's log; NOT SHOWN, not a failure, when this boot's log holds none of
#       XenosGPU's start lines, and then XenosGPUPriorityPresents published before the sizes and higher after them.
# From pp2-run.sh (row 241): the run after one boot of XPP2.MKE
# (row 237's XH13.MKE with only XenosGPU 0.0.6d14: present priority, the key XenosGPUPresentPriority = 2), its queue
# row's criteria in numbers. --run only when the desk is free, after the boot (the lead's restart, the owner's eject start).
# Looks, two small read-only tools (fs-props reads the registry, fs-test reads the keys and refuses), and P10: gs1-submit
# --sizes 1,4096,7680 1000 as the login user (NOP batches back to back, each after its fence; its own lines give the
# desktop's frames a second and the longest time without a frame during each size); loads nothing, leaves no GPU client.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - desk.sh state: processors running, the boot kind (BootXCacheHits), kboot.conf.
# - Copies fs-test (G5 fs4/fs-test), fs-props (G5 fo11/tools/fs-props), gs1-submit and xenos-gpu (G5 r64t2/, row 215's)
#   to /tmp/osx360-gpusys-pp2run; removed at the end.
# - On the Xbox: uptime, hw.tbfrequency, WindowServer, loginwindow, Finder and Dock, kextstat's project kexts, the keys
#   (fs-test --property; fs-test short as root and fs-test user as the login user, each refused before any client),
#   the registry numbers (fs-props) before the sizes, after them and after the health suite, and the XenosGPU lines of
#   this boot in system.log.0.gz and system.log (the lines from the boot's time on), read first and again at the end.
# - P10: gs1-submit --sizes under a 600 s watchdog, its system.log window kept; XenosGPUPriorityPresents before and after.
# - tools/host/xbox-health.sh after the sizes, then the numbers and the log again.
# The windowed play (frames in Quake's demo and the desktop's presents under it) is gpu's part of the row, run by gpu.
# Results in gpu-work/gpusys-pp2-run3 (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
# PP2_KIND: the boot kind next-boot.sh predicted ("cache", the default, or "onebyone").
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-pp2-run3}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
KIND=${PP2_KIND:-cache}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-pp2run2
G5=osx360-build/gpusys
TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d; PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
SIZES=1,4096,7680
# The archive's nine project kexts and their versions (XPP2.MKE, unpacked by mkextunpack on the G5, 2026-12-28).
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5)
fish.goldfish64.osx360.XenosGPU (0.0.6d14)'
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: desk.sh state (processors running, the boot kind, kboot.conf); expected kind: $KIND"
    echo "DRY: copy g5:~/$G5/fs4/fs-test ($TOOL), g5:~/$G5/fo11/tools/fs-props ($PROPS), g5:~/$G5/r64t2/gs1-submit ($SUBMIT), g5:~/$G5/r64t2/xenos-gpu ($XGPU) to xbox:$C"
    echo "DRY: uptime, hw.tbfrequency, WindowServer/loginwindow/Finder/Dock, kextstat (9 project kexts, XenosGPU 0.0.6d14)"
    echo "DRY: fs-test --property, sudo fs-test short, fs-test user: each refused; fs-props $NUMS; this boot's XenosGPU lines (the present priority line)"
    echo "DRY: P10: fs-props, xenos-gpu status, gs1-submit --sizes $SIZES 1000 (600 s watchdog, as the login user), xenos-gpu status, fs-props"
    echo "DRY: health ($HEALTH); the processes, fs-props and this boot's lines again; remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: pp2-run3.sh --dry | --run   (--run only when the desk is free, after the boot)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "PP2 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "PP2 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/boot.txt
echo "== pp2 run 3 (row 248), host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "pp2 run 3 (row 248, decision 101): row 241's part 1 once more on XPP2's boot, XenosGPU 0.0.6d14 (looks, fs-test's key read, fs-props, gs1-submit --sizes $SIZES 1000 as the login user, health); loads nothing; about 8 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "pp2 run 3 done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "PP2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fs4/fs-test fo11/tools/fs-props r64t2/gs1-submit r64t2/xenos-gpu; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "PP2 STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done

reading() {   # $1: first (everything), sizes (P10) or again (the processes, the numbers and the log)
  { printf 'C=%s\nNUMS="%s"\nWHAT=%s\nSIZES=%s\n' "$C" "$NUMS" "$1" "$SIZES"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-test fs-props gs1-submit xenos-gpu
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
  echo "tools: fs-test $(md5 -q fs-test) fs-props $(md5 -q fs-props) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu)"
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
  grep -m1 'present priority: a submission draws' boot-lines.txt | sed 's/^.*kernel\[0\]: /priority line: /'
  echo "start lines: $(grep -cE 'XenosGPU: (\[again at frame 50\] )?(CPU framebuffer refresh stopped|interrupts at start:|GPU memory manager:|framebuffer for the pointer watch:|ring: |command processor (PASS|FAIL) attempt|command submission: up to|present priority:|marker )' boot-lines.txt)"
  ./fs-props XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly | sed 's/^/keys /'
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
  kill $w 2>/dev/null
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
  echo "again this boot's XenosGPU lines: $(wc -l < boot-lines.txt | tr -d ' '), freed or closed $(grep -c 'was freed or closed during the submission' boot-lines.txt), full screen $(grep -c -i 'full screen' boot-lines.txt), screen surface attached $(grep -c 'screen surface attached' boot-lines.txt), stall $(grep -c 'stall after' boot-lines.txt), hang $(grep -c 'GPU hang' boot-lines.txt)"
  grep -e 'was freed or closed' -e 'full screen attach refused' boot-lines.txt | head -10 | sed 's/^.*kernel\[0\]: /again line: /'
fi
./fs-props $NUMS | sed "s/^/$WHAT /"; echo "$WHAT fs-props: exit ${PIPESTATUS[0]}"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1
}
reading first || { echo "PP2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
reading sizes || { echo "PP2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
reading again || { echo "PP2 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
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
crit "P3 the tools copied" "grep -q '^tools: fs-test $TOOL fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU\$' $R"
crit "P3 no full-screen key: fs-test --property" "grep -q 'fs-test --property: exit 2' $R && grep -q 'XenosGPUFullScreenTest absent' $R"
crit "P3 refused as root before any client" "grep -q 'fs-test short (root): exit 2' $R && grep -q 'REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $R"
crit "P3 refused as the login user" "grep -q 'fs-test user (login user): exit 2' $R && grep -q 'fs-test user: REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $R"
crit "P4 the seven numbers, twice" "[ \$(grep -c '^first counter: XenosGPU[A-Za-z]* [0-9][0-9]*\$' $R) = 7 ] && [ \$(grep -c '^again counter: XenosGPU[A-Za-z]* [0-9][0-9]*\$' $R) = 7 ]"
crit "P4 no full-screen attach or refusal" "[ '$(num again XenosGPUFullScreenAttaches)' = 0 ] && [ '$(num again XenosGPUFullScreenRefusals)' = 0 ]"
crit "P4 no submit refused busy (XenosGPUDrainWaited recorded: a submit may now wait for a present)" "[ '$(num again XenosGPUDrainBusy)' = 0 ]"
crit "P4 the health suite's submits counted" "[ -n '$(num first XenosGPUDrainSubmits)' ] && [ -n '$(num again XenosGPUDrainSubmits)' ] && [ '$(num again XenosGPUDrainSubmits)' -gt '$(num first XenosGPUDrainSubmits)' ]"
crit "P5 the log reaches back before the boot" "grep -q '^the log reaches back before the boot: yes\$' $R"
crit "P5 this boot's log: no full-screen, stall or hang line, before and after the sizes and the health suite" "grep -q '^this boot.s XenosGPU lines: [1-9][0-9]*, full screen 0, stall 0, hang 0, ' $R && grep -qE '^again this boot.s XenosGPU lines: [1-9][0-9]*, freed or closed [0-9]+, full screen 0, screen surface attached 0, stall 0, hang 0\$' $R"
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
# (b), decision 100: PASS when the start line is in this boot's log; NOT SHOWN when the log holds none of XenosGPU's start
# lines, and then the rule's being on is shown by XenosGPUPriorityPresents published before the sizes and higher after.
if grep -q '^priority line: ' "$R" || [ "$(sed -n 's/^start lines: \([0-9][0-9]*\)$/\1/p' "$R" | head -1)" != 0 ]; then
  crit "P1 the start line names K = 2 (in this boot's log, or again at frame 50)" \
       "grep -qE '^priority line: XenosGPU: (\\[again at frame 50\\] )?present priority: a submission draws the desktop.s present first when the timer is 2 busy ticks behind \\(XenosGPUPresentPriority\\)\$' $R"
else
  echo "NOT SHOWN P1 the start line: this boot's log holds none of XenosGPU's start lines (start lines: 0); the key's value was not read on the Xbox" | tee -a "$R"
  p1b=$(sed -n 's/^before sizes counter: XenosGPUPriorityPresents \([0-9][0-9]*\)$/\1/p' "$R" | head -1)
  p1a=$(sed -n 's/^after sizes counter: XenosGPUPriorityPresents \([0-9][0-9]*\)$/\1/p' "$R" | head -1)
  crit "P1 the rule is on: XenosGPUPriorityPresents published before the sizes and higher after them (${p1b:-absent} -> ${p1a:-absent})" \
       "[ -n '${p1b:-}' ] && [ -n '${p1a:-}' ] && [ ${p1a:-0} -gt ${p1b:-0} ]"
fi
sz() { sed -n "s/^sizes: *$1 words: \([0-9]*\) of \([0-9]*\) accepted, \([0-9]*\) completed within [0-9]* ms, lost \([0-9]*\)\$/\1 \2 \3 \4/p" "$R" | head -1; }
fr() { awk -v w="$1" '$1 == "sizes:" && $2 == w && $3 == "words:" {on = 1; next} on && $1 == "sizes:" && $2 == "frames" {print $7, $(NF - 1); exit} on && $1 == "sizes:" && $3 == "words:" {exit}' "$R" | tr -d '('; }
for w in $(echo $SIZES | tr ',' ' '); do
  read -r acc cnt cmp lost <<< "$(sz $w)"
  crit "P10 $w words: 1000 of 1000 accepted and completed, lost 0" "[ '${acc:-x}' = 1000 ] && [ '${cnt:-x}' = 1000 ] && [ '${cmp:-x}' = 1000 ] && [ '${lost:-x}' = 0 ]"
  read -r rate gap <<< "$(fr $w)"
  if [ $w -ge 4096 ]; then
    crit "P10 $w words: the desktop at 25 frames a second or more (${rate:-none}), at most 100 ms without a frame (${gap:-none} ms)" \
         "[ -n '${gap:-}' ] && awk -v r='$rate' -v g='$gap' 'BEGIN { exit !(r >= 25 && g <= 100) }'"
  else
    echo "RECORDED P10 $w words: the desktop at ${rate:-none} frames a second, the longest gap ${gap:-none} ms" | tee -a "$R"
  fi
done
pb=$(sed -n 's/^before sizes counter: XenosGPUPriorityPresents \([0-9][0-9]*\)$/\1/p' "$R" | head -1)
pa=$(sed -n 's/^after sizes counter: XenosGPUPriorityPresents \([0-9][0-9]*\)$/\1/p' "$R" | head -1)
crit "P10 XenosGPUPriorityPresents higher after the sizes (${pb:-none} -> ${pa:-none})" "[ -n '${pa:-}' ] && [ -n '${pb:-}' ] && [ ${pa:-0} -gt ${pb:-0} ]"
crit "P10 the sizes ended by themselves, their log window: no refusal, stall or hang" \
     "grep -q '^sizes exit: 0\$' $R && [ \"\$(grep '^sizes: ' $R | tail -1)\" = 'sizes: gs1-submit: PASS' ] && ! grep -q '^sizes: WATCHDOG:' $R && grep -qE '^sizes log: [0-9]+ lines, rotated 0, refused 0, stall 0, hang 0\$' $R"
crit "P8 the health suite's 31 runs through the hold (HEALTH PASS) and its submits counted" \
     "grep -q 'HEALTH PASS' $R && [ -n '$(num again XenosGPUDrainSubmits)' ] && [ '$(num again XenosGPUDrainSubmits)' -gt '$(num first XenosGPUDrainSubmits)' ]"
echo "numbers (recorded): first $(sed -n 's/^first counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g'); again $(sed -n 's/^again counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
echo "pp2 run: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
