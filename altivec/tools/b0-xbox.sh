#!/bin/bash
# B0 and B0b on the Xbox (LOG.md, "B0, VRSAVE in user mode", V3 to V6;
# "B0b", W3 to W6): PROG=vrsave (default) or PROG=b0b, built by
# tools/g5-b0.sh (out/b0/vrsave, out/b0b/b0b), run once as the normal user, no
# sudo, no load, nothing on the stick. Needs the altivec thread's claim
# (desk.sh claim altivec "..."); does not claim or release by itself.
# Usage: tools/b0-xbox.sh (from altivec/). Output: out/b0/xbox/.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
DESK=$here/../../../coordination/xbox/desk.sh
[ -x "$DESK" ] || DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox/desk.sh
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "b0-xbox: $*"; exit 1; }
PROG=${PROG:-vrsave}
case "$PROG" in
  vrsave) bin=$here/out/b0/vrsave; out=$here/out/b0/xbox; endline='^end steps=7$'; okexit='0 2' ;;
  b0b)    bin=$here/out/b0b/b0b;   out=$here/out/b0b/xbox; endline='^end n=4000$'; okexit='0' ;;
  *) die "PROG is vrsave or b0b" ;;
esac
RDIR='~/osx360-altivec/b0'

"$DESK" check altivec || die "the altivec thread does not hold the Xbox"
[ -f "$bin" ] || die "no build: run PROG=$PROG tools/g5-b0.sh first"
[ ! -e "$out/run.txt" ] || die "$out/run.txt exists already; move it away first (never overwrite a result)"
mkdir -p "$out"

"$DESK" state altivec > "$out/state-before.txt" 2>&1 || die "desk.sh state failed before the run"
echo "before: $(grep -m1 -iE 'booted' "$out/state-before.txt")"
want=$(md5sum < "$bin" | cut -c1-32)
X 30 "mkdir -p $RDIR && cat > $RDIR/$PROG && chmod 755 $RDIR/$PROG && md5 -q $RDIR/$PROG && ls -l $RDIR/$PROG" \
  < "$bin" > "$out/copy.txt" 2>&1 || die "copy failed"
got=$(head -1 "$out/copy.txt")
[ "$got" = "$want" ] || die "the copy on the Xbox has MD5 $got, the build $want"
echo "copied: $(tail -1 "$out/copy.txt"), MD5 $got equal to the build"

echo "$PROG: the VRSAVE probe runs in 5 s, as the normal user"
sleep 5
"$DESK" note altivec "$PROG: running ~/osx360-altivec/b0/$PROG as the normal user (mfspr/mtspr 256 in user mode), no sudo, no load"
X 60 "cd $RDIR && id -un && ./$PROG > $PROG-run.txt 2> $PROG-run.err; echo \"exit \$?\"; cat $PROG-run.txt; echo '-- stderr:'; cat $PROG-run.err" \
  > "$out/run-session.txt" 2>&1
rc=$?
cat "$out/run-session.txt"
X 20 "cat $RDIR/$PROG-run.txt" > "$out/run.txt" 2>/dev/null
if ! X 10 true; then
  "$DESK" note altivec "B0: SSH does not answer after the run (V5): stop"
  die "SSH does not answer after the run (V5): stop"
fi
"$DESK" state altivec > "$out/state-after.txt" 2>&1
echo "after: $(grep -m1 -iE 'booted' "$out/state-after.txt")"
ex=$(sed -n 's/^exit //p' "$out/run-session.txt" | head -1)
verdict=$(grep -E '^(verdict VRSAVE|readback probe)' "$out/run.txt" | head -1)
"$DESK" note altivec "$PROG ran: exit ${ex:-none} (ssh $rc); ${verdict:-no verdict line}"
case " $okexit " in
  *" $ex "*) grep -q "$endline" "$out/run.txt" && echo "b0-xbox: a result (exit $ex): $verdict" ||
               { echo "b0-xbox: no end line (V5, W5): stop"; exit 1; } ;;
  *)         echo "b0-xbox: exit ${ex:-none} (V5, W5): stop"; exit 1 ;;
esac
