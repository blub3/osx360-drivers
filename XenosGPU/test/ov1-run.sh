#!/bin/bash
# ov1-run.sh --dry | --run [SESSIONS] [SECONDS]   (2026-12-29, gpusys; decision 135; docs/gpusys-inflight2-kernel.md section 6):
# the overlap test. SESSIONS (3; 1 to 10) runs of ov1-overlap (beside this script in its frozen kit), SECONDS (300; 10 to
# 1800) each, 10 s apart, on the boot that runs: each run attaches the whole screen, draws a long batch, copies a picture
# into the back buffer, presents, and a second thread submits small batches from the copy's submit until the flip. So each
# frame has submissions that meet the ring not yet drained and a flip while the GPU draws: the condition the dm1 stop of
# 12-29 15:23:28 may have needed. A STOP IS WHAT IT LOOKS FOR: it runs only with the owner at the console,
# OWNER_WORDS='the owner's own words for this run, with their time' and LEAD_WORD='the lead's word after them, with its
# time', the desk free and no claim saying quiet=yes. Before the first session it announces and waits 5 s (rule 12).
# OV_ARM says which kernel the run expects (B2): d15 (the default): XenosGPU 0.0.6d15, the key XenosGPUFullScreenFlipIdle
# absent; off: the test build 0.0.6d16 with the key absent or false; on: the test build with the key true.
# The base (decision 138, 2026-12-30): every arm runs on pb3's XenonPlatform, so that a stop can show whether it is a
# panic: 0.0.5d34 with XenonPanicBuffer and XenonPanicScreenFront true (row 315's entry pb3 for d15; XFP0.MKE and
# XFP1.MKE for off and on). The start check O5 reads it: kextstat's XenonPlatform (0.0.5), the plist's version, or
# (0.0.5d34); in the registry XenonPanicBuffer and XenonPanicScreenFront Yes, XenonPanicBufferSize 4096,
# XenonPanicBufferResult 0 and XenonPanicScreenFrontArmed 1 (the three numbers only 0.0.5d34 publishes). The start
# record names the stick's default entry (kboot.conf, read only).
# OV_CLIENT_ARGS: passed to 'ov1-overlap run SECONDS' (only --fills N, --b-ms MS, --b-fills N, --b-strict; none: 8 fills,
# 10 ms, 2 small fills, on until the flip). The arm d15 runs B on until the flip (--b-strict refused: the strongest
# overlap); off and on run B for its B_MS alone (--b-strict added when absent), so that the two arms of the test build
# submit alike and the held flip of 'on' does not wait on B and B on it until both limits.
# The PC watches: ping every 0.2 s and a heartbeat line every 2 s over its own SSH session; 60 s without a heartbeat is a
# STOP: NOTHING more is sent to the Xbox; the record keeps the client's, the heartbeat's and ping's last lines and the
# lead's logger's status and last lines (its folder on this computer, read only); a desk note; release with what may be
# left. The owner's photo and power cycle next.
# After each session a look: the kernel's lines since the last look (the drain and off lines of the attach, any hang,
# stall, watchdog or refusal line), the registry numbers, the screen's status, the desktop's processes. At the end:
# health (tools/host/xbox-health.sh), then release. The verdict in $OUT/ov1.txt, by the criteria below (written before
# any run).
# Fakes for the dry tests: OV_SSH, OV_PING, OV_DESK, OV_OUT, OV_HEALTH, OV_LOGGER, OV_HANG_S (60), OV_GAP_S (10),
# OV_ANNOUNCE_S (5), OV_SLACK_S (120: the client's time past SECONDS before it is stopped); with the real ssh the script
# refuses any of them (OV_ARM and OV_CLIENT_ARGS are settings of the run, not fakes).
set -u
export LC_ALL=C   # the numbers with a decimal point (awk printf), whatever the computer's locale
mode=${1:-}; SESS=${2:-3}; SEC=${3:-300}
ARM=${OV_ARM:-d15}; CARGS=${OV_CLIENT_ARGS:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${OV_DESK:-$top/coordination/xbox/desk.sh}
SSH=${OV_SSH:-ssh}
PING=${OV_PING:-ping}
OUT=${OV_OUT:-$top/gpu-work/gpusys-ov1-$ARM-$(date +%m%d-%H%M)}
HEALTH=${OV_HEALTH:-$here/../../tools/host/xbox-health.sh}
newest() { for d in "$top"/session-baseline/2026-12-15-stallbeacon/watch-*; do [ -d "$d" ] && echo "${d##*watch-} $d"; done | sort -n | tail -1 | cut -d' ' -f2-; }
LOGDIR=${OV_LOGGER:-$(newest)}
CLIENT=$here/ov1-overlap; CLIENTSUM=a1bf666b4ab6086e83f9123b96a32644
HANG_S=${OV_HANG_S:-60}; GAP_S=${OV_GAP_S:-10}; ANN_S=${OV_ANNOUNCE_S:-5}; SLACK_S=${OV_SLACK_S:-120}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=5 -o ServerAliveCountMax=3"
C=/tmp/osx360-gpusys-ov1
case $ARM in
  d15) XVER=0.0.6d15; KEYOK='absent'; INPCT=90;;
  off) XVER=0.0.6d16; KEYOK='absent|false'; INPCT=25;;
  on)  XVER=0.0.6d16; KEYOK='true'; INPCT=0;;
  *) echo "OV STOP: OV_ARM '$ARM' is not d15, off or on"; exit 2;;
