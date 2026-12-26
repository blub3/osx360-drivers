#!/bin/bash
# fs1-run.sh --dry | STEP   (2026-12-15, gpusys): one step of the full-screen test's sitting (docs/gpusys-fullscreen-test-plan.md,
# the queue row), on the boot of the test entry, under gpusys's claim (the script checks it and claims nothing itself).
# STEP: boot | short | compare | kill | stall | long | copy | scaled | end. The steps the owner watches (short, kill, stall, long) are
# announced through the lead first, then started 5 s later by hand; this script does not wait for anyone.
#   boot     the boot's XenosGPU (0.0.6d3), fs-test copied from the G5 to /tmp/osx360-gpusys-fs1 (MD5), fs-test --property
#            (both keys true), WindowServer's PID kept, health
#   short    sudo fs-test short (600 frames);  compare: sudo fs-test compare (600 frames);  kill: sudo fs-test kill (10 rounds)
#   stall    sudo fs-test stall;  long: sudo fs-test long 600
#   copy     (fs3) sudo fs-test copy (300 frames the CPU draws, the GPU copies);  scaled: sudo fs-test scaled (960 x 540)
# fs3 (ft3): FS1_VERSION=0.0.6d5 FS1_TOOL=980c12682dddf1693853ce09aafc7fa1 FS1_TOOLPATH=fs3/fs-test.
# fs5 (ft5, row 176): FS1_VERSION=0.0.6d7 FS1_TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d FS1_TOOLPATH=fs4/fs-test (fs5-steps.sh sets them).
#   wait     (fs5) sudo env FS_TEST_WAIT=1 fs-test short: fs-test waits for each frame's fence itself (xenos_wait), the
#            0.0.6d7 fence sleep; fs-test's process state must never be U (uninterruptible) in the step's samples
#   nouser   (fs6) fs-test user 30 as the uid nobody (sudo -u nobody), which has no console session: 0.0.6d8 refuses the
#            attach (0xe00002e2) and logs "full screen attach refused ... not the console's user now"; nothing attached
#   counters (fs6) after the next row on this boot (gpu's play row): the XenosGPUDrain* and XenosGPUFullScreen* numbers
#            by fs-props (FS1_PROPS, FS1_PROPSPATH; Tiger's ioreg cannot reach XenosGPU's properties), copied to its
#            own folder and removed after; the refusal, drain and attach lines since the boot step (its offset kept on
#            the host); health
#   FS1_DRAIN=1 (fs6-steps.sh): every attach step also needs a drain line for each off line (0.0.6d8)
#   end      health, WindowServer's PID against the boot's, the kernel's stall and hang lines of this boot; (fs5) the
#            full-screen attaches and offs since the boot step (nothing left attached), the keys (fs-test --property),
#            then the folder removed
# Each step: the program under a time limit, system.log's XenosGPU lines of the step, its criteria PASS or FAIL.
# Results in gpu-work/gpusys-fs1/STEP.txt (never committed). Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH.
set -u
step=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-fs1}
HEALTH=${FS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-fs1
TOOL=${FS1_TOOL:-4d021f8559be2cd6ceb06177e819402d}  # fs-test: ft1 4d021f85 (fs1/fs-test); ft3 980c1268 (fs3/fs-test)
TOOLPATH=${FS1_TOOLPATH:-fs1/fs-test}
VERSION=${FS1_VERSION:-0.0.6d3}           # XenosGPU of the test entry: ft1 0.0.6d3, ft2 0.0.6d4 (the signed-time fix)
case $step in
  --dry)
    echo "DRY: every step: desk status (stop on quiet=yes by another), 'desk.sh check gpusys' (stop unless gpusys holds it)"
    echo "DRY: boot: kextstat (XenosGPU $VERSION), copy g5:~/osx360-build/gpusys/$TOOLPATH ($TOOL) to xbox:$D, fs-test --property"
    echo "DRY:   (exit 0: XenosGPUFullScreenTest and XenosGPUScreenTest true), WindowServer's PID to $OUT/ws-pid.txt, health"
    echo "DRY: short 120 s, compare 120 s, kill 240 s, stall 60 s, long 700 s, copy/scaled/memcpy/memcpyh 240 s, again 120 s:"
    echo "DRY:   'sudo ./fs-test MODE' in $D under that limit; user 120 s: './fs-test user 300' as the login user (no sudo),"
    echo "DRY:   system.log's XenosGPU lines of the step, WindowServer's PID before and after, the step's criteria"
    echo "DRY: wait 120 s: 'sudo env FS_TEST_WAIT=1 ./fs-test short' (the fence sleep), fs-test never in U"
    echo "DRY: nouser 60 s: 'sudo -u nobody ./fs-test user 30': refused at the attach (0xe00002e2), the kernel's refusal line"
    echo "DRY: counters: g5:~/osx360-build/gpusys/${FS1_PROPSPATH:-fs6tool/fs-props} (${FS1_PROPS:-?}) to xbox:/tmp/osx360-gpusys-fs6cnt, its six"
    echo "DRY:   numbers (XenosGPUDrain*, XenosGPUFullScreen*), the folder removed; system.log since the boot step's offset"
    echo "DRY:   ($OUT/log-offset.txt): refusal, drain and attach lines; health (FS1_DRAIN=${FS1_DRAIN:-0})"
    echo "DRY: end: health, WindowServer's PID against the boot's, stall and hang lines of this boot, attaches = offs since"
    echo "DRY:   the boot step, the keys (fs-test --property), $D removed; results in $OUT"
    exit 0;;
  boot|short|compare|kill|stall|long|copy|scaled|memcpy|memcpyh|again|user|wait|nouser|counters|end) ;;
  *) echo "usage: fs1-run.sh --dry | boot | short | compare | kill | stall | long | copy | scaled | memcpy | memcpyh | again |"\
          "user | wait | nouser | counters | end"; exit 2;;
