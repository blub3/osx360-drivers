#!/bin/bash
# av-speed.sh OUTDIR LABEL [N]: platform's AltiVec speed measurements on the running Xbox profile
# (avoff, avcold, or a profile with XenonAltiVecTrapPages). Needs the desk claimed (it runs
# programs, no load, no restart). Every result goes to OUTDIR/LABEL.txt with this PC's time.
#   1. the state: boot, processors (must be 1), hw.vectorunit, the XenonAltiVec counters
#   2. avcost N: the full cost of one trapped word (meaningful where the 22 trap: avcold, avemu)
#   3. cgbench 5: the same CoreGraphics work, ms per kind and round
#   4. TextEdit and Preview: activate and quit, 3 times each, seconds (the console user's session)
#   5. the counters again; XenonAltiVecTrapPages if the key is on
# The binaries come from the G5 (~/osx360-build/platform/avspeed/, built there) via this PC.
export LC_ALL=C; set -u
out=${1:?usage: av-speed.sh OUTDIR LABEL [N]}; lab=${2:?label}; n=${3:-200000}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
R='osx360-platform/avspeed'; f="$out/$lab.txt"; mkdir -p "$out"
say() { echo "$(date '+%F %T') $*" | tee -a "$f"; }
x() { ssh $S xbox "$@" 2>&1 | while IFS= read -r l; do say "[$1] $l"; done; }
reg='ioreg -w0 -c XenonPE | grep "\"XenonAltiVec" | sed "s/^[ |]*//" | egrep "EmulatedUser|EmulatedCold|HookTicks|RefusedNoVec|Mismatch|TrapPages" | tr "\n" " "'
tmp=$(mktemp -d)
scp -q $S g5:osx360-build/platform/avspeed/avcost g5:osx360-build/platform/avspeed/cgbench "$tmp/" || { say "FAIL: no binaries on the G5"; exit 2; }
ssh $S xbox "mkdir -p $R" && scp -q $S "$tmp/avcost" "$tmp/cgbench" "xbox:$R/" || { say "FAIL: copy to the Xbox"; exit 2; }
say "GO $lab: avcost $n, cgbench 5, two apps 3 times; binaries $(md5sum "$tmp/avcost" "$tmp/cgbench" | cut -c1-8 | tr '\n' ' ')"
x state "echo boot \$(sysctl -n kern.boottime | sed 's/.*} //') cpus \$(sysctl -n hw.ncpu)/\$(sysctl -n hw.availcpu) vectorunit \$(sysctl -n hw.vectorunit) \$(uptime | sed 's/.*load/load/'); $reg"
x avcost "$reg; echo; cd $R && ./avcost $n; $reg"
x cgbench "$reg; echo; cd $R && ./cgbench 5; $reg"
for app in TextEdit Preview; do
  x "$app" "for i in 1 2 3; do perl -MTime::HiRes=time -e '\$t=time; system(q{osascript}, q{-e}, q{tell application \"$app\" to activate}); printf qq{activate %.2f s\n}, time-\$t; \$t=time; system(q{osascript}, q{-e}, q{tell application \"$app\" to quit}); printf qq{quit %.2f s\n}, time-\$t'; sleep 2; done"
done
x end "$reg"
rm -rf "$tmp"
say "END $lab"