esac
case " $CARGS " in *" --b-strict "*) strict=1;; *) strict=0;; esac
[ $ARM = d15 ] && [ $strict = 1 ] && { echo "OV STOP: the arm d15 runs B on until the flip: no --b-strict"; exit 2; }
[ $ARM != d15 ] && [ $strict = 0 ] && CARGS="${CARGS:+$CARGS }--b-strict"
case $ARM in
  d15) V3TXT="flips inside B's window at least 90 %";;
  off) V3TXT="flips inside B's window at least 25 %, the kernel's flip idle off (held 0, forced 0)";;
  on)  V3TXT="the kernel's flip idle on, held flips at least a quarter of the frames, none forced";;
esac
NUMS='XenosGPUDrain|XenosGPUFullScreenAttaches|XenosGPUFlip|XenosGPUBootMark|XenosGPUWhere'

case $mode in
  --dry)
    echo "DRY: refuse without OWNER_WORDS and LEAD_WORD, unless the desk is free and no claim says quiet=yes; $SESS sessions of $SEC s, the arm $ARM (XenosGPU $XVER, XenosGPUFullScreenFlipIdle $KEYOK), the client's options '${CARGS:-none}'"
    echo "DRY: claim gpusys for the overlap test; release at the end in every case"
    echo "DRY: copy $CLIENT ($CLIENTSUM) to xbox:$C"
    echo "DRY: the start checks (any FAIL: nothing started): O1 three processors and the desktop (WindowServer, loginwindow, Finder, Dock), no panic.log; O2 XenosGPU $XVER, XenosGPUFullScreenTest true, XenosGPUFullScreenFlipIdle $KEYOK; O3 the screen free (status 0) and no earlier client, game or load (ov1-overlap, fs-test, gs1-submit, Quake3, fork-storm); O4 the client's md5; O5 pb3's XenonPlatform: kextstat (0.0.5) or (0.0.5d34), XenonPanicBuffer and XenonPanicScreenFront Yes, XenonPanicBufferSize 4096, XenonPanicBufferResult 0, XenonPanicScreenFrontArmed 1; the stick's default entry recorded"
    echo "DRY: the announce and $ANN_S s; ping every 0.2 s; a heartbeat every 2 s; $HANG_S s without a heartbeat = a STOP (nothing more sent)"
    echo "DRY: each session: 'sudo ./ov1-overlap run $SEC ${CARGS}' in $C, its lines timed on this computer, stopped after $SEC + $SLACK_S s; then a look (the kernel's lines since the last look, the registry numbers, the screen's status, the processes); $GAP_S s to the next"
    echo "DRY: the lead's logger read on this computer only: ${LOGDIR:-none} (status.txt, the last beacon and kernel lines at a stop)"
    echo "DRY: at the end: health ($HEALTH), $C removed, the verdict V1 to V4 in $OUT/ov1.txt"
    exit 0;;
  --run) ;;
  *) echo "usage: OWNER_WORDS='...' LEAD_WORD='...' [OV_ARM=d15|off|on] [OV_CLIENT_ARGS='...'] ov1-run.sh --dry | --run [SESSIONS] [SECONDS]"; exit 2;;