esac
st=$("$DESK" status 2>&1)
"$DESK" check gpusys > /dev/null 2>&1 || { echo "FS1 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/$step.txt
fail=0
crit() { local label=$1; if eval "$2"; then echo "PASS $label" | tee -a "$R"; else echo "FAIL $label" | tee -a "$R"; fail=1; fi; }
echo "== fs1 $step, host $(date '+%Y-%m-%d %H:%M:%S')" > "$R"

if [ "$step" = boot ] || [ "$step" = end ]; then
  { printf 'D=%s\nSTEP=%s\n' "$D" "$step"; cat <<'EOT'
echo "uptime: $(uptime)"
echo "boot: $(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')"
kextstat | awk '/fish.goldfish64.osx360.Xenos/ {print "kext: " $6 " " $7}'
echo "WindowServer: $(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')"
echo "stall or hang lines in system.log (all boots it holds): $(grep -c -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang' /var/log/system.log)"
if [ "$STEP" = boot ]; then
  sudo rm -rf "$D" && mkdir "$D" && echo "folder: $D" && wc -c < /var/log/system.log | tr -d ' ' > "$D/log-offset"
  echo "log offset: $(cat "$D/log-offset")"
fi
if [ "$STEP" = end ]; then                # fs5: what the next row finds on this boot
  off=$(cat "$D/log-offset" 2>/dev/null || echo 0); now=$(wc -c < /var/log/system.log | tr -d ' ')
  if [ -s "$D/log-offset" ] && [ "$now" -ge "$off" ]; then
    tail -c +$((off + 1)) /var/log/system.log > "$D/since-boot.log"
    echo "since the boot step: attached $(grep -c 'full screen test attached' "$D/since-boot.log"), off $(grep -c 'full screen test off (.*): [0-9]* presents,' "$D/since-boot.log")"   # fullScreenOff's line: one per attach
  else
    echo "since the boot step: NOT KNOWN (no offset or the log rotated)"
  fi
  (cd "$D" && ./fs-test --property; echo "fs-test --property: exit $?")
  cd / && sudo rm -rf "$D" && [ ! -e "$D" ] && echo "folder removed: $D"
fi
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1 || { echo "FS1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
  if [ "$step" = boot ]; then
    $S g5 "cat ~/osx360-build/gpusys/$TOOLPATH" < /dev/null | $S xbox "cat > $D/fs-test" || { echo "FS1 STOP: copy failed"; exit 1; }
    $S xbox "cd $D && chmod 755 fs-test && echo \"tool: \$(md5 -q fs-test)\" && ./fs-test --property; echo \"fs-test --property: exit \$?\"" \
      < /dev/null >> "$R" 2>&1
    awk '/^WindowServer: / {print $2}' "$R" > "$OUT/ws-pid.txt"
    sed -n 's/^log offset: \([0-9]*\)$/\1/p' "$R" > "$OUT/log-offset.txt"     # fs6: for the step counters
  fi
  bash "$HEALTH" "$OUT/health-$step.txt" > "$OUT/health-$step.out" 2>&1
  grep -e 'HEALTH' -e 'crash logs' "$OUT/health-$step.out" "$OUT/health-$step.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
  cat "$R"
  crit "XenosGPU $VERSION"   "grep -q '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)' $R"
  crit "health"             "grep -q 'HEALTH PASS' $R"
  if [ "$step" = boot ]; then
    crit "fs-test copied"   "grep -q 'tool: $TOOL' $R"
    crit "both keys true"   "grep -q 'fs-test --property: exit 0' $R"
  else
    crit "WindowServer as at the boot ($(cat "$OUT/ws-pid.txt" 2>/dev/null))" \
         "[ -s $OUT/ws-pid.txt ] && grep -q \"^WindowServer: \$(cat $OUT/ws-pid.txt)\$\" $R"
    # fs5: the hand-over to the next row on this boot (gpu's play row): nothing attached, the keys as the archive has them.
    crit "nothing left attached (attaches = offs since the boot step)" \
         "grep -q '^since the boot step: attached [0-9]*, off [0-9]*$' $R && [ \"\$(sed -n 's/^since the boot step: attached \([0-9]*\), off \([0-9]*\)$/\1/p' $R)\" = \"\$(sed -n 's/^since the boot step: attached \([0-9]*\), off \([0-9]*\)$/\2/p' $R)\" ]"
    crit "the keys: XenosGPUFullScreenTest and XenosGPUScreenTest true" "grep -q 'fs-test --property: exit 0' $R"
    crit "the folder removed"  "grep -q '^folder removed: ' $R"
  fi
  echo "fs1 $step: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
  exit $fail
fi

# fs6: the counters and the refusal log, after the next row on this boot. Reads only; nothing of $D is needed.
if [ "$step" = counters ]; then
  C=/tmp/osx360-gpusys-fs6cnt
  PROPS=${FS1_PROPS:-}; PROPSPATH=${FS1_PROPSPATH:-fs6tool/fs-props}
  $S xbox "rm -rf $C && mkdir $C" < /dev/null || { echo "FS1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
  $S g5 "cat ~/osx360-build/gpusys/$PROPSPATH" < /dev/null | $S xbox "cat > $C/fs-props" || { echo "FS1 STOP: copy failed"; exit 1; }
  { printf 'OFF=%s\nC=%s\n' "$(cat "$OUT/log-offset.txt" 2>/dev/null)" "$C"; cat <<'EOT'
L=/var/log/system.log; T=$C/since-boot.log
echo "uptime: $(uptime)"
kextstat | awk '/fish.goldfish64.osx360.Xenos/ {print "kext: " $6 " " $7}'
echo "WindowServer: $(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')"
chmod 755 $C/fs-props && echo "props tool: $(md5 -q $C/fs-props)"
$C/fs-props XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals; echo "fs-props: exit $?"
now=$(wc -c < $L | tr -d ' ')
if [ -n "$OFF" ] && [ "$now" -ge "$OFF" ]; then
  tail -c +$((OFF + 1)) $L | grep 'XenosGPU' > $T
  echo "since the boot step: attached $(grep -c 'full screen test attached' $T), off $(grep -c 'full screen test off (.*): [0-9]* presents,' $T), drain $(grep -c 'full screen test drain (attach' $T), refusal lines $(grep -c 'full screen test refusal' $T), attach refused $(grep -c 'full screen attach refused' $T), stall $(grep -c 'stall after' $T), hang $(grep -c 'GPU hang' $T)"
  echo "== the lines"
  grep -e 'full screen test refusal' -e 'full screen test drain' -e 'full screen attach refused' -e 'full screen attach by' -e 'full screen test off (.*): [0-9]* presents,' $T | sed 's/^.*kernel\[0\]: //'
  echo "== end of the lines"
else
  echo "since the boot step: NOT KNOWN (no offset or the log rotated)"
fi
cd / && rm -rf "$C" && [ ! -e "$C" ] && echo "folder removed: $C"
EOT
  } | $S xbox 'bash -s' >> "$R" 2>&1 || { echo "FS1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
  bash "$HEALTH" "$OUT/health-$step.txt" > "$OUT/health-$step.out" 2>&1
  grep -e 'HEALTH' -e 'crash logs' "$OUT/health-$step.out" "$OUT/health-$step.txt" 2>/dev/null | sed 's/^[^:]*://' | sort -u >> "$R"
  cat "$R"
  since() { sed -n 's/^since the boot step: .*'"$1"' \([0-9]*\).*/\1/p' "$R" | head -1; }
  crit "XenosGPU $VERSION"   "grep -q '^kext: fish.goldfish64.osx360.XenosGPU ($VERSION)' $R"
  crit "health"             "grep -q 'HEALTH PASS' $R"
  crit "fs-props copied ($PROPS)" "[ -n '$PROPS' ] && grep -q '^props tool: $PROPS\$' $R && grep -q '^fs-props: exit 0' $R"
  crit "the six numbers in the registry" "[ \$(grep -c '^counter: XenosGPU[A-Za-z]* [0-9][0-9]*\$' $R) = 6 ]"
  crit "the folder removed" "grep -q '^folder removed: ' $R"
  crit "the log since the boot step read" "grep -q '^since the boot step: attached [0-9]*, ' $R"
  crit "a drain line for each off line"  "[ -n '$(since drain)' ] && [ '$(since drain)' = '$(since off)' ]"
  crit "no stall or hang line"           "[ '$(since stall)' = 0 ] && [ '$(since hang)' = 0 ]"
  echo "counters (recorded, not judged): $(sed -n 's/^counter: //p' "$R" | tr '\n' ',' | sed 's/,$//; s/,/, /g')" | tee -a "$R"
  echo "fs1 $step: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
  exit $fail
fi

RUNAS=sudo
case $step in
  short) args="short"; limit=120;;
  memcpy) args="memcpy 300 1920"; limit=240;;   # fs4: drawn in ordinary memory, one memcpy into the source, the GPU copies
  memcpyh) args="memcpy 300 960"; limit=240;;   # fs4: the same at 960 x 540, stretched
  again) args="again 300"; limit=120;;          # fs4: frames, the watchdog's end, the same client attaches again
  user) args="user 300"; limit=120; RUNAS=;;    # fs4: as the login user (XenosGPUFullScreenUser)
  wait) args="short"; limit=120; RUNAS="sudo env FS_TEST_WAIT=1";;   # fs5: the fence sleep of 0.0.6d7
  nouser) args="user 30"; limit=60; RUNAS="sudo -u nobody";;          # fs6: no console session: refused (0.0.6d8)
  copy) args="copy"; limit=240;;          # fs3: the CPU draws, the GPU copies (fs-test 980c1268 on)
  scaled) args="scaled"; limit=240;;
  compare) args="compare"; limit=120;;
  kill) args="kill"; limit=240;;
  stall) args="stall"; limit=60;;
  long) args="long 600"; limit=700;;
