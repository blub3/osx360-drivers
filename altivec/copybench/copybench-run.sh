#!/bin/bash
# copybench-run.sh: copybench on the G5 or on the Xbox, the same binary (built on the G5, md5 in CB_MD5).
#   copybench-run.sh g5 OUT_DIR     waits (up to G5_WAIT minutes, a look a minute) until the G5's 1-minute load is
#                                   at most 0.30 and no process other than the look's own uses more than 5 %;
#                                   then runs it once (one thread; at most 600 s) and fetches the output
#   copybench-run.sh xbox OUT_DIR   the altivec queue row: refuses unless the desk's holder is altivec with quiet=no;
#                                   no Quake, Chess, the second game or screen saver running (the second game's
#                                   process pattern comes from COPYBENCH_GAME_PAT, which must be set: the run sheet
#                                   or a local file outside git); the top 7 other processes at
#                                   most 10 % CPU; free + inactive pages at least 28,800; copies the binary to
#                                   /tmp/av-cb, runs it (at most 420 s), fetches the output, removes the folder,
#                                   then the health check without the GPU suite
#   dry run: copybench-dry.sh SCRATCH_DIR (a fake ssh that sends "xbox" to the G5)
# Adapted from altivec/bench/bench-run.sh (altivec/q3-bench), whose guards ran on 12-14 and 12-15.
# Run it from a frozen copy (cp to the output folder first): bash reads a script as it goes.
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
WHERE=${1:?usage: copybench-run.sh g5|xbox OUT_DIR}
OUT=${2:?usage: copybench-run.sh g5|xbox OUT_DIR}
SSH=${SSH:-ssh}
WD=${WD:-/tmp/av-cb}
COORD=${COORD:-$HOME/Documents/Development/osx360/coordination}
HOLDER_FILE=${HOLDER_FILE:-$COORD/xbox/HOLDER}
HEALTH=${HEALTH:-$here/../../tools/host/xbox-health.sh}
G5DIR=osx360-build/altivec/copybench
G5BIN=$G5DIR/copybench
CB_MD5=${CB_MD5:?set CB_MD5 to the md5 of the binary}
CB_ARGS=${CB_ARGS:--b 16}
G5_WAIT=${G5_WAIT:-120}
BIN=$OUT/copybench.ppc