esac
if [ "$SSH" = ssh ]; then
  [ -z "${OV_PING:-}${OV_DESK:-}${OV_OUT:-}${OV_HEALTH:-}${OV_LOGGER:-}${OV_HANG_S:-}${OV_GAP_S:-}${OV_ANNOUNCE_S:-}${OV_SLACK_S:-}" ] ||
    { echo "OV STOP: a dry-test setting (OV_...) with the real ssh"; exit 1; }
fi
[ -n "${OWNER_WORDS:-}" ] && [ -n "${LEAD_WORD:-}" ] || { echo "OV STOP: no OWNER_WORDS or no LEAD_WORD; nothing done"; exit 1; }
case $SESS in ''|*[!0-9]*) echo "OV STOP: SESSIONS '$SESS' is not a number"; exit 1;; esac
case $SEC in ''|*[!0-9]*) echo "OV STOP: SECONDS '$SEC' is not a number"; exit 1;; esac
[ "$SESS" -ge 1 ] && [ "$SESS" -le 10 ] && [ "$SEC" -ge 10 ] && [ "$SEC" -le 1800 ] || { echo "OV STOP: $SESS sessions of $SEC s (1 to 10 of 10 to 1800 s)"; exit 1; }
case " $CARGS " in *[!-a-z0-9\ ]*) echo "OV STOP: OV_CLIENT_ARGS '$CARGS' has a character other than a-z, 0-9, - and space"; exit 1;; esac
[ -f "$CLIENT" ] && [ "$(md5sum < "$CLIENT" | cut -c1-32)" = $CLIENTSUM ] || { echo "OV STOP: no ov1-overlap with $CLIENTSUM beside the script"; exit 1; }
[ -f "$HEALTH" ] || { echo "OV STOP: no health script at $HEALTH"; exit 1; }
[ -e "$OUT" ] && { echo "OV STOP: $OUT exists"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "OV STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "OV STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/ov1.txt; HB=$OUT/hb.log; PG=$OUT/ping.log
say() { echo "$(date '+%F %T') $*" | tee -a "$R"; }
echo "== ov1 overlap test, host $(date '+%Y-%m-%d %H:%M:%S'), $SESS sessions of $SEC s, the arm $ARM, the client's options '${CARGS:-none}'; the owner's words: $OWNER_WORDS; the lead's word: $LEAD_WORD" > "$R"
"$DESK" claim gpusys "the overlap test (decision 135), arm $ARM: $SESS sessions of $SEC s of ov1-overlap on the whole screen (the owner at the console; a stop is what it looks for); loads nothing; the owner's words: $OWNER_WORDS; quiet=no" | tail -1
done_=0; noanswer=0; started=0; hp=; pp=; cp=; stopwhy=
lstop() {
  for p in $cp $hp; do { pkill -P "$p"; kill "$p"; wait "$p"; } 2>/dev/null; done
  [ -n "$pp" ] && { kill "$pp"; wait "$pp"; } 2>/dev/null; hp=; pp=; cp=
}
finish() {
  [ $done_ = 1 ] && return; done_=1
  lstop
  if [ $noanswer = 1 ]; then   # nothing more to the Xbox after it stopped answering
    "$DESK" note gpusys "the overlap test (arm $ARM): STOP or NO ANSWER at $(date +%T): $stopwhy; nothing sent to the Xbox since; the owner's photo (on pb3's XenonPlatform a panic brings its text to the front: the photo shows whether the stop is a panic), then the power cycle (rule 12)" | tail -1
    "$DESK" release gpusys "the overlap test stopped: the Xbox did not answer ($stopwhy); nothing loaded or unloaded; the lead's logger not touched; ov1-overlap and $C may be left on the Xbox" | tail -1
    return
  fi
  $S xbox "case $C in /tmp/osx360-gpusys-*) rm -rf $C;; esac" < /dev/null
  if [ $started = 1 ]; then
    "$DESK" release gpusys "the overlap test (arm $ARM) ended ($(tail -1 "$R" | cut -c21-120)); nothing loaded or unloaded; no GPU client left open; the lead's logger not touched; $C removed" | tail -1
  else
    "$DESK" release gpusys "the overlap test: nothing started ($stopwhy); nothing loaded or unloaded; the lead's logger not touched; $C removed" | tail -1
  fi
}
trap finish EXIT
echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
logger_read() {   # the lead's logger on this computer, read only: its status and last lines (never its command line)
  [ -n "${OV_LOGGER:-}" ] || LOGDIR=$(newest)
  [ -n "$LOGDIR" ] && [ -d "$LOGDIR" ] || { echo "logger folder: none"; return; }
  echo "logger folder: $(basename "$LOGDIR")"
  sed 's/^/logger status: /' "$LOGDIR/status.txt" 2>/dev/null
  tail -n "${1:-1}" "$LOGDIR/beacon.log" 2>/dev/null | cut -c1-200 | sed 's/^/logger beacon: /'
  tail -n "${2:-0}" "$LOGDIR/kernel.log" 2>/dev/null | cut -c1-200 | sed 's/^/logger kernel: /'
}
logger_read 1 0 >> "$R"

# The Xbox side of a look. $1: start (before the first session), after (after session $2). Output into $OUT/$1-$2.txt; it
# ends with "LOOK END $1 $2" when it ran through.
remote() {
  local f=$OUT/$1-$2.txt
  { printf 'C=%s\nNUMS="%s"\nWHAT=%s\nN=%s\n' "$C" "$NUMS" "$1" "$2"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 ov1-overlap
echo "time: $(date +%s) $(date '+%H:%M:%S')"
if [ "$WHAT" = start ]; then
  echo "boot: $(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')"
  echo "memsize: $(sysctl -n hw.memsize)"
  echo "cpus: $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
  kextstat | awk '/fish.goldfish64.osx360.XenosGPU / {print "xenosgpu: " $7}'
  kextstat | awk '/fish.goldfish64.osx360.XenonPlatform / {print "xenonplatform: " $7}'
  ioreg -l -w0 | sed -n 's/.*"\(XenonPanic[A-Z][A-Za-z]*\)" = \(.*\)$/pb \1: \2/p' | sort -u
  echo "entry: $(sed -n 's/^default=//p' /Volumes/OSX360BOOT/kboot.conf 2>/dev/null | head -1)"
  echo "client: $(md5 -q ov1-overlap)"
  wc -c < /var/log/system.log | tr -d ' ' > logoff
fi
echo "earlier load: ov1 $(ps -axco command | grep -c '^ov1-overlap$'), fs-test $(ps -axco command | grep -c '^fs-test$'), gs1 $(ps -axco command | grep -c '^gs1-submit$'), game $(ps -axco command | grep -c '^Quake3'), storm $(ps -axww -o command | grep -c '[f]ork-storm')"
./ov1-overlap --property | sed 's/^/prop /'
ioreg -n XenosGPU -r -w0 | grep -E "\"($NUMS)" | sed 's/^[ |]*"\([A-Za-z0-9]*\)" = \(.*\)$/ioreg \1 \2/'
for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
echo "panic: $(ls /Library/Logs/panic.log 2>/dev/null | wc -l | tr -d ' ')"
echo "saver: $(ps -axco command | grep -c '^ScreenSaverEngine$')"
if [ "$WHAT" != start ]; then   # the log since the last look (3 s for syslogd to write the detach's lines)
  sleep 3
  L=/var/log/system.log; prev=$(cat logoff 2>/dev/null || echo 0); now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $prev ]; then tail -c +$((prev + 1)) $L > since.txt; rot=0
  else { [ -f $L.0.gz ] && gzip -dc $L.0.gz | tail -c +$((prev + 1)); cat $L; } > since.txt; rot=1; fi
  echo $now > logoff
  echo "since: rotated $rot, lines $(wc -l < since.txt | tr -d ' '), XenosGPU $(grep -c 'XenosGPU' since.txt), drain $(grep -c 'full screen test drain' since.txt), off $(grep -c 'full screen test off' since.txt), hang $(grep -c 'GPU hang' since.txt), stall $(grep -c 'stall after' since.txt), watchdog $(grep -c 'no present for [0-9]* ms (the watchdog' since.txt), refused $(grep -c 'refused a batch' since.txt)"
  echo "flip window lines: $(grep -c 'full screen test flip windows: [0-9]* flips' since.txt)"   # every 600 flips (0.0.6d16)
  grep -E 'full screen test (drain|off|ends|attached)|GPU hang|stall after|no present for|refused a batch|flip' since.txt | grep XenosGPU | grep -v 'flip windows: [0-9]* flips' | grep -v 'full screen test: [0-9]* flips (' | head -40 | cut -c1-400 | sed 's/^.*kernel\[0\]: /since line: /'
  # the progress line every 600 flips: only the last (12-30: up to 9 in a session of 300 s pushed the drain line past head -12)
  grep 'full screen test: [0-9]* flips (' since.txt | grep XenosGPU | tail -1 | cut -c1-400 | sed 's/^.*kernel\[0\]: /since line: /'
fi
vm_stat | awk '/Pages free/ {f = $3} /Pages inactive/ {i = $3} /Pages wired/ {w = $4} END {printf "vm: free %s inactive %s wired %s\n", f, i, w}' | tr -d .
echo "LOOK END $WHAT $N"
EOT
  } | timeout 300 $S xbox 'bash -s' > "$f" 2>&1
  grep -q "^LOOK END $1 $2\$" "$f"
}
v() { sed -n "s/^$2: //p" "$1" | head -1; }   # the first value of a line "name: value" in a look's file

