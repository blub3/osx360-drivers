#!/bin/bash
# qd0-look.sh: QD0's look (docs/ALTIVEC-TO-DEFAULT.md, section 10). Which programs ended with EXC_BAD_INSTRUCTION
# on the Xbox, by process, date and the crashed thread's frame 0. Reads only; nothing is loaded or written there.
#
#   tools/qd0-look.sh OUT            a look: needs the desk free or held by altivec, and quiet not yes
#   tools/qd0-look.sh --dry OUT CUT  no SSH: parses CUT (a file in qd0-remote.sh's format) as if fetched
#
# Writes OUT/state.txt (desk.sh state; not in --dry), OUT/crash-cut.txt (the reports, cut on the Xbox by
# qd0-remote.sh: no host name, no account name) and OUT/qd0.txt (qd0-parse.py: only the parsed fields).
# OUT stays out of git: crash reports are never committed, only counts by process, image and function.
set -u
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$(cd "$here/../../.." && pwd)/coordination/xbox/desk.sh}
SSH=${SSH:-ssh}
X() { timeout "$1" $SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }

dry=0
if [ "${1:-}" = --dry ]; then dry=1; shift; fi
out=${1:?usage: qd0-look.sh [--dry] OUT [CUT]}
mkdir -p "$out" || exit 1

if [ $dry = 1 ]; then
	cut=${2:?--dry needs CUT}
	cp "$cut" "$out/crash-cut.txt" || exit 1
else
	st=$(bash "$DESK" status 2>&1)
	case "$st" in
	free*) ;;
	*"quiet=yes"*) echo "REFUSED: the holder's claim says quiet=yes"; exit 3 ;;
	*)
		bash "$DESK" check altivec > /dev/null 2>&1 || {
			echo "REFUSED: the desk is held by another thread; a look waits for it"; exit 3; }
		;;
	esac
	bash "$DESK" state altivec > "$out/state.txt" 2>&1
	X 120 'sudo /bin/sh -s' < "$here/qd0-remote.sh" > "$out/crash-cut.txt"
	rc=$?
	[ $rc = 0 ] || { echo "FAIL: ssh exit $rc"; exit 1; }
fi

python3 -I "$here/qd0-parse.py" "$out/crash-cut.txt" > "$out/qd0.txt"
rc=$?
grep -E '^(C|T)	' "$out/qd0.txt"
exit $rc
