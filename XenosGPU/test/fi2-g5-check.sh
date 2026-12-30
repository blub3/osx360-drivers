#!/bin/bash
# fi2-g5-check.sh OUT_DIR G5DIR   (2026-12-30, gpusys; the lead's order of 01:51, item (3)): the byte compare of
# fi2-build.sh's two archives on the G5, as fi1-g5-check.sh, with no claim and nothing on the Xbox. Copies
# OUT_DIR/XFP0.MKE and XFP1.MKE and the base XPB3.MKE (session-baseline/2026-12-30-pb2, 47cca0a9) to G5
# ~/osx360-build/gpusys/G5DIR/ (refused if that folder exists), checks their MD5s there, and unpacks them, and the G5's
# fi1/XFI0.MKE and fi1/XFI1.MKE (4b41c478, cb619a54, read only), with mkextunpack. Every file compared:
# G1 all five unpacked (exit 0); G2 20 files each, the same names;
# G3 XFP0 against XPB3: exactly XenosGPU's Info.plist (XFP0's) and executable (57540a3d) differ;
# G4 XFP1 against XFP0: exactly XenosGPU's Info.plist differs (XFP1's);
# G5 XFP0 against XFI0 and XFP1 against XFI1: exactly XenonPlatform's Info.plist (c376133f) and executable (4c47b1f6).
# Verdict "fi2 g5 check: PASS" or "FAIL". Leaves G5DIR with the archives and the unpacked trees (gpusys's own folder).
set -u; export LC_ALL=C
O=${1:-}; G=${2:-}
[ -n "$G" ] || { echo "usage: fi2-g5-check.sh OUT_DIR G5DIR"; exit 2; }
[ -f "$O/XFP0.MKE" ] && [ -f "$O/XFP1.MKE" ] || { echo "fi2-g5-check: no XFP0.MKE and XFP1.MKE in $O"; exit 2; }
echo "$G" | grep -qE '^[a-z0-9][a-z0-9-]*$' || { echo "fi2-g5-check: G5DIR must be a plain lower-case folder name"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
[ "$top" != / ] || { echo "fi2-g5-check: no coordination folder above $here"; exit 2; }
X=$top/session-baseline/2026-12-30-pb2/XPB3.MKE
[ "$(md5sum "$X" | cut -d' ' -f1)" = 47cca0a9d5efdb7460740af7e8690d0e ] || { echo "fi2-g5-check: XPB3.MKE is not 47cca0a9"; exit 2; }
S="${FI2_SSH:-ssh} -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
M0=$(md5sum "$O/XFP0.MKE" | cut -d' ' -f1); M1=$(md5sum "$O/XFP1.MKE" | cut -d' ' -f1)
P0=$(md5sum "$O/k0/XenosGPU.kext/Contents/Info.plist" | cut -d' ' -f1); P1=$(md5sum "$O/k1/XenosGPU.kext/Contents/Info.plist" | cut -d' ' -f1)
$S g5 "cd ~/osx360-build/gpusys && [ ! -e $G ] && [ \"\$(md5 -q fi1/XFI0.MKE)\" = 4b41c47878e3f79780119b8a7948a32e ] && [ \"\$(md5 -q fi1/XFI1.MKE)\" = cb619a541f038901363d7637d9fb9535 ] && mkdir $G" < /dev/null ||
  { echo "FI2 STOP: G5 $G exists, or fi1/XFI0.MKE or fi1/XFI1.MKE is not 4b41c478, cb619a54"; exit 1; }
for f in "$O/XFP0.MKE" "$O/XFP1.MKE" "$X"; do
  $S g5 "cat > ~/osx360-build/gpusys/$G/$(basename "$f")" < "$f" || { echo "FI2 STOP: the copy of $(basename "$f") failed"; exit 1; }
done
out=$({ printf 'G=%s\n' "$G"; cat <<'EOT'
cd ~/osx360-build/gpusys/$G || exit 1
echo "copy: $(md5 -q XFP0.MKE) $(md5 -q XFP1.MKE) $(md5 -q XPB3.MKE)"
mkdir u0 u1 ux f0 f1
mkextunpack -d u0 XFP0.MKE > /dev/null 2>&1; echo "unpack XFP0: exit $?"
mkextunpack -d u1 XFP1.MKE > /dev/null 2>&1; echo "unpack XFP1: exit $?"
mkextunpack -d ux XPB3.MKE > /dev/null 2>&1; echo "unpack XPB3: exit $?"
mkextunpack -d f0 ../fi1/XFI0.MKE > /dev/null 2>&1; echo "unpack XFI0: exit $?"
mkextunpack -d f1 ../fi1/XFI1.MKE > /dev/null 2>&1; echo "unpack XFI1: exit $?"
for t in u0 u1 ux f0 f1; do (cd $t && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $t.list; cut -d' ' -f1 $t.list > $t.names; done
echo "files: XFP0 $(wc -l < u0.list | tr -d ' '), XFP1 $(wc -l < u1.list | tr -d ' '), XPB3 $(wc -l < ux.list | tr -d ' '), XFI0 $(wc -l < f0.list | tr -d ' '), XFI1 $(wc -l < f1.list | tr -d ' ')"
echo "names the same: $(cmp -s u0.names ux.names && cmp -s u1.names ux.names && cmp -s f0.names ux.names && cmp -s f1.names ux.names && echo yes || echo NO)"
echo "XFP0 against XPB3:"; diff ux.list u0.list | grep '^>' | sed 's/^> /  /'
echo "XFP1 against XFP0:"; diff u0.list u1.list | grep '^>' | sed 's/^> /  /'
echo "XFP0 against XFI0:"; diff f0.list u0.list | grep '^>' | sed 's/^> /  /'
echo "XFP1 against XFI1:"; diff f1.list u1.list | grep '^>' | sed 's/^> /  /'
echo "end"
EOT
} | $S g5 'bash -s' 2>&1)
echo "$out" | sed 's#/Users/[^/ ]*#~#g'
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "G0 the copies' MD5s ($M0, $M1, 47cca0a9)" "^copy: $M0 $M1 47cca0a9d5efdb7460740af7e8690d0e\$"
for a in XFP0 XFP1 XPB3 XFI0 XFI1; do v "G1 $a unpacked" "^unpack $a: exit 0\$"; done
v "G2 20 files each" '^files: XFP0 20, XFP1 20, XPB3 20, XFI0 20, XFI1 20$'
v "G2 the same names" '^names the same: yes$'
part() { echo "$out" | sed -n "/^$1:/,/^$2/p" | grep '^  \./' | sort; }
a=$(part "XFP0 against XPB3" "XFP1 against XFP0:")
want=$(printf '  ./XenosGPU.kext/Contents/Info.plist %s\n  ./XenosGPU.kext/Contents/MacOS/XenosGPU 57540a3d7967e85e27fc93f1fdaa87b8' "$P0" | sort)
[ "$a" = "$want" ] && echo "PASS G3 XFP0 against XPB3: only XenosGPU's plist ($P0) and executable (57540a3d)" || { echo "FAIL G3 XFP0 against XPB3"; bad=1; }
b=$(part "XFP1 against XFP0" "XFP0 against XFI0:")
[ "$b" = "  ./XenosGPU.kext/Contents/Info.plist $P1" ] && echo "PASS G4 XFP1 against XFP0: only XenosGPU's plist ($P1)" || { echo "FAIL G4 XFP1 against XFP0"; bad=1; }
want=$(printf '  ./XenonPlatform.kext/Contents/Info.plist c376133f78eb24c80d22dd8fa9a6879f\n  ./XenonPlatform.kext/Contents/MacOS/XenonPlatform 4c47b1f62a1e4ea4156815d44923ff2e' | sort)
c=$(part "XFP0 against XFI0" "XFP1 against XFI1:"); d=$(part "XFP1 against XFI1" "end")
[ "$c" = "$want" ] && [ "$d" = "$want" ] && echo "PASS G5 XFP0 against XFI0 and XFP1 against XFI1: only XenonPlatform's plist (c376133f) and executable (4c47b1f6)" || { echo "FAIL G5 against XFI0 and XFI1"; bad=1; }
[ $bad = 0 ] && echo "fi2 g5 check: PASS" || echo "fi2 g5 check: FAIL"
exit $bad