# The start: the client, the checks; any FAIL and nothing starts.
if ! $S xbox "rm -rf $C && mkdir $C" < /dev/null; then stopwhy="no answer at the first command"; say "OV STOP: $stopwhy"; noanswer=1; exit 1; fi
$S xbox "cat > $C/ov1-overlap" < "$CLIENT" || { stopwhy="the copy of ov1-overlap failed"; say "OV STOP: $stopwhy"; exit 1; }
if ! remote start 0; then stopwhy="the start look did not run through"; say "OV STOP: $stopwhy"; noanswer=1; exit 1; fi
F=$OUT/start-0.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "O1 three processors; WindowServer, loginwindow, Finder, Dock; no panic.log" \
     "[ \"\$(v $F cpus)\" = '3 3' ] && ( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $F || exit 1; done ) && [ \"\$(v $F panic)\" = 0 ]"
crit "O2 XenosGPU $XVER, XenosGPUFullScreenTest true, XenosGPUFullScreenFlipIdle $KEYOK" \
     "[ \"\$(v $F xenosgpu)\" = '($XVER)' ] && [ \"\$(v $F 'prop XenosGPUFullScreenTest')\" = true ] && echo \"\$(v $F 'prop XenosGPUFullScreenFlipIdle')\" | grep -qxE '$KEYOK'"
