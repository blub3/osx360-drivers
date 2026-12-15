#!/bin/bash
# bench-run.sh: scalarbench on the G5 or on the Xbox, the same binary (built on the G5, md5 below).
#   bench-run.sh g5 OUT_DIR        on the G5 with 2 threads; waits for nothing: it refuses when the load
#                                  is above 0.30 or a process other than the benchmark uses more than 5 %
#   bench-run.sh xbox OUT_DIR      the altivec queue row: refuses unless the desk's holder is altivec; no
#                                  Quake, Chess or screen saver running; copies the binary to /tmp/av-sb,
#                                  runs it with 3 threads (at most 240 s), fetches the output, removes the
#                                  folder, then the health check without the GPU suite
#   dry run: DRY=1 SSH=<fake ssh> WD=<work folder there> HEALTH=<stub> HOLDER_FILE=<fake> SB_ARGS="-t 3 -r 1 -q" \
#            bench-run.sh xbox OUT   (bench-dry.sh)
#   the rule "other processes": the top 7 by %CPU without kernel_task at most 10 % in all; kernel_task recorded.
#   The look's own connection is not counted: the state command prints "self SHELL SSHD SSHD-PARENT" and the
#   shell, its sshd, that sshd's parent and the ps itself are skipped (on 12-14 21:50 the first try counted
#   the look's own root sshd at 29.7 %: 0.20 s of key exchange in a process under a second old; Tiger's ps
#   also has no keyword "comm", so the listing uses pid,pcpu,ucomm)
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
WHERE=${1:?usage: bench-run.sh g5|xbox OUT_DIR}
OUT=${2:?usage: bench-run.sh g5|xbox OUT_DIR}
DRY=${DRY:-0}
SSH=${SSH:-ssh}
WD=${WD:-/tmp/av-sb}
COORD=${COORD:-$HOME/Documents/Development/osx360/coordination}
HOLDER_FILE=${HOLDER_FILE:-$COORD/xbox/HOLDER}
HEALTH=${HEALTH:-$here/../../tools/host/xbox-health.sh}
G5BIN=osx360-build/altivec/bench/scalarbench
BIN_MD5=f090f50303379e2cd95c6c5dd8cecb29      # scalarbench.c built on the G5, gcc-4.0 -arch ppc -mcpu=G3 -O2, 10.4u SDK
BIN=$OUT/scalarbench.ppc

