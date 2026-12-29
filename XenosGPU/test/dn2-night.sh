#!/bin/bash
# dn2-night.sh --dry | --run [MINUTES]   (2026-12-29, gpusys; queue row 311): the candidate's night on dc2's START OF 15:39:41
# (booted 12-29 15:39:41 after the owner's restart; 272 MiB; three processors PIR 0, 2, 4 from the boot; XDC2's drivers, XenosGPU 0.0.6d15 and
# XenosAccel 0.0.5d1; the lead's logger running). Row 298's night (dn1-night.sh, 5226624a) for dc2's boot: dm1's boot of 10:09:47
# went silent at 15:23:28 during gpu's soak, so row 298 cannot run. Changed against dn1: the boot (B1: kern.boottime
# 1798555181, hw.memsize 285212672), B5 also counts a running game (Quake3), the names (row 311, gpusys-dn2-night). docs/gpusys-default-candidate.md section 5, "a night under load on
# three processors": a3p's night (420 minutes under platform's fork-storm.sh) with what the Xenos driver adds:
#   - the candidate's XenosGPU presents the desktop all night (the default's level 1; level 2 is NOT part of it: it
#     needs gpu's GLD install for a session, which this boot does not have);
#   - every 15 minutes a look, which first moves the pointer (gpu's saver-wake, 310a660e: 50 pixels aside and back, no
#     click; the screen saver is never killed, Tiger starts it again within 1 s) and then runs the GPU client once:
#     gs1-submit --sizes 1,4096,7680 1000, as rows 281 and 293, as the login user, with a 600 s watchdog;
#   - the look reads the desktop, the processors, XenosGPU's counters and its log lines since the last look.
# Only with the desk free and OWNER_WORDS='the owner's own words for this night, with their time' and LEAD_WORD='the
# lead's word after them, with its time' (rule 12: three processors on a test entry need the owner's words for the run).
# MINUTES: 420 (the default) to 480. To end early on the lead's word: touch gpu-work/gpusys-dn2-night/.endnow (the night
# then ends as at its end: the final look, the storm stopped, health, release).
# The load: platform's fork-storm.sh (tools/host/smp6r/fork-storm.sh on platform/sc1-sensors, 9af90e4f, the one a3p's
# night ran) beside this script in its frozen kit; six perl processes of about 0.3 s each every 2 s, for MINUTES + 3.
# The PC watches: ping every 0.2 s and a heartbeat line every 2 s over one SSH session, both timestamped; 300 s without a
# heartbeat is a hang (as l3v's soak, queue row 226).
# A STOP (a look found a break; the list in judge() below): the storm stopped, health, the last look, release.
# A hang or no answer (a look twice without its end, 60 s apart, or 300 s without a heartbeat): NOTHING more is sent to
# the Xbox; the record keeps the heartbeat's and ping's last lines and the lead's logger's status and last lines (its
# folder on this computer, read only); a desk note; release with what may be left. The owner's photo and power cycle next.
# The storm's alive count (B7 and the looks) is the storm's own pid in ps with fork-storm in its command: counting every
# line with fork-storm read 3 at B7 on 12-29 20:47:42 (the ssh command line and its subshell hold the name too) and
# would read a forked child of the storm before its exec as a second storm.
# DN_BOOT (below, at BOOT) is no fake. Fakes for the dry tests: DN_SSH, DN_PING, DN_DESK, DN_OUT, DN_HEALTH, DN_LOGGER, and the dry clock DN_LOOK_S (900),
# DN_HANG_S (300), DN_GAP_S (60), DN_RETRY_S (60), DN_MINDT (60: the rates are judged only over at least this many
# seconds since the last look), DN_MIN_OK (1: MINUTES below 420 allowed); with the real ssh the
# script refuses any of them.
set -u
mode=${1:-}; MIN=${2:-420}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${DN_DESK:-$top/coordination/xbox/desk.sh}
SSH=${DN_SSH:-ssh}
PING=${DN_PING:-ping}
OUT=${DN_OUT:-$top/gpu-work/gpusys-dn2-night}
HEALTH=${DN_HEALTH:-$here/../../tools/host/xbox-health.sh}
newest() { for d in "$top"/session-baseline/2026-12-15-stallbeacon/watch-*; do [ -d "$d" ] && echo "${d##*watch-} $d"; done | sort -n | tail -1 | cut -d' ' -f2-; }
LOGDIR=${DN_LOGGER:-$(newest)}
STORM=$here/fork-storm.sh
LOOK_S=${DN_LOOK_S:-900}; HANG_S=${DN_HANG_S:-300}; GAP_S=${DN_GAP_S:-60}; RETRY_S=${DN_RETRY_S:-60}; MIN_OK=${DN_MIN_OK:-0}; MINDT=${DN_MINDT:-60}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=5 -o ServerAliveCountMax=3"
C=/tmp/osx360-gpusys-night
G5=osx360-build
PROPS=00463bb14df774d866d32faa9da6d800; SUBMIT=f402b8ad84bbf2efb0fe2fb39d27806f; XGPU=6ac90631268025295f352e4197119b67
WAKE=310a660e6e441394530be4fbfd6ec07c; STORMSUM=9af90e4f78306a13f9be62592655e1c5
BOOT=${DN_BOOT:-1798555181}   # dc2's start, 12-29 15:39:41
# DN_BOOT: B1's kern.boottime, 1798555181 or 1798555182 only, also with the real ssh. The lead's word of 20:42:24 on
# 12-29: kern.boottime reads 1798555182 on the same boot since the clock was set (the lead's logger unbroken since 15:41:52).
case $BOOT in 1798555181|1798555182) ;; *) echo "DN STOP: DN_BOOT '$BOOT' is not 1798555181 or 1798555182"; exit 1;; esac
KEXTS='fish.goldfish64.osx360.XenonAudio (0.0.5)
fish.goldfish64.osx360.XenonEthernet (0.0.6d1)
fish.goldfish64.osx360.XenonFramebufferTest (0.0.5d3)
fish.goldfish64.osx360.XenonPCI (0.0.5)
fish.goldfish64.osx360.XenonPlatform (0.0.5)
fish.goldfish64.osx360.XenonSATA (0.0.5)
fish.goldfish64.osx360.XenonSMC (0.0.5d2)
fish.goldfish64.osx360.XenosAccel (0.0.5d1)
fish.goldfish64.osx360.XenosGPU (0.0.6d15)'
KEYS="XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly XenosGPUFullScreenWatchdogMS XenosGPUPresentPriority XenosGPUSubmitWords XenosGPUSubmitWordsFullScreen XenosGPUTigerMemory"
NUMS="XenosGPUDrainSubmits XenosGPUDrainWaited XenosGPUDrainBusy XenosGPUDrainLongestUS XenosGPUFullScreenAttaches XenosGPUFullScreenRefusals XenosGPUPriorityPresents"