esac
{ printf 'D=%s\nARGS="%s"\nLIMIT=%s\nMODE=%s\nRUNAS="%s"\n' "$D" "$args" "$limit" "$step" "$RUNAS"; cat <<'EOT'
cd "$D" || { echo "REMOTE STOP: no $D (run the step boot first)"; exit 1; }
L=/var/log/system.log
off=$(wc -c < $L | tr -d ' ')
ws0=$(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')
t0=$(date +%s)
$RUNAS ./fs-test $ARGS > $MODE.out 2>&1 &
p=$!
( sleep $LIMIT; sudo kill $p 2>/dev/null && echo "TIME LIMIT: fs-test killed after $LIMIT s" >> $MODE.out ) > /dev/null 2>&1 &
w=$!
# fs3: fs-test's process states every second (ps's first letter: U uninterruptible, the stall logger's UWAIT; S, R, ...).
( while ps -p $p > /dev/null 2>&1; do ps -axco stat,command | awk '$2 == "fs-test" {print substr($1, 1, 1)}'; sleep 1; done ) \
  > $MODE.ps 2>/dev/null &
q=$!
wait $p; e=$?
kill $w $q 2>/dev/null; wait $w $q 2>/dev/null
t1=$(date +%s)
sleep 3                                   # the kernel's lines reach system.log through syslogd
now=$(wc -c < $L | tr -d ' ')
if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > $MODE.log; else echo "LOG ROTATED" > $MODE.log; fi
ws1=$(ps -axc -o pid,command | awk '$2 == "WindowServer" {print $1}')
echo "== $MODE: exit $e, $((t1 - t0)) s, WindowServer $ws0 -> $ws1"
cat $MODE.out
echo "== kernel lines"
grep -e 'full screen test' -e 'full screen attach by' -e 'full screen attach refused' -e 'stall after' -e 'GPU hang' -e 'refused a batch' -e 'display restored' $MODE.log | sed 's/^.*kernel\[0\]: //'
echo "== process states of fs-test, one a second: $(sort $MODE.ps | uniq -c | awk '{printf "%s %s, ", $2, $1}')samples $(wc -l < $MODE.ps | tr -d ' ')"
echo "== counts: attached $(grep -c 'full screen test attached' $MODE.log), ends $(grep -c 'full screen test ends' $MODE.log), off $(grep -c 'full screen test off' $MODE.log), watchdog $(grep -c 'full screen test: no present for' $MODE.log), stall $(grep -c 'stall after' $MODE.log), hang $(grep -c 'GPU hang' $MODE.log), refused $(grep -c 'refused a batch' $MODE.log), drain $(grep -c 'full screen test drain (attach' $MODE.log), refusal lines $(grep -c 'full screen test refusal' $MODE.log)"
EOT
} | $S xbox 'bash -s' >> "$R" 2>&1 || { echo "FS1 STOP: no answer from the Xbox" | tee -a "$R"; exit 1; }
cat "$R"
count() { sed -n 's/^== counts: .*'"$1"' \([0-9]*\).*/\1/p' "$R" | head -1; }
# The display's flips of the last full-screen attach (flipOff's line: "N flips, L late, F failed"), summed over the step.
flips=$(awk '/full screen test off .* flips, .* late, .* failed/ {for (i = 1; i <= NF; i++) {if ($(i+1) == "flips,") f += $i; if ($(i+1) == "late,") l += $i; if ($(i+1) == "failed,") x += $i}} END {print f + 0, l + 0, x + 0}' "$R")
set -- $flips; nflips=$1; nlate=$2; nfailed=$3
echo "display flips $nflips, late $nlate, failed $nfailed" | tee -a "$R"
ws=$(sed -n 's/^== .*WindowServer \([0-9]*\) -> \([0-9]*\)$/\1 \2/p' "$R")
fsmode=${args%% *}                            # memcpyh runs fs-test's mode memcpy
if [ "$step" = nouser ]; then                 # fs6: the uid nobody, no console session (0.0.6d8)
  crit "fs-test user as nobody: refused at the attach (0xe00002e2)" "grep -q '^attach 0xe00002e2' $R && grep -q '^fs-test user: FAIL' $R"
  crit "the kernel: refused, its user not on the console" "grep -q \"full screen attach refused for pid [0-9]*: not root, and its user is not the console's user now\" $R"
  crit "nothing attached"    "[ '$(count attached)' = 0 ] && [ '$(count off)' = 0 ]"
  crit "no stall or hang line" "[ '$(count stall)' = 0 ] && [ '$(count hang)' = 0 ]"
  crit "WindowServer the same ($ws)" "set -- $ws; [ \$# = 2 ] && [ \$1 = \$2 ] && [ \"\$1\" = \"\$(cat $OUT/ws-pid.txt 2>/dev/null)\" ]"
  echo "fs1 $step: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
  exit $fail
fi
crit "fs-test $fsmode: PASS"   "grep -q '^fs-test $fsmode: PASS' $R"
# stall: exactly one refusal is expected, the child's frame into the desktop's buffer after the watchdog (fs-test checks
# its 0xe00002c2; row 173, 12-15 17:44). Every other step: none.
refusals=0; [ "$step" = stall ] && refusals=1
crit "no stall or hang line, $refusals refusal(s)" "[ '$(count stall)' = 0 ] && [ '$(count hang)' = 0 ] && [ '$(count refused)' = $refusals ]"
crit "WindowServer the same ($ws)" "set -- $ws; [ \$# = 2 ] && [ \$1 = \$2 ] && [ \"\$1\" = \"\$(cat $OUT/ws-pid.txt 2>/dev/null)\" ]"
crit "display: 0 failed flips"  "[ $nfailed = 0 ]"
# fs3: the way back always by the desktop's present and a flip, never forced (row 173's stall was forced: b30288e).
crit "the way back not forced"  "! grep -q 'the way back took too long' $R"
if [ "$step" != stall ]; then                 # stall: two or three flips in all, recorded only
  crit "display: late at most 5 % of the flips" "[ $nflips -gt 0 ] && [ \$(( nlate * 20 )) -le $nflips ]"
fi
case $step in
  short|compare|long|copy|scaled|memcpy|memcpyh|user|wait)
    crit "one attach, one end by detach, one off" "[ '$(count attached)' = 1 ] && [ '$(count ends)' = 1 ] && [ '$(count off)' -ge 1 ] && grep -q 'ends (detached by its client)' $R";;
  kill)
    crit "10 attaches, 10 ends by close" "[ '$(count attached)' = 10 ] && [ \$(grep -c 'ends (its client closed)' $R) = 10 ]";;
  stall)
    crit "one watchdog line, one end by the watchdog" "[ '$(count watchdog)' = 1 ] && [ '$(count attached)' = 1 ] && grep -q 'ends (the watchdog)' $R"
    # fs3 (row 175 P2): the planned way back, in numbers.
    back=$(sed -n 's/.*the desktop back after \([0-9]*\)\.[0-9]* ms (the watchdog.*/\1/p' "$R" | head -1)
    fired=$(sed -n 's/.*full screen test: no present for \([0-9]*\) ms.*/\1/p' "$R" | head -1)
    steps=$(sed -n 's/.*full screen test off (.*): .* \([0-9]*\) steps back;.*/\1/p' "$R" | head -1)
    echo "stall: the desktop back after ${back:-?} ms, the watchdog at ${fired:-?} ms, ${steps:-?} steps back" | tee -a "$R"
    crit "row 175: the desktop back 2950 to 3100 ms"  "[ -n '$back' ] && [ '${back:-0}' -ge 2950 ] && [ '${back:-0}' -le 3100 ]"
    crit "row 175: the watchdog at 3000 to 3020 ms"   "[ -n '$fired' ] && [ '${fired:-0}' -ge 3000 ] && [ '${fired:-0}' -le 3020 ]"
    crit "row 175: 1 or 2 steps back"                 "[ '${steps:-0}' = 1 ] || [ '${steps:-0}' = 2 ]";;
  again)
    # fs4: the first attach ends by the watchdog (the planned way back), the second by the detach.
    crit "two attaches, one end by the watchdog, one by detach" "[ '$(count attached)' = 2 ] && [ '$(count watchdog)' = 1 ] && [ \$(grep -c 'ends (the watchdog)' $R) = 1 ] && [ \$(grep -c 'ends (detached by its client)' $R) = 1 ]"
    fired=$(sed -n 's/.*full screen test: no present for \([0-9]*\) ms.*/\1/p' "$R" | head -1)
    steps=$(sed -n 's/.*full screen test off (the watchdog): .* \([0-9]*\) steps back;.*/\1/p' "$R" | head -1)
    echo "again: the watchdog at ${fired:-?} ms, ${steps:-?} steps back" | tee -a "$R"
    crit "the watchdog at 3000 to 3020 ms, 1 or 2 steps back" "[ -n '$fired' ] && [ '${fired:-0}' -ge 3000 ] && [ '${fired:-0}' -le 3020 ] && { [ '${steps:-0}' = 1 ] || [ '${steps:-0}' = 2 ]; }";;
