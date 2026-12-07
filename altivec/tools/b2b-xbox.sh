#!/bin/bash
# B2B on the Xbox (LOG.md, "B2B: the 22 back to back"; criteria BB1-BB3,
# CB1-CB2, YB1-YB2 written before any start). From altivec/.
#
#   tools/b2b-xbox.sh stage           copy out/b2b/b2b (the G5 build) to ~/osx360-altivec/b2b/
#                                     and check its MD5. Runs nothing. Needs the claim.
#   tools/b2b-xbox.sh run|cold|yield [TAG]  the program once in that mode, as the normal user (no sudo,
#                                     no load): the state, the crash logs and a desk note first;
#                                     the output fetched to out/b2b-xbox/MODE/ and compared with
#                                     b2b/reference/g5-MODE.txt (run: g5-run.txt). Needs the claim.
#                                     TAG: the output goes to out/b2b-xbox/MODE-TAG/ instead.
#
# platform reads its counters right before and right after each run; this script does not.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox/desk.sh
MD5=46ec018340b3a7f69f218f410a6adab8   # since 19:53; ffcb0c80 (sigsetjmp after the hand-over) ran on avcold 19:51
RDIR=osx360-altivec/b2b
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "b2b-xbox: $*"; exit 1; }
mode=${1:-}
case "$mode" in stage|run|cold|yield) ;; *) sed -n '2,15p' "$0"; exit 2 ;; esac
"$DESK" check altivec || die "the altivec thread does not hold the Xbox"

if [ "$mode" = stage ]; then
  [ "$(md5sum < "$here/out/b2b/b2b" | cut -d' ' -f1)" = $MD5 ] || die "out/b2b/b2b is not build $MD5"
  X 30 "mkdir -p $RDIR" && X 30 "cat > $RDIR/b2b && chmod 755 $RDIR/b2b" < "$here/out/b2b/b2b" || die "copy failed"
  m=$(X 20 "md5 -q $RDIR/b2b")
  [ "$m" = $MD5 ] && echo "stage: $RDIR/b2b MD5 $m, equal to the G5 build" || die "MD5 on the Xbox $m"
  "$DESK" note altivec "B2B staged: ~/$RDIR/b2b (MD5 $MD5), nothing run"
  exit 0
fi

flag=; [ "$mode" = cold ] && flag=-cold; [ "$mode" = yield ] && flag=-yield
ref=$here/b2b/reference/g5-$mode.txt
out=$here/out/b2b-xbox/$mode${2:+-$2}
[ ! -e "$out/out.txt" ] || die "$out/out.txt exists already (never overwrite a result)"
mkdir -p "$out"
[ "$(X 20 "md5 -q $RDIR/b2b")" = $MD5 ] || die "b2b on the Xbox is not the staged build (run stage)"
"$DESK" state altivec > "$out/state-before.txt" 2>&1
echo "before: $(grep -m1 booted "$out/state-before.txt")"
X 20 "ls -l Library/Logs/CrashReporter/ | awk 'NR>1 {print \$5, \$NF}'" > "$out/crash-before.txt"
echo "B2B $mode: runs in 5 s, as the normal user"
sleep 5
"$DESK" note altivec "B2B $mode: running ~/$RDIR/b2b $flag once as the normal user, no sudo, no load"
X 120 "cd $RDIR && /usr/bin/time ./b2b $flag > out-$mode.txt 2> err-$mode.txt; echo \"exit \$?\"; tail -1 out-$mode.txt; cat err-$mode.txt" > "$out/session.txt" 2>&1
cat "$out/session.txt"
X 30 "cat $RDIR/out-$mode.txt" > "$out/out.txt"
X 10 true || { "$DESK" note altivec "B2B $mode: SSH does not answer after the run: stop"; die "SSH does not answer: stop"; }
X 20 "ls -l Library/Logs/CrashReporter/ | awk 'NR>1 {print \$5, \$NF}'" > "$out/crash-after.txt"
"$DESK" state altivec > "$out/state-after.txt" 2>&1
echo "after: $(grep -m1 booted "$out/state-after.txt")"
echo "crash logs: $(diff "$out/crash-before.txt" "$out/crash-after.txt" | grep -c '^>') new or changed"
diff "$out/crash-before.txt" "$out/crash-after.txt" | grep '^[<>]'
ex=$(sed -n 's/^exit //p' "$out/session.txt" | head -1)
python3 -I - "$mode" "$ref" "$out/out.txt" <<'EOF' | tee "$out/verdict.txt"
import re, sys
mode, ref, got = sys.argv[1:4]
body = lambda f: [l.rstrip('\n') for l in open(f) if not l.startswith('#')]
r, g = body(ref), body(got)
if mode in ('run', 'cold'):
    same = sum(1 for a, b in zip(r, g) if a == b)
    print('%s: %d of %d lines equal to the G5%s' % (mode, same, len(r), '' if len(r) == len(g) else ', line counts %d and %d' % (len(r), len(g))))
    for a, b in zip(r, g):
        if a != b:
            print('  G5:   ' + a[:150]); print('  Xbox: ' + b[:150])
    sig = [l for l in g if ' SIG ' in l]
    print('%s: %d SIG lines' % (mode, len(sig)))
else:
    pat = re.compile(r'yield (\w+) set5 rounds=(\d+) ran=(\d+) sigs=(\d+) differ=(\d+)(.*)')
    rv = {m.group(1): m.group(6) for m in map(pat.match, r) if m}
    bad = ran = sigs = 0
    for l in g:
        m = pat.match(l)
        if not m:
            continue
        ran += int(m.group(3)); sigs += int(m.group(4))
        if int(m.group(5)) or (int(m.group(3)) and m.group(6) != rv.get(m.group(1))):
            bad += 1; print('  value differs: ' + l[:150])
        if int(m.group(4)):
            print('  %s: %s of %s rounds SIG' % (m.group(1), m.group(4), m.group(2)))
    print('yield: ran %d, sigs %d, words whose values differ from the G5: %d' % (ran, sigs, bad))
print('end lines: G5 %r, Xbox %r' % (r[-1] if r else None, g[-1] if g else None))
EOF
"$DESK" note altivec "B2B $mode ran: exit ${ex:-none}; $(grep -m1 -E '^(run|cold|yield):' "$out/verdict.txt")"
echo "b2b-xbox: $mode: exit ${ex:-none}"
