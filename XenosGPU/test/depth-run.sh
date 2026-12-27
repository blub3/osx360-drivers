#!/bin/bash
# depth-run.sh --dry | --run | --judge FILE   (2026-12-27, gpusys; queue row 221, the lead's word of 05:47; from
# span-run.sh): fs-test depth on the running boot of a full-screen test entry (ft6: XenosGPU 0.0.6d8). Whether EDRAM
# keeps its DEPTH between two submissions of the full-screen client (fs-depth.h; HiZ off). A user program only: nothing
# loaded or unloaded, no GUI stop, no restart. --run only when the desk is free (refuses if a claim says quiet=yes or the
# desk is not free).
# - Claims the desk for gpusys; releases at the end in every case, the folder removed.
# - Copies fs-test (G5 ~/osx360-build/gpusys/depth2-src/fs-test, its MD5 checked) to /tmp/osx360-gpusys-depth;
#   fs-test --property must exit 0.
# - sudo fs-test depth 600 under a 120 s limit (row 176's watchdog: killed at the limit; the kernel's full-screen watchdog
#   brings the desktop back if it stops presenting); fs-test's process states; system.log's XenosGPU lines of the run;
#   WindowServer's PID before and after; the stall and hang lines of this boot.
# - Health after (FS1_HEALTH, the frozen copy of row 176 by default); the row's criteria D1 to D5.
#   --judge FILE: the criteria again on a saved depth.txt (host only). K4 and K5 read the kernel's test line ("N
#   presents"), not the display's ("N flips, L late, F failed"): row 216's lesson.
# Results in gpu-work/gpusys-depth (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
set -u
export LC_ALL=C
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-depth}
HEALTH=${FS1_HEALTH:-$top/gpu-work/gpusys-fs6-frozen/xbox-health.sh}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-depth
TOOL=4f44b7d4a7479e3c13fb08e33141cb9c; TOOLPATH=depth2-src/fs-test
VERSION=0.0.6d8; FRAMES=600; LIMIT=120

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/osx360-build/gpusys/$TOOLPATH ($TOOL) to xbox:$D; fs-test --property exit 0, the surface free"
    echo "DRY: sudo ./fs-test depth $FRAMES, killed at $LIMIT s; process states; system.log's XenosGPU lines; WindowServer's PID"
    echo "DRY: health ($HEALTH); D1 to D5 (queue row 221); remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  --judge)
    [ -f "${2:-}" ] || { echo "usage: depth-run.sh --judge FILE"; exit 2; }
    mkdir -p "$OUT" || exit 1
    R=$OUT/depth-judged.txt
    grep -v -e '^PASS ' -e '^FAIL ' -e '^recorded: ' -e '^depth: fs-test says' -e '^depth run: ' "$2" > "$R"
    echo "== judged again on the host $(date '+%Y-%m-%d %H:%M:%S') from $(basename "$2")" >> "$R";;
  *) echo "usage: depth-run.sh --dry | --run | --judge FILE   (--run only when the desk is free)"; exit 2;;
esac
if [ "$mode" = --run ]; then
[ -f "$HEALTH" ] || { echo "DEPTH STOP: no $HEALTH"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DEPTH STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DEPTH STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/depth.txt
"$DESK" claim gpusys "row 221 depth: fs-test depth $FRAMES as a user program (depth over two submissions; EDRAM depth kept?), about 2 min; loads nothing, no GUI stop; full-screen colour frames for about 15 s; health after" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "row 221 depth done; nothing loaded or unloaded; $D removed; the running boot as before" | tail -1
}
trap finish EXIT
echo "== depth-run, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "DEPTH STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
$S g5 "cat ~/osx360-build/gpusys/$TOOLPATH" < /dev/null | $S xbox "cat > $D/fs-test" || { echo "DEPTH STOP: copy failed" | tee -a "$R"; exit 1; }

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
sudo ./fs-test depth $FRAMES > depth.out 2>&1 &
p=$!
( sleep $LIMIT; sudo kill $p 2>/dev/null && echo "TIME LIMIT: fs-test killed after $LIMIT s" >> depth.out ) > /dev/null 2>&1 &
w=$!
( while ps -p $p > /dev/null 2>&1; do ps -axco stat,command | awk '$2 == "fs-test" {print substr($1, 1, 1)}'; sleep 1; done ) \
  > depth.ps 2>/dev/null &
