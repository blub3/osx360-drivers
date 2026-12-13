#!/bin/bash
# a3p-start.sh OUTDIR [+MINUTES | HH:MM, default +420] (platform, 2026-12-13): the long run on an a3p boot under
# fork-storm.sh. a3p is the default au11 with only XenonPlatform's Info.plist changed (XA3P.MKE): XenonPE's
# thread mask is 0x15, so PIR 2 and PIR 4 start during boot as logical 1 and 2, and PIR 1, 3, 5 stay parked.
# The owner's question of 17:10 on 2026-12-13 ("three processors as the default (0,2,4)"); docs/platform-log.md,
# 2026-12-13 "a3p".
# Needs the desk held by platform and OWNER_WORDS='the owner's own words for this run, with their time'.
#   1. copies the four Xbox-side scripts (storm-after.sh, fork-storm.sh, smp6r-rec.pl, kwread.pl) into
#      ~/osx360-platform/smp6r on the Xbox and checks them there by MD5
#   2. the checks (about 20 s); any FAIL: nothing started
#      A1 XenonPE: XenonSMPThread2 and 4 Yes; XenonSMPThread1, 3, 5 and XenonSMPDeferStart No (an a3p boot)
#      A2 system.log: "SMP enabled for thread mask 0x15", 0 to 600 s after this boot
#      A3 hw.ncpu 3 and hw.availcpu 3
#      A4 WindowServer, loginwindow, Dock and Finder run; no panic.log; no Xenos kext loaded
#      A5 the four scripts on the Xbox have the host's MD5s
#   3. announces the start in a desk note, waits 5 s, then smp6r-run.sh, detached from this shell (setsid nohup):
#      CPUS=none START_AV=3 LOAD=storm-after.sh KW=1, base 60 s, the main watch until END; no processor is
#      stopped at the end (the boot started them; the base state needs a shutdown and an eject start)
#   4. waits for the run, prints how it ended (exit 0 time up, 3 STOP, 2 a start step failed), and notes it
# a3p-start.sh --wait OUTDIR: only step 4, for a run already started (the waiting shell was lost).
# End early, on the lead's word: touch OUTDIR/.endnow (the run then ends as at END: records, check).
# Dry run: DESK (a stub desk.sh) and RUNNER (a stub for smp6r-run.sh) may be set; put a fake ssh, scp and ping
# first in PATH. Never against the Xbox without the claim.
export LC_ALL=C; set -u
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
RUNNER=${RUNNER:-$here/smp6r-run.sh}
note() { "$DESK" note platform "$1" > /dev/null 2>&1; }
waitrun() {
  local o=$1 p r
  p=$(cat "$o/run.pid" 2>/dev/null)
  while [ ! -f "$o/exit.code" ]; do
    if [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null; then sleep 2; [ -f "$o/exit.code" ] && break
      echo "$(date '+%F %T') the run process $p ended without an exit code"; tail -5 "$o/run.log"; return 9; fi
    sleep 10
  done
  r=$(cat "$o/exit.code")
  echo "$(date '+%F %T') the run ended with exit $r"
  grep -e STOP -e FAIL -e 'TIME UP' -e 'END NOW' -e SUMMARY -e RUNNING -e PASS "$o/run.log" | tail -12
  case "$r" in
    0) note "a3p run END: exit 0 at $(date +%T); $(grep -e SUMMARY "$o/run.log" | tail -1 | cut -d' ' -f3- | cut -c1-300)";;
    3) note "a3p run HANG: $(grep 'STOP:' "$o/run.log" | tail -1 | cut -d' ' -f3- | cut -c1-300); nothing more until the owner's photo";;
    *) note "a3p run exit $r: $(grep -e FAIL "$o/run.log" | tail -1 | cut -d' ' -f3- | cut -c1-300)";;
  esac
  return "$r"
}
if [ "${1:-}" = --wait ]; then waitrun "${2:?usage: a3p-start.sh --wait OUTDIR}"; exit $?; fi
out=${1:?usage: OWNER_WORDS=... a3p-start.sh OUTDIR [+MIN|HH:MM]}; end=${2:-+420}
case "$out" in /*) ;; *) out=$PWD/$out ;; esac
words=${OWNER_WORDS:-}; [ -n "$words" ] || { echo "FAIL: no OWNER_WORDS; nothing done"; exit 2; }
[ -x "$DESK" ] || { echo "FAIL: no desk.sh at $DESK; set DESK"; exit 2; }
"$DESK" status | grep -q '^  thread=platform$' || { echo "FAIL: the desk is not held by platform; nothing done"; exit 2; }
[ -e "$out/run.log" ] && { echo "FAIL: $out has a run already; nothing done"; exit 2; }
base=60
case "$end" in +[0-9]*) endat=$(( $(date +%s) + base + 30 + ${end#+} * 60 ));; *) endat=$(date -d "today $end" +%s) || exit 2;; esac
left=$(( endat - $(date +%s) - base - 30 ))
[ $left -ge 600 ] || { echo "FAIL: less than 10 min of the main watch before $end; nothing done"; exit 2; }
min=$(( (left + 59) / 60 ))
mkdir -p "$out"; C=$out/checks.txt
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5"
F="storm-after.sh fork-storm.sh smp6r-rec.pl kwread.pl"
want=$(cd "$here" && md5sum $F | cut -c1-32 | tr '\n' ' ' | sed 's/ $//')
{ echo "$(date '+%F %T') a3p checks; the owner's words: $words"; "$DESK" state 2>&1 | sed 's/^/state: /'; } > "$C"
timeout 60 ssh $S xbox 'mkdir -p osx360-platform/smp6r' >> "$C" 2>&1 \
  && (cd "$here" && timeout 60 scp -q $S $F xbox:osx360-platform/smp6r/) >> "$C" 2>&1 \
  || echo "COPY FAILED" >> "$C"
timeout 60 ssh $S xbox "sh -s" >> "$C" 2>&1 <<'EOF'
echo "BOOT $(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/; s/[^0-9].*//')"
echo "NCPU $(sysctl -n hw.ncpu) $(sysctl -n hw.availcpu)"
m=$(grep 'SMP enabled for thread mask' /var/log/system.log | tail -1)
echo "MASKT $(echo "$m" | cut -c1-15)"
echo "MASK $(echo "$m" | sed 's/.*thread mask //')"
echo "KEYS $(ioreg -c XenonPE -w0 | grep -E '"XenonSMP(Thread[1-5]|DeferStart)"' | sed 's/^[ |]*//' | tr -d '"' | sed 's/^XenonSMP//; s/ = /=/' | sort | tr '\n' ' ')"
echo "KEXTS $(kextstat | grep -v com.apple | tail -n +2 | tr -s ' ' | cut -d' ' -f7,8 | tr '\n' ' ')"
echo "PANIC $(ls /Library/Logs/panic.log 2>/dev/null | wc -l | tr -d ' ')"
echo "PIDS $(ps -axco pid,command | egrep ' (WindowServer|loginwindow|Dock|Finder|ScreenSaverEngine)$' | sed 's/^ *//' | tr ' \n' '= ')"
echo "MD5 $(cd osx360-platform/smp6r && md5 -q storm-after.sh fork-storm.sh smp6r-rec.pl kwread.pl | tr '\n' ' ')"
EOF
v() { grep "^$1 " "$C" | tail -1 | cut -d' ' -f2- | sed 's/ *$//'; }
bt=$(v BOOT); ok=1
res() { echo "$1: $2 ($3)" | tee -a "$C"; [ "$2" = PASS ] || ok=0; }
since() { local t; t=$(date -d "$1" +%s 2>/dev/null) || { echo -1; return; }; echo $(( t - bt )); }
k=$(v KEYS)
[ "$k" = "DeferStart=No Thread1=No Thread2=Yes Thread3=No Thread4=Yes Thread5=No" ] \
  && res A1 PASS "XenonSMP $k" || res A1 FAIL "XenonSMP '$k', want DeferStart=No Thread1=No Thread2=Yes Thread3=No Thread4=Yes Thread5=No"