crit "O3 the screen free (status 0); no earlier client, game or load" \
     "[ \"\$(v $F 'prop screen status')\" = 0 ] && [ \"\$(v $F 'earlier load')\" = 'ov1 0, fs-test 0, gs1 0, game 0, storm 0' ]"
crit "O4 the client on the Xbox: $CLIENTSUM" "[ \"\$(v $F client)\" = $CLIENTSUM ]"
crit "O5 pb3's XenonPlatform: kextstat $(v $F xenonplatform); XenonPanicBuffer $(v $F 'pb XenonPanicBuffer'), XenonPanicScreenFront $(v $F 'pb XenonPanicScreenFront'), XenonPanicBufferSize $(v $F 'pb XenonPanicBufferSize'), XenonPanicBufferResult $(v $F 'pb XenonPanicBufferResult'), XenonPanicScreenFrontArmed $(v $F 'pb XenonPanicScreenFrontArmed') (wanted (0.0.5) or (0.0.5d34); Yes, Yes, 4096, 0, 1)" \
     "echo \"\$(v $F xenonplatform)\" | grep -qxE '\\(0\\.0\\.5(d34)?\\)' && [ \"\$(v $F 'pb XenonPanicBuffer')\" = Yes ] && [ \"\$(v $F 'pb XenonPanicScreenFront')\" = Yes ] && [ \"\$(v $F 'pb XenonPanicBufferSize')\" = 4096 ] && [ \"\$(v $F 'pb XenonPanicBufferResult')\" = 0 ] && [ \"\$(v $F 'pb XenonPanicScreenFrontArmed')\" = 1 ]"
echo "start: boot $(v $F boot), the stick's default entry $(v $F entry), memsize $(v $F memsize), saver $(v $F saver), $(v $F vm); $(grep '^ioreg ' $F | tr '\n' ';' | cut -c1-400)" >> "$R"
[ $fail = 1 ] && { stopwhy="a start check failed: $(grep -m1 '^FAIL' "$R" | cut -c6-120)"; say "OV STOP: $stopwhy"; exit 1; }
ip=$($S -G xbox 2>/dev/null | awk '$1 == "hostname" {print $2}')
[ -n "$ip" ] || { stopwhy="no address for the ping (ssh -G)"; say "OV STOP: $stopwhy"; exit 1; }
pids0=$(for p in WindowServer loginwindow Finder Dock; do v $F "process $p"; done | tr '\n' ' ')
$PING -D -O -i 0.2 "$ip" > "$PG" 2>&1 & pp=$!
hb() { $S xbox 'while :; do echo "HB $(date +%T) av=$(sysctl -n hw.availcpu)"; sleep 2; done' < /dev/null 2>&1 \
       | while IFS= read -r l; do echo "$(date +%s) $(date +%T) $l"; done >> "$HB"; }
