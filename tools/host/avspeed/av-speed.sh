#!/bin/bash
# av-speed.sh OUTDIR LABEL [N]: platform's AltiVec speed measurements on the running Xbox profile
# (avoff, avcold, a profile with XenonAltiVecTrapPages, and since 2026-12-27 l3v against the default l3t
# with three processors: queue row 225, V4). Needs the desk claimed by platform (it runs programs, no
# load, no restart); refuses without it. Every result goes to OUTDIR/LABEL.txt with this PC's time.
#   1. the state: boot, processors (recorded; av-speed-compare.py wants the same count on both runs),
#      hw.vectorunit, the boot kind (desk.sh state), the XenonAltiVec counters; and since the l3q row the
#      [asked] line (asked.pl: hw.optional.altivec, the commpage word and byte, Gestalt 'ppcf', XenonAltiVecUnitOn)
#   2. avcost N: the full cost of one trapped word (meaningful where the 22 trap: avcold, avemu, l3v, l3q).
#      Skipped where hw.vectorunit is 0 and XenonAltiVecUnitOn is not 1 (l3t, avoff): there Tiger gives no
#      process the vector unit, so every vector word of avcost would be refused (a crash report, no number).
#      On l3q hw.vectorunit is 0 by XenonPlatform 0.0.5d32's key while pfAltivec is on: UnitOn 1 runs it
#   3. cgbench 5: the same CoreGraphics work, ms per kind and round
#   4. TextEdit and Preview: activate (the first one launches) and quit, 3 times each, seconds
#   5. the counters again; XenonAltiVecTrapPages if the key is on
# The binaries come from the G5 (~/osx360-build/platform/avspeed/, built there) via this PC; their MD5s
# are in the GO line (avcost 0f7bea76, cgbench b5d3107c since 11:33 on 2026-12-27: ppc ALL, hw.tbfrequency
# read as 8 bytes; the builds 3cb7ea83 and 0ae8069e were ppc7400, which Tiger refused on the Xbox, and f77de08f
# and a316345e stopped at a 4-byte read of hw.tbfrequency there).
# Judge two runs with av-speed-compare.py (V4). Dry run: DESK, SSH and SCP may name stubs
# (tools/host/l3v/dry/run-dry-avspeed.sh does it).
export LC_ALL=C; set -u
out=${1:?usage: av-speed.sh OUTDIR LABEL [N]}; lab=${2:?label}; n=${3:-200000}
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
SSH=${SSH:-ssh}; SCP=${SCP:-scp}
case "$lab" in *[!A-Za-z0-9_-]*) echo "FAIL: label '$lab' (letters, digits, _ and - only)"; exit 2;; esac
bash "$DESK" check platform > /dev/null 2>&1 || { echo "REFUSED: platform does not hold the desk"; exit 3; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
R='osx360-platform/avspeed'; f="$out/$lab.txt"; mkdir -p "$out"
[ -e "$f" ] && { echo "FAIL: $f exists; use a new LABEL"; exit 2; }
say() { echo "$(date '+%F %T') $*" | tee -a "$f"; }
x() { $SSH $S -n xbox "$2" 2>&1 | while IFS= read -r l || [ -n "$l" ]; do say "[$1] $l"; done; }   # the last line may lack its newline ($reg's)
reg='ioreg -w0 -c XenonPE | grep "\"XenonAltiVec" | sed "s/^[ |]*//" | egrep "EmulatedUser|EmulatedCold|ColdClaimed|HookTicks|RefusedNoVec|RefusedIntsOn|ColdRefused|Mismatch|TrapPages|Stage|Forms|FormOther|UnitOn|VectorUnitHidden" | tr "\n" " "'
tmp=$(mktemp -d)
$SCP -q $S g5:osx360-build/platform/avspeed/avcost g5:osx360-build/platform/avspeed/cgbench "$tmp/" || { say "FAIL: no binaries on the G5"; exit 2; }
$SSH $S -n xbox "mkdir -p $R" && $SCP -q $S "$tmp/avcost" "$tmp/cgbench" "$here/asked.pl" "xbox:$R/" || { say "FAIL: copy to the Xbox"; exit 2; }
vu=$($SSH $S -n xbox 'sysctl -n hw.vectorunit' 2>/dev/null)
case "$vu" in 0|1) ;; *) say "FAIL: hw.vectorunit not read ('$vu')"; exit 2;; esac
asked=$($SSH $S -n xbox "cd $R && perl asked.pl" 2>/dev/null)
case "$asked" in "ASKED vectorunit $vu "*) ;; *) say "FAIL: asked.pl's line ('$asked')"; exit 2;; esac
uo=$(echo "$asked" | sed -n 's/.* uniton \([^ ]*\).*/\1/p')
run=0; { [ "$vu" = 1 ] || [ "$uo" = 1 ]; } && run=1
say "GO $lab: avcost $n$([ $run = 0 ] && echo ' (skipped: hw.vectorunit 0, pfAltivec off)'), cgbench 5, two apps 3 times; binaries $(md5sum "$tmp/avcost" "$tmp/cgbench" | cut -c1-8 | tr '\n' ' ')"
say "[desk] $(bash "$DESK" state platform 2>&1 | tail -1)"
say "[asked] $asked"
x state "echo boot \$(sysctl -n kern.boottime | sed 's/.*{ sec = \\([0-9]*\\).*/\\1/; s/[^0-9].*//') cpus \$(sysctl -n hw.ncpu)/\$(sysctl -n hw.availcpu) vectorunit \$(sysctl -n hw.vectorunit) \$(uptime | sed 's/.*load/load/'); $reg"
if [ $run = 1 ]; then x avcost "$reg; echo; cd $R && ./avcost $n; $reg"
else say "[avcost] skipped: hw.vectorunit 0 and pfAltivec off (no process gets the vector unit here)"; fi
x cgbench "$reg; echo; cd $R && ./cgbench 5; $reg"
for app in TextEdit Preview; do
  x "$app" "for i in 1 2 3; do perl -MTime::HiRes=time -e '\$t=time; system(q{osascript}, q{-e}, q{tell application \"$app\" to activate}); printf qq{activate %.2f s\n}, time-\$t; \$t=time; system(q{osascript}, q{-e}, q{tell application \"$app\" to quit}); printf qq{quit %.2f s\n}, time-\$t'; sleep 2; done"
done
x end "$reg"
rm -rf "$tmp"
say "END $lab"
