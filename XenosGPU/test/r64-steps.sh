#!/bin/bash
# r64-steps.sh --dry | freeze | start | sizes | over | fs STEP | probe   (2026-12-27, gpusys; queue row 215, the lead's
# message of 08:48): the readings of row 215 on the boot of the entry r64 (XR64.MKE 2f095bc8: XenosGPU 0.0.6d10 with
# XenosGPURing64K), or with R64_KIND=xr32 on the boot of XR32.MKE (a6305be8: the same build without the key; P8).
# User programs only: nothing loaded or unloaded, no GUI stop, no restart, nothing on the stick.
#   freeze   once before the sitting: this script, fs1-run.sh, probe-run.sh and tools/host/xbox-health.sh to
#            gpu-work/gpusys-r64-frozen/ (refuses to overwrite); every step then runs from that copy
#   start    (S1: P1, or P8's start part) under gpusys's claim (checked; it claims nothing): XenosGPU's version; the
#            registry (fs-props): XenosGPUSubmitWords, XenosGPURing64K, the full-screen keys, and the platform's
#            XenosGPUHeapBase and XenosGPUHeapSize; the ring's own registers by the debug client (sudo xenos-gpu read):
#            CP_RB_BASE 0x0700, CP_RB_CNTL 0x0704 (its size field: 13 is 64 KiB, 12 is 32 KiB), CP_RB_RPTR 0x0710,
#            CP_RB_WPTR 0x0714; xenos-gpu status twice 2 s apart (frames counted, fences completed: the command
#            processor runs); gs1-submit --property; this boot's XenosGPU start lines in system.log and in the kernel's
#            buffer (sudo dmesg): "command processor", "ring:", "command submission: up to", "GPU heap:", the
#            "[again at frame 50]" copies; the stall and hang lines of this boot
#   sizes    (S2: P2, P3) under the claim: gs1-submit --sizes 1,4096,7680,7816,10000,15360 1000 (xr32: up to 7680) and
#            its system.log window (no "refused a batch", no "ring room", no "wrote ... ring words")
#   over     (S2: P2's refusal) under the claim: gs1-submit --over: the limit + 1 words straight to the kernel,
#            0xe00002c2 with no check and no "refused a batch" line; one NOP after it completes, Status lost 0
#   fs STEP  (S3: P4) the frozen fs1-run.sh STEP (row 176's steps: boot, user, again, memcpy, memcpyh, wait, nouser,
#            stall, short, kill, end, counters) with XenosGPU 0.0.6d10 and the new fs-props pinned; under the claim
#   probe    (S4: P5) the frozen probe-run.sh --run, which claims and releases the desk itself: release first
# The order in the sitting: claim; start; sizes; over; fs boot ... end; release; probe; then gpu's play row (P6, gpu's);
# fs counters after it under a new claim; the way back is the lead's (P7's last part).
# Tools (G5 ~/osx360-build/gpusys/r64t2/, built from this commit's tree): fs-props, gs1-submit (the new header:
# kXenosCheckLimitWords 15,360), xenos-gpu (tools/gpu/xenos-gpu.c unchanged). Results in gpu-work/gpusys-r64 (never
# committed). Fakes for the dry tests: R64_SSH, R64_DESK, R64_OUT, R64_FROZEN (and FS1_* for the fs steps).
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
FROZEN=${R64_FROZEN:-$top/gpu-work/gpusys-r64-frozen}
DESK=${R64_DESK:-$top/coordination/xbox/desk.sh}
SSH=${R64_SSH:-ssh}
KIND=${R64_KIND:-xr64}
OUT=${R64_OUT:-$top/gpu-work/gpusys-r64}/$KIND
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-r64
G5DIR=osx360-build/gpusys/r64t2
PROPS=9d27b3dd6cb970b6147a2bea7edda28d; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
VERSION=0.0.6d10
case $KIND in
  xr64) WORDS=15360; FIELD=13; RINGOFF=$((0x10000)); SIZES=1,4096,7680,7816,10000,15360; KEY=true;;
  xr32) WORDS=7680; FIELD=12; RINGOFF=0; SIZES=1,4096,6144,7680; KEY=absent;;
  *) echo "R64 STOP: R64_KIND is xr64 or xr32"; exit 2;;
