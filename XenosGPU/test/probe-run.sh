#!/bin/bash
# probe-run.sh --dry | --run   (2026-12-27, gpusys; the lead's job 3 of 03:29): what IOSleep(1) lasts on this machine, by
# sleep-probe (XenosGPU's fence wait for a fence that never comes), on the boot that runs. No restart, nothing loaded.
# --run only when the desk is free and no full-screen program runs. Its expectation follows XenosGPU's version:
#   0.0.5 (the default's) to 0.0.6d8: the limit counts IOSleep(1) calls, so a limit of N makes N sleeps: MEASURED.
#   0.0.6d9 to 0.0.6d11: the limit is counted by the time base (job 2's fix): each wait must last N ms: the fix TESTED.
# (0.0.6d11's run) The two clocks by waits that complete: sleep-probe --done 100 200 500 1000 (a child submits one NOP
#   after N ms while the parent waits for it). A timed-out wait answers with an error, which carries no output values,
#   so the kernel's elapsed time of the timed-out waits reads 0 (row 215 on r64): they cannot show it.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies sleep-probe (G5 fo11/tools/sleep-probe) and fs-props (G5 fs6tool/fs-props) to /tmp/osx360-gpusys-probe; removed after.
# - On the Xbox: uptime (the load), XenosGPU's version, the full-screen attaches before and after (fs-props; absent on
#   0.0.5), the stall and hang lines of system.log before and after, sleep-probe 1 10 100 1000 1000 1000 10000, then
#   sleep-probe --done 100 200 500 1000 (four one-word NOP submits, from child processes).
# - tools/host/xbox-health.sh after.
# Results in gpu-work/gpusys-probe (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
set -u
export LC_ALL=C                 # the host's awk prints numbers with a point
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-probe}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
C=/tmp/osx360-gpusys-probe
G5=osx360-build/gpusys
PROBE=464579fbab1a89f16c6489640c818fda; PROPS=6647c4a795e6243c706688a35a7853a6
LIMITS="1 10 100 1000 1000 1000 10000"
DONE="100 200 500 1000"

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/fo11/tools/sleep-probe ($PROBE) and g5:~/$G5/fs6tool/fs-props ($PROPS) to xbox:$C"
    echo "DRY: uptime, XenosGPU's version (0.0.5 to 0.0.6d8: measured; 0.0.6d9: the fix tested), fs-props and the log's stall/hang lines before and after"
    echo "DRY: sleep-probe $LIMITS (about 13 s if one sleep is 1 ms; the tool skips a wait that would pass 80 s)"
    echo "DRY: sleep-probe --done $DONE (about 2 s: four waits that complete, a child's one-word NOP each)"
    echo "DRY: health ($HEALTH); remove $C; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: probe-run.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "PROBE STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "PROBE STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/probe.txt
echo "== probe, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"
"$DESK" claim gpusys "probe: what IOSleep(1) lasts (sleep-probe: XenosGPU's fence wait for a fence that never comes, 1 to 10000 ms), then four waits that complete (a child's one-word NOP each); loads nothing, no full screen; about 2 min; the stall logger may show sleep-probe as UWAIT" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  "$DESK" release gpusys "probe done; nothing loaded or unloaded; no GPU client left open; $C removed" | tail -1
}
trap finish EXIT

$S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "PROBE STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
for f in fo11/tools/sleep-probe fs6tool/fs-props; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { echo "PROBE STOP: copy of $f failed" | tee -a "$R"; exit 1; }
done
{ printf 'C=%s\nLIMITS="%s"\nDONE="%s"\n' "$C" "$LIMITS" "$DONE"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 sleep-probe fs-props
echo "uptime: $(uptime)"
echo "tools: sleep-probe $(md5 -q sleep-probe) fs-props $(md5 -q fs-props)"
kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print "kext: " $6 " " $7}'
lines() { cat /var/log/system.log | grep -c -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang'; }
echo "stall or hang lines before: $(lines)"
./fs-props XenosGPUFullScreenAttaches | sed 's/^/before /'
./sleep-probe $LIMITS; echo "sleep-probe: exit $?"
./sleep-probe --done $DONE; echo "sleep-probe done: exit $?"
./fs-props XenosGPUFullScreenAttaches | sed 's/^/after /'
echo "stall or hang lines after: $(lines)"
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1 || { echo "PROBE STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1
grep -e 'HEALTH' -e 'crash logs' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
cat "$R"

fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
version=$(sed -n 's/^kext: fish.goldfish64.osx360.XenosGPU (\(.*\))$/\1/p' "$R" | head -1)
case $version in
  0.0.5|0.0.6d[1-8]) kind=count;;
  0.0.6d9|0.0.6d10|0.0.6d11) kind=time;;
  *) kind=unknown;;