q=$!
wait $p; e=$?
kill $w $q 2>/dev/null; wait $w $q 2>/dev/null
t1=$(date +%s)
sleep 3                                   # the kernel's lines reach system.log through syslogd
now=$(wc -c < $L | tr -d ' ')
if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > depth.log; else echo "LOG ROTATED" > depth.log; fi
ws1=$(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')
echo "== depth: exit $e, $((t1 - t0)) s, WindowServer $ws0 -> $ws1"
cat depth.out
echo "== kernel lines"
grep -e 'full screen test' -e 'full screen attach' -e 'stall after' -e 'GPU hang' -e 'refused a batch' -e 'display restored' -e 'flips,' depth.log | sed 's/^.*kernel\[0\]: //'
echo "== process states of fs-test, one a second: $(sort depth.ps | uniq -c | awk '{printf "%s %s, ", $2, $1}')samples $(wc -l < depth.ps | tr -d ' ')"
echo "== counts: attached $(grep -c 'full screen test attached' depth.log), off $(grep -c 'full screen test off (' depth.log), drain $(grep -c 'full screen test drain (attach' depth.log), watchdog $(grep -c 'full screen test: no present for' depth.log), forced $(grep -c 'the way back took too long' depth.log), stall $(grep -c 'stall after' depth.log), hang $(grep -c 'GPU hang' depth.log), refused $(grep -c 'refused a batch' depth.log), log lines $(wc -l < depth.log | tr -d ' ')"
echo "stall or hang lines in system.log after: $(grep -c -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang' /var/log/system.log)"
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1 || echo "DEPTH: the remote part's answer ended with an error" | tee -a "$R"
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
cat "$R"
fi

# The criteria (queue row 221).
fail=0
crit() { local label=$1 test=$2; if eval "$test"; then echo "PASS $label" | tee -a "$R"; else echo "FAIL $label" | tee -a "$R"; fail=1; fi; }
count() { sed -n 's/^== counts: .*'"$1"' \([0-9]*\).*/\1/p' "$R" | head -1; }
num() { sed -n "s/^depth $1: \([0-9]*\) frames, \([0-9]*\) exact, \([0-9]*\) mismatched samples.*/\1 \2 \3/p" "$R" | head -1; }
off1=$(grep -m1 'full screen test off (.*): [0-9]* presents,' "$R")
drain1=$(grep -m1 'full screen test drain (attach' "$R")
testoff=$(grep -c 'full screen test off (.*): [0-9]* presents,' "$R"); dispoff=$(grep -c 'full screen test off (.*): [0-9]* flips, [0-9]* late, [0-9]* failed' "$R")
set -- $(num "split (two submissions, the near box's depth written)"); sf=${1:-0} se=${2:-0} ss=${3:-x}
set -- $(num 'd1 (one submission, the control)'); d1f=${1:-0} d1e=${2:-0}
set -- $(num "d2 (two submissions, the near box's depth not written)"); d2f=${1:-0} d2e=${2:-0}
ws=$(sed -n 's/^== depth: .*WindowServer \([0-9]*\) -> \([0-9]*\)$/\1 \2/p' "$R")
crit "setup: the tool $TOOL, XenosGPU $VERSION, fs-test --property exit 0" "grep -q '^tool: $TOOL' $R && grep -q '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)' $R && grep -q '^fs-test --property: exit 0' $R"
crit "D1 split: $FRAMES frames, $FRAMES exact, 0 mismatched points ($sf, $se, $ss)" "[ '$sf' = $FRAMES ] && [ '$se' = $FRAMES ] && [ '$ss' = 0 ]"
crit "D2 d1: a byte order found; 100 of 100 exact ($d1f, $d1e)" "grep -q '^depth: d1.s first frame reads 0x[0-9a-f]* at (0, 0) for 0x[0-9a-f]*: byte order [0-3]\$' $R && [ '$d1f' = 100 ] && [ '$d1e' = 100 ]"
crit "D3 d2: 100 of 100 exact, the far shape shown everywhere ($d2f, $d2e)" "[ '$d2f' = 100 ] && [ '$d2e' = 100 ]"
crit "D4 the run: 800 presented, nothing refused or failed, the detach within 50 ms" "grep -q '^depth: 800 frames presented of 800; refused 0, presents failed 0, wrong next buffer 0' $R && grep -q '^depth: detach 0x00000000, ' $R && grep -q '^depth: the run complete; ' $R"
crit "D4 the kernel: 1 attached, 1 test off line with 800 presents (the display's $dispoff), 1 drain with 1500 submits; no refusal, watchdog or forced way back" "[ '$(count attached)' = 1 ] && [ '$testoff' = 1 ] && echo '$off1' | grep -q ': 800 presents, ' && [ '$(count drain)' = 1 ] && echo '$drain1' | grep -q ': 1500 submits,' && [ '$(count refused)' = 0 ] && [ '$(count watchdog)' = 0 ] && [ '$(count forced)' = 0 ] && ! grep -q '^TIME LIMIT' $R"
crit "D5 no stall or hang line" "[ '$(count stall)' = 0 ] && [ '$(count hang)' = 0 ]"
crit "D5 WindowServer the same ($ws)" "set -- $ws; [ \$# = 2 ] && [ \$1 = \$2 ]"
crit "D5 health" "grep -q 'HEALTH PASS' $R"
echo "recorded: $(grep -m1 '^depth split (two submissions' "$R" | sed 's/.*frames with another submission between/frames with another submission between/')" | tee -a "$R"
grep -m1 '^depth split: frames whose box' "$R" | sed 's/^/recorded: /' | tee -a "$R"
grep -m1 '^depth: present ' "$R" | sed 's/^/recorded: /' | tee -a "$R"
k=$(sed -n "s/^depth: the run .*; EDRAM's depth kept between the two submissions: \(.*\)$/\1/p" "$R" | head -1)
echo "depth: fs-test says EDRAM's depth kept: ${k:-no answer}" | tee -a "$R"
echo "depth run: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
