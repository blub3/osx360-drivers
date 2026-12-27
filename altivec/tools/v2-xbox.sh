#!/bin/bash
# V2 of queue row 224 (the AltiVec sitting S1 on l3v): the correctness run against the G5, altivec's part.
# Criteria and stop rules: the row, and altivec/LOG.md (2026-12-27, "V2"), written before the run. From altivec/.
#
#   tools/v2-xbox.sh run OUTDIR     stage the three G5 builds, then four steps, each three copies started together:
#                                   b2b -cold, b2b -yield, avtest, avmig -t 6 -n 20000 -D 300. A step that fails
#                                   ends the run (its later programs do not run). Needs altivec's claim.
#   tools/v2-xbox.sh stop OUTDIR    the owner's word: kill the four programs on the Xbox (killall, the normal
#                                   user's own processes) and mark OUTDIR so the run stops.
#
# Runs as the normal user, no sudo, nothing loaded. Reads the counters (ioreg -c XenonPE), the temperatures
# (ioreg -c XenonSMC), the crash reports and system.log's "Illegal instruction" lines before and after each step.
# A second S1 (the lead's decision 82, altivec/docs/ALTIVEC-TO-DEFAULT.md section 9): each copy's PID is recorded;
# the bytes the crash reports gained over a step are judged entry by entry (v2-judge.py crash): over avtest only
# its self-test's two named entries per copy, over the others none; RefusedNotMine +3 over avtest, +0 otherwise.
# SC-1 is watched every 10 s while a step runs: CPU 80.00, GPU 76.00, eDRAM 71.00, chassis 50.00 C, or a rise of
# more than 5.00 C within 60 s, kills the programs and stops the run.
# Exit: 0 PASS, 1 FAIL or stopped, 2 a step could not run, 3 refused (no claim, a build that is not the G5's).
# V2_STEPS may name a subset of the four steps, in this order (for example V2_STEPS=avmig), on the lead's word.
# V2_ENTRY=l3q: Q2 of row 232 (the entry l3q: AltiVec usable, hw.vectorunit hidden). It wants hw.vectorunit 0 and
# XenonAltiVecUnitOn 1, runs avmig with -f, judges avtest's estimates against l3v's of 12-27 and avmig's
# hw.vectorunit line as 0, and records RefusedNotMine without judging it (the row's criteria).
# Dry run: tools/v2dry/run-dry.sh sets SSH, DESK and V2_SLEEP to stubs. Never against the Xbox without the claim.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
[ -n "${V2_HERE:-}" ] && here=$V2_HERE
DESK=${DESK:-$(cd "$here/../../.." && pwd)/coordination/xbox/desk.sh}
SSH=${SSH:-ssh}
SLEEP=${V2_SLEEP:-sleep}
WATCH_S=${WATCH_S:-10}
MD5_B2B=46ec018340b3a7f69f218f410a6adab8      # altivec/census-g14 ec7d0e8's b2b, the G5's build of 12-27 09:02
MD5_AVTEST=dd5f33e7d21f0f67680b83d6be263351   # main's altivec/src/avtest.c, the G5's build of 12-27 09:02
MD5_AVMIG=f994b8b4148d5cdc426ab3be36924106    # altivec/to-default 7aa788b, the G5's build of 12-27 08:56
X() { timeout "$1" $SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
mode=${1:-}; out=${2:-}
[ -n "$mode" ] && [ -n "$out" ] || { sed -n '2,19p' "$0"; exit 2; }

if [ "$mode" = stop ]; then
  echo "stop: the owner's word, $(date '+%F %T')" >> "$out/STOP"
  X 20 "killall b2b avtest avmig" 2>&1; echo "stop: the programs killed (killall's answer above), $out/STOP written"
  bash "$DESK" note altivec "V2 stopped on the owner's word: b2b, avtest and avmig killed" 2>/dev/null
  exit 1
fi
[ "$mode" = run ] || { sed -n '2,19p' "$0"; exit 2; }

# Freeze: the run goes on from copies in OUTDIR, so an edit of this file cannot touch it (rule of 12-14).
if [ -z "${V2_FROZEN:-}" ]; then
  [ ! -e "$out" ] || { echo "REFUSED: $out exists (never overwrite a result)"; exit 3; }
  mkdir -p "$out/frozen/ref" "$out/frozen/bin" || exit 2
  cp "$0" "$here/tools/v2-judge.py" "$out/frozen/" && \
  cp "$here/b2b/reference/g5-cold.txt" "$here/b2b/reference/g5-yield.txt" "$here/reference/g5.txt" \
     "$here/avmig/reference/g5-t6-n20000.txt" "$here/reference/l3v-2026-12-27-estimates.txt" "$out/frozen/ref/" && \
  cp "$here/out/v2/bin/b2b" "$here/out/v2/bin/avtest" "$here/out/v2/bin/avmig" "$out/frozen/bin/" || {
    echo "REFUSED: the frozen copies could not be made"; exit 3; }
  out=$(cd "$out" && pwd)
  V2_FROZEN=1 V2_HERE="$here" exec bash "$out/frozen/v2-xbox.sh" run "$out"
fi
F=$out/frozen
L=$out/v2.log
say() { echo "$(date '+%T') $*" | tee -a "$L"; }
res() { say "RESULT $*"; bash "$DESK" note altivec "V2 $*" > /dev/null 2>&1; }
stopped() { [ -e "$out/STOP" ]; }

bash "$DESK" check altivec > /dev/null 2>&1 || { say "REFUSED: altivec does not hold the desk"; exit 3; }
for p in b2b:$MD5_B2B avtest:$MD5_AVTEST avmig:$MD5_AVMIG; do
  [ "$(md5sum < "$F/bin/${p%%:*}" | cut -d' ' -f1)" = "${p#*:}" ] || { say "REFUSED: ${p%%:*} is not the G5's build ${p#*:}"; exit 3; }
done
tag=$(basename "$out"); RD=osx360-altivec/v2/$tag
say "START V2 $tag (frozen copy $(md5sum < "$F/v2-xbox.sh" | cut -c1-8), judge $(md5sum < "$F/v2-judge.py" | cut -c1-8))"

# The reads before and after each step: counters, temperatures, crash reports, Illegal-instruction lines.
READ='echo "HW $(sysctl -n hw.vectorunit) $(sysctl -n hw.ncpu) $(sysctl -n kern.boottime | tr -d " ")";
ioreg -c XenonPE -w0 | grep -o "\"XenonAltiVec[A-Za-z]*\" = [0-9]*" | tr -d "\"" | sed "s/^/CNT /";
ioreg -c XenonSMC -w0 | grep -o "\"SMCTemp[A-Za-z]*\" = [0-9]*" | tr -d "\"" | sed "s/^/TEMP /";
for f in /Library/Logs/CrashReporter/*.crash.log $HOME/Library/Logs/CrashReporter/*.crash.log; do
  [ -f "$f" ] && echo "CRASH $(wc -c < "$f" | tr -d " ") $(grep -c EXC_BAD_INSTRUCTION "$f") $f"; done;
n=$(grep -c "Illegal instruction" /var/log/system.log 2>/dev/null); echo "ILL ${n:--}"'
snap() { X 40 "$READ" > "$out/$1.txt" 2>&1; }
temps() { awk '$1=="TEMP"{t[$2]=$4} END{printf "%s %s %s %s\n", t["SMCTempCPU"]?t["SMCTempCPU"]:"-", t["SMCTempGPU"]?t["SMCTempGPU"]:"-", t["SMCTempEDRAM"]?t["SMCTempEDRAM"]:"-", t["SMCTempChassis"]?t["SMCTempChassis"]:"-"}' "$1"; }
# SC-1 on a list of "seconds cpu gpu edram chassis" lines: BREAK at a limit, or a rise of more than 500 within 60 s.
sc1() { python3 -I -c '
import sys
lim = (8000, 7600, 7100, 5000); names = ("CPU", "GPU", "eDRAM", "chassis")
rows = [l.split() for l in open(sys.argv[1]) if l.strip()]
rows = [(int(r[0]), [int(v) if v.isdigit() else None for v in r[1:5]]) for r in rows if len(r) == 5]
if not rows: print("OK no reading"); sys.exit()
t, cur = rows[-1]
for i, v in enumerate(cur):
    if v is not None and v >= lim[i]: print("BREAK %s %.2f C reached" % (names[i], v / 100.0)); sys.exit()
for t0, old in rows[:-1]:
    if t - t0 <= 60:
        for i, (a, b) in enumerate(zip(old, cur)):
            if a is not None and b is not None and b - a > 500:
                print("BREAK %s rose %.2f C in %d s" % (names[i], (b - a) / 100.0, t - t0)); sys.exit()
print("OK")' "$1"; }
cmp_snaps() { python3 -I -c '
import sys
step, entry = sys.argv[3], sys.argv[4]
def rd(p):
    c, cr, ill, hw = {}, {}, None, None
    for l in open(p):
        w = l.split()
        if w[:1] == ["CNT"] and len(w) >= 4: c[w[1]] = int(w[3])
        if w[:1] == ["CRASH"] and len(w) >= 4: cr[" ".join(w[3:])] = (int(w[1]), int(w[2]))
        if w[:1] == ["ILL"] and len(w) > 1: ill = w[1]
        if w[:1] == ["HW"]: hw = " ".join(w[1:])
    return c, cr, ill, hw
(c0, r0, i0, h0), (c1, r1, i1, h1) = rd(sys.argv[1]), rd(sys.argv[2])
d = {k: c1.get(k, 0) - c0.get(k, 0) for k in sorted(set(c0) | set(c1))}
keys = ["XenonAltiVecEmulatedUser", "XenonAltiVecColdClaimed", "XenonAltiVecMismatch", "XenonAltiVecRefusedNoVec", "XenonAltiVecRefusedIntsOn"]
print("COUNTERS " + " ".join("%s+%d" % (k.replace("XenonAltiVec", ""), d.get(k, 0)) for k in keys) +
      " ColdRefused*+%d" % sum(v for k, v in d.items() if k.startswith("XenonAltiVecColdRefused")))
grown = [f for f in r1 if f not in r0 or r1[f][0] != r0[f][0]]
judged = [f for f in grown if step == "avtest" and f.rsplit("/", 1)[-1] == "avtest.crash.log"]
new = [f for f in grown if f not in judged]
bad = sum(r1[f][1] - (r0[f][1] if f in r0 else 0) for f in new)
mine = [f for f in new if f.rsplit("/", 1)[-1].split(".")[0] in ("b2b", "avtest", "avmig")]
print("CRASHES new or grown %d, of these programs %d, new EXC_BAD_INSTRUCTION %d%s%s" % (len(new), len(mine), bad, (": " + ", ".join(f.rsplit("/", 1)[-1] for f in new)) if new else "", "; avtest.crash.log grew (judged entry by entry below)" if judged else ""))
nm0, nm1 = c0.get("XenonAltiVecRefusedNotMine"), c1.get("XenonAltiVecRefusedNotMine")
nm_want = 3 if step == "avtest" else 0
nm_ok = nm0 is not None and nm1 is not None and nm1 - nm0 == nm_want
if entry == "l3q":
    print("NOTMINE " + ("RefusedNotMine +%d" % (nm1 - nm0) if nm0 is not None and nm1 is not None else "RefusedNotMine could not be read") + " (recorded, not judged in Q2)")
    nm_ok = True
else:
    print("NOTMINE " + ("RefusedNotMine +%d (want +%d)" % (nm1 - nm0, nm_want) if nm0 is not None and nm1 is not None else "RefusedNotMine could not be read") + ("" if nm_ok else ": FAIL"))
ill = (int(i1) - int(i0)) if (i0 or "").isdigit() and (i1 or "").isdigit() else None
print("ILLEGAL " + ("+%d" % ill if ill is not None else "not readable (%s, %s)" % (i0, i1)))
print("SAMEBOOT " + ("yes" if h0 == h1 and h0 else "NO (%s, %s)" % (h0, h1)))
guard = ["XenonAltiVecMismatch", "XenonAltiVecRefusedNoVec", "XenonAltiVecRefusedIntsOn"] + sorted(k for k in d if k.startswith("XenonAltiVecColdRefused"))
risen = [k.replace("XenonAltiVec", "") for k in guard if d.get(k, 0) != 0]
cnt_ok = bool(c0) and bool(c1) and not risen
print("GUARD " + ("the mismatch and refusal counters +0 (%d read)" % len(guard) if cnt_ok else "FAIL: " + (", ".join(risen) + " rose" if risen else "the counters could not be read")))
sys.exit(1 if (new or mine or bad > 0 or (ill or 0) > 0 or h0 != h1 or not h0 or not cnt_ok or not nm_ok) else 0)' "$1" "$2" "$3" "${V2_ENTRY:-l3v}"; }
crash_new() {  # the bytes each crash report gained between two reads, into $3, each file's after '=== FILE name'
  : > "$3"
  python3 -I -c '
import sys
def rd(p):
    r = {}
    for l in open(p):
        w = l.split()
        if w[:1] == ["CRASH"] and len(w) >= 4: r[" ".join(w[3:])] = int(w[1])
    return r
a, b = rd(sys.argv[1]), rd(sys.argv[2])
for f in sorted(b):
    if f not in a or b[f] != a[f]: print("%d\t%s" % (min(a.get(f, 0), b[f]), f))' "$1" "$2" |
  while IFS=$'\t' read -r old f; do
    echo "=== FILE ${f##*/}" >> "$3"
    case "$f" in *\'*) echo "(a path with a quote: not read)" >> "$3"; continue;; esac
    X 30 "tail -c +$((old + 1)) '$f'" < /dev/null >> "$3" 2> /dev/null
  done; }
