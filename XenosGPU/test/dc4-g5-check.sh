#!/bin/bash
# dc4-g5-check.sh ARCHIVE BASE.MKE G5DIR   (2026-12-29, gpusys; the default candidate's step 4): the byte compare of a
# dc4-build.sh archive on the G5, with no claim and nothing on the Xbox. Copies ARCHIVE to G5
# ~/osx360-build/gpusys/G5DIR/ (refused if that folder exists), checks its MD5 there, and unpacks it, the base
# (G5 ~/osx360-build/gpusys/<base>/BASE.MKE, read only) and XAK1.MKE (G5 xak1/, read only) with mkextunpack into G5DIR.
# Every file of the three compared:
# G1 all three unpacked (exit 0); G2 20 files each, the same names;
# G3 against the base: exactly XenosAccel's Info.plist (1bdb6181) and executable (633a9d6d) differ;
# G4 against XAK1: exactly XenosGPU's Info.plist and executable differ, and both are the base's.
# Verdict "dc4 g5 check: PASS" or "FAIL". Leaves G5DIR with the archive and the unpacked trees (gpusys's own folder).
set -u
A=${1:-}; BNAME=${2:-}; G=${3:-}
[ -n "$G" ] || { echo "usage: dc4-g5-check.sh ARCHIVE BASE.MKE G5DIR"; exit 2; }
[ -f "$A" ] || { echo "dc4-g5-check: no archive $A"; exit 2; }
N=$(basename "$A"); echo "$N" | grep -qE '^[A-Z0-9]{1,8}\.MKE$' || { echo "dc4-g5-check: $N is not a FAT 8.3 .MKE name"; exit 2; }
echo "$BNAME" | grep -qE '^[A-Z0-9]{1,8}\.MKE$' || { echo "dc4-g5-check: $BNAME is not a FAT 8.3 .MKE name"; exit 2; }
echo "$G" | grep -qE '^[a-z0-9][a-z0-9-]*$' || { echo "dc4-g5-check: G5DIR must be a plain lower-case folder name"; exit 2; }
BDIR=$(echo "${BNAME%.MKE}" | tr 'A-Z' 'a-z')
S="${DC4_SSH:-ssh} -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
M=$(md5sum "$A" | cut -d' ' -f1)
$S g5 "cd ~/osx360-build/gpusys && [ ! -e $G ] && [ -f $BDIR/$BNAME ] && [ -f xak1/XAK1.MKE ] && mkdir $G" < /dev/null ||
  { echo "DC4 STOP: G5 $G exists, or the base or XAK1 is missing on the G5"; exit 1; }
$S g5 "cat > ~/osx360-build/gpusys/$G/$N" < "$A" || { echo "DC4 STOP: the copy failed"; exit 1; }
out=$({ printf 'G=%s\nN=%s\nB=%s/%s\nM=%s\n' "$G" "$N" "$BDIR" "$BNAME" "$M"; cat <<'EOT'
cd ~/osx360-build/gpusys/$G || exit 1
echo "copy: $(md5 -q $N) (sent $M)"
mkdir un ub uk
mkextunpack -d un $N > /dev/null 2>&1; echo "unpack the candidate: exit $?"
mkextunpack -d ub ../$B > /dev/null 2>&1; echo "unpack the base: exit $?"
mkextunpack -d uk ../xak1/XAK1.MKE > /dev/null 2>&1; echo "unpack XAK1: exit $?"
for t in un ub uk; do (cd $t && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $t.list; cut -d' ' -f1 $t.list > $t.names; done
echo "files: candidate $(wc -l < un.list | tr -d ' '), base $(wc -l < ub.list | tr -d ' '), XAK1 $(wc -l < uk.list | tr -d ' ')"
echo "names the same: $(cmp -s un.names ub.names && cmp -s un.names uk.names && echo yes || echo NO)"
echo "against the base:"; diff ub.list un.list | grep '^>' | sed 's/^> /  /'
echo "against XAK1:"; diff uk.list un.list | grep '^>' | sed 's/^> /  /'
echo "the base's XenosGPU:"; grep 'XenosGPU.kext/Contents/\(Info.plist\|MacOS/XenosGPU\) ' ub.list | sed 's/^/  /'
echo "end"
EOT
} | $S g5 'bash -s' 2>&1)
echo "$out" | sed 's#/Users/[^/ ]*#~#g'
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "G0 the copy's MD5 ($M)" "^copy: $M \\(sent $M\\)\$"
v "G1 the candidate unpacked" '^unpack the candidate: exit 0$'
v "G1 the base unpacked" '^unpack the base: exit 0$'
v "G1 XAK1 unpacked" '^unpack XAK1: exit 0$'
v "G2 20 files each" '^files: candidate 20, base 20, XAK1 20$'
v "G2 the same names" '^names the same: yes$'
ab=$(echo "$out" | sed -n '/^against the base:/,/^against XAK1:/p' | grep '^  \./' | sort)
want=$(printf '  ./XenosAccel.kext/Contents/Info.plist 1bdb61815d1e92ee4c35e08bf35cfaed\n  ./XenosAccel.kext/Contents/MacOS/XenosAccel 633a9d6d0deb443a008b0c8fef4f1916' | sort)
[ "$ab" = "$want" ] && echo "PASS G3 against the base: only XenosAccel's plist (1bdb6181) and executable (633a9d6d)" || { echo "FAIL G3 against the base"; bad=1; }
ak=$(echo "$out" | sed -n '/^against XAK1:/,/^the base.s XenosGPU:/p' | grep '^  \./' | sort)
bg=$(echo "$out" | sed -n '/^the base.s XenosGPU:/,/^end$/p' | grep '^  \./' | sort)
[ -n "$ak" ] && [ "$(echo "$ak" | wc -l)" = 2 ] && [ "$ak" = "$bg" ] && echo "PASS G4 against XAK1: only XenosGPU's plist and executable, the base's" || { echo "FAIL G4 against XAK1"; bad=1; }
[ $bad = 0 ] && echo "dc4 g5 check: PASS" || echo "dc4 g5 check: FAIL"
exit $bad