case $mode in
  --dry)
    echo "DRY: refuse without OWNER_WORDS and LEAD_WORD, unless the desk is free and no claim says quiet=yes; MINUTES $MIN (420 to 480)"
    echo "DRY: claim gpusys for the night; release at the end in every case"
    echo "DRY: copy g5:~/$G5/gpusys/fo11/tools/fs-props ($PROPS), gpusys/r64t2/gs1-submit ($SUBMIT), gpusys/r64t2/xenos-gpu ($XGPU), gpu/wake/saver-wake ($WAKE, gpu's, read only) and $STORM ($STORMSUM) to xbox:$C"
    echo "DRY: the start checks (any FAIL: nothing started): B1 the boot $BOOT (12-29 15:39:41), hw.memsize 285212672, 3 and 3 processors, hw.tbfrequency 49875000, the driver cache; B2 the nine kexts, the five tools; B3 the keys; B4 the desktop, no panic.log, the saver gone after the move; B5 no load, client or game (Quake3) of an earlier run; B6 the client's first run"
    echo "DRY: the lead's logger read on this computer only: ${LOGDIR:-none} (status.txt, the last beacon and kernel lines at a hang)"
    echo "DRY: fork-storm.sh for $((MIN + 3)) minutes; ping every 0.2 s; a heartbeat every 2 s; a look every $LOOK_S s (the pointer move, the client, the counters, the log since the last look); $HANG_S s without a heartbeat = a hang"
    echo "DRY: at the end: the final look, the storm stopped, health ($HEALTH), the last look (no client), $C removed, the verdict N1 to N5 in $OUT/night.txt"
    exit 0;;
  --run) ;;
  *) echo "usage: OWNER_WORDS='...' LEAD_WORD='...' dn2-night.sh --dry | --run [MINUTES]"; exit 2;;
esac
if [ "$SSH" = ssh ]; then
  [ -z "${DN_PING:-}${DN_DESK:-}${DN_OUT:-}${DN_HEALTH:-}${DN_LOGGER:-}${DN_LOOK_S:-}${DN_HANG_S:-}${DN_GAP_S:-}${DN_RETRY_S:-}${DN_MIN_OK:-}${DN_MINDT:-}" ] ||
    { echo "DN STOP: a dry-test setting (DN_...) with the real ssh"; exit 1; }