esac
if [ "${FS1_DRAIN:-0}" = 1 ]; then             # fs6: 0.0.6d8 writes a drain line after each off line of an attach
  crit "0.0.6d8: a drain line for each attach's off" "[ '$(count drain)' -ge 1 ] && [ '$(count drain)' = \$(grep -c 'full screen test off (.*): [0-9]* presents,' $R) ]"
  echo "$step: the attach's drain and refusals (recorded, not judged): $(grep 'full screen test drain (attach' $R | sed 's/.*full screen test drain //' | tr '\n' ' ')" | tee -a "$R"
fi
if [ "$step" = wait ]; then                    # fs5: 0.0.6d7's fence sleep is interruptible
  states=$(sed -n 's/^== process states of fs-test, one a second: \(.*\)samples \([0-9]*\)$/\1|\2/p' "$R" | head -1)
  echo "wait: fs-test's states ${states%|*}of ${states#*|} samples" | tee -a "$R"
  crit "fs-test never in U (0.0.6d7's fence sleep)" "[ -n '$states' ] && [ '${states#*|}' -gt 0 ] && ! echo '${states%|*}' | grep -q '\(^\|, \)U '"
fi
if [ "$step" = user ]; then
  crit "the kernel: the attach by a console user's process" "grep -q \"full screen attach by a console user's process (pid [0-9]*, XenosGPUFullScreenUser): 0x00000000\" $R"