: > "$HB"; hb 2>/dev/null & hp=$!; hstart=$(date +%s); hrest=0
"$DESK" note gpusys "the overlap test (arm $ARM) starts in $ANN_S s: $SESS sessions of $SEC s; the screen shows a white bar moving on dark blue; a stop is what it looks for" | tail -1
say "ANNOUNCE: the overlap test starts in $ANN_S s ($SESS sessions of $SEC s; the whole screen shows a white bar moving on dark blue)"
sleep "$ANN_S"
started=1

hbage() { local t; t=$(tail -n 50 "$HB" | grep ' HB [0-9]' | tail -1 | cut -d' ' -f1); [ -z "$t" ] && t=$hstart; echo $(( $(date +%s) - t )); }
hbkeep() {   # restarts an ended heartbeat session (an SSH session can end without a stop)
  local now age; now=$(date +%s); age=$(hbage)
  if [ $age -ge 10 ] && ! kill -0 "$hp" 2>/dev/null && [ $((now - hrest)) -ge 20 ]; then
    echo "$(date '+%F %T') the heartbeat session ended (age $age s); restarting it" >> "$R"; hb 2>/dev/null & hp=$!; hrest=$now
  fi
}
stoprec() {   # what a stop leaves: the client's, the heartbeat's and ping's last lines and the lead's logger, all on this computer
  say "STOP: $stopwhy"
  { echo "last client line: $(tail -1 "$OUT/session-$k.txt" 2>/dev/null | cut -c1-200)"
    echo "last heartbeat: $(grep ' HB [0-9]' "$HB" | tail -1)"
    echo "last ping reply: $(grep 'bytes from' "$PG" | tail -1 | cut -c1-80); replies in the last 10 s: $(awk -F'[][]' -v n=$(date +%s) '/bytes from/ { if ($2 + 0 > n - 10) c++ } END { print c + 0 }' "$PG")"
    logger_read 3 5; } | tee -a "$R"
  say "ov1 ($ARM): STOP in session $k of $SESS: $stopwhy"
}
# One session: the client in the background over its own SSH session, its lines timed here; the watch until it ends.
# 0: the client ended; 3: a STOP (no heartbeat for HANG_S); 5: the client did not end by SEC + SLACK_S (stopped by TERM).
session() {
  local f=$OUT/session-$k.txt t0 now
  : > "$f"
  { $S xbox "cd $C && sudo ./ov1-overlap run $SEC $CARGS < /dev/null 2>&1; echo \"CLIENT EXIT \$?\"" < /dev/null 2>&1 \
      | while IFS= read -r l; do echo "$(date '+%T.%N' | cut -c1-12) $l"; done >> "$f"; } & cp=$!
  t0=$(date +%s)
  while kill -0 "$cp" 2>/dev/null; do
    sleep 1; now=$(date +%s); hbkeep
    [ "$(hbage)" -ge "$HANG_S" ] && { stopwhy="no heartbeat for $(hbage) s at $(date +%T), $((now - t0)) s into session $k"; return 3; }
    if [ $((now - t0)) -ge $((SEC + SLACK_S)) ]; then
      echo "$(date '+%F %T') session $k: the client still runs after $((now - t0)) s; TERM" >> "$R"
      $S xbox "sudo kill -TERM \$(ps -axco pid,command | awk '\$2 == \"ov1-overlap\" {print \$1}') 2>/dev/null; sleep 5; ps -axco command | grep -c '^ov1-overlap\$'" < /dev/null 2>&1 | sed 's/^/ov1-overlap processes after the TERM: /' >> "$R"
      t0=$(date +%s); while kill -0 "$cp" 2>/dev/null && [ $(( $(date +%s) - t0 )) -lt 30 ]; do sleep 1; done
      kill -0 "$cp" 2>/dev/null && { echo "$(date '+%F %T') session $k: the client's SSH session still open 30 s after the TERM; closed here" >> "$R"; { pkill -P "$cp"; kill "$cp"; } 2>/dev/null; }
      wait "$cp" 2>/dev/null; cp=
      return 5
    fi
  done
  wait "$cp" 2>/dev/null; cp=
  return 0
}
# The numbers of one session: the client's lines and the look after it.
judge() {
  local f=$OUT/session-$k.txt a=$OUT/after-$k.txt frames inside drain waited subs longest fw held forced fidle ok=1
  frames=$(sed -n 's/^[0-9:.]* ov1 run: \([0-9]*\) frames in .*/\1/p' $f | head -1)
  inside=$(sed -n "s/^[0-9:.]* ov1 run: flips inside B's window: \([0-9]*\) of .*/\1/p" $f | head -1)
  drain=$(grep "^since line: XenosGPU: full screen test drain" $a | tail -1)
  subs=$(echo "$drain" | sed -n 's/.*): \([0-9]*\) submits, .*/\1/p')
  waited=$(echo "$drain" | sed -n 's/.* submits, \([0-9]*\) waited for the drained ring.*/\1/p')
  longest=$(echo "$drain" | sed -n 's/.* the longest \([0-9]*\) us.*/\1/p')
  fw=$(grep "^since line: XenosGPU: full screen test flip windows (attach" $a | tail -1)   # 0.0.6d16 only
  held=$(echo "$fw" | sed -n 's/.*): held \([0-9]*\), forced .*/\1/p')
  forced=$(echo "$fw" | sed -n 's/.*, forced \([0-9]*\) (flip idle .*/\1/p')
  fidle=$(echo "$fw" | sed -n 's/.*(flip idle \([a-z]*\)).*/\1/p')
  j() { if eval "$2"; then echo "PASS S$k $1" >> "$R"; else echo "FAIL S$k $1" >> "$R"; ok=0; fi; }
  j "a the client ran to its end: 'ov1 run: DONE', exit 0" "grep -q ' ov1 run: DONE\$' $f && grep -q ' CLIENT EXIT 0\$' $f"
  j "b the condition: the kernel's drain line, waited ${waited:-none} of ${subs:-none} submits, at least the frames (${frames:-none})" \
    "awk -v w='${waited:-x}' -v n='${frames:-x}' 'BEGIN { exit !(w ~ /^[0-9]+\$/ && n ~ /^[0-9]+\$/ && n > 0 && w >= n) }'"
  case $ARM in
    d15|off) j "c the condition: flips inside B's window ${inside:-none} of ${frames:-none} frames, at least $INPCT %" \
      "awk -v i='${inside:-x}' -v n='${frames:-x}' -v p=$INPCT 'BEGIN { exit !(i ~ /^[0-9]+\$/ && n ~ /^[0-9]+\$/ && n > 0 && i * 100 >= n * p) }'";;
    on) j "c the condition: the kernel's flip windows line (flip idle ${fidle:-none}): held ${held:-none} of ${frames:-none} frames, at least a quarter; forced ${forced:-none}, none" \
      "[ '${fidle:-x}' = on ] && awk -v h='${held:-x}' -v g='${forced:-x}' -v n='${frames:-x}' 'BEGIN { exit !(h ~ /^[0-9]+\$/ && g ~ /^0\$/ && n ~ /^[0-9]+\$/ && n > 0 && h * 4 >= n) }'";;
  esac
  [ $ARM = off ] && j "e the key off in the kernel: flip idle ${fidle:-none}, held ${held:-none}, forced ${forced:-none}" \
    "[ '${fidle:-x}' = off ] && [ '${held:-x}' = 0 ] && [ '${forced:-x}' = 0 ]"
  j "d no GPU hang, stall, watchdog or refusal line; the screen free again; the four with the start's pids" \
    "grep -qE '^since: rotated [01], lines [0-9]+, XenosGPU [0-9]+, drain [0-9]+, off [0-9]+, hang 0, stall 0, watchdog 0, refused 0\$' $a && [ \"\$(v $a 'prop screen status')\" = 0 ] && [ \"\$(for p in WindowServer loginwindow Finder Dock; do v $a \"process \$p\"; done | tr '\n' ' ')\" = '$pids0' ] && [ \"\$(v $a panic)\" = 0 ]"
  echo "S$k: $( [ $ok = 1 ] && echo PASS || echo FAIL ); frames ${frames:-none} ($(sed -n 's/^[0-9:.]* ov1 run: [0-9]* frames in [0-9.]* s (\([0-9.]*\) a second).*/\1/p' $f | head -1) a second); kernel: ${waited:-none} waited of ${subs:-none} submits, the longest ${longest:-none} us; flips inside B's window ${inside:-none}; $(sed -n "s/^[0-9:.]* ov1 run: B: //p" $f | head -1); $(grep "^since line: XenosGPU: full screen test off" $a | tail -1 | sed 's/.*longest wait for a blank/longest wait for a blank/' | cut -c1-60); ${fw:+flip windows: $(echo "$fw" | sed 's/.*(attach [0-9]*): //' | cut -c1-170); }$(v $a vm)" >> "$R"
  grep "^S$k: " "$R" | tail -1 | cut -c1-200
}

