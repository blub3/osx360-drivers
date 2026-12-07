#!/bin/bash
# B0 on the Xbox (LOG.md, "B0, VRSAVE in user mode", V3 to V6): the probe
# built by tools/g5-b0.sh (out/b0/vrsave), run once as the normal user, no
# sudo, no load, nothing on the stick. Needs the altivec thread's claim
# (desk.sh claim altivec "..."); does not claim or release by itself.
# Usage: tools/b0-xbox.sh (from altivec/). Output: out/b0/xbox/.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
DESK=$here/../../../coordination/xbox/desk.sh
[ -x "$DESK" ] || DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox/desk.sh
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "b0-xbox: $*"; exit 1; }
out=$here/out/b0/xbox
RDIR='~/osx360-altivec/b0'

"$DESK" check altivec || die "the altivec thread does not hold the Xbox"
[ -f "$here/out/b0/vrsave" ] || die "no build: run tools/g5-b0.sh first"
[ ! -e "$out/run.txt" ] || die "$out/run.txt exists already; move it away first (never overwrite a result)"
mkdir -p "$out"

"$DESK" state altivec > "$out/state-before.txt" 2>&1 || die "desk.sh state failed before the run"
echo "before: $(grep -m1 -iE 'booted' "$out/state-before.txt")"
want=$(md5sum < "$here/out/b0/vrsave" | cut -c1-32)
X 30 "mkdir -p $RDIR && cat > $RDIR/vrsave && chmod 755 $RDIR/vrsave && md5 -q $RDIR/vrsave && ls -l $RDIR/vrsave" \
  < "$here/out/b0/vrsave" > "$out/copy.txt" 2>&1 || die "copy failed"
got=$(head -1 "$out/copy.txt")
[ "$got" = "$want" ] || die "the copy on the Xbox has MD5 $got, the build $want"
echo "copied: $(tail -1 "$out/copy.txt"), MD5 $got equal to the build"

echo "B0: the VRSAVE probe runs in 5 s, as the normal user"
sleep 5
"$DESK" note altivec "B0: running ~/osx360-altivec/b0/vrsave as the normal user (mfspr/mtspr 256 in user mode), no sudo, no load"
X 30 "cd $RDIR && id -un && ./vrsave > run.txt 2> run.err; echo \"exit \$?\"; cat run.txt; echo '-- stderr:'; cat run.err" \
  > "$out/run-session.txt" 2>&1
rc=$?
cat "$out/run-session.txt"
X 20 "cat $RDIR/run.txt" > "$out/run.txt" 2>/dev/null
if ! X 10 true; then
  "$DESK" note altivec "B0: SSH does not answer after the run (V5): stop"
  die "SSH does not answer after the run (V5): stop"
fi
"$DESK" state altivec > "$out/state-after.txt" 2>&1
echo "after: $(grep -m1 -iE 'booted' "$out/state-after.txt")"
ex=$(sed -n 's/^exit //p' "$out/run-session.txt" | head -1)
verdict=$(sed -n 's/^verdict VRSAVE //p' "$out/run.txt")
"$DESK" note altivec "B0 ran: exit ${ex:-none} (ssh $rc); ${verdict:-no verdict line}"
case "$ex" in
  0|2) grep -q '^end steps=7$' "$out/run.txt" && echo "b0-xbox: a result (exit $ex): $verdict" ||
         { echo "b0-xbox: no end line (V5): stop"; exit 1; } ;;
  *)   echo "b0-xbox: exit ${ex:-none} (V5): stop"; exit 1 ;;
esac
