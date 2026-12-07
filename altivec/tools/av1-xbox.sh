#!/bin/bash
# AV-1's program on the Xbox, once, as the normal user (no sudo, no load):
# the A sitting's steps 2 (A0d, on avoff) and 4 (A6, on avemu), and step 6
# (B3, on avtold: it must end with exit 0, AB1 to AB5 in LOG.md), run sheet
# session-baseline/2026-12-07-altivec-sitting/RUN-SHEET.md. Staged at
# ~/osx360-altivec/av1/avtest (MD5 1c5f72a2..., e2ba763's src/avtest.c).
# Needs the altivec thread's claim; writes a desk note first. Records exit
# status and signal; a SIGILL is the expected end while Tiger is not told.
# Usage: tools/av1-xbox.sh LABEL (A0d, A6 or B3), from altivec/. Output: out/av1/LABEL/.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox/desk.sh
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "av1-xbox: $*"; exit 1; }
label=${1:-}
case "$label" in A0d|A6|B3) ;; *) die "usage: tools/av1-xbox.sh A0d|A6|B3" ;; esac
out=$here/out/av1/$label
"$DESK" check altivec || die "the altivec thread does not hold the Xbox"
[ ! -e "$out/run.txt" ] || die "$out/run.txt exists already (never overwrite a result)"
mkdir -p "$out"
"$DESK" state altivec > "$out/state-before.txt" 2>&1
echo "before: $(grep -m1 booted "$out/state-before.txt")"
X 20 "md5 -q osx360-altivec/av1/avtest" > "$out/md5.txt"
[ "$(cat "$out/md5.txt")" = 1c5f72a2b28b610233a2b1ec8f2c952e ] || die "avtest on the Xbox is not the staged one"
echo "AV-1 ($label): runs in 5 s, as the normal user"
sleep 5
"$DESK" note altivec "AV-1 $label: running ~/osx360-altivec/av1/avtest once as the normal user, no sudo, no load"
X 120 "cd osx360-altivec/av1 && ./avtest > run-$label.txt 2> run-$label.err; echo \"exit \$?\"; wc -l < run-$label.txt; tail -3 run-$label.txt; echo '-- stderr:'; cat run-$label.err" \
  > "$out/session.txt" 2>&1
cat "$out/session.txt"
X 30 "cat osx360-altivec/av1/run-$label.txt" > "$out/run.txt" 2>/dev/null
X 10 true || { "$DESK" note altivec "AV-1 $label: SSH does not answer after the run: stop"; die "SSH does not answer: stop"; }
"$DESK" state altivec > "$out/state-after.txt" 2>&1
echo "after: $(grep -m1 booted "$out/state-after.txt")"
ex=$(sed -n 's/^exit //p' "$out/session.txt" | head -1)
sig=""; [ -n "$ex" ] && [ "$ex" -gt 128 ] 2>/dev/null && sig=" (signal $((ex - 128))$([ "$ex" = 132 ] && echo ', SIGILL'))"
"$DESK" note altivec "AV-1 $label ran: exit ${ex:-none}$sig, $(wc -l < "$out/run.txt" | tr -d ' ') lines of output"
echo "av1-xbox: $label: exit ${ex:-none}$sig"
# B3: the comparison (AB3) on the PC, against the G5 reference.
if [ "$label" = B3 ]; then
  python3 -I "$here/tools/avcompare.py" --table "$here/reference/g5.txt" "$out/run.txt" > "$out/compare.txt" 2>&1
  echo "avcompare exit $?"; tail -3 "$out/compare.txt"
  grep "^# commpage" "$out/run.txt"
fi
