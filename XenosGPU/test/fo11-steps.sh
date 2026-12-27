#!/bin/bash
# fo11-steps.sh --dry | freeze | start | sizes | over | wide | fs STEP | probe   (2026-12-27, gpusys; from r64-steps.sh;
# queue row 228): the readings of row 228 on the boot of the entry fo11 (XFO11.MKE 4833e58b: XenosGPU 0.0.6d11 with
# XenosGPURing64K and XenosGPUSubmitWordsFullScreenOnly: 15,360 words only for the attached full-screen client).
# User programs only: nothing loaded or unloaded, no GUI stop, no restart, nothing on the stick.
#   freeze   once before the sitting: this script, fs1-run.sh, probe-run.sh and tools/host/xbox-health.sh to
#            gpu-work/gpusys-fo11-frozen/ (refuses to overwrite); every step then runs from that copy
#   start    (P1, P6) under gpusys's claim (checked; it claims nothing): XenosGPU's version; processors and time base;
#            the boot kind (BootXCacheHits, judged by hand against next-boot.sh's prediction); the registry (fs-props):
#            XenosGPUSubmitWords, XenosGPUSubmitWordsFullScreen, the keys; fs-props --platform XenosGPUHeapBase
#            XenosGPUHeapSize (P6); the ring's registers (sudo xenos-gpu read 0700 0704); xenos-gpu status twice 2 s
#            apart; gs1-submit --property; this boot's start lines in system.log and dmesg
#   sizes    (P2) under the claim: gs1-submit --sizes 1,4096,7680 1000 and its system.log window; the desktop's frames
#            a second at 7,680 against row 215's 19.5 less 10 % (17.5)
#   over     (P2) under the claim: gs1-submit --over: 7,681 words straight to the kernel from a client not attached:
#            0xe00002c2 and one "refused a batch of 7681 words: above 7680" line; one NOP after it completes
#   wide     (P3) under the claim: sudo fs-test wide 300 (w1 to w4) and its window: three "above 7680" lines
#   fs STEP  (P4) the frozen fs1-run.sh STEP (row 176's steps: boot, user, again, memcpy, memcpyh, wait, nouser,
#            stall, short, kill, end, counters) with XenosGPU 0.0.6d11 and the new fs-test and fs-props; under the claim
#   probe    (P5) the frozen probe-run.sh --run, which claims and releases the desk itself: release first
# The order in the sitting: claim; fs boot (HEALTH before); start; sizes; over; wide; fs user ... end (HEALTH after);
# release; probe. The kernel logs at most five "above" refusals a boot: over's one and wide's three are four.
# Tools (G5 ~/osx360-build/gpusys/): fo11/tools/fs-props and fo11/tools/fs-test (from 78e8132), r64t2/gs1-submit and
# r64t2/xenos-gpu (row 215's). Results in gpu-work/gpusys-fo11 (never committed). Fakes for the dry tests: FO11_SSH,
# FO11_DESK, FO11_OUT, FO11_FROZEN (and FS1_* for the fs steps).
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
FROZEN=${FO11_FROZEN:-$top/gpu-work/gpusys-fo11-frozen}
DESK=${FO11_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FO11_SSH:-ssh}
OUT=${FO11_OUT:-$top/gpu-work/gpusys-fo11}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-fo11
G5=osx360-build/gpusys
PROPS=00463bb14df774d866d32faa9da6d800; FSTEST=b8c00f2800a1b16f64b298a3db79dcb4
SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
TOOLS="fs-props:fo11/tools/fs-props fs-test:fo11/tools/fs-test gs1-submit:r64t2/gs1-submit xenos-gpu:r64t2/xenos-gpu"
VERSION=0.0.6d11; PLAIN=7680; FULL=15360; SIZES=1,4096,7680; FRAMES=300; HEAPBASE=$((0x08200000))
# The fs steps: row 176's, with this build's version and the new fs-test and fs-props.
export FS1_PROPS=$PROPS FS1_PROPSPATH=fo11/tools/fs-props
export FS1_DRAIN=1 FS1_VERSION=$VERSION FS1_TOOL=$FSTEST FS1_TOOLPATH=fo11/tools/fs-test
export FS1_DESK=${FS1_DESK:-$DESK}
export FS1_OUT=${FS1_OUT:-$OUT/fs}
export FS1_HEALTH=${FS1_HEALTH:-$FROZEN/xbox-health.sh}