ssh_ok() {  # after a step: SSH back within 5 min, else nothing more on the Xbox
  local n=0
  until X 15 true > /dev/null 2>&1; do
    n=$((n + 1)); [ $n -ge 20 ] && return 1; $SLEEP 15
  done; return 0; }

# Before anything: the facts V2 needs (V1 is platform's; this only refuses a wrong boot), and SC-1 at rest.
snap before
hw=$(grep -m1 '^HW ' "$out/before.txt")
set -- $hw
if [ "${V2_ENTRY:-l3v}" = l3q ]; then
  [ "${2:-}" = 0 ] && [ "${3:-}" = 3 ] || { res "FAIL before the start: hw.vectorunit and hw.ncpu are '${2:-} ${3:-}', not '0 3' (l3q)"; exit 2; }
  grep -q '^CNT XenonAltiVecUnitOn = 1$' "$out/before.txt" || { res "FAIL before the start: XenonAltiVecUnitOn is not 1: not l3q (l3t has no such property)"; exit 2; }
  AVMIG_F='-f '; EST_ARG="--estimates=$F/ref/l3v-2026-12-27-estimates.txt"; HID_ARG=--hidden
else
  [ "${2:-}" = 1 ] && [ "${3:-}" = 3 ] || { res "FAIL before the start: hw.vectorunit and hw.ncpu are '${2:-} ${3:-}', not '1 3'"; exit 2; }
  AVMIG_F=''; EST_ARG=''; HID_ARG=''
