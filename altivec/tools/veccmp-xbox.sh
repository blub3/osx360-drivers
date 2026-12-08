#!/bin/bash
# veccmp on the Xbox (LOG.md, "veccmp"; criteria V1 to V7 written before any start). From altivec/.
#
#   tools/veccmp-xbox.sh stage        copy out/veccmp/veccmp (the G5 build) to ~/osx360-altivec/veccmp/
#                                     and check its MD5. Runs nothing. Needs the claim.
#   tools/veccmp-xbox.sh run TAG      the program once, as the normal user (no sudo, no load): the state,
#                                     the crash logs and the XenonAltiVec* counters before and after, a desk
#                                     note; output to out/veccmp-xbox/TAG/, compared with
#                                     veclib/reference/g5-run.txt by tools/veccmp-compare.py. Needs the claim.
#                                     TAG names the profile, e.g. avcold or avoff.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
DESK=$here/../../../coordination/xbox/desk.sh
MD5=ff41f7ed38e3f4c086970d2e9e42b9a9
RDIR=osx360-altivec/veccmp
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "veccmp-xbox: $*"; exit 1; }
mode=${1:-}
case "$mode" in stage) ;; run) [ -n "${2:-}" ] || die "run needs a TAG" ;; *) sed -n '2,12p' "$0"; exit 2 ;; esac
"$DESK" check altivec || die "the altivec thread does not hold the Xbox"

if [ "$mode" = stage ]; then
  [ "$(md5sum < "$here/out/veccmp/veccmp" | cut -d' ' -f1)" = $MD5 ] || die "out/veccmp/veccmp is not build $MD5"
  X 30 "mkdir -p $RDIR" && X 30 "cat > $RDIR/veccmp && chmod 755 $RDIR/veccmp" < "$here/out/veccmp/veccmp" || die "copy failed"
  m=$(X 20 "md5 -q $RDIR/veccmp")
  [ "$m" = $MD5 ] && echo "stage: $RDIR/veccmp MD5 $m, equal to the G5 build" || die "MD5 on the Xbox $m"
  "$DESK" note altivec "veccmp staged: ~/$RDIR/veccmp (MD5 $MD5), nothing run"
  exit 0
fi

out=$here/out/veccmp-xbox/$2
[ ! -e "$out/out.txt" ] || die "$out/out.txt exists already (never overwrite a result)"
mkdir -p "$out"
[ "$(X 20 "md5 -q $RDIR/veccmp")" = $MD5 ] || die "veccmp on the Xbox is not the staged build (run stage)"
rd() { { echo "# read $1 PC $(date '+%F %T')"; X 20 "date '+# xbox %T'; ioreg -w0 -c XenonPE | grep '\"XenonAltiVec'"; } > "$out/counters-$1.txt"; }
"$DESK" state altivec > "$out/state-before.txt" 2>&1
echo "before: $(grep -m1 booted "$out/state-before.txt")"
X 20 "ls -l Library/Logs/CrashReporter/ | awk 'NR>1 {print \$5, \$NF}'" > "$out/crash-before.txt"
rd before
echo "veccmp: runs in 5 s, as the normal user"
sleep 5
"$DESK" note altivec "veccmp $2: running ~/$RDIR/veccmp once as the normal user, no sudo, no load"
X 180 "cd $RDIR && /usr/bin/time ./veccmp > out-$2.txt 2> err-$2.txt; echo \"exit \$?\"; tail -1 out-$2.txt; cat err-$2.txt" > "$out/session.txt" 2>&1
rd after
cat "$out/session.txt"
X 60 "cat $RDIR/out-$2.txt" > "$out/out.txt"
X 10 true || { "$DESK" note altivec "veccmp $2: SSH does not answer after the run: stop"; die "SSH does not answer: stop"; }
X 20 "ls -l Library/Logs/CrashReporter/ | awk 'NR>1 {print \$5, \$NF}'" > "$out/crash-after.txt"
"$DESK" state altivec > "$out/state-after.txt" 2>&1
echo "after: $(grep -m1 booted "$out/state-after.txt")"
echo "crash logs: $(diff "$out/crash-before.txt" "$out/crash-after.txt" | grep -c '^>') new or changed"
python3 -I "$here/tools/veccmp-compare.py" "$here/veclib/reference/g5-run.txt" "$out/out.txt" | tee "$out/verdict.txt"
python3 -I - "$out/counters-before.txt" "$out/counters-after.txt" <<'PY' | tee "$out/counters-delta.txt"
import re, sys
rd = lambda f: {m.group(1): int(m.group(2)) for m in re.finditer(r'"XenonAltiVec(\w+)" ?= ?(\d+)', open(f).read())}
a, b = rd(sys.argv[1]), rd(sys.argv[2])
print('counters: ' + (', '.join('%s +%d' % (k, b[k] - a.get(k, 0)) for k in sorted(b) if b[k] != a.get(k, 0)) or 'none changed'))
PY
ex=$(sed -n 's/^exit //p' "$out/session.txt" | head -1)
"$DESK" note altivec "veccmp $2 ran: exit ${ex:-none}; $(grep -m1 '^verdict' "$out/verdict.txt")"
echo "veccmp-xbox: $2: exit ${ex:-none}"