step=${1:-}
case $step in
  --dry)
    echo "DRY: XenosGPU $VERSION; expected XenosGPUSubmitWords $PLAIN, XenosGPUSubmitWordsFullScreen $FULL, the ring at the heap base + 0x10000, CP_RB_CNTL size field 13"
    echo "DRY: freeze: fo11-steps.sh, fs1-run.sh, probe-run.sh, xbox-health.sh to $FROZEN; each step runs from there"
    echo "DRY: start/sizes/over/wide: desk status (stop on quiet=yes), 'desk.sh check gpusys' (stop unless gpusys holds it); tools from g5:~/$G5 ($TOOLS) to xbox:$D, removed after"
    echo "DRY: start: kextstat; hw.availcpu, hw.tbfrequency, BootXCacheHits; fs-props; fs-props --platform XenosGPUHeapBase XenosGPUHeapSize; sudo xenos-gpu read 0700 0704; xenos-gpu status x2; gs1-submit --property; start lines"
    echo "DRY: sizes: gs1-submit --sizes $SIZES 1000 (limit 600 s); over: gs1-submit --over (limit 60 s); wide: sudo fs-test wide $FRAMES (limit 300 s); each with its system.log window"
    echo "DRY: fs STEP: $FROZEN/fs1-run.sh STEP with FS1_VERSION=$FS1_VERSION FS1_TOOL=$FS1_TOOL FS1_PROPS=$FS1_PROPS; probe: $FROZEN/probe-run.sh --run"
    echo "DRY: results in $OUT"
    exit 0;;
  freeze)
    [ -e "$FROZEN" ] && { echo "FO11 STOP: $FROZEN exists (one frozen copy per sitting)"; exit 1; }
    mkdir -p "$FROZEN" && cp "$here/fo11-steps.sh" "$here/fs1-run.sh" "$here/probe-run.sh" "$FROZEN/" &&
      cp "$here/../../tools/host/xbox-health.sh" "$FROZEN/xbox-health.sh" || exit 1
    (cd "$FROZEN" && md5sum fo11-steps.sh fs1-run.sh probe-run.sh xbox-health.sh)
    exit 0;;
  fs)
    case ${2:-} in
      boot|user|again|memcpy|memcpyh|wait|nouser|stall|short|kill|end|counters) ;;
      *) echo "usage: fo11-steps.sh fs boot|user|again|memcpy|memcpyh|wait|nouser|stall|short|kill|end|counters"; exit 2;;
    esac
    [ -f "$here/fs1-run.sh" ] || { echo "FO11 STOP: no fs1-run.sh beside this script"; exit 1; }
    exec bash "$here/fs1-run.sh" "$2";;
  probe)
    [ -f "$here/probe-run.sh" ] || { echo "FO11 STOP: no probe-run.sh beside this script"; exit 1; }
    export FS1_OUT=$OUT/probe
    exec bash "$here/probe-run.sh" --run;;
  start|sizes|over|wide) ;;
  *) echo "usage: fo11-steps.sh --dry | freeze | start | sizes | over | wide | fs STEP | probe"; exit 2;;
esac

