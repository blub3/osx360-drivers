#!/bin/bash
# span-run.sh --dry | --run   (2026-12-27, gpusys; queue row 216, the lead's word of 05:31): fs-test span on the running
# boot of a full-screen test entry (ft6: XenosGPU 0.0.6d8). Whether EDRAM keeps its contents between two submissions of
# the full-screen client (fs-span.h). A user program only: nothing loaded or unloaded, no GUI stop, no restart.
# --run only when the desk is free (refuses if a claim says quiet=yes or the desk is not free).
# - Claims the desk for gpusys; releases at the end in every case, the folder removed.
# - Copies fs-test (G5 ~/osx360-build/gpusys/span-src/fs-test, its MD5 checked) to /tmp/osx360-gpusys-span on the Xbox;
#   fs-test --property must exit 0 (XenosGPUFullScreenTest and XenosGPUScreenTest true) and the screen surface be free.
# - sudo fs-test span 600 under a 120 s limit (row 176's watchdog: killed at the limit; the kernel's full-screen watchdog
#   brings the desktop back if it stops presenting); fs-test's process states once a second; system.log's XenosGPU lines
#   of the run; WindowServer's PID before and after; the stall and hang lines of this boot.
# - Health after (FS1_HEALTH, the frozen copy of row 176 by default); the row's criteria K1 to K6.
#   span-run.sh --judge FILE: the criteria again on a saved span.txt (host only; nothing on the Xbox).
# The kernel writes two "full screen test off" lines per attach: the display's (flipOff: "N flips, L late, F failed") and
# the test's (fullScreenOff: "N presents, ... compared C, M mixed, S stale"); K4 and K5 read the test's. (The run of
# 05:43 on 12-27 took the display's for K4 and counted both kinds for K5: a fault of this script, fixed after it.)
# Results in gpu-work/gpusys-span (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
set -u
export LC_ALL=C
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-span}
HEALTH=${FS1_HEALTH:-$top/gpu-work/gpusys-fs6-frozen/xbox-health.sh}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-span
TOOL=770f2c8de7fadec9652398e7639f62b0; TOOLPATH=span-src/fs-test
VERSION=0.0.6d8; FRAMES=600; LIMIT=120

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/osx360-build/gpusys/$TOOLPATH ($TOOL) to xbox:$D; fs-test --property exit 0, the surface free"
    echo "DRY: sudo ./fs-test span $FRAMES, killed at $LIMIT s; process states; system.log's XenosGPU lines; WindowServer's PID"
    echo "DRY: health ($HEALTH); K1 to K6 (queue row 216); remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  --judge)
    [ -f "${2:-}" ] || { echo "usage: span-run.sh --judge FILE"; exit 2; }
    mkdir -p "$OUT" || exit 1
    R=$OUT/span-judged.txt
    grep -v -e '^PASS ' -e '^FAIL ' -e '^recorded: ' -e '^span: fs-test says' -e '^span run: ' "$2" > "$R"
    echo "== judged again on the host $(date '+%Y-%m-%d %H:%M:%S') from $(basename "$2")" >> "$R";;
  *) echo "usage: span-run.sh --dry | --run | --judge FILE   (--run only when the desk is free)"; exit 2;;
esac
if [ "$mode" = --run ]; then
[ -f "$HEALTH" ] || { echo "SPAN STOP: no $HEALTH"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "SPAN STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "SPAN STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/span.txt
"$DESK" claim gpusys "row 216 span: fs-test span $FRAMES as a user program (one frame over two submissions; EDRAM kept?), about 2 min; loads nothing, no GUI stop; full-screen colour frames for about 15 s; health after" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "row 216 span done; nothing loaded or unloaded; $D removed; the running boot as before" | tail -1
}
trap finish EXIT
echo "== span-run, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "SPAN STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
$S g5 "cat ~/osx360-build/gpusys/$TOOLPATH" < /dev/null | $S xbox "cat > $D/fs-test" || { echo "SPAN STOP: copy failed" | tee -a "$R"; exit 1; }