k=0; end_why=all
while [ $k -lt "$SESS" ]; do
  k=$((k + 1))
  say "session $k of $SESS: ov1-overlap run $SEC ${CARGS}"
  session; w=$?
  [ $w = 3 ] && { stoprec; noanswer=1; exit 3; }
  [ $w = 5 ] && end_why="session $k did not end by its time"
  if ! remote after $k; then
    sleep 10
    if ! remote after $k; then stopwhy="the look after session $k twice without its end"; stoprec; noanswer=1; exit 3; fi
    echo "look after session $k: answered at the second try" >> "$R"
  fi
  judge
  [ $w = 5 ] && break
  grep -q ' CLIENT EXIT 0$' "$OUT/session-$k.txt" || { end_why="session $k: the client's exit $(sed -n 's/.* CLIENT EXIT //p' "$OUT/session-$k.txt" | tail -1)"; break; }
  [ $k -lt "$SESS" ] && { t=$(( $(date +%s) + GAP_S )); while [ "$(date +%s)" -lt $t ]; do sleep 1; hbkeep
    [ "$(hbage)" -ge "$HANG_S" ] && { stopwhy="no heartbeat for $(hbage) s at $(date +%T), between sessions $k and $((k + 1))"; stoprec; noanswer=1; exit 3; }; done; }
