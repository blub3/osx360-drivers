#!/bin/bash
# r3-start.sh OUTDIR [END HH:MM | +MINUTES, default 16:00]: R3, part B's three processors (PIR 0, 1, 2) with the
# hang watch d17 on hw16, XenosGPU not loaded (docs/platform-log.md, 2026-12-10 "R3: criteria").
# 2026-12-10, for R2 under d18 (hw18; the entry "R2: criteria"): RUN=R2 RCPUS="2 4" RSTOPS="4 2"
#   DLINE='Hang watch d18 (' LIVE=1; END "+480" is 480 minutes of the main watch from the start.
#   LIVE=1 adds H6: the live row's drawing time on PIR 0 over the H3 reads, at most 10 ms a second, and
#   its longest draw at most 20,000 ticks (0.4 ms).
# Needs the desk held by platform and OWNER_WORDS='the owner's own words for this run, with their time'.
#   1. the checks on one processor (H1, H3, H4, H5 of R3's criteria, about 30 s); any FAIL: nothing started
#   2. smp6r-run.sh, detached from this shell (setsid nohup: it outlives the app, not the PC): 120 s on one
#      processor, then PIR 2, then PIR 1 (2 s apart), the main watch until END; at the end PIR 1, then
#      PIR 2 stopped (STOP_AFTER=1)
#   3. waits for the run and prints how it ended (exit 0 time up, 3 STOP, 2 a start step failed)
# r3-start.sh --wait OUTDIR: only step 3, for a run already started (the waiting shell was lost).
# End early, on the lead's word: touch OUTDIR/.endnow (the run then ends as at END: records, check, stops).
export LC_ALL=C; set -u
here=$(cd "$(dirname "$0")" && pwd)
waitrun() {
  local o=$1 p
  p=$(cat "$o/run.pid" 2>/dev/null)
  while [ ! -f "$o/exit.code" ]; do
    if [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null; then sleep 2; [ -f "$o/exit.code" ] && break
      echo "$(date '+%F %T') the run process $p ended without an exit code"; tail -5 "$o/run.log"; return 9; fi
    sleep 10
  done
  echo "$(date '+%F %T') the run ended with exit $(cat "$o/exit.code")"
  grep -e STOP -e FAIL -e 'TIME UP' -e 'END NOW' -e SUMMARY -e '^.* T[0-9]' -e PASS "$o/run.log" | tail -12
  return "$(cat "$o/exit.code")"
}
if [ "${1:-}" = --wait ]; then waitrun "${2:?usage: r3-start.sh --wait OUTDIR}"; exit $?; fi
out=${1:?usage: OWNER_WORDS=... r3-start.sh OUTDIR [HH:MM|+MIN]}; end=${2:-16:00}
RUN=${RUN:-R3}; RCPUS=${RCPUS:-2 1}; RSTOPS=${RSTOPS:-1 2}; LIVE=${LIVE:-0}
DLINE=${DLINE:-Hang watch d17 (status row at every check, kept from the screen copy)}
case "$out" in /*) ;; *) out=$PWD/$out ;; esac
words=${OWNER_WORDS:-}; [ -n "$words" ] || { echo "FAIL: no OWNER_WORDS; nothing done"; exit 2; }
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
[ -x "$DESK" ] || { echo "FAIL: no desk.sh at $DESK; set DESK"; exit 2; }
"$DESK" status | grep -q '^  thread=platform$' || { echo "FAIL: the desk is not held by platform; nothing done"; exit 2; }
[ -e "$out/run.log" ] && { echo "FAIL: $out has a run already; nothing done"; exit 2; }
base=120
case "$end" in +[0-9]*) endat=$(( $(date +%s) + base + 30 + ${end#+} * 60 ));; *) endat=$(date -d "today $end" +%s) || exit 2;; esac
left=$(( endat - $(date +%s) - base - 30 ))
[ $left -ge 600 ] || { echo "FAIL: less than 10 min of the main watch before $end; nothing done"; exit 2; }
min=$(( (left + 59) / 60 ))
mkdir -p "$out"; C=$out/checks.txt
{ echo "$(date '+%F %T') $RUN checks; the owner's words: $words"; "$DESK" state 2>&1 | sed 's/^/state: /'; } > "$C"
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5"
timeout 60 ssh $S xbox "DLINE='$DLINE' sh -s" >> "$C" 2>&1 <<'EOF'
echo "BOOT $(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/; s/[^0-9].*//')"
echo "AVAIL $(sysctl -n hw.availcpu)"
echo "D17 $(grep -F "$DLINE" /var/log/system.log | tail -1 | cut -c1-15)"
echo "INST $(grep 'Hang watch installed on perfIntHook' /var/log/system.log | tail -1 | cut -c1-15)"
echo "KEXTS $(kextstat | grep -v com.apple | tail -n +2 | tr -s ' ' | cut -d' ' -f7,8 | tr '\n' ' ')"
echo "PANIC $(ls /Library/Logs/panic.log 2>/dev/null | wc -l | tr -d ' ')"
echo "PIDS $(ps -axco pid,command | egrep ' (WindowServer|loginwindow|Dock|Finder|ScreenSaverEngine)$' | sed 's/^ *//' | tr ' \n' '= ')"
for i in 1 2 3 4 5; do
  echo "HW $(date +%T) $(ioreg -c XenonPE -w0 | grep XenonHangWatch | sed 's/^[ |]*//' | tr -d '"' | sed 's/^XenonHangWatch//; s/ = /=/' | tr '\n' ' ')"
  [ $i -lt 5 ] && sleep 3
done
EOF
v() { grep "^$1 " "$C" | tail -1 | cut -d' ' -f2-; }
bt=$(v BOOT); ok=1
res() { echo "$1: $2 ($3)" | tee -a "$C"; [ "$2" = PASS ] || ok=0; }
since() { local t; t=$(date -d "$1" +%s 2>/dev/null) || { echo -1; return; }; echo $(( t - bt )); }
d=$(since "$(v D17)"); i=$(since "$(v INST)")
[ "$d" -ge 0 ] && [ "$d" -le 600 ] && [ "$i" -ge 0 ] && [ "$i" -le 600 ] && v KEXTS | grep -q 'XenonPlatform (0.0.5)' \
  && res H1 PASS "watch line ${d} s and the install line ${i} s after the boot; XenonPlatform 0.0.5" \
  || res H1 FAIL "watch line ${d} s, install line ${i} s after the boot (0 to 600 wanted); kexts: $(v KEXTS)"
awk -v f0="${FIRES0:-0}" '/^HW /{n++; for(k=3;k<=NF;k++){split($k,a,"="); if(a[1]=="Fires"&&a[2]!=f0)bad=bad" fires="a[2];
  if(a[1]=="AliveTicks"){if(a[2]+0>500000)bad=bad" alive="a[2]; al=al" "a[2]}
  if(a[1]=="Checks"){if(c!=""&&a[2]+0<=c)bad=bad" checks-not-rising"; c=a[2]+0; cs=cs" "a[2]}}}
  END{if(n!=5)bad=bad" reads="n; print (bad==""?"PASS":"FAIL") "|5 reads: AliveTicks" al "; Checks" cs (bad==""?"":"; bad:" bad)}' "$C" > "$out/.h3"