fi
[ -n "${OWNER_WORDS:-}" ] && [ -n "${LEAD_WORD:-}" ] || { echo "DN STOP: no OWNER_WORDS or no LEAD_WORD; nothing done"; exit 1; }
case $MIN in ''|*[!0-9]*) echo "DN STOP: MINUTES '$MIN' is not a number"; exit 1;; esac
[ "$MIN_OK" = 1 ] || { [ "$MIN" -ge 420 ] && [ "$MIN" -le 480 ]; } || { echo "DN STOP: MINUTES $MIN, not 420 to 480"; exit 1; }
[ -f "$STORM" ] && [ "$(md5sum < "$STORM" | cut -c1-32)" = $STORMSUM ] || { echo "DN STOP: no fork-storm.sh with $STORMSUM beside the script"; exit 1; }
[ -f "$HEALTH" ] || { echo "DN STOP: no health script at $HEALTH"; exit 1; }
[ -e "$OUT/night.txt" ] && { echo "DN STOP: $OUT has a night already"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DN STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "DN STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
R=$OUT/night.txt; HB=$OUT/hb.log; PG=$OUT/ping.log
say() { echo "$(date '+%F %T') $*" | tee -a "$R"; }
echo "== dn2 night (row 311), host $(date '+%Y-%m-%d %H:%M:%S'), $MIN minutes; the owner's words: $OWNER_WORDS; the lead's word: $LEAD_WORD; B1 takes kern.boottime $BOOT" > "$R"
"$DESK" claim gpusys "row 311: the candidate's night on dc2's start (boot 12-29 15:39:41): fork-storm.sh for $MIN minutes on the three processors, a look every 15 min (a pointer move, gs1-submit --sizes 1,4096,7680 1000 as the login user, the counters), health at the end; loads nothing; the owner's words: $OWNER_WORDS; quiet=no" | tail -1
done_=0; noanswer=0; started=0; hp=; pp=; stopwhy=
lstop() { [ -n "$hp" ] && { pkill -P "$hp"; kill "$hp"; wait "$hp"; } 2>/dev/null; [ -n "$pp" ] && { kill "$pp"; wait "$pp"; } 2>/dev/null; hp=; pp=; }
finish() {
  [ $done_ = 1 ] && return; done_=1
  lstop
  if [ $noanswer = 1 ]; then   # nothing more to the Xbox after it stopped answering
    "$DESK" note gpusys "row 311 HANG or NO ANSWER at $(date +%T): $stopwhy; nothing sent to the Xbox since; the owner's photo, then the power cycle (rule 12)" | tail -1
    "$DESK" release gpusys "row 311 stopped: the Xbox did not answer ($stopwhy); nothing loaded or unloaded; the lead's logger not touched; the storm and $C may be left on the Xbox" | tail -1
    return
  fi
  $S xbox "case $C in /tmp/osx360-gpusys-*) [ -f $C/storm.pid ] && kill \$(cat $C/storm.pid) 2>/dev/null; rm -rf $C;; esac" < /dev/null
  if [ $started = 1 ]; then
    "$DESK" release gpusys "row 311 ended ($(tail -1 "$R" | cut -c21-120)); the storm stopped; nothing loaded or unloaded; no GPU client left open; the lead's logger not touched; $C removed" | tail -1
  else
    "$DESK" release gpusys "row 311: nothing started ($stopwhy); nothing loaded or unloaded; the lead's logger not touched; $C removed" | tail -1
  fi
}
trap finish EXIT
echo "state: $("$DESK" state 2>&1 | tail -1)" >> "$R"
logger_read() {   # the lead's logger on this computer, read only: its status and last lines (never its command line)
  [ -n "${DN_LOGGER:-}" ] || LOGDIR=$(newest)
  [ -n "$LOGDIR" ] && [ -d "$LOGDIR" ] || { echo "logger folder: none"; return; }
  echo "logger folder: $(basename "$LOGDIR")"
  sed 's/^/logger status: /' "$LOGDIR/status.txt" 2>/dev/null
  tail -n "${1:-1}" "$LOGDIR/beacon.log" 2>/dev/null | cut -c1-200 | sed 's/^/logger beacon: /'
  tail -n "${2:-0}" "$LOGDIR/kernel.log" 2>/dev/null | cut -c1-200 | sed 's/^/logger kernel: /'
}
logger_read 1 0 >> "$R"

# The Xbox side of a look. $1: start (before the storm), look, final (the last with the client), again (after health, no
# client); $2: the look's number. Output into $OUT/$1-$2.txt; it ends with "LOOK END $1 $2" when it ran through.
remote() {
  local f=$OUT/$1-$2.txt
  { printf 'C=%s\nNUMS="%s"\nKEYS="%s"\nWHAT=%s\nN=%s\nSMIN=%s\n' "$C" "$NUMS" "$KEYS" "$1" "$2" "$((MIN + 3))"; cat <<'EOT'
set -u
cd "$C" || { echo "REMOTE STOP: no $C"; exit 1; }
chmod 755 fs-props gs1-submit xenos-gpu saver-wake
sv() { ps -axco command | grep -c '^ScreenSaverEngine$'; }
echo "time: $(date +%s) $(date '+%H:%M:%S')"
if [ "$WHAT" = start ]; then
  echo "boot: $(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')"
  echo "memsize: $(sysctl -n hw.memsize)"
  echo "cpus: $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
  echo "tbfrequency: $(sysctl -n hw.tbfrequency)"
  kextstat | awk '/fish.goldfish64.osx360/ {print "kext: " $6 " " $7}'
  echo "tools: fs-props $(md5 -q fs-props) gs1-submit $(md5 -q gs1-submit) xenos-gpu $(md5 -q xenos-gpu) saver-wake $(md5 -q saver-wake) fork-storm.sh $(md5 -q fork-storm.sh)"
  ./fs-props $KEYS | sed 's/^/keys /'
  echo "earlier load: storm $(ps -axww -o command | grep -c '[f]ork-storm'), client $(ps -axco command | grep -c '^gs1-submit$'), game $(ps -axco command | grep -c '^Quake3')"
  wc -c < /var/log/system.log | tr -d ' ' > logoff
fi
s1=$(sv); ./saver-wake > wake.out 2>&1; we=$?
i=0; while [ $i -lt 20 ] && [ "$(sv)" != 0 ]; do perl -e 'select(undef, undef, undef, 0.5)'; i=$((i + 1)); done
echo "saver: before $s1, move exit $we, after $(sv) ($(head -1 wake.out))"
echo "uptime: $(uptime)"
echo "availcpu: $(sysctl -n hw.availcpu)"
for p in WindowServer loginwindow Finder Dock; do echo "process $p: $(ps -axc -o pid,command | awk -v p=$p '$2 == p {print $1}' | head -1)"; done
echo "panic: $(ls /Library/Logs/panic.log 2>/dev/null | wc -l | tr -d ' ')"
echo "crash logs: $(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"
if [ -f storm.txt ]; then
  echo "storm: alive $(ps -axww -o pid,command | awk -v p="$(cat storm.pid 2>/dev/null)" '$1 == p && /[f]ork-storm/' | wc -l | tr -d ' '), bursts $(grep -c ' done$' storm.txt), last $(tail -1 storm.txt)"
else echo "storm: alive $(ps -axww -o command | grep -c '[f]ork-storm'), bursts 0, last none"; fi
./xenos-gpu status
./fs-props $NUMS
if [ "$WHAT" != again ]; then
  L=/var/log/system.log; off=$(wc -c < $L | tr -d ' ')
  ./gs1-submit --sizes 1,4096,7680 1000 > client.out 2>&1 &
  p=$!
  ( sleep 600; kill $p 2>/dev/null && echo "WATCHDOG: the client killed after 600 s" >> client.out ) > /dev/null 2>&1 &
  w=$!
  wait $p; e=$?
  { kill $w; wait $w; } 2>/dev/null
  sleep 3
  now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > client.log; else echo "LOG ROTATED" > client.log; fi
  sed 's/^/client: /' client.out; echo "client exit: $e"
  echo "client log: $(wc -l < client.log | tr -d ' ') lines, rotated $(grep -c 'LOG ROTATED' client.log), refused $(grep -c 'refused a batch' client.log), stall $(grep -c 'stall after' client.log), hang $(grep -c 'GPU hang' client.log)"
  ./xenos-gpu status | sed 's/^/after /'
fi
if [ "$WHAT" != start ]; then   # the log since the last look (Tiger rotates system.log at about 03:15)
  L=/var/log/system.log; prev=$(cat logoff 2>/dev/null || echo 0); now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $prev ]; then tail -c +$((prev + 1)) $L > since.txt; rot=0
  else { [ -f $L.0.gz ] && gzip -dc $L.0.gz | tail -c +$((prev + 1)); cat $L; } > since.txt; rot=1; fi
  echo $now > logoff
  echo "since: rotated $rot, lines $(wc -l < since.txt | tr -d ' '), XenosGPU $(grep -c 'XenosGPU' since.txt), hang $(grep -c 'GPU hang' since.txt), stall $(grep -c 'stall after' since.txt), XenosAccel surface log $(grep -c 'XenosAccel: surface log' since.txt)"
  grep -E 'GPU hang|stall after|watchdog' since.txt | grep XenosGPU | head -3 | sed 's/^.*kernel\[0\]: /since line: /'
fi
if [ "$WHAT" = final ]; then
  kill $(cat storm.pid) 2>/dev/null; sleep 3
  echo "storm stopped: alive $(ps -axww -o command | grep -c '[f]ork-storm'), bursts $(grep -c ' done$' storm.txt), last $(tail -1 storm.txt)"
fi
vm_stat | awk '/Pages free/ {f = $3} /Pages inactive/ {i = $3} /Pages wired/ {w = $4} /^Pageouts/ {o = $2} END {printf "vm: free %s inactive %s wired %s pageouts %s\n", f, i, w, o}' | tr -d .
echo "logger: $(ps -axww -o pid,time,command | awk '/[s]tallbeacon/ { n = $3; sub(/.*\//, "", n); printf "%s %s %s;", $1, $2, n }')"
echo "LOOK END $WHAT $N"
EOT
  } | timeout "${T:-720}" $S xbox 'bash -s' > "$f" 2>&1
  grep -q "^LOOK END $1 $2\$" "$f"
}
v() { sed -n "s/^$2: //p" "$1" | head -1; }   # the first value of a line "name: value" in a look's file