d=$(since "$(v MASKT)")
[ "$(v MASK)" = 0x15 ] && [ "$d" -ge 0 ] && [ "$d" -le 600 ] \
  && res A2 PASS "thread mask 0x15, ${d} s after the boot" || res A2 FAIL "thread mask '$(v MASK)', ${d} s after the boot (0x15, 0 to 600 s wanted)"
[ "$(v NCPU)" = "3 3" ] && res A3 PASS "hw.ncpu 3, hw.availcpu 3" || res A3 FAIL "hw.ncpu and hw.availcpu '$(v NCPU)', want 3 3"
p=$(v PIDS)
echo "$p" | grep -q '=WindowServer' && echo "$p" | grep -q '=loginwindow' && echo "$p" | grep -q '=Dock' \
  && echo "$p" | grep -q '=Finder' && [ "$(v PANIC)" = 0 ] && ! v KEXTS | grep -qi xenos \
  && res A4 PASS "$p; no panic.log; kexts: $(v KEXTS)" || res A4 FAIL "$p; panic.log: $(v PANIC); kexts: $(v KEXTS)"
[ "$(v MD5)" = "$want" ] && ! grep -q 'COPY FAILED' "$C" \
  && res A5 PASS "the four scripts as the host's" || res A5 FAIL "on the Xbox '$(v MD5)', want '$want'$(grep -q 'COPY FAILED' "$C" && echo '; the copy failed')"
[ $ok = 1 ] || { echo "FAIL: a check failed; nothing started (read $C)"; note "a3p run: a check failed, nothing started: $(grep -e ': FAIL' "$C" | head -1 | cut -c1-250)"; exit 2; }
note "ANNOUNCED: the a3p run (PIR 0, 2, 4 from the boot) starts in 5 s: fork-storm.sh, the main watch until $(date -d @$endat '+%F %T'); the owner's words: $words"
echo "$(date '+%F %T') announced; 5 s"; sleep 5
echo "$(date '+%F %T') a3p start: three processors from the boot, base $base s, main watch until $(date -d @$endat '+%F %T'), MINUTES $min for the Xbox-side timers; the owner's words: $words" | tee "$out/start.txt"
CPUS=none START_AV=3 KW=1 STOP_AFTER=0 LOAD=storm-after.sh END_AT=$endat setsid nohup bash -c \
  'echo $$ > "$2/run.pid"; r=$1; shift; "$r" "$@"; echo $? > "$1/exit.code"' _ "$RUNNER" "$out" "$base" "$min" \
  > "$out/nohup.out" 2>&1 < /dev/null &
sleep 2; echo "the run's pid $(cat "$out/run.pid" 2>/dev/null); run.log: $out/run.log"
waitrun "$out"