esac
echo "XenosGPU ${version:-?}: $kind" | tee -a "$R"
crit "the tools copied" "grep -q '^tools: sleep-probe $PROBE fs-props $PROPS\$' $R"
crit "a known version (0.0.5 to 0.0.6d11)" "[ $kind != unknown ]"
# Seven waits, each answered kIOReturnTimeout; only the 10000 ms one may be skipped (the tool's 80 s guard: then one sleep
# lasted 8 ms or more, itself the answer).
crit "seven waits answered kIOReturnTimeout (the 10000 may be skipped)" "[ \$(grep -c '^probe [0-9]*: answer 0xe00002d6, ' $R) = \$(grep -c '^probe [0-9]*: answer ' $R) ] && [ \$(( \$(grep -c '^probe [0-9]*: answer ' $R) + \$(grep -c '^probe 10000: skipped' $R) )) = 7 ] && [ \$(grep -c '^probe [0-9]*: skipped' $R) = \$(grep -c '^probe 10000: skipped' $R) ] && grep -q '^sleep-probe: exit 0\$' $R"
# Both clocks saw the same wait: the kernel's time base / 50 against this process's clock, for the waits that completed
# (--done) and lasted 100 ms or more: 0.990 to 1.001 (0.9975 expected on l3t's 49.875 MHz; 1.000 if the time base were
# 50 MHz). Timed-out waits carry no kernel time (row 215).
crit "four waits completed, each child's NOP submitted (--done)" "[ \$(grep -c '^done [0-9]*: answer 0x00000000, .* child 0x00000000\$' $R) = 4 ] && grep -q '^sleep-probe done: exit 0\$' $R"
crit "the two clocks agree (completed waits of 100 ms and more)" "awk '/^done [0-9]*: answer 0x00000000,/ { k = \$6; p = \$9; if (p >= 100000) { m++; r = k / p; if (r < 0.990 || r > 1.001) bad++ } } END { exit !(m >= 3 && bad == 0) }' $R"
if [ $kind = time ]; then
  # 0.0.6d9: the wait ends by the time base, at N ms of it (N x 1.0025 ms here), plus at most one sleep.
  crit "0.0.6d9 on: each wait of 10 ms and more lasts N to N x 1.01 + 20 ms" "awk '/^probe [0-9]*: answer/ { n = \$2 + 0; p = \$9; if (n >= 10) { m++; if (p < n * 1000 || p > n * 1010 + 20000) bad++ } } END { exit !(m == 6 && bad == 0) }' $R"
fi
crit "no full-screen attach during it" "[ \"\$(sed -n 's/^before counter: XenosGPUFullScreenAttaches //p' $R)\" = \"\$(sed -n 's/^after counter: XenosGPUFullScreenAttaches //p' $R)\" ]"
crit "no new stall or hang line" "[ \"\$(sed -n 's/^stall or hang lines before: //p' $R)\" = \"\$(sed -n 's/^stall or hang lines after: //p' $R)\" ]"
crit "health" "grep -q 'HEALTH PASS' $R"
# The numbers (recorded): one IOSleep(1) on this machine (count kind), or the wait's length (time kind).
awk -v kind=$kind '/^probe [0-9]*: answer/ { n = $2 + 0; p = $9; printf "%s %s ms: %.0f us in all, %.2f us per ms of the limit\n", (kind == "count" ? "measured: IOSleep(1) x" : "the wait of"), n, p, p / n }' "$R" | tee -a "$R"
echo "probe: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