# The start: the tools, the checks; any FAIL and nothing starts.
if ! $S xbox "rm -rf $C && mkdir $C" < /dev/null; then stopwhy="no answer at the first command"; say "DN STOP: $stopwhy"; noanswer=1; exit 1; fi
for f in gpusys/fo11/tools/fs-props gpusys/r64t2/gs1-submit gpusys/r64t2/xenos-gpu gpu/wake/saver-wake; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $C/$(basename $f)" || { stopwhy="the copy of $(basename $f) failed"; say "DN STOP: $stopwhy"; exit 1; }
done
$S xbox "cat > $C/fork-storm.sh" < "$STORM" || { stopwhy="the copy of fork-storm.sh failed"; say "DN STOP: $stopwhy"; exit 1; }
if ! remote start 0; then stopwhy="the start look did not run through"; say "DN STOP: $stopwhy"; noanswer=1; exit 1; fi
F=$OUT/start-0.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1" | tee -a "$R"; fail=1; fi; }
crit "B1 the boot: $BOOT (12-29 15:39:41), hw.memsize 285212672, 3 and 3 processors, hw.tbfrequency 49875000, the driver cache" \
     "[ \"\$(v $F boot)\" = $BOOT ] && [ \"\$(v $F memsize)\" = 285212672 ] && [ \"\$(v $F cpus)\" = '3 3' ] && [ \"\$(v $F tbfrequency)\" = 49875000 ] && grep -q '^state: .*processors running 3;' $R && grep -q '^state: .*driver cache used' $R"
