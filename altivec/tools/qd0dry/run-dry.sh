#!/bin/bash
# The dry run of QD0's look: qd0-remote.sh on a fake tree (made-up entries, a made-up account "alice"),
# then qd0-look.sh --dry and qd0-parse.py on its output and on planted faults. No SSH, no desk.
# Usage: tools/qd0dry/run-dry.sh   (from altivec/; it writes only into a new temporary folder)
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
tools=$here/..
t=$(mktemp -d)
pass=0
fail=0
ok() { pass=$((pass + 1)); echo "ok   $1"; }
bad() { fail=$((fail + 1)); echo "BAD  $1"; }
want() { # NAME PATTERN FILE
	if grep -q -- "$2" "$3"; then ok "$1"; else bad "$1 (no '$2' in $(basename "$3"))"; fi
}

# entry CMD EXC FRAME0  (FRAME0 empty: no crashed thread)
entry() {
	cat <<EOF
Host Name:      alice-mac
Date/Time:      2026-12-20 10:11:12 +0100
OS Version:     10.4.11 (Build 8S165)
Report Version: 4

Command: $1
Path:    /Users/alice/Applications/$1.app/Contents/MacOS/$1
Parent:  WindowServer [62]

Version: 1.0

PID:    321
Thread: 0

Exception:  $2
${CODES:-Code[0]:    0x00000002
Code[1]:    0x0001a2b4}

EOF
	if [ -n "$3" ]; then
		printf 'Thread 0 Crashed:\n0   %s\n1   libSystem.B.dylib  0x9000b48c _pthread_body + 96\n\n' "$3"
	fi
	printf 'Binary Images Description:\n    0x1000 -    0x2ffff com.example.app 1.0 /Users/alice/Applications/x\n'
	printf '   0x10000 -    0x3ffff com.roxio.ToastVideo 8.0.4 (8.0.4)\t/Applications/Toast.app/Contents/MacOS/ToastVideo\n'
	printf '**********\n\n'
}

T=$t/tree
mkdir -p "$T/Library/Logs/CrashReporter" "$T/Users/alice/Library/Logs/CrashReporter" "$T/Users/Shared" \
	"$T/var/root/Library/Logs/CrashReporter"
CODES='Codes:      KERN_INVALID_ADDRESS (0x0001) at 0x00000100' entry WindowServer EXC_BAD_ACCESS "com.apple.CoreGraphics 0x9475a1b0 _CGSFillRect + 12" \
	> "$T/Library/Logs/CrashReporter/WindowServer.crash.log"
{ entry "Toast Video Player" EXC_BAD_INSTRUCTION "com.roxio.ToastVideo 0x0001a2b4 _vecBlend + 40"
  entry "Toast Video Player" EXC_BAD_INSTRUCTION "com.roxio.ToastVideo 0x0001a2c0 _vecBlend + 52"; } \
	> "$T/Users/alice/Library/Logs/CrashReporter/Toast Video Player.crash.log"
entry syslogd EXC_BAD_INSTRUCTION "" > "$T/var/root/Library/Logs/CrashReporter/syslogd.crash.log"
cp "$T/Users/alice/Library/Logs/CrashReporter/Toast Video Player.crash.log" \
	"$T/Users/alice/Library/Logs/CrashReporter/alice-tool.crash.log"

for shell in sh bash; do
	ROOT=$T $shell "$tools/qd0-remote.sh" > "$t/cut-$shell.txt" 2> "$t/cut-$shell.err"
	if grep -q -i alice "$t/cut-$shell.txt"; then bad "$shell: the account name left the tree"; else ok "$shell: no account name"; fi
	if grep -q '^Host Name' "$t/cut-$shell.txt"; then bad "$shell: a Host Name line left"; else ok "$shell: no Host Name line"; fi
	want "$shell: END 4" '^=== END 4$' "$t/cut-$shell.txt"
done

SSH=false DESK=/nonexistent bash "$tools/qd0-look.sh" --dry "$t/o1" "$t/cut-sh.txt" > "$t/o1.log"; rc=$?
[ $rc = 0 ] && ok "look --dry exit 0 without SSH or desk" || bad "look --dry exit $rc"
want "totals" $'^T\tentries 6\tEXC_BAD_INSTRUCTION 4\tunread 1\tfiles 4$' "$t/o1/qd0.txt"
want "count by function" $'^C\t4\tToast Video Player\tcom.roxio.ToastVideo\t_vecBlend$' "$t/o1/qd0.txt"
want "the U file name" $'^E\t3 U-tool.crash.log' "$t/o1/qd0.txt"
want "Tiger's Code[0] and Code[1]" $'\t0x00000002, 0x0001a2b4\tcom.roxio.ToastVideo\t0x0001a2b4\t_vecBlend + 40\t/Applications/Toast.app/Contents/MacOS/ToastVideo$' "$t/o1/qd0.txt"
if grep -q -v -E '^(E|C|T)	' "$t/o1/qd0.txt"; then bad "qd0.txt holds a line not parsed"; else ok "qd0.txt only parsed fields"; fi

grep -v '^=== END' "$t/cut-sh.txt" > "$t/noend.txt"
python3 -I "$tools/qd0-parse.py" "$t/noend.txt" > "$t/noend.out"; rc=$?
[ $rc = 1 ] && want "no END fails" "not complete" "$t/noend.out" || bad "no END exit $rc"
sed 's/^=== END 4$/=== END 5/' "$t/cut-sh.txt" > "$t/end5.txt"
python3 -I "$tools/qd0-parse.py" "$t/end5.txt" > "$t/end5.out"; rc=$?
[ $rc = 1 ] && want "END 5 for 4 files fails" "not complete" "$t/end5.out" || bad "END 5 exit $rc"
mkdir -p "$t/empty"
ROOT=$t/empty sh "$tools/qd0-remote.sh" > "$t/empty.txt" 2>/dev/null
python3 -I "$tools/qd0-parse.py" "$t/empty.txt" > "$t/empty.out"; rc=$?
[ $rc = 0 ] && want "no crash log at all" $'^T\tentries 0\tEXC_BAD_INSTRUCTION 0\tunread 0\tfiles 0$' "$t/empty.out" \
	|| bad "empty exit $rc"
awk '/^\*\*\*\*\*\*\*\*\*\*$/ { n++; if (n == 2) next } { print }' "$t/cut-sh.txt" > "$t/merged.txt"
python3 -I "$tools/qd0-parse.py" "$t/merged.txt" > "$t/merged.out"; rc=$?
want "two entries run together are unread" $'unread 2' "$t/merged.out"

echo "DRY $pass of $((pass + fail)) as designed"
[ $fail = 0 ]