fi
t=$(temps "$out/before.txt")
case "$t" in *-*) res "FAIL before the start: the four temperatures are '$t' (SC-1 cannot be watched)"; exit 2;; esac
echo "$(date +%s) $t" > "$out/temps.txt"
v=$(sc1 "$out/temps.txt"); case "$v" in BREAK*) res "FAIL before the start: SC-1 ${v#BREAK }"; exit 1;; esac
say "before: entry ${V2_ENTRY:-l3v}, hw.vectorunit $2, hw.ncpu 3; temperatures CPU GPU eDRAM chassis $t (hundredths of a degree C)"
bash "$DESK" state altivec > "$out/state-before.txt" 2>&1
say "boot: $(grep -m1 -i booted "$out/state-before.txt" | cut -c1-160)"

# Stage the three builds.
for p in b2b avtest avmig; do
  X 60 "mkdir -p $RD && cat > $RD/$p && chmod 755 $RD/$p" < "$F/bin/$p" || { res "FAIL staging $p: the copy failed"; exit 2; }
done
m=$(X 30 "cd $RD && md5 -q b2b avtest avmig" | tr '\n' ' ')
[ "$m" = "$MD5_B2B $MD5_AVTEST $MD5_AVMIG " ] || { res "FAIL staging: the MD5s on the Xbox are '$m'"; exit 2; }
say "staged ~/$RD: b2b ${MD5_B2B:0:8}, avtest ${MD5_AVTEST:0:8}, avmig ${MD5_AVMIG:0:8}, equal to the G5's builds"
bash "$DESK" note altivec "V2 $tag: starts in 5 s: three copies at once of b2b -cold, b2b -yield, avtest, avmig, as the normal user, no sudo" > /dev/null 2>&1
$SLEEP 5