done
say "END of the sessions: $end_why"
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' -e '^heap: ' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
grep -q '^HEALTH FAIL: SSH' "$OUT/health.out" && { stopwhy="no answer at health"; stoprec; noanswer=1; exit 3; }
lstop

# The verdict, written before any run (decision 135; the row).
hbgap=$(awk '/ HB [0-9]/ { if (p && $1 - p > g) g = $1 - p; p = $1 } END { print g + 0 }' "$HB")
pggap=$(awk -F'[][]' '/bytes from/ { t = $2 + 0; if (p && t - p > g) g = t - p; p = t } END { printf "%.1f", g }' "$PG")
V() { if [ -z "$2" ]; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1: $2" | tee -a "$R"; fi; }
fails() { grep -E "^FAIL S[0-9]+ $1 " "$R" | head -2 | cut -c6-140 | tr '\n' ';'; }
V "V1 no stop: $k of $SESS sessions ($end_why), the longest heartbeat gap $hbgap s and ping reply gap $pggap s" \
  "$( [ "$end_why" = all ] && [ $k = "$SESS" ] || echo "ended by $end_why" )"
V "V2 every session's client ran to its end, and nothing in the kernel's lines (hang, stall, watchdog, refusal), the desktop's processes unchanged" "$(fails a)$(fails d)"
V "V3 the condition reached in every session: waits for the drained ring at least one a frame, $V3TXT" "$(fails b)$(fails c)$(fails e)"
V "V4 health at the end" "$(grep -q '^HEALTH PASS' "$R" || echo 'not HEALTH PASS')"
if ! grep -q '^FAIL V' "$R"; then say "ov1 ($ARM): NO STOP, the condition reached in $k sessions"; exit 0
elif grep -q '^FAIL V3' "$R" && [ "$(grep -c '^FAIL V' "$R")" = 1 ]; then say "ov1 ($ARM): NO STOP, but the condition NOT reached (V3): the run says nothing about the flip in the busy ring"; exit 4
else say "ov1 ($ARM): FAIL (no stop, but $(grep '^FAIL V' "$R" | cut -d' ' -f2 | tr '\n' ' ' | sed 's/ $//'))"; exit 1; fi