st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && ! "$DESK" check gpusys > /dev/null 2>&1 && { echo "FO11 STOP: a claim says quiet=yes"; exit 1; }
"$DESK" check gpusys > /dev/null 2>&1 || { echo "FO11 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/$step.txt
[ -e "$R" ] && { echo "FO11 STOP: $R exists (one reading per step; move it away to read again)"; exit 1; }
fail=0
crit() { local label=$1 test=$2; if eval "$test"; then echo "PASS $label" | tee -a "$R"; else echo "FAIL $label" | tee -a "$R"; fail=1; fi; }
echo "== fo11 $step, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"

# The tools, their MD5s checked on the Xbox.
$S xbox "case $D in /tmp/osx360-gpusys-*) [ ! -e $D ] && mkdir $D;; esac" < /dev/null || { echo "FO11 STOP: $D exists or no ssh" | tee -a "$R"; exit 1; }
cleanup() { $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null; }
trap cleanup EXIT
for t in $TOOLS; do
  $S g5 "cat ~/$G5/${t#*:}" < /dev/null | $S xbox "cat > $D/${t%%:*} && chmod 755 $D/${t%%:*}" || { echo "FO11 STOP: copy of ${t%%:*}" | tee -a "$R"; exit 1; }
done

{ printf 'D=%s\nSTEP=%s\nSIZES=%s\nFRAMES=%s\n' "$D" "$step" "$SIZES" "$FRAMES"; cat <<'EOT'
cd $D || exit 1
L=/var/log/system.log
echo "tools: fs-props $(md5 -q fs-props) fs-test $(md5 -q fs-test) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu)"
echo "uptime: $(uptime)"
b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')
echo "boot: $b $(date -r $b '+%m-%d %H:%M:%S')"
kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print "kext: " $6 " " $7}'
# Seconds in the year from syslog's "Mmm dd hh:mm:ss" (gs1-part1.sh's; not across a new year).
stamp() { awk 'BEGIN { n = split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); split("0 31 59 90 120 151 181 212 243 273 304 334", d, " ")
  for (i = 1; i <= n; i++) k[m[i]] = d[i] }
  ($1 in k) { split($3, t, ":"); print (k[$1] + $2) * 86400 + t[1] * 3600 + t[2] * 60 + t[3], $0 }'; }
bootsec=$(date -r $b "+%b %d %H:%M:%S" | stamp | cut -d' ' -f1)
grep -e 'XenosGPU: GPU hang' -e 'XenosGPU: stall after' $L | stamp | awk -v s=${bootsec:-0} '$1 >= s' > hangs.txt
echo "hang lines this boot: $(grep -c 'GPU hang' hangs.txt), stall lines this boot: $(grep -c 'stall after' hangs.txt)"
if [ "$STEP" = start ]; then
  echo "cpus: $(sysctl -n hw.availcpu)"
  echo "timebase: $(sysctl -n hw.tbfrequency)"
  echo "boot kind: BootXCacheHits $(ioreg -p IODeviceTree -w0 -n chosen | sed -n 's/.*BootXCacheHits. = <\(.*\)>.*/\1/p' | head -1)"
  ./fs-props XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly XenosGPUFullScreenTest XenosGPUFullScreenUser
  ./fs-props --platform XenosGPUHeapBase XenosGPUHeapSize; echo "fs-props --platform: exit $?"
  for r in 0700 0704; do sudo ./xenos-gpu read $r 2>&1 | sed 's/^/reg: /'; done
  ./xenos-gpu status; sleep 2; ./xenos-gpu status
  ./gs1-submit --property; echo "gs1-submit --property: exit $?"
  # This boot's start lines: from the boot on (they may be lost to the kernel's message buffer, as on 12-15).
  grep 'XenosGPU: ' $L | stamp | awk -v s=${bootsec:-0} '$1 >= s' | sed 's/^[0-9]* [A-Z][a-z][a-z] *[0-9]* [0-9:]* [^ ]* kernel\[0\]: //' |
    grep -e 'command processor' -e 'XenosGPU: ring' -e '\] ring' -e 'command submission: up to' -e 'GPU heap:' |
    sed 's/^/log: /' | head -60
  sudo dmesg 2>/dev/null | grep -e 'command processor' -e 'XenosGPU: ring' -e '\] ring' -e 'command submission: up to' -e 'GPU heap:' | sed 's/^/dmesg: /' | head -30
else
  run() {   # run LIMIT_S NAME COMMAND...: under a watchdog, its system.log window kept as NAME.log
    local limit=$1 name=$2; shift 2
    local off=$(wc -c < $L | tr -d ' ')
    "$@" > $name.out 2>&1 &
    local p=$!
    ( sleep $limit; sudo kill $p 2>/dev/null && echo "WATCHDOG: $name killed after $limit s" >> $name.out ) > /dev/null 2>&1 &
    local w=$!
    wait $p; local e=$?
    kill $w 2>/dev/null
    sleep 3
    local now=$(wc -c < $L | tr -d ' ')
    if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' | sed 's/^.*kernel\[0\]: //' > $name.log; else echo "LOG ROTATED" > $name.log; fi
    echo "== $name: exit $e"; cat $name.out; echo "== $name: system.log"; cat $name.log; echo "== $name: end"
    echo "== $name: refused $(grep -c 'refused a batch' $name.log), above $(grep -c 'refused a batch of [0-9]* words: above 7680' $name.log), ring room $(grep -c 'ring room' $name.log), wrote $(grep -c 'wrote .* ring words' $name.log), stall $(grep -c 'stall after' $name.log), hang $(grep -c 'GPU hang' $name.log)"
  }
  case $STEP in
    sizes) run 600 sizes ./gs1-submit --sizes $SIZES 1000;;
    over) run 60 over ./gs1-submit --over;;
    wide) run 300 wide sudo ./fs-test wide $FRAMES;;
  esac