mkdir -p "$OUT"
LOG=$OUT/run.log
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$LOG" >&2; }
stop() { log "STOP: $*"; rm -f "$BIN"; exit 1; }
O="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
g5() { timeout "${XT:-60}" ssh $O g5 "$@"; }
x() { timeout "${XT:-60}" "$SSH" $O xbox "$@"; }
SELF='echo "self $$ $PPID $(ps -o ppid -p $PPID | tail -1)"'
PSL='ps -axo pid,pcpu,ucomm -r'
# load: prints "KERNEL_TASK_PCT OTHER_TOP7_SUM ABOVE5_COUNT ALLOWED" from a state file with a self line and a $PSL
# listing. ALLOW (G5 mode only, empty by default) names one process (ucomm, its start) that may stand above 5 % up to
# ALLOW_PCT without counting as busy; it is still summed and reported (ALLOWED: its %CPU, or -). Written 12-15 01:58:
# Carbon Copy Cloner's app stayed at about 8 % for 6 hours after its backup, the G5's only process above 5 %.
ALLOW=${ALLOW:-}; ALLOW_PCT=${ALLOW_PCT:-0}
[ "$WHERE" = g5 ] || ALLOW=
load() { awk -v al="$ALLOW" -v ap="$ALLOW_PCT" '/^self / {sk[$2]; sk[$3]; sk[$4]; next}
  /%CPU/ {f=1; next}
  f && $3 == "kernel_task" {k = $2; next}
  f && (($1 in sk) || $3 == "ps") {next}
  f && n < 7 {nm = $3; for (i = 4; i <= NF; i++) nm = nm " " $i
    s += $2; n++
    if (al != "" && index(nm, al) == 1 && $2 + 0 <= ap + 0) {a = $2; next}
    if ($2 + 0 > 5) b++}
  END {printf "%s %.1f %d %s\n", k + 0, s, b + 0, (a == "" ? "-" : a)}' "$1"; }

log "bench-run start: $WHERE, DRY=$DRY"
if [ "$WHERE" = g5 ]; then
  [ "$(g5 "md5 -q '$G5BIN'")" = "$BIN_MD5" ] || stop "the binary on the G5 is not $BIN_MD5"
  g5 "uptime; sysctl -n vm.loadavg; $SELF; $PSL | head -10" > "$OUT/before.txt" 2>&1 || stop "SSH g5"
  load=$(sed -n 2p "$OUT/before.txt" | awk '{print $2}')
  read -r _ _ busy allowed <<< "$(load "$OUT/before.txt")"
  log "G5 load $load, processes above 5 %: $busy; allowed '${ALLOW:-none}' (at most ${ALLOW_PCT} %): $allowed"
  awk -v l="$load" 'BEGIN {exit !(l <= 0.30)}' || stop "G5 load $load above 0.30"
  [ "$busy" = 0 ] || stop "a process above 5 % on the G5"
  XT=400 g5 "'$G5BIN' -t 2 -r 3" > "$OUT/out.tsv" 2>&1
  log "G5 run: $(grep '^[CZ]' "$OUT/out.tsv" | tr '\n' ' ')"
  g5 'uptime' >> "$OUT/after.txt" 2>&1
  grep -q '^C	checksums agree' "$OUT/out.tsv" && { log "bench-run END: done"; exit 0; }
  log "bench-run END: checksums or run failed"; exit 1
fi

[ "$WHERE" = xbox ] || stop "g5 or xbox"
holder=$(sed -n 's/^thread=//p' "$HOLDER_FILE" 2>/dev/null)
[ "$holder" = altivec ] || stop "the desk's holder is '${holder:-nobody}', not altivec"
scp -q $O "g5:$G5BIN" "$BIN" || stop "the binary from the G5"
[ "$(md5sum "$BIN" | cut -d' ' -f1)" = "$BIN_MD5" ] || stop "the binary here is not $BIN_MD5"
procs=$(x 'ps -axc -o command') || stop "SSH (ps)"
echo "$procs" | grep -Eqi 'quake|^chess$|ScreenSaverEngine' && stop "running: $(echo "$procs" | grep -Ei 'quake|^chess$|ScreenSaverEngine' | tr '\n' ' ')"
x "$SELF; date; uptime; sysctl hw.ncpu hw.availcpu hw.cpufrequency; vm_stat | head -6; $PSL | head -12" > "$OUT/before.txt" 2>&1 || stop "SSH (state)"
read -r ktask other _ <<< "$(load "$OUT/before.txt")"
free=$(awk '/Pages free/ {gsub("\\.", "", $3); f=$3} /Pages inactive/ {gsub("\\.", "", $3); i=$3} END {print f + i}' "$OUT/before.txt")
log "Xbox: kernel_task ${ktask:-0} % CPU, other processes ${other} % (top 7), free + inactive pages $free"
awk -v o="$other" 'BEGIN {exit !(o <= 10.0)}' || stop "other processes use $other % CPU"
[ "${free:-0}" -ge 28800 ] || stop "free + inactive pages $free below 28800"
crashes=$(x 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash') || true
log "crash logs before: $crashes"
x "mkdir -p '$WD' && cat > '$WD/scalarbench'" < "$BIN" || stop "copy"
[ "$(x "chmod 755 '$WD/scalarbench' && md5 -q '$WD/scalarbench'")" = "$BIN_MD5" ] || stop "md5 there"
log "copied, md5 there matches; the run starts"
t0=$(date +%s)
rc=$(XT=240 x "cd '$WD' && ./scalarbench ${SB_ARGS:--t 3 -r 3} > out.tsv 2> err.txt; echo rc=\$?")
log "run ended: ${rc:-no answer}, $(( $(date +%s) - t0 )) s"
x "cat '$WD/out.tsv'" > "$OUT/out.tsv" || log "FAIL fetch out.tsv"
x "cat '$WD/err.txt'" > "$OUT/err.txt" || log "FAIL fetch err.txt"
log "fetched: $(grep '^[CZ]' "$OUT/out.tsv" | tr '\n' ' ')"
x "rm -rf '$WD'" || log "FAIL remove $WD"
x "ls -d '$WD'" >/dev/null 2>&1 && log "FAIL $WD still there" || log "$WD removed"
x 'uptime; vm_stat | head -6' > "$OUT/after.txt" 2>&1
"$HEALTH" --no-gpu-suite --crashes "$crashes" "$OUT/health.txt" >> "$LOG" 2>&1
rm -f "$BIN"
log "health: $(tail -1 "$OUT/health.txt" 2>/dev/null)"
[ "$rc" = rc=0 ] && grep -q '^C	checksums agree' "$OUT/out.tsv" && grep -q 'HEALTH PASS' "$OUT/health.txt" 2>/dev/null &&
  ! grep -q FAIL "$LOG" && { log "bench-run END: PASS"; exit 0; }
log "bench-run END: not all steps passed"
exit 1
