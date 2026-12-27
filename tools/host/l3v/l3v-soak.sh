#!/bin/bash
# l3v-soak.sh OUTDIR [+MINUTES | HH:MM, default +420] (platform, 2026-12-27): V6 of queue row 226, l3v's night:
# 420 minutes under load on a fresh l3v boot (three processors, PIR 0, 2, 4 from the boot; the AltiVec emulator
# with its cold path). Built on a3p's night (smp6r/a3p-start.sh, smp6r-run.sh). docs/platform-log.md, 2026-12-27.
# Needs platform's claim and OWNER_WORDS='the owner's own words for this night, with their time' (rule 12).
#   1. prepares on this PC: a frozen copy of the runner, the judges and the Xbox-side files in OUTDIR/frozen;
#      cgbench and avmig from the G5, checked by MD5; avmig's reference from 7aa788b, checked by SHA-1
#   2. copies the Xbox-side files into ~/osx360-platform/smp6r and checks (about 30 s); any FAIL: nothing started
#      B1 V1 PASS on this boot (l3v-judge.py v1: the hook and its registry, vectorunit 1, three processors,
#         real_ncpus and the three per_procs by /dev/kmem, the keys, the GUI, the counters at 0)
#      B2 the seven files on the Xbox have the host's MD5s (cgbench 0ae8069e, avmig f994b8b4)
#      B3 the four temperatures read, below SC-1's limits
#      B4 no load of an earlier run (fork-storm, storm-av, cgbench, avmig, the recorder)
#   3. a desk note ANNOUNCED, 5 s, then the frozen smp6r-run.sh, detached (setsid nohup): CPUS=none START_AV=3
#      KW=1 STOP_AFTER=0 LOAD=storm-av.sh HANG_S=300, base 60 s, the main watch until the end
#   4. while it runs: every 10 s SC-1's watch on the recorder's TEMP lines (l3v-soak-judge.py sc1); every 15 min
#      a look: l3v-probe.pl, V3 against the look before (--claimed --limits --nocrash), the loads' exit codes.
#      A break of either: STOP (the loads killed, OUTDIR/.endnow, a desk note); the run then ends as at its end
#   5. at the end (not after a hang): the loads ended, V3 from the start to the end, the loads' files and the new
#      crash reports fetched, HEALTH (--no-gpu-suite), l3v-soak-judge.py final (N1 to N5), a desk note.
#      After a hang (the runner's exit 3): a desk note, and nothing more on the Xbox: the owner's photo first.
# l3v-soak.sh --wait OUTDIR: steps 4 and 5 for a run already started (the waiting shell was lost).
# End early, on the lead's word: touch OUTDIR/.endnow (the run then ends as at its end; N1 fails: no TIME UP).
# Dry run (l3v/dry/run-dry-soak.sh): DESK, HEALTH, SSH, SCP, G5_CGBENCH, G5_AVMIG, WANT_CGBENCH, WANT_AVMIG,
# LOOK_S, SC1_S, BASE_S, MIN_WATCH_S, HANG_S and HB_GAP_MAX may be set. Never against the Xbox without the claim.
export LC_ALL=C; set -u
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
HEALTH=${HEALTH:-$here/../../../../drivers-lead/tools/host/xbox-health.sh}
SSH=${SSH:-ssh}; SCP=${SCP:-scp}
G5_CGBENCH=${G5_CGBENCH:-osx360-build/platform/avspeed/cgbench}; WANT_CGBENCH=${WANT_CGBENCH:-0ae8069e0825ea31942c93f983613dc3}
G5_AVMIG=${G5_AVMIG:-osx360-build/altivec/avmig-tree/avmig/avmig}; WANT_AVMIG=${WANT_AVMIG:-f994b8b4148d5cdc426ab3be36924106}
REF_SHA1=76ba03c56f98bdcfb201546c155476da01b973aa
LOOK_S=${LOOK_S:-900}; SC1_S=${SC1_S:-10}; base=${BASE_S:-60}; MIN_WATCH_S=${MIN_WATCH_S:-600}
HANG=${HANG_S:-300}; HB_GAP_MAX=${HB_GAP_MAX:-60}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
R=osx360-platform/smp6r
XF="storm-av.sh fork-storm.sh smp6r-rec.pl kwread.pl l3v-probe.pl cgbench avmig"
note() { bash "$DESK" note platform "$1" > /dev/null 2>&1; }
say() { echo "$(date '+%F %T') $*" >> "$out/soak.log"; }
killloads() {   # the loads end by their timers; at a stop or the end this makes sure (Tiger has no pkill)
  # "left A B": A of storm.pids' processes still alive, B processes named cgbench or avmig (both 0 wanted; by pid and
  # by name, as this command's own text names the programs)
  timeout 60 $SSH $S -n xbox "cd $R && touch stopnow && kill \$(cat storm.pids 2>/dev/null) 2>/dev/null; killall cgbench avmig 2>/dev/null; sleep 3; a=0; for p in \$(cat storm.pids 2>/dev/null); do kill -0 \$p 2>/dev/null && a=\$((a + 1)); done; echo left \$a \$(ps -axco command | egrep -c '^(cgbench|avmig)\$')" 2>&1 \
    | while IFS= read -r l; do say "[kill] $l"; done
}
stopit() { stopped=1; say "STOP: $1"; note "l3v soak STOP at $(date +%T): $1"; touch "$out/.endnow"; killloads; }
look() {   # look FILE: the probe and the loads' counts
  timeout 120 $SSH $S -n xbox "cd $R && sudo perl l3v-probe.pl; echo LOADS cgexit \$(cat cg1.txt cg2.txt cg3.txt 2>/dev/null | grep '^EXIT ' | grep -vc '^EXIT [0-9]* 0 ') cgruns \$(cat cg1.txt cg2.txt cg3.txt 2>/dev/null | grep -c '^EXIT ') avexit \$(cat avmig.txt 2>/dev/null | grep '^ROUND [0-9]* exit ' | grep -vc ' exit 0 ') avruns \$(cat avmig.txt 2>/dev/null | grep -c '^ROUND [0-9]* exit ') bursts \$(cat load.txt 2>/dev/null | grep -c ' done\$')" > "$1" 2>&1
}
waitrun() {
  local o=$out F=$out/frozen p r k=0 nl prev=$out/probe-start.txt f v stopped= t
  [ -f "$o/look.last" ] && { k=$(cat "$o/look.last"); prev=$o/look-$k.txt; }
  nl=$(( $(date +%s) + LOOK_S )); p=$(cat "$o/run.pid" 2>/dev/null)
  while [ ! -f "$o/exit.code" ]; do
    sleep "$SC1_S"
    [ -f "$o/exit.code" ] && break
    if [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null; then sleep 2; [ -f "$o/exit.code" ] && break
      say "the run process $p ended without an exit code"; note "l3v soak: the runner ended without an exit code"; return 9; fi
    [ -n "$stopped" ] && continue
    grep -q 'RUNNING at' "$o/run.log" 2>/dev/null || continue
    v=$(python3 -I "$F/l3v-soak-judge.py" sc1 "$o/rec-live.txt" "$o/hb.log")
    case "$v" in BREAK*) stopit "SC-1: ${v#BREAK }"; continue;; esac
    [ "$(date +%s)" -ge "$nl" ] || continue
    k=$((k + 1)); nl=$((nl + LOOK_S)); f=$o/look-$k.txt; look "$f"
    if grep -q '^END$' "$f"; then
      python3 -I "$F/l3v-judge.py" v3 "$prev" "$f" --claimed --limits --nocrash > "$o/look-$k.v3" 2>&1
      t=$(python3 -I "$F/l3v-soak-judge.py" loads "$f")
      say "LOOK $k: $(grep '^RESULT' "$o/look-$k.v3"); loads: $t; $(grep '^TEMP' "$f")"
      echo "$k" > "$o/look.last"; prev=$f
      grep -q '^RESULT V3 PASS' "$o/look-$k.v3" || { stopit "V3 at look $k: $(grep '^FAIL' "$o/look-$k.v3" | head -2 | cut -c1-200 | tr '\n' ' ')"; continue; }
      case "$t" in BREAK*) stopit "the loads at look $k: ${t#BREAK }";; esac
    else
      say "LOOK $k: no answer ($(tail -1 "$f" | cut -c1-100)); the heartbeat decides about a hang"
    fi
  done
  r=$(cat "$o/exit.code"); say "the run ended with exit $r"
  case "$r" in
    3) note "l3v soak HANG: $(grep 'STOP:' "$o/run.log" | tail -1 | cut -d' ' -f3- | cut -c1-250); nothing more on the Xbox until the owner's photo"
       say "HANG: nothing more on the Xbox"; return 3;;
    0) ;;
    *) note "l3v soak: the runner's exit $r: $(grep -e FAIL "$o/run.log" | tail -1 | cut -d' ' -f3- | cut -c1-250)"; killloads; return "$r";;
  esac
  killloads
  look "$o/end.txt"
  python3 -I "$F/l3v-judge.py" v3 "$o/probe-start.txt" "$o/end.txt" --claimed --limits --nocrash > "$o/end.v3" 2>&1
  say "END V3: $(grep '^RESULT' "$o/end.v3")"
  mkdir -p "$o/x"
  for x in cg1.txt cg2.txt cg3.txt avmig.txt load.err storm.pids; do timeout 120 $SSH $S -n xbox "cat $R/$x" > "$o/x/$x" 2>/dev/null; done
  timeout 120 $SSH $S -n xbox "cd $R && for f in \$(find /Library/Logs/CrashReporter/ ~/Library/Logs/CrashReporter/ -name '*.crash.log' -newer soak.start 2>/dev/null); do echo \"== \$f\"; cat \"\$f\"; done" > "$o/crash-new.txt" 2>/dev/null
  "$HEALTH" --no-gpu-suite "$o/health-end.txt" > /dev/null 2>&1
  python3 -I "$F/l3v-soak-judge.py" final "$o" > "$o/verdict.txt" 2>&1
  say "VERDICT: $(grep '^RESULT' "$o/verdict.txt")"
  note "l3v soak END at $(date +%T): $(grep '^RESULT' "$o/verdict.txt" | cut -c1-200); $(grep '^FAIL' "$o/verdict.txt" | head -1 | cut -c1-200)"
  grep -q '^RESULT V6 PASS' "$o/verdict.txt"
}
if [ "${1:-}" = --wait ]; then out=${2:?usage: l3v-soak.sh --wait OUTDIR}; waitrun; exit $?; fi
out=${1:?usage: OWNER_WORDS=... l3v-soak.sh OUTDIR [+MIN|HH:MM]}; end=${2:-+420}
case "$out" in /*) ;; *) out=$PWD/$out ;; esac
words=${OWNER_WORDS:-}; [ -n "$words" ] || { echo "FAIL: no OWNER_WORDS; nothing done"; exit 2; }
bash "$DESK" check platform > /dev/null 2>&1 || { echo "REFUSED: platform does not hold the desk; nothing done"; exit 3; }
[ -e "$out/run.log" ] || [ -e "$out/soak.log" ] && { echo "FAIL: $out has a run already; nothing done"; exit 2; }
case "$end" in +[0-9]*) endat=$(( $(date +%s) + base + 30 + ${end#+} * 60 ));; *) endat=$(date -d "today $end" +%s) || exit 2;; esac
left=$(( endat - $(date +%s) - base - 30 ))
[ $left -ge "$MIN_WATCH_S" ] || { echo "FAIL: less than $MIN_WATCH_S s of the main watch before $end; nothing done"; exit 2; }
min=$(( (left + 59) / 60 ))
F=$out/frozen; mkdir -p "$F/x"; : > "$out/soak.log"
printf 'HB_GAP_MAX=%s\nLOOK_S=%s\nMAIN_S=%s\nHANG_S=%s\n' "$HB_GAP_MAX" "$LOOK_S" "$left" "$HANG" > "$out/soak.env"
say "PREPARE: the owner's words: $words; the main watch until $(date -d @$endat '+%F %T') ($left s), looks every $LOOK_S s"
cp "$here/../smp6r/smp6r-run.sh" "$here/../smp6r/smp6r-check.py" "$here/l3v-judge.py" "$here/l3v-soak-judge.py" "$F/" \
  && cp "$here/storm-av.sh" "$here/../smp6r/fork-storm.sh" "$here/../smp6r/smp6r-rec.pl" "$here/../smp6r/kwread.pl" "$here/l3v-probe.pl" "$F/x/" \
  || { echo "FAIL: the frozen copy"; exit 2; }
timeout 120 $SCP -q $S "g5:$G5_CGBENCH" "g5:$G5_AVMIG" "$F/x/" || { echo "FAIL: cgbench and avmig not fetched from the G5"; exit 2; }
for b in cgbench:$WANT_CGBENCH avmig:$WANT_AVMIG; do
  [ "$(md5sum < "$F/x/${b%%:*}" | cut -c1-32)" = "${b#*:}" ] || { echo "FAIL: ${b%%:*}'s MD5 is not ${b#*:}"; exit 2; }
done
git -C "$here" show 7aa788b:altivec/avmig/reference/g5-t6-n20000.txt > "$F/avmig-ref.txt" 2>/dev/null
[ "$(sha1sum < "$F/avmig-ref.txt" | cut -c1-40)" = "$REF_SHA1" ] || { echo "FAIL: avmig's reference (7aa788b) not read or not $REF_SHA1"; exit 2; }
want=$(cd "$F/x" && md5sum $XF | cut -c1-32 | tr '\n' ' ' | sed 's/ $//')
say "PREPARED: $(cd "$F/x" && md5sum $XF | cut -c1-8 | tr '\n' ' ')"
C=$out/checks.txt
{ echo "$(date '+%F %T') l3v soak checks; the owner's words: $words"; bash "$DESK" state platform 2>&1 | sed 's/^/state: /'; } > "$C"
timeout 60 $SSH $S -n xbox "mkdir -p $R" >> "$C" 2>&1 && (cd "$F/x" && timeout 120 $SCP -q $S $XF "xbox:$R/") >> "$C" 2>&1 || echo "COPY FAILED" >> "$C"
look "$out/probe-start.txt"
timeout 60 $SSH $S -n xbox "cd $R && echo MD5 \$(md5 -q $XF | tr '\n' ' ')" >> "$C" 2>&1
# in a call of its own: the command's text must not name the programs it counts (the brackets keep egrep off itself)
timeout 60 $SSH $S -n xbox "echo EARLIER \$(ps -axwwo command | egrep -c '[f]ork-storm|[s]torm-av|[c]gbench|[a]vmig|[s]mp6r-rec')" >> "$C" 2>&1
ok=1; res() { echo "$1: $2 ($3)" | tee -a "$C"; [ "$2" = PASS ] || ok=0; }
python3 -I "$F/l3v-judge.py" v1 "$out/probe-start.txt" > "$out/b1.txt" 2>&1
grep -q '^RESULT V1 PASS' "$out/b1.txt" && res B1 PASS "$(grep '^RESULT' "$out/b1.txt")" \
  || res B1 FAIL "$(grep -e '^FAIL' -e '^RESULT' "$out/b1.txt" | head -3 | tr '\n' ' ' | cut -c1-300)"
m=$(grep '^MD5 ' "$C" | tail -1 | cut -d' ' -f2- | sed 's/ *$//')
[ "$m" = "$want" ] && ! grep -q 'COPY FAILED' "$C" && res B2 PASS "the seven files as the host's" \
  || res B2 FAIL "on the Xbox '$m', want '$want'$(grep -q 'COPY FAILED' "$C" && echo '; the copy failed')"
set -- $(grep '^TEMP ' "$out/probe-start.txt" | tail -1 | cut -d' ' -f2-)
[ $# = 4 ] && [[ "$1$2$3$4" =~ ^[0-9]+$ ]] && [ "$1" -lt 8000 ] && [ "$2" -lt 7600 ] && [ "$3" -lt 7100 ] && [ "$4" -lt 5000 ] \
  && res B3 PASS "CPU $1, GPU $2, eDRAM $3, chassis $4 (hundredths of a degree C)" || res B3 FAIL "temperatures '$*'"
e=$(grep '^EARLIER ' "$C" | tail -1 | cut -d' ' -f2)
[ "$e" = 0 ] && res B4 PASS "no load of an earlier run" || res B4 FAIL "${e:-no answer} processes of an earlier load"
[ $ok = 1 ] || { echo "FAIL: a check failed; nothing started (read $C)"; say "CHECKS FAILED"; note "l3v soak: a check failed, nothing started: $(grep -e ': FAIL' "$C" | head -1 | cut -c1-250)"; exit 2; }
timeout 30 $SSH $S -n xbox "cd $R && rm -f stopnow storm.pids cg1.txt cg2.txt cg3.txt avmig.txt && touch soak.start" >> "$C" 2>&1
note "ANNOUNCED: l3v's night (row 226; PIR 0, 2, 4 from the boot; the AltiVec emulator) starts in 5 s: fork-storm, three cgbench loops, an avmig loop; the main watch until $(date -d @$endat '+%F %T'); the owner's words: $words"
echo "$(date '+%F %T') announced; 5 s"; sleep 5
say "START: base $base s, the main watch until $(date -d @$endat '+%F %T'), MINUTES $min for the Xbox-side timers, a hang after $HANG s"
(cd "$F" && CPUS=none START_AV=3 KW=1 STOP_AFTER=0 LOAD=storm-av.sh HANG_S=$HANG END_AT=$endat setsid nohup bash -c \
  'echo $$ > "$2/run.pid"; r=$1; shift; "$r" "$@"; echo $? > "$1/exit.code"' _ "$F/smp6r-run.sh" "$out" "$base" "$min" \
  > "$out/nohup.out" 2>&1 < /dev/null &)
sleep 2; echo "the run's pid $(cat "$out/run.pid" 2>/dev/null); run.log: $out/run.log; soak.log: $out/soak.log"
waitrun