fi
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1
cat "$R"

has() { grep -q -e "$1" "$R"; }
crit "tools: fs-props $PROPS, fs-test $FSTEST, gs1-submit $SUBMIT, xenos-gpu $XGPU" "has '^tools: fs-props $PROPS fs-test $FSTEST gs1-submit $SUBMIT xenos-gpu $XGPU\$'"
crit "XenosGPU $VERSION" "has '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)\$'"
hang=$(sed -n 's/^hang lines this boot: \([0-9]*\), stall lines this boot: \([0-9]*\)$/\1/p' "$R")
stall=$(sed -n 's/^hang lines this boot: \([0-9]*\), stall lines this boot: \([0-9]*\)$/\2/p' "$R")
crit "P7 no GPU hang line this boot ($hang; stall lines $stall, reported, not judged)" "[ '$hang' = 0 ]"
case $step in
start)
  val() { sed -n "s/^counter: $1 \\(.*\\)\$/\\1/p" "$R" | head -1; }
  reg() { sed -n "s/^reg: 0x$1 = \\(0x[0-9a-f]*\\)\$/\\1/p" "$R" | head -1; }
  words=$(val XenosGPUSubmitWords); full=$(val XenosGPUSubmitWordsFullScreen); key=$(val XenosGPUSubmitWordsFullScreenOnly)
  r64=$(val XenosGPURing64K); base=$(val XenosGPUHeapBase); hsize=$(val XenosGPUHeapSize)
  rbase=$(reg 0700); rcntl=$(reg 0704)
  field=$([ -n "$rcntl" ] && echo $(( rcntl & 0x3f )) || echo none)
  crit "P1 three processors, time base 49875000 ($(sed -n 's/^cpus: //p' "$R"), $(sed -n 's/^timebase: //p' "$R"))" "has '^cpus: 3\$' && has '^timebase: 49875000\$'"
  echo "BY HAND P1 the boot kind against next-boot.sh's prediction: $(sed -n 's/^boot kind: //p' "$R")" | tee -a "$R"
  crit "P1 the registry: XenosGPUSubmitWords $PLAIN ($words; gs1-submit: $(sed -n 's/^XenosGPUSubmitWords = //p' "$R" | head -1)), XenosGPUSubmitWordsFullScreen $FULL ($full)" "[ '$words' = $PLAIN ] && has '^XenosGPUSubmitWords = $PLAIN\$' && [ '$full' = $FULL ]"
  crit "P1 the keys: XenosGPUSubmitWordsFullScreenOnly true ($key), XenosGPURing64K true ($r64)" "[ '$key' = true ] && [ '$r64' = true ]"
  want=$([ -n "$base" ] && [ "$base" != absent ] && printf '0x%08x' $(( base + 0x10000 )) || echo none)
  crit "P1 the ring: CP_RB_CNTL size field 13 ($rcntl, field $field), CP_RB_BASE the heap base + 0x10000 ($rbase; expected $want)" "[ '$field' = 13 ] && [ -n '$rbase' ] && [ '$want' != none ] && [ \$(( $rbase )) = \$(( $want )) ]"
  f1=$(sed -n 's/^status: GPU running, \([0-9]*\) frames, fence \([0-9]*\) completed (0x00000000)$/\1/p' "$R" | head -1)
  f2=$(sed -n 's/^status: GPU running, \([0-9]*\) frames, fence \([0-9]*\) completed (0x00000000)$/\1/p' "$R" | sed -n 2p)
  crit "P1 the command processor runs: GPU running, frames counted in 2 s ($f1 -> $f2)" "[ -n '$f1' ] && [ -n '$f2' ] && [ $f2 -gt $f1 ]"
  crit "P1 no 'command processor FAIL' and no 'refused' start line (log or dmesg)" "! has 'command processor FAIL' && ! has 'XenosGPURing64K refused'"
  # The driver may repeat its start lines later with a prefix, "[again at frame 50] " (fo11's first boot, 12-27).
  pass=$(grep -cE '^(log|dmesg): XenosGPU: (\[again at frame [0-9]+\] )?command processor PASS' "$R")
  ringline=$(grep -m1 -o "ring: 65536 bytes at 0x[0-9a-f]* (XenosGPURing64K)" "$R")
  subline=$(grep -m1 -o "command submission: up to [0-9]* words for the full-screen client, [0-9]* for the others (XenosGPUSubmitWordsFullScreenOnly; display state [0-9]* ring words)" "$R")
  echo "lines: command processor PASS $pass; ring: ${ringline:-not in the log}; submission: ${subline:-not in the log}" | tee -a "$R"
  if [ -n "$ringline" ] && [ -n "$subline" ]; then
    crit "P1 by the lines: '$ringline', '$subline'" "echo '$ringline' | grep -q 'at $want (' && echo '$subline' | grep -q 'up to $FULL words for the full-screen client, $PLAIN for the others (XenosGPUSubmitWordsFullScreenOnly; display state 165 ring words)'"
  else
    miss=; [ -n "$ringline" ] || miss="the ring line"; [ -n "$subline" ] || miss="${miss:+$miss and }the submission line"
    echo "NOT SHOWN P1 by the lines: $miss not in system.log or dmesg (command processor PASS $pass times; the registers and the registry above stand)" | tee -a "$R"; fi
  where=$(sed -n 's/^fs-props: XenosGPUHeapBase found on \(.*\)$/\1/p' "$R" | head -1)
  crit "P6 fs-props --platform finds the heap: XenosGPUHeapBase 0x08200000 ($base), XenosGPUHeapSize above 0 ($hsize); found on ${where:-the platform expert by its class}" "[ '$base' = $HEAPBASE ] && [ -n '$hsize' ] && [ '$hsize' != absent ] && [ '$hsize' -gt 0 ] 2>/dev/null && has '^fs-props --platform: exit 0\$'"
  ;;