crit "B2 the nine project kexts at XDC2's versions; the five tools" \
     "[ \"\$(sed -n 's/^kext: //p' $F | sort)\" = \"\$(echo \"\$KEXTS\" | sort)\" ] && [ \"\$(v $F tools)\" = 'fs-props $PROPS gs1-submit $SUBMIT xenos-gpu $XGPU saver-wake $WAKE fork-storm.sh $STORMSUM' ]"
crit "B3 the keys: XL3S's five and the play's four true, the watchdog 25000, the submit sizes 7680 and 15360, the present priority and the Tiger memory key absent" \
     "( for k in XenosGPUCachedReadbackWindowServer XenosGPUCursorTest XenosGPUEdramInit XenosGPUScreen XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do grep -q \"^keys counter: \$k true\$\" $F || exit 1; done ) && grep -q '^keys counter: XenosGPUFullScreenWatchdogMS 25000\$' $F && grep -q '^keys counter: XenosGPUSubmitWords 7680\$' $F && grep -q '^keys counter: XenosGPUSubmitWordsFullScreen 15360\$' $F && grep -q '^keys counter: XenosGPUPresentPriority absent\$' $F && grep -q '^keys counter: XenosGPUTigerMemory absent\$' $F"
crit "B4 the desktop: WindowServer, loginwindow, Finder, Dock; no panic.log; the pointer moved and no screen saver after it" \
     "( for p in WindowServer loginwindow Finder Dock; do grep -q \"^process \$p: [0-9][0-9]*\$\" $F || exit 1; done ) && [ \"\$(v $F panic)\" = 0 ] && grep -qE '^saver: before [0-9]+, move exit 0, after 0 ' $F"
crit "B5 no load, client or game of an earlier run" "[ \"\$(v $F 'earlier load')\" = 'storm 0, client 0, game 0' ]"
# One look's client: three sizes, 1000 of 1000 each, lost 0, PASS, exit 0, no watchdog; its window: no refusal, no hang.
client_ok() {
  [ "$(grep -cE '^client: +(1|4096|7680) words: 1000 of 1000 accepted, 1000 completed within [0-9]+ ms, lost 0$' "$1")" = 3 ] &&
  [ "$(grep '^client: ' "$1" | tail -1)" = 'client: gs1-submit: PASS' ] && grep -q '^client exit: 0$' "$1" &&
  ! grep -q '^client: WATCHDOG' "$1" && grep -qE '^client log: [0-9]+ lines, rotated [0-9]+, refused 0, stall [0-9]+, hang 0$' "$1"
}
crit "B6 the client's first run: 1000 of 1000 at each size, lost 0, PASS; no refusal and no hang line in its window" "client_ok $F"
[ $fail = 1 ] && { stopwhy="a start check failed: $(grep -m1 '^FAIL' "$R" | cut -c6-120)"; say "DN STOP: $stopwhy"; exit 1; }
ip=$($S -G xbox 2>/dev/null | awk '$1 == "hostname" {print $2}')
[ -n "$ip" ] || { stopwhy="no address for the ping (ssh -G)"; say "DN STOP: $stopwhy"; exit 1; }
started=1   # from here the Xbox may run the storm: every end but a hang stops it
$S xbox "cd $C && { nohup sh fork-storm.sh storm.txt $((MIN + 3)) > storm.err 2>&1 < /dev/null & echo \$! > storm.pid; }; sleep 4; echo \"storm started: pid \$(cat storm.pid), alive \$(ps -axww -o pid,command | awk -v p=\$(cat storm.pid) '\$1 == p && /[f]ork-storm/' | wc -l | tr -d ' '), \$(head -1 storm.txt 2>/dev/null)\"" < /dev/null >> "$F" 2>&1 ||
  { stopwhy="no answer at the storm's start"; say "DN STOP: $stopwhy"; noanswer=1; exit 1; }