esac
# The fs steps: row 176's, as fs6-steps.sh pins them for ft6, with this build's version and the new fs-props.
export FS1_PROPS=$PROPS FS1_PROPSPATH=r64t2/fs-props
export FS1_DRAIN=1 FS1_VERSION=$VERSION FS1_TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d FS1_TOOLPATH=fs4/fs-test
export FS1_DESK=${FS1_DESK:-$DESK}
export FS1_OUT=${FS1_OUT:-${R64_OUT:-$top/gpu-work/gpusys-r64}/$KIND-fs}
export FS1_HEALTH=${FS1_HEALTH:-$FROZEN/xbox-health.sh}

step=${1:-}
case $step in
  --dry)
    echo "DRY: kind $KIND: XenosGPU $VERSION; expected XenosGPUSubmitWords $WORDS, XenosGPURing64K $KEY, CP_RB_CNTL size field $FIELD, CP_RB_BASE = the heap base + $(printf 0x%x $RINGOFF)"
    echo "DRY: freeze: r64-steps.sh, fs1-run.sh, probe-run.sh, xbox-health.sh to $FROZEN; each step runs from there"
    echo "DRY: start/sizes/over: desk status (stop on quiet=yes), 'desk.sh check gpusys' (stop unless gpusys holds it); tools from g5:~/$G5DIR (fs-props $PROPS, gs1-submit $SUBMIT, xenos-gpu $XGPU) to xbox:$D, removed after"
    echo "DRY: start: kextstat; fs-props; fs-props --platform XenosGPUHeapBase XenosGPUHeapSize; sudo xenos-gpu read 0700 0704 0710 0714; xenos-gpu status x2; gs1-submit --property; system.log and dmesg start lines; stall/hang lines"
    echo "DRY: sizes: gs1-submit --sizes $SIZES 1000 (limit 600 s); over: gs1-submit --over (limit 60 s); each with its system.log window"
    echo "DRY: fs STEP: $FROZEN/fs1-run.sh STEP with FS1_VERSION=$FS1_VERSION FS1_PROPS=$FS1_PROPS FS1_PROPSPATH=$FS1_PROPSPATH; probe: $FROZEN/probe-run.sh --run"
    echo "DRY: results in $OUT"
    exit 0;;
  freeze)
    [ -e "$FROZEN" ] && { echo "R64 STOP: $FROZEN exists (one frozen copy per sitting)"; exit 1; }
    mkdir -p "$FROZEN" && cp "$here/r64-steps.sh" "$here/fs1-run.sh" "$here/probe-run.sh" "$FROZEN/" &&
      cp "$here/../../tools/host/xbox-health.sh" "$FROZEN/xbox-health.sh" || exit 1
    (cd "$FROZEN" && md5sum r64-steps.sh fs1-run.sh probe-run.sh xbox-health.sh)
    exit 0;;
  fs)
    case ${2:-} in
      boot|user|again|memcpy|memcpyh|wait|nouser|stall|short|kill|end|counters) ;;
      *) echo "usage: r64-steps.sh fs boot|user|again|memcpy|memcpyh|wait|nouser|stall|short|kill|end|counters"; exit 2;;
    esac
    [ -f "$here/fs1-run.sh" ] || { echo "R64 STOP: no fs1-run.sh beside this script"; exit 1; }
    exec bash "$here/fs1-run.sh" "$2";;
  probe)
    [ -f "$here/probe-run.sh" ] || { echo "R64 STOP: no probe-run.sh beside this script"; exit 1; }
    export FS1_OUT=${R64_OUT:-$top/gpu-work/gpusys-r64}/$KIND-probe
    exec bash "$here/probe-run.sh" --run;;
  start|sizes|over) ;;
  *) echo "usage: r64-steps.sh --dry | freeze | start | sizes | over | fs STEP | probe   (R64_KIND=xr64 | xr32)"; exit 2;;
esac

