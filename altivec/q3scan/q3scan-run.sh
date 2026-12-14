#!/bin/bash
# q3scan-run.sh: the altivec queue row "Quake 3's executables and the 22 forms": q3scan on the Xbox, in place,
# read only. Nothing of the game leaves the Xbox but the counts and the file names q3scan prints; nothing of
# the game is started; a file whose name contains "key" is never opened (q3scan.c).
#
#   q3scan-run.sh OUT_DIR          the run; refuses unless the desk's holder is altivec
#   DRY=1 SSH=<fake ssh> GAME=<folder on the fake host> WD=<work folder there> HEALTH=<stub> \
#     HOLDER_FILE=<fake HOLDER> q3scan-run.sh OUT_DIR       the dry run
#
# Steps: the guards (holder, local md5s, no Quake process, the game folder there); the copy of q3scan and the
# table to WD and their md5s there; the scan (at most 240 s); the output fetched; WD removed; no Quake
# process; the health check without the GPU suite, with the crash-log count from before.
set -u
here=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?usage: q3scan-run.sh OUT_DIR}
DRY=${DRY:-0}
SSH=${SSH:-ssh}
GAME=${GAME:-/Applications/Quake 3}
WD=${WD:-/tmp/av-q3}
COORD=${COORD:-$HOME/Documents/Development/osx360/coordination}
HOLDER_FILE=${HOLDER_FILE:-$COORD/xbox/HOLDER}
HEALTH=${HEALTH:-$here/../../tools/host/xbox-health.sh}
BIN=$OUT/q3scan.ppc                           # fetched from the G5 at the start, removed at the end
G5BIN=${G5BIN:-osx360-build/altivec/q3scan/q3scan}
TABLE=$here/../instructions.tsv
BIN_MD5=c13fa3ebb36593ed8d600e49d6ddbb9c      # q3scan.c built on the G5, gcc-4.0 -arch ppc -mcpu=G3 -O2, 10.4u SDK
TABLE_MD5=0b9678598d70b210626bc8c393923f75

mkdir -p "$OUT"
LOG=$OUT/run.log
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$LOG" >&2; }
stop() { log "STOP: $*"; rm -f "$BIN"; exit 1; }
x() { timeout "${XT:-60}" "$SSH" -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "$@"; }
md5of() { md5sum "$1" | cut -d' ' -f1; }

log "q3scan-run start, DRY=$DRY, GAME=$GAME, WD=$WD"
holder=$(sed -n 's/^thread=//p' "$HOLDER_FILE" 2>/dev/null)
[ "$holder" = altivec ] || stop "the desk's holder is '${holder:-nobody}', not altivec"
scp -q -o IgnoreUnknown=UseKeychain "g5:$G5BIN" "$BIN" || stop "q3scan from the G5"
[ "$(md5of "$BIN")" = "$BIN_MD5" ] || stop "q3scan here is not $BIN_MD5"
[ "$(md5of "$TABLE")" = "$TABLE_MD5" ] || stop "the table here is not $TABLE_MD5"

procs=$(x 'ps -axc -o command') || stop "SSH (ps)"
echo "$procs" | grep -qi quake && stop "a Quake process runs: $(echo "$procs" | grep -i quake | tr '\n' ' ')"
log "no Quake process"
x 'date; uptime' >> "$LOG" 2>&1 || stop "SSH (uptime)"
crashes=$(x 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash') || true
log "crash logs before: $crashes"
x "ls -d \"$GAME\"/*.app" > "$OUT/bundles.txt" 2>&1 || stop "the game folder: $(cat "$OUT/bundles.txt")"
log "bundles: $(wc -l < "$OUT/bundles.txt")"

x "mkdir -p '$WD' && cat > '$WD/q3scan'" < "$BIN" || stop "copy q3scan"
x "cat > '$WD/instructions.tsv'" < "$TABLE" || stop "copy the table"
got=$(x "chmod 755 '$WD/q3scan' && md5 -q '$WD/q3scan' '$WD/instructions.tsv'" | tr '\n' ' ')
[ "$got" = "$BIN_MD5 $TABLE_MD5 " ] || stop "md5 there: $got"
log "copied, md5 there match"

log "scan starts"
t0=$(date +%s)
rc=$(XT=240 x "cd '$WD' && nice -n 10 ./q3scan instructions.tsv --tree \"$GAME\" > out.tsv 2> err.txt; echo rc=\$?")
log "scan ended: ${rc:-no answer}, $(( $(date +%s) - t0 )) s"
x "cat '$WD/out.tsv'" > "$OUT/out.tsv" || log "FAIL fetch out.tsv"
x "cat '$WD/err.txt'" > "$OUT/err.txt" || log "FAIL fetch err.txt"
log "fetched: $(wc -l < "$OUT/out.tsv") lines, err.txt $(wc -c < "$OUT/err.txt") bytes; $(grep '^Z' "$OUT/out.tsv")"
x "rm -rf '$WD'" || log "FAIL remove $WD"
x "ls -d '$WD'" >/dev/null 2>&1 && log "FAIL $WD still there" || log "$WD removed"

procs=$(x 'ps -axc -o command') || stop "SSH (ps) after"
echo "$procs" | grep -qi quake && log "FAIL a Quake process after the scan" || log "no Quake process after"
"$HEALTH" --no-gpu-suite --crashes "$crashes" "$OUT/health.txt" >> "$LOG" 2>&1
rm -f "$BIN"
log "health: $(tail -1 "$OUT/health.txt" 2>/dev/null)"
[ "$rc" = rc=0 ] && grep -q '^Z' "$OUT/out.tsv" && grep -q 'HEALTH PASS' "$OUT/health.txt" 2>/dev/null &&
  ! grep -q FAIL "$LOG" && { log "q3scan-run END: PASS"; exit 0; }
log "q3scan-run END: not all steps passed"
exit 1