{ printf 'D=%s\nFRAMES=%s\nLIMIT=%s\n' "$D" "$FRAMES" "$LIMIT"; cat <<'EOT'
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
chmod 755 fs-test
echo "tool: $(md5 -q fs-test)"
echo "uptime: $(uptime)"
kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print "kext: " $6 " " $7}'
echo "stall or hang lines in system.log before: $(grep -c -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang' /var/log/system.log)"
./fs-test --property; echo "fs-test --property: exit $?"
L=/var/log/system.log
off=$(wc -c < $L | tr -d ' ')
ws0=$(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')
t0=$(date +%s)
sudo ./fs-test span $FRAMES > span.out 2>&1 &
p=$!
( sleep $LIMIT; sudo kill $p 2>/dev/null && echo "TIME LIMIT: fs-test killed after $LIMIT s" >> span.out ) > /dev/null 2>&1 &
w=$!
( while ps -p $p > /dev/null 2>&1; do ps -axco stat,command | awk '$2 == "fs-test" {print substr($1, 1, 1)}'; sleep 1; done ) \
  > span.ps 2>/dev/null &
q=$!
wait $p; e=$?
kill $w $q 2>/dev/null; wait $w $q 2>/dev/null
t1=$(date +%s)
sleep 3                                   # the kernel's lines reach system.log through syslogd
now=$(wc -c < $L | tr -d ' ')
if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > span.log; else echo "LOG ROTATED" > span.log; fi
ws1=$(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')
echo "== span: exit $e, $((t1 - t0)) s, WindowServer $ws0 -> $ws1"
cat span.out
echo "== kernel lines"
grep -e 'full screen test' -e 'full screen attach' -e 'stall after' -e 'GPU hang' -e 'refused a batch' -e 'display restored' -e 'flips,' span.log | sed 's/^.*kernel\[0\]: //'
echo "== process states of fs-test, one a second: $(sort span.ps | uniq -c | awk '{printf "%s %s, ", $2, $1}')samples $(wc -l < span.ps | tr -d ' ')"
echo "== counts: attached $(grep -c 'full screen test attached' span.log), off $(grep -c 'full screen test off (' span.log), drain $(grep -c 'full screen test drain (attach' span.log), watchdog $(grep -c 'full screen test: no present for' span.log), forced $(grep -c 'the way back took too long' span.log), stall $(grep -c 'stall after' span.log), hang $(grep -c 'GPU hang' span.log), refused $(grep -c 'refused a batch' span.log), log lines $(wc -l < span.log | tr -d ' ')"
echo "stall or hang lines in system.log after: $(grep -c -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang' /var/log/system.log)"
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1 || echo "SPAN: the remote part's answer ended with an error" | tee -a "$R"
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
cat "$R"
fi

# The criteria (queue row 216).
fail=0
crit() { local label=$1 test=$2; if eval "$test"; then echo "PASS $label" | tee -a "$R"; else echo "FAIL $label" | tee -a "$R"; fail=1; fi; }
count() { sed -n 's/^== counts: .*'"$1"' \([0-9]*\).*/\1/p' "$R" | head -1; }
num() { sed -n "s/^span $1: \([0-9]*\) frames, \([0-9]*\) exact, \([0-9]*\) mismatched samples.*/\1 \2 \3/p" "$R" | head -1; }
off1=$(grep -m1 'full screen test off (.*): [0-9]* presents,' "$R")
testoff=$(grep -c 'full screen test off (.*): [0-9]* presents,' "$R"); dispoff=$(grep -c 'full screen test off (.*): [0-9]* flips, [0-9]* late, [0-9]* failed' "$R")
set -- $(num 'split (two submissions)'); sf=${1:-0} se=${2:-0} ss=${3:-x}
set -- $(num 'c1 (one submission, the control)'); c1f=${1:-0} c1e=${2:-0}
set -- $(num 'c2 (the left half overwritten between)'); c2f=${1:-0} c2e=${2:-0}
ws=$(sed -n 's/^== span: .*WindowServer \([0-9]*\) -> \([0-9]*\)$/\1 \2/p' "$R")
crit "setup: the tool $TOOL, XenosGPU $VERSION, fs-test --property exit 0" "grep -q '^tool: $TOOL' $R && grep -q '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)' $R && grep -q '^fs-test --property: exit 0' $R"
crit "K1 split: $FRAMES frames, $FRAMES exact, 0 mismatched points ($sf, $se, $ss)" "[ '$sf' = $FRAMES ] && [ '$se' = $FRAMES ] && [ '$ss' = 0 ]"
crit "K2 c1: a byte order found; 100 of 100 exact ($c1f, $c1e)" "grep -q '^span: the control.s first frame reads 0x[0-9a-f]* for 0x[0-9a-f]*: byte order [0-3]\$' $R && [ '$c1f' = 100 ] && [ '$c1e' = 100 ]"
crit "K3 c2: 100 of 100 exact, the overwrite seen ($c2f, $c2e)" "[ '$c2f' = 100 ] && [ '$c2e' = 100 ]"
crit "K4 the kernel's compare, attach 1: 700 presents, compared 700, mixed 0, stale 0" "echo '$off1' | grep -q ': 700 presents, .* compared 700, 0 mixed, 0 stale;'"
crit "K5 the run: 800 presented, nothing refused or failed, both detaches within 50 ms" "grep -q '^span: 800 frames presented of 800; refused 0, presents failed 0, wrong next buffer 0' $R && grep -q '^span: detach 1 0x00000000, .* detach 2 0x00000000, ' $R && grep -q '^span: the run complete; ' $R"
crit "K5 the kernel: 2 attached, 2 off (the test's; the display's $dispoff), 2 drain; no refusal, watchdog or forced way back" "[ '$(count attached)' = 2 ] && [ '$testoff' = 2 ] && [ '$(count drain)' = 2 ] && [ '$(count refused)' = 0 ] && [ '$(count watchdog)' = 0 ] && [ '$(count forced)' = 0 ] && ! grep -q '^TIME LIMIT' $R"
crit "K6 no stall or hang line" "[ '$(count stall)' = 0 ] && [ '$(count hang)' = 0 ]"
crit "K6 WindowServer the same ($ws)" "set -- $ws; [ \$# = 2 ] && [ \$1 = \$2 ]"
crit "K6 health" "grep -q 'HEALTH PASS' $R"
echo "recorded: $(grep -m1 '^span split (two submissions): ' "$R" | sed 's/.*frames with another submission between/frames with another submission between/')" | tee -a "$R"
grep -m1 '^span c2: frames whose' "$R" | sed 's/^/recorded: /' | tee -a "$R"
grep -m1 '^span: present ' "$R" | sed 's/^/recorded: /' | tee -a "$R"
k=$(sed -n 's/^span: the run .*; EDRAM kept between the two submissions: \(.*\)$/\1/p' "$R" | head -1)
echo "span: fs-test says EDRAM kept: ${k:-no answer}" | tee -a "$R"
echo "span run: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