st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && ! "$DESK" check gpusys > /dev/null 2>&1 && { echo "R64 STOP: a claim says quiet=yes"; exit 1; }
"$DESK" check gpusys > /dev/null 2>&1 || { echo "R64 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/$step.txt
fail=0
crit() { local label=$1 test=$2; if eval "$test"; then echo "PASS $label" | tee -a "$R"; else echo "FAIL $label" | tee -a "$R"; fail=1; fi; }
echo "== r64 $step ($KIND), host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"

# The tools, their MD5s checked on the Xbox.
$S xbox "case $D in /tmp/osx360-gpusys-*) [ ! -e $D ] && mkdir $D;; esac" < /dev/null || { echo "R64 STOP: $D exists or no ssh" | tee -a "$R"; exit 1; }
cleanup() { $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null; }
trap cleanup EXIT
for t in fs-props gs1-submit xenos-gpu; do
  $S g5 "cat ~/$G5DIR/$t" < /dev/null | $S xbox "cat > $D/$t && chmod 755 $D/$t" || { echo "R64 STOP: copy of $t" | tee -a "$R"; exit 1; }
done

{ printf 'D=%s\nSTEP=%s\nSIZES=%s\nPROPS=%s\nSUBMIT=%s\nXGPU=%s\n' "$D" "$step" "$SIZES" "$PROPS" "$SUBMIT" "$XGPU"; cat <<'EOT'
cd $D || exit 1
L=/var/log/system.log
echo "tools: fs-props $(md5 -q fs-props) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu)"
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
  ./fs-props XenosGPUSubmitWords XenosGPURing64K XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPUFullScreenAttaches
  ./fs-props --platform XenosGPUHeapBase XenosGPUHeapSize
  for r in 0700 0704 0710 0714; do sudo ./xenos-gpu read $r 2>&1 | sed 's/^/reg: /'; done
  ./xenos-gpu status; sleep 2; ./xenos-gpu status
  ./gs1-submit --property; echo "gs1-submit --property: exit $?"
  # This boot's start lines: from the boot on (they may be lost to the kernel's 4 KiB message buffer, as on 12-15).
  grep 'XenosGPU: ' $L | stamp | awk -v s=${bootsec:-0} '$1 >= s' | sed 's/^[0-9]* [A-Z][a-z][a-z] *[0-9]* [0-9:]* [^ ]* kernel\[0\]: //' |
    grep -e 'command processor' -e 'XenosGPU: ring' -e '\] ring' -e 'command submission: up to' -e 'GPU heap:' -e 'again at frame 50' |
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
    echo "== $name: refused $(grep -c 'refused a batch' $name.log), ring room $(grep -c 'ring room' $name.log), wrote $(grep -c 'wrote .* ring words' $name.log), stall $(grep -c 'stall after' $name.log), hang $(grep -c 'GPU hang' $name.log)"
  }
  if [ "$STEP" = sizes ]; then run 600 sizes ./gs1-submit --sizes $SIZES 1000; else run 60 over ./gs1-submit --over; fi
fi
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1
cat "$R"

has() { grep -q -e "$1" "$R"; }
crit "tools: fs-props $PROPS, gs1-submit $SUBMIT, xenos-gpu $XGPU" "has '^tools: fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU\$'"
crit "XenosGPU $VERSION" "has '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)\$'"
hang=$(sed -n 's/^hang lines this boot: \([0-9]*\), stall lines this boot: \([0-9]*\)$/\1 \2/p' "$R")
crit "no GPU hang and no stall line this boot ($hang)" "[ '$hang' = '0 0' ]"
if [ "$step" = start ]; then
  val() { sed -n "s/^counter: $1 \\(.*\\)\$/\\1/p" "$R" | head -1; }
  reg() { sed -n "s/^reg: 0x$1 = \\(0x[0-9a-f]*\\)\$/\\1/p" "$R" | head -1; }
  words=$(val XenosGPUSubmitWords); key=$(val XenosGPURing64K); base=$(val XenosGPUHeapBase); hsize=$(val XenosGPUHeapSize)
  rbase=$(reg 0700); rcntl=$(reg 0704)
  field=$([ -n "$rcntl" ] && echo $(( rcntl & 0x3f )) || echo none)
  want=$([ -n "$base" ] && [ "$base" != absent ] && printf '0x%08x' $(( base + RINGOFF )) || echo none)
  crit "P1 XenosGPUSubmitWords $WORDS by the registry ($words; gs1-submit: $(sed -n 's/^XenosGPUSubmitWords = //p' "$R" | head -1))" "[ '$words' = $WORDS ] && has '^XenosGPUSubmitWords = $WORDS\$'"
  crit "P1 XenosGPURing64K $KEY ($key)" "[ '$key' = $KEY ]"
  crit "P1 the ring's register CP_RB_CNTL: size field $FIELD ($rcntl, field $field)" "[ '$field' = $FIELD ]"
  crit "P1 the ring's register CP_RB_BASE = the heap base + $(printf 0x%x $RINGOFF) ($rbase; heap $base, $hsize bytes; expected $want)" "[ -n '$rbase' ] && [ '$want' != none ] && [ \$(( $rbase )) = \$(( $want )) ] && [ \$(( $rbase & 0xffff )) = 0 ]"
  f1=$(sed -n 's/^status: GPU running, \([0-9]*\) frames, fence \([0-9]*\) completed (0x00000000)$/\1/p' "$R" | head -1)
  f2=$(sed -n 's/^status: GPU running, \([0-9]*\) frames, fence \([0-9]*\) completed (0x00000000)$/\1/p' "$R" | sed -n 2p)
  crit "P1 the command processor runs: GPU running, frames counted in 2 s ($f1 -> $f2)" "[ -n '$f1' ] && [ -n '$f2' ] && [ $f2 -gt $f1 ]"
  crit "P1 no 'command processor FAIL' and no 'XenosGPURing64K refused' line (log or dmesg)" "! has 'command processor FAIL' && ! has 'XenosGPURing64K refused'"
  # The lines by P1's letter: shown only if they reached system.log or the kernel's buffer.
  pass=$(grep -c '^log: XenosGPU: command processor PASS\|^dmesg: XenosGPU: command processor PASS' "$R")
  if [ "$KIND" = xr64 ]; then
    ringline=$(grep -m1 -o "ring: 65536 bytes at 0x[0-9a-f]* (XenosGPURing64K)" "$R")
  else
    ringline=$(grep -m1 -o "ring: .*" "$R")
  fi
  subline=$(grep -m1 -o "command submission: up to [0-9]* words (display state [0-9]* ring words)" "$R")
  echo "lines: command processor PASS $pass; ring: ${ringline:-not in the log}; submission: ${subline:-not in the log}" | tee -a "$R"
  if [ "$KIND" = xr64 ]; then
    if [ -n "$ringline" ] && [ -n "$subline" ]; then
      crit "P1 by the lines: '$ringline' at the heap base + 0x10000, '$subline'" "echo '$ringline' | grep -q 'at $want (' && echo '$subline' | grep -q 'up to 15360 words (display state 165 ring words)'"
    else echo "NOT SHOWN P1 by the lines: the kept lines did not reach system.log or dmesg (the registers and the registry above stand)" | tee -a "$R"; fi
  else
    crit "P8 no 'ring:' start line" "[ -z '$ringline' ]"
    [ -n "$subline" ] && crit "P8 by the line: '$subline'" "echo '$subline' | grep -q 'up to 7680 words'"
  fi
elif [ "$step" = sizes ]; then
  crit "P2 gs1-submit --sizes $SIZES 1000: exit 0, PASS, no watchdog" "has '^== sizes: exit 0\$' && has '^gs1-submit: PASS\$' && ! has '^WATCHDOG'"
  for w in ${SIZES//,/ }; do
    crit "P2 $w words: 1000 of 1000 accepted, 1000 completed within 100 ms, lost 0" "has '^ *$w words: 1000 of 1000 accepted, 1000 completed within 100 ms, lost 0\$'"
    if [ $w -ge 4096 ]; then
      med=$(awk -v w=$w '$1 == w && $2 == "words:" {f = 1; next} f && /the submit call, us:/ {print $8; exit}' "$R")
      per=$(awk -v m=${med:-0} -v w=$w 'BEGIN {printf "%.3f", m / w}')
      crit "P3 $w words: the submit call's median $med us = $per us a word (0.36 to 0.40)" "awk -v p=$per 'BEGIN {exit !(p >= 0.36 && p <= 0.40)}'"
    fi
  done
  crit "P2 sizes: no 'refused a batch', no 'ring room', no 'wrote ... ring words', no stall or hang line in its window" "has '^== sizes: refused 0, ring room 0, wrote 0, stall 0, hang 0\$'"
else
  crit "P2 $((WORDS + 1)) words straight to the kernel: 0xe00002c2, LastRefusal 0/0/0" "has '^PASS 5: $((WORDS + 1)) words: 0xe00002c2 (kIOReturnBadArgument 0xe00002c2), LastRefusal 0/0/0x00000000 (0/0/0)\$'"
  crit "P2 one NOP after it completes, Status lost 0" "has '^PASS 5c: one NOP afterwards: 0x00000000, completed yes; Status lost 0\$' && has '^gs1-submit: PASS\$'"
  crit "P2 no 'refused a batch' line (the refusal comes before the check), no ring room, stall or hang line" "has '^== over: refused 0, ring room 0, wrote 0, stall 0, hang 0\$'"
fi
echo "r64 $step ($KIND): $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