fi
if [ "$step" = copy ] || [ "$step" = scaled ] || [ "$step" = memcpy ] || [ "$step" = memcpyh ]; then
  # fs3 (row 175 P4): the decision's numbers, recorded; the 30 fps rule: at least 30 a second and the CPU at most 8 ms.
  fps=$(sed -n "s/^$fsmode: [0-9]* frames in [0-9.]* s (\([0-9.]*\) a second).*/\1/p" "$R" | head -1)
  fmed=$(sed -n "s/^$fsmode: frame ms: min [0-9.]*, median \([0-9.]*\),.*/\1/p" "$R" | head -1)
  cmed=$(sed -n "s/^$fsmode: the CPU's drawing ms (recorded, not judged): min [0-9.]*, median \([0-9.]*\),.*/\1/p" "$R" | head -1)
  mmed=$(sed -n "s/^$fsmode: the memcpy ms (recorded, not judged): min [0-9.]*, median \([0-9.]*\),.*/\1/p" "$R" | head -1)
  [ -n "$mmed" ] && echo "$step: the memcpy median $mmed ms of the CPU's $cmed ms ($(awk -v m="$mmed" 'BEGIN { printf "%.0f", 100 * m / 33.3 }') % of a 30 fps frame)" | tee -a "$R"
  share=$(awk -v c="${cmed:-0}" -v f="${fmed:-0}" 'BEGIN { if (f > 0) printf "%.0f", 100 * c / f; else print "?" }')
  rule=$(awk -v r="${fps:-0}" -v c="${cmed:-99}" 'BEGIN { print (r >= 30 && c <= 8) ? "meets" : "does not meet" }')
  echo "$step: ${fps:-?} frames a second, frame median ${fmed:-?} ms, the CPU's drawing median ${cmed:-?} ms (${share} % of the frame): $rule the 30 fps rule" | tee -a "$R"
fi
if [ "$step" = compare ]; then
  sed -n 's/^.*full screen test off (.*): .* presents,.*compared \([0-9]*\), \([0-9]*\) mixed, \([0-9]*\) stale.*/compare (recorded, not judged): compared \1, mixed \2, stale \3/p' "$R" | tee -a "$R"
fi
echo "fs1 $step: $([ $fail = 0 ] && echo PASS || echo FAIL)" | tee -a "$R"
exit $fail