grep -q '^storm started: pid [0-9][0-9]*, alive 1, .* B1 fork' "$F" && echo "PASS B7 the storm started" | tee -a "$R" ||
  { echo "FAIL B7 the storm started ($(v $F 'storm started'))" | tee -a "$R"; stopwhy="the storm did not start"; say "DN STOP: $stopwhy"; exit 1; }
t0=$(v $F time | cut -d' ' -f1)
pids0=$(for p in WindowServer loginwindow Finder Dock; do v $F "process $p"; done | tr '\n' ' ')
crash0=$(v $F 'crash logs'); att0=$(sed -n 's/^counter: XenosGPUFullScreenAttaches //p' $F | head -1)
say "STARTED: the storm ($(v $F 'storm started')); the watch until $(date -d @$(( $(date +%s) + MIN * 60 )) '+%F %T'); the start's pids $pids0; crash logs $crash0; full-screen attaches $att0"
$PING -D -O -i 0.2 "$ip" > "$PG" 2>&1 & pp=$!
hb() { $S xbox 'while :; do echo "HB $(date +%T) av=$(sysctl -n hw.availcpu)"; sleep 2; done' < /dev/null 2>&1 \
       | while IFS= read -r l; do echo "$(date +%s) $(date +%T) $l"; done >> "$HB"; }
: > "$HB"; hb 2>/dev/null & hp=$!; hstart=$(date +%s); hrest=0