res H3 "$(cut -d'|' -f1 "$out/.h3")" "$(cut -d'|' -f2- "$out/.h3")"; rm -f "$out/.h3"
p=$(v PIDS)
echo "$p" | grep -q '=WindowServer' && echo "$p" | grep -q '=loginwindow' && echo "$p" | grep -q '=Dock' \
  && echo "$p" | grep -q '=Finder' && [ "$(v PANIC)" = 0 ] \
  && res H4 PASS "$p; no panic.log" || res H4 FAIL "$p; panic.log: $(v PANIC)"
[ "$(v AVAIL)" = 1 ] && ! v KEXTS | grep -qi xenos \
  && res H5 PASS "one processor; XenosGPU not loaded" || res H5 FAIL "hw.availcpu $(v AVAIL); kexts: $(v KEXTS)"
if [ "$LIVE" = 1 ]; then
  awk '/^HW /{split($2,t,":"); s=t[1]*3600+t[2]*60+t[3]; for(k=3;k<=NF;k++) if($k ~ /^Live=/){split(substr($k,6),a,"/"); if(!n){s0=s;l0=a[1]} s1=s;l1=a[1]; if(!n)m0=a[2]+0; if(a[2]+0>m)m=a[2]+0; n++}}
    END{if(n<2||s1<=s0){print "FAIL|no XenonHangWatchLive in the reads"; exit} r=(l1-l0)/(s1-s0)/50000
      # T10 (2026-12-11): the longest draw is the maximum since the boot; a second run in one boot carries the first one.
      # Above 20,000 and unchanged during the reads, it comes from before them: noted, and H6 judged on the rate alone.
      if(m<=20000||m>m0){ok=(r<=10&&m<=20000); w=sprintf("the longest draw %d ticks", m)}
      else{ok=(r<=10); w=sprintf("the longest draw %d ticks unchanged in the reads: the boot maximum from before, not judged", m)}
      printf "%s|PIR 0 drew %.2f ms a second over %d s, %s\n", ok?"PASS":"FAIL", r, s1-s0, w}' "$C" > "$out/.h6"
  res H6 "$(cut -d'|' -f1 "$out/.h6")" "$(cut -d'|' -f2- "$out/.h6")"; rm -f "$out/.h6"
fi
[ $ok = 1 ] || { echo "FAIL: a check failed; nothing started (read $C)"; exit 2; }
echo "$(date '+%F %T') $RUN start: CPUS=\"$RCPUS\" base $base s, main watch until $(date -d @$endat '+%F %T'), MINUTES $min for the Xbox-side timers; the owner's words: $words" | tee "$out/start.txt"
CPUS="$RCPUS" KW=1 STOP_AFTER=1 STOP_LIST="$RSTOPS" END_AT=$endat setsid nohup bash -c \
  'echo $$ > "$2/run.pid"; r=$1; shift; "$r" "$@"; echo $? > "$1/exit.code"' _ "$here/smp6r-run.sh" "$out" "$base" "$min" \
  > "$out/nohup.out" 2>&1 < /dev/null &
sleep 2; echo "the run's pid $(cat "$out/run.pid" 2>/dev/null); run.log: $out/run.log"
waitrun "$out"