prev=before; steps=0
for step in ${V2_STEPS:-cold yield avtest avmig}; do
  stopped && { res "FAIL stopped before $step: $(tail -1 "$out/STOP")"; exit 1; }
  case $step in
    cold)   cmd='./b2b -cold';  ref=g5-cold.txt;  lim=120 ;;
    yield)  cmd='./b2b -yield'; ref=g5-yield.txt; lim=120 ;;
    avtest) cmd='./avtest';     ref=g5.txt;       lim=300 ;;
    avmig)  cmd="./avmig ${AVMIG_F}-t 6 -n 20000 -D 300"; ref=g5-t6-n20000.txt; lim=360 ;;
  esac
  say "STEP $step: three copies of '$cmd' started together (limit ${lim} s)"
  X $((lim + 30)) "cd $RD && t0=\$(date +%s) && for k in 1 2 3; do $cmd > $step-\$k.txt 2> $step-\$k.err & echo \$! > $step-\$k.pid; done; for k in 1 2 3; do wait \$(cat $step-\$k.pid); echo \$? > $step-\$k.rc; done; echo \"secs \$((\$(date +%s) - t0))\"" \
    > "$out/$step-session.txt" 2>&1 &
  run=$!
  while kill -0 $run 2> /dev/null; do  # SC-1 while the step runs
    $SLEEP "$WATCH_S"; kill -0 $run 2> /dev/null || break
    X 20 'ioreg -c XenonSMC -w0 | grep -o "\"SMCTemp[A-Za-z]*\" = [0-9]*" | tr -d "\"" | sed "s/^/TEMP /"' > "$out/t.txt" 2>&1
    echo "$(date +%s) $(temps "$out/t.txt")" >> "$out/temps.txt"
    v=$(sc1 "$out/temps.txt")
    case "$v" in BREAK*) echo "SC-1: ${v#BREAK } $(date '+%F %T')" >> "$out/STOP"; X 20 "killall b2b avtest avmig" > /dev/null 2>&1;; esac
    stopped && X 20 "killall b2b avtest avmig" > /dev/null 2>&1
  done
  wait $run; sx=$?
  ssh_ok || { res "FAIL $step: SSH did not answer for 5 min after the step: nothing more on the Xbox"; exit 1; }
  mkdir -p "$out/$step"
  X 120 "cd $RD && tar cf - $step-[123].txt $step-[123].err $step-[123].rc $step-[123].pid" 2> /dev/null | tar xf - -C "$out/$step" 2> /dev/null
  snap "after-$step"
  secs=$(sed -n 's/^secs //p' "$out/$step-session.txt" | head -1)
  say "$step: ${secs:-?} s on the Xbox (ssh exit $sx); temperatures $(temps "$out/after-$step.txt")"
  case $step in avtest) jx=$EST_ARG;; avmig) jx=$HID_ARG;; *) jx='';; esac
  python3 -I "$F/v2-judge.py" "$step" "$F/ref/$ref" "$out/$step" $jx | tee -a "$L" | sed 's/^/  /'
  j=${PIPESTATUS[0]}
  cmp_snaps "$out/$prev.txt" "$out/after-$step.txt" "$step" | tee -a "$L" | sed 's/^/  /'
  c=${PIPESTATUS[0]}
  crash_new "$out/$prev.txt" "$out/after-$step.txt" "$out/$step/crash-new.txt"
  python3 -I "$F/v2-judge.py" crash "$step" "$out/$step" | tee -a "$L" | sed 's/^/  /'
  ce=${PIPESTATUS[0]}; prev=after-$step
  for k in 1 2 3; do [ -s "$out/$step/$step-$k.err" ] && say "  copy $k stderr: $(head -c 300 "$out/$step/$step-$k.err" | tr '\n' ' ')"; done
  stopped && { res "FAIL $step stopped: $(tail -1 "$out/STOP")"; exit 1; }
  [ $j = 0 ] || { res "FAIL $step: $(grep "^$step FAIL" "$L" | tail -1 | cut -d' ' -f3-); later programs not run"; exit 1; }
  [ $ce = 0 ] || { res "FAIL $step: the crash entries are not the named self-test entries alone (above); later programs not run"; exit 1; }
  [ $c = 0 ] || { res "FAIL $step: a crash report, an Illegal-instruction line, a mismatch or refusal counter, RefusedNotMine, or another boot (above); later programs not run"; exit 1; }
  steps=$((steps + 1))
done
bash "$DESK" state altivec > "$out/state-after.txt" 2>&1
res "PASS V2 $tag (${V2_ENTRY:-l3v}): ${V2_STEPS:-cold yield avtest avmig}, 3 of 3 copies each equal to the G5, exit 0, 0 SIGILL, no crash entry but avtest's named self-test entries, RefusedNotMine as named, the same boot"
exit 0