# judge FILE LABEL: a look against the start and the look before; PASS or FAIL lines into the record; sets stopwhy at a break.
pt=$t0; pb=0; pf=$(sed -n 's/^status: GPU running, \([0-9]*\) frames,.*/\1/p' "$OUT/start-0.txt" | head -1)
judge() {
  local f=$1 n=$2 t b fr r ok=1 c
  j() { if eval "$2"; then echo "PASS $n $1" >> "$R"; else echo "FAIL $n $1" >> "$R"; ok=0; [ "${3:-}" = stop ] && [ -z "$stopwhy" ] && stopwhy="$n: $1"; fi; }
  t=$(v $f time | cut -d' ' -f1); b=$(sed -n 's/^storm: alive [0-9]*, bursts \([0-9]*\),.*/\1/p' $f | head -1)
  fr=$(sed -n 's/^status: GPU running, \([0-9]*\) frames,.*/\1/p' $f | head -1)
  j "L2 hw.availcpu 3" "[ \"\$(v $f availcpu)\" = 3 ]" stop
  j "L3 the four with the start's pids ($pids0)" "[ \"\$(for p in WindowServer loginwindow Finder Dock; do v $f \"process \$p\"; done | tr '\n' ' ')\" = '$pids0' ]" stop
  j "L4 no panic.log" "[ \"\$(v $f panic)\" = 0 ]" stop
  if [ "${3:-}" != noclient ]; then j "L5 the client: 1000 of 1000 at each size, lost 0, PASS; no refusal, no hang line" "client_ok $f" stop; fi
  j "L6 no GPU hang line since the last look" "grep -qE '^since: rotated [01], lines [0-9]+, XenosGPU [0-9]+, hang 0, ' $f" stop
  local dt=$(( ${t:-$pt} - pt ))
  if [ "${3:-}" != noclient ]; then j "L7 the storm alive ($b bursts)" "grep -q '^storm: alive 1, ' $f" stop; fi
  r=$(awk -v a="${pf:-x}" -v b="${fr:-x}" -v t="${t:-x}" -v pt=$pt 'BEGIN { if (a ~ /^[0-9]+$/ && b ~ /^[0-9]+$/ && t ~ /^[0-9]+$/ && t > pt) printf "%.1f", (b - a) / (t - pt); else print "none" }')
  if [ $dt -ge $MINDT ]; then   # the rates over at least MINDT s (the final look can follow a STOP within seconds)
    if [ "${3:-}" != noclient ]; then
      j "L7 the storm: $b bursts, at least 10 a minute over the $dt s since the last look" \
        "awk -v b='${b:-x}' -v pb=$pb -v d=$dt 'BEGIN { exit !(b ~ /^[0-9]+\$/ && (b - pb) * 60 >= 10 * d) }'" stop
    fi
    j "L8 the desktop's present: frames ${pf:-none} to ${fr:-none}, risen" "awk -v a='${pf:-x}' -v b='${fr:-x}' 'BEGIN { exit !(a ~ /^[0-9]+\$/ && b ~ /^[0-9]+\$/ && b > a) }'" stop
    j "L8 the desktop's present: $r a second since the last look (at least 10)" "awk -v r='$r' 'BEGIN { exit !(r ~ /^[0-9.]+\$/ && r >= 10) }'"
  else
    echo "NOTE $n L7's and L8's rates not judged: $dt s since the last look (under $MINDT); frames ${pf:-none} to ${fr:-none}, bursts $pb to ${b:-none}" >> "$R"
  fi
  j "L9 the pointer moved (exit 0) and no screen saver after it" "grep -qE '^saver: before [0-9]+, move exit 0, after 0 ' $f"
  c=$(v $f 'crash logs'); j "L10 no new crash report (${c:-none}, the start $crash0)" "[ '${c:-x}' = '$crash0' ]"
  j "L11 no stall line since the last look" "grep -qE '^since: rotated [01], lines [0-9]+, XenosGPU [0-9]+, hang [0-9]+, stall 0, ' $f"
  echo "$n: $( [ $ok = 1 ] && echo PASS || echo FAIL ); $(v $f 'time' | cut -d' ' -f2); $(v $f saver); storm $b bursts; present $r a second; $(v $f vm); $( [ "${3:-}" = noclient ] || echo "$(sed -n 's/^client:   frames \([0-9]*\) in \([0-9.]*\) s (\([0-9.]*\) a second).*/\3/p' $f | tr '\n' ' ' | sed 's/ $//; s/ /, /g' | sed 's/^/client rates /') a second; waits at 7680 $(awk '/^client: +7680 words:/ {on = 1} on && /1000 us or more:/ {print $NF; exit}' $f); ")logger $(v $f logger)" >> "$R"
  [ "${3:-}" = noclient ] || { pt=${t:-$pt}; pb=${b:-$pb}; pf=${fr:-$pf}; }
  return 0
}
# watch_until EPOCH: the heartbeat every 2 s; 0 at the time, 3 at a hang, 4 at .endnow
watch_until() {
  local now age t
  while [ "$(date +%s)" -lt "$1" ]; do
    sleep 2; now=$(date +%s)
    [ -f "$OUT/.endnow" ] && return 4
    t=$(tail -n 50 "$HB" | grep ' HB [0-9]' | tail -1 | cut -d' ' -f1); [ -z "$t" ] && t=$hstart; age=$((now - t))
    if [ $age -ge 10 ] && ! kill -0 "$hp" 2>/dev/null && [ $((now - hrest)) -ge 20 ]; then
      echo "$(date '+%F %T') the heartbeat session ended (age $age s); restarting it" >> "$R"; hb 2>/dev/null & hp=$!; hrest=$now
    fi
    [ $age -ge "$HANG_S" ] && { stopwhy="no heartbeat for $age s at $(date +%T)"; return 3; }
  done
  return 0
}
hangrec() {   # what a hang leaves: the last heartbeat, ping and the lead's logger, all on this computer
  say "HANG: $stopwhy"
  { echo "last heartbeat: $(grep ' HB [0-9]' "$HB" | tail -1)"
    echo "last ping reply: $(grep 'bytes from' "$PG" | tail -1 | cut -c1-80); replies in the last 10 s: $(awk -F'[][]' -v n=$(date +%s) '/bytes from/ { if ($2 + 0 > n - 10) c++ } END { print c + 0 }' "$PG")"
    logger_read 3 5; } | tee -a "$R"
}
end_why=time
k=1; next=$((hstart + LOOK_S)); endat=$((hstart + MIN * 60))
while :; do
  [ $next -gt $endat ] && next=$endat
  watch_until $next; w=$?
  [ $w = 3 ] && { hangrec; noanswer=1; exit 3; }
  [ $w = 4 ] && { end_why="the lead's .endnow at $(date +%T)"; break; }
  [ $next -ge $endat ] && break
  if ! T=720 remote look $k; then
    say "look $k did not run through; again in $RETRY_S s"
    watch_until $(( $(date +%s) + RETRY_S )); w=$?
    [ $w = 3 ] && { hangrec; noanswer=1; exit 3; }
    if ! T=720 remote look $k; then stopwhy="look $k twice without its end"; hangrec; noanswer=1; exit 3; fi
    echo "look $k: answered at the second try" >> "$R"
  fi
  judge "$OUT/look-$k.txt" "look $k"
  grep "^look $k: " "$R" | tail -1 | cut -c1-160
  if [ -n "$stopwhy" ]; then end_why="STOP: $stopwhy"; break; fi
  k=$((k + 1)); next=$((next + LOOK_S))