sizes)
  crit "P2 gs1-submit --sizes $SIZES 1000: exit 0, PASS, no watchdog" "has '^== sizes: exit 0\$' && has '^gs1-submit: PASS\$' && ! has '^WATCHDOG'"
  for w in ${SIZES//,/ }; do
    crit "P2 $w words: 1000 of 1000 accepted, 1000 completed within 100 ms, lost 0" "has '^ *$w words: 1000 of 1000 accepted, 1000 completed within 100 ms, lost 0\$'"
    if [ $w -ge 4096 ]; then
      med=$(awk -v w=$w '$1 == w && $2 == "words:" {f = 1; next} f && /the submit call, us:/ {print $8; exit}' "$R")
      echo "INFO $w words: the submit call's median $med us ($(awk -v m=${med:-0} -v w=$w 'BEGIN {printf "%.3f", m / w}') us a word)" | tee -a "$R"
    fi
  done
  fps=$(awk -v w=$PLAIN '$1 == w && $2 == "words:" {f = 1; next} f && $1 == "frames" {s = $0; sub(/.*\(/, "", s); sub(/ a second.*/, "", s); print s; exit}' "$R")
  crit "P2 the desktop's frames a second during the $PLAIN-word batches at least 17.5 (row 215: 19.5) ($fps)" "[ -n '$fps' ] && awk -v f='$fps' 'BEGIN {exit !(f >= 17.5)}'"
  crit "P2 sizes: no batch refused in its window" "has '^== sizes: refused 0, above 0, '"
  grep '^== sizes: refused' "$R" | sed 's/^/INFO /'
  ;;
over)
  crit "P2 $((PLAIN + 1)) words straight to the kernel: 0xe00002c2, LastRefusal 0/0/0" "has '^PASS 5: $((PLAIN + 1)) words: 0xe00002c2 (kIOReturnBadArgument 0xe00002c2), LastRefusal 0/0/0x00000000 (0/0/0)\$'"
  crit "P2 one NOP after it completes, Status lost 0" "has '^PASS 5c: one NOP afterwards: 0x00000000, completed yes; Status lost 0\$' && has '^gs1-submit: PASS\$'"
  crit "P2 the kernel's line 'refused a batch of $((PLAIN + 1)) words: above $PLAIN, the limit of a client not attached full screen', once" "has 'refused a batch of $((PLAIN + 1)) words: above $PLAIN, the limit of a client not attached full screen' && has '^== over: refused 1, above 1, '"
  ;;