mkdir -p "$OUT"
LOG=$OUT/run.log
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$LOG" >&2; }
stop() { log "STOP: $*"; rm -f "$BIN"; exit 1; }
O="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
g5() { timeout "${XT:-60}" ssh $O g5 "$@"; }
x() { timeout "${XT:-60}" "$SSH" $O xbox "$@"; }
SELF='echo "self $$ $PPID $(ps -o ppid -p $PPID | tail -1)"'
PSL='ps -axo pid,pcpu,ucomm -r'
# load: prints "KERNEL_TASK_PCT OTHER_TOP7_SUM ABOVE5_COUNT" from a state file with a self line and a $PSL listing;
# the look's own shell, its sshd, that sshd's parent and the ps are not counted.
load() { awk '/^self / {sk[$2]; sk[$3]; sk[$4]; next}
  /%CPU/ {f=1; next}
  f && $3 == "kernel_task" {k = $2; next}
  f && (($1 in sk) || $3 == "ps") {next}
  f && n < 7 {s += $2; n++; if ($2 + 0 > 5) b++}
  END {printf "%s %.1f %d\n", k + 0, s, b + 0}' "$1"; }

log "copybench-run start: $WHERE, args '$CB_ARGS'"
if [ "$WHERE" = g5 ]; then
  [ "$(g5 "md5 -q '$G5BIN'")" = "$CB_MD5" ] || stop "the binary on the G5 is not $CB_MD5"
  i=0
  while :; do
    g5 "uptime; sysctl -n vm.loadavg; $SELF; $PSL | head -10" > "$OUT/before.txt" 2>&1 || stop "SSH g5"
    l1=$(sed -n 2p "$OUT/before.txt" | awk '{print $2}')
    read -r _ _ busy <<< "$(load "$OUT/before.txt")"
    awk -v l="$l1" 'BEGIN {exit !(l <= 0.30)}' && [ "$busy" = 0 ] && break
    [ $i -ge "$G5_WAIT" ] && stop "the G5 was not idle in $G5_WAIT minutes (last: load $l1, $busy above 5 %)"
    [ $((i % 10)) = 0 ] && log "G5 busy: load $l1, $busy processes above 5 % ($(awk '/%CPU/ {f=1; next} f && $2 + 0 > 5 {printf "%s %s; ", $3, $2}' "$OUT/before.txt"))"
    i=$((i + 1)); sleep 60
  done
  log "G5 idle: load $l1, nothing above 5 %"
  t0=$(date +%s)
  XT=600 g5 "cd '$G5DIR' && ./copybench $CB_ARGS" > "$OUT/out.tsv" 2> "$OUT/err.txt"
  rc=$?
  log "G5 run: rc=$rc, $(( $(date +%s) - t0 )) s; $(grep -E '^(C	all|E)' "$OUT/out.tsv" | tr '\n' ' ')"
  g5 "uptime; $PSL | head -6" > "$OUT/after.txt" 2>&1
  [ $rc = 0 ] && grep -q '^E	0	' "$OUT/out.tsv" && { log "copybench-run END: done"; exit 0; }
  log "copybench-run END: the run failed"; exit 1
fi

[ "$WHERE" = xbox ] || stop "g5 or xbox"
holder=$(sed -n 's/^thread=//p' "$HOLDER_FILE" 2>/dev/null)
[ "$holder" = altivec ] || stop "the desk's holder is '${holder:-nobody}', not altivec"
grep -q '^quiet=yes' "$HOLDER_FILE" 2>/dev/null && stop "the claim says quiet=yes"
[ -n "${COPYBENCH_GAME_PAT:-}" ] || stop "set COPYBENCH_GAME_PAT to the second game's process pattern (the run sheet or a local file outside git)"
XT=120 scp -q $O "g5:$G5BIN" "$BIN" || stop "the binary from the G5"
[ "$(md5sum "$BIN" | cut -d' ' -f1)" = "$CB_MD5" ] || stop "the binary here is not $CB_MD5"
procs=$(x 'ps -axc -o command') || stop "SSH (ps)"
pat='quake|^chess$|ScreenSaverEngine|'"$COPYBENCH_GAME_PAT"
echo "$procs" | grep -Eqi "$pat" && stop "running: $(echo "$procs" | grep -Ei "$pat" | tr '\n' ' ')"
x "$SELF; date; uptime; sysctl hw.ncpu hw.cpufrequency hw.vectorunit; vm_stat | head -6; $PSL | head -12" > "$OUT/before.txt" 2>&1 || stop "SSH (state)"
read -r ktask other _ <<< "$(load "$OUT/before.txt")"
free=$(awk '/Pages free/ {gsub("\\.", "", $3); f=$3} /Pages inactive/ {gsub("\\.", "", $3); i=$3} END {print f + i}' "$OUT/before.txt")
log "Xbox: kernel_task ${ktask:-0} % CPU, other processes ${other} % (top 7), free + inactive pages $free"
awk -v o="$other" 'BEGIN {exit !(o <= 10.0)}' || stop "other processes use $other % CPU"
[ "${free:-0}" -ge 28800 ] || stop "free + inactive pages $free below 28800"
crashes=$(x 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash') || true
log "crash logs before: $crashes"
x "mkdir -p '$WD' && cat > '$WD/copybench'" < "$BIN" || stop "copy"
[ "$(x "chmod 755 '$WD/copybench' && md5 -q '$WD/copybench'")" = "$CB_MD5" ] || stop "md5 there"
log "copied, md5 there matches; the run starts"
t0=$(date +%s)
rc=$(XT=420 x "cd '$WD' && ./copybench $CB_ARGS > out.tsv 2> err.txt; echo rc=\$?")
log "run ended: ${rc:-no answer}, $(( $(date +%s) - t0 )) s"
x "cat '$WD/out.tsv'" > "$OUT/out.tsv" || log "FAIL fetch out.tsv"
x "cat '$WD/err.txt'" > "$OUT/err.txt" || log "FAIL fetch err.txt"
log "fetched: $(grep -E '^(C	all|E)' "$OUT/out.tsv" | tr '\n' ' ')"
x "rm -rf '$WD'" || log "FAIL remove $WD"
x "ls -d '$WD'" >/dev/null 2>&1 && log "FAIL $WD still there" || log "$WD removed"
x "uptime; vm_stat | head -6; $PSL | head -8" > "$OUT/after.txt" 2>&1
"$HEALTH" --no-gpu-suite --crashes "$crashes" "$OUT/health.txt" >> "$LOG" 2>&1
rm -f "$BIN"
log "health: $(tail -1 "$OUT/health.txt" 2>/dev/null)"
[ "$rc" = rc=0 ] && grep -q '^E	0	' "$OUT/out.tsv" && grep -q 'HEALTH PASS' "$OUT/health.txt" 2>/dev/null &&
  ! grep -q FAIL "$LOG" && { log "copybench-run END: PASS"; exit 0; }
log "copybench-run END: not all steps passed"
exit 1