done
say "END of the watch: $end_why"
if T=720 remote final $k; then judge "$OUT/final-$k.txt" "final"; else
  stopwhy="the final look without its end"; hangrec; noanswer=1; exit 3; fi
$S xbox "[ -f $C/storm.pid ] && kill \$(cat $C/storm.pid) 2>/dev/null; sleep 2; ps -axww -o command | grep -c '[f]ork-storm'" < /dev/null | sed 's/^/storm processes after the stop: /' >> "$R"
bash "$HEALTH" "$OUT/health.txt" > "$OUT/health.out" 2>&1; echo "health exit: $?" >> "$R"
grep -h -e '^HEALTH' -e '^crash logs' -e '^heap: ' "$OUT/health.out" "$OUT/health.txt" 2>/dev/null | sort -u >> "$R"
grep -q '^HEALTH FAIL: SSH' "$OUT/health.out" && { stopwhy="no answer at health"; hangrec; noanswer=1; exit 3; }
if T=300 remote again $k; then judge "$OUT/again-$k.txt" "again" noclient; else stopwhy="the last look without its end"; hangrec; noanswer=1; exit 3; fi
$S xbox "cat $C/storm.txt" < /dev/null > "$OUT/storm.txt" 2>/dev/null
lstop

# The verdict, written before the run (queue row 311).
hbgap=$(awk '/ HB [0-9]/ { if (p && $1 - p > g) g = $1 - p; p = $1 } END { print g + 0 }' "$HB")
pggap=$(awk -F'[][]' '/bytes from/ { t = $2 + 0; if (p && t - p > g) g = t - p; p = t } END { printf "%.1f", g }' "$PG")
looks=$(grep -cE '^look [0-9]+: (PASS|FAIL);' "$R")
fails() { grep -E "^FAIL (look [0-9]+|final|again) $1 " "$R" | head -2 | cut -c6-140 | tr '\n' ';'; }
N() { if [ -z "$2" ]; then echo "PASS $1" | tee -a "$R"; else echo "FAIL $1: $2" | tee -a "$R"; fi; }
mins=$(( ($(date +%s) - hstart) / 60 ))
pgn=$(grep -c 'bytes from' "$PG")
N "N1 no hang: $looks looks and the final, $mins minutes of the watch ($end_why), the longest heartbeat gap $hbgap s and ping reply gap $pggap s (at most $GAP_S), $pgn ping replies" \
  "$( [ "$end_why" = time ] || echo "ended by $end_why; " )$( [ "$pgn" -gt 0 ] || echo 'no ping reply; ' )$(awk -v a=$hbgap -v b=$pggap -v g=$GAP_S 'BEGIN { if (a > g || b > g) print "a gap above the limit" }')$(grep -q 'answered at the second try' "$R" && echo '; a look answered only at the second try')"
N "N2 the system at every look and at the end: the four with the start's pids, no panic.log, 3 processors, 0 new crash reports" "$(fails L2)$(fails L3)$(fails L4)$(fails L10)"
N "N3 the GPU: every look's client 1000 of 1000 at each size, lost 0, PASS; 0 GPU hang and 0 stall lines from the start to the end; the present at least 10 a second between looks; no full-screen attach during the night" \
  "$(fails L5)$(fails L6)$(fails L11)$(fails L8)$(a=$(sed -n 's/^counter: XenosGPUFullScreenAttaches //p' "$OUT/again-$k.txt" | head -1); [ "${a:-x}" = "$att0" ] || echo "full-screen attaches $att0 at the start, ${a:-none} at the end")"
N "N4 the load and the pointer: the storm alive at every look, at least 10 bursts a minute; the pointer moved at every look and no screen saver after it" "$(fails L7)$(fails L9)"
N "N5 health at the end" "$(grep -q '^HEALTH PASS' "$R" || echo 'not HEALTH PASS')"
echo "recorded: the client's rates at 7680 words and its millisecond waits per look; the present's rate; vm_stat; the logger's pid and CPU time (lines 'look N:' above)" >> "$R"
if [ "$end_why" = time ] && ! grep -q '^FAIL N' "$R"; then say "dn2 night: PASS"
elif [ "${end_why#the lead}" != "$end_why" ] && [ "$(grep -c '^FAIL N' "$R")" = 1 ] && grep -q '^FAIL N1 ' "$R"; then
  say "dn2 night: ENDED EARLY by the lead's word after $mins minutes, N2 to N5 PASS (not a pass of the night)"
else say "dn2 night: FAIL"; fi