wide)
  crit "P3 fs-test wide $FRAMES: exit 0, PASS, no watchdog" "has '^== wide: exit 0\$' && has '^fs-test wide: PASS\$' && ! has '^WATCHDOG'"
  crit "P3 the two numbers: $PLAIN and $FULL" "has '^wide: XenosGPUSubmitWords $PLAIN, XenosGPUSubmitWordsFullScreen $FULL\$'"
  crit "P3 w1 before the attach: libxenos $PLAIN, $((PLAIN + 1)) refused, $PLAIN completes" "has '^w1 before the attach: xenos_submit_words $PLAIN; $((PLAIN + 1)) words 0xe00002c2; $PLAIN words 0x00000000, completed\$'"
  crit "P3 w2 attached: libxenos $FULL, $FRAMES frames of $FULL words shown, 0 refused, 0 failed, slow or wrong" "has '^w2 attached yes: xenos_submit_words $FULL; $FRAMES frames of $FULL words in [0-9.]* s; refused 0, presents failed 0, slow 0, wrong 0\$'"
  crit "P3 w3 attached: $((FULL + 1)) refused; client B: $PLAIN, $((PLAIN + 1)) refused, $PLAIN completes; status 1 or 2" "has '^w3 attached: $((FULL + 1)) words 0xe00002c2; client B: xenos_submit_words $PLAIN, $((PLAIN + 1)) words 0xe00002c2, $PLAIN words 0x00000000, completed; status [12]\$'"
  back=$(sed -n 's/^w4 detach 0x00000000, the desktop back after \([0-9.]*\) ms .*/\1/p' "$R")
  crit "P3 w4 the detach: the desktop back within 50 ms ($back), libxenos $PLAIN, $FULL refused, $PLAIN completes" "has '^w4 detach 0x00000000, the desktop back after [0-9.]* ms (limit 50); xenos_submit_words $PLAIN; $FULL words 0xe00002c2; $PLAIN words 0x00000000, completed\$' && [ -n '$back' ] && awk -v b='$back' 'BEGIN {exit !(b <= 50)}'"
  crit "P3 the kernel's log: exactly three 'above $PLAIN' lines and no other refusal in its window" "has '^== wide: refused 3, above 3, '"
  ;;
esac
echo "fo11 $step: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
