#!/bin/bash
# fi1-g5-check.sh OUT_DIR G5DIR   (2026-12-29, gpusys; decision 135 (2)): the byte compare of fi1-build.sh's two archives
# on the G5, with no claim and nothing on the Xbox. Copies OUT_DIR/XFI0.MKE and XFI1.MKE to G5 ~/osx360-build/gpusys/G5DIR/
# (refused if that folder exists), checks their MD5s there, and unpacks them and dc2's archive (G5 dc4/XDC2.MKE, 4b0ddf8b,
# read only) with mkextunpack. Every file compared:
# G1 all three unpacked (exit 0); G2 20 files each, the same names;
# G3 XFI0 against XDC2: exactly XenosGPU's Info.plist (XFI0's) and executable (57540a3d) differ;
# G4 XFI1 against XFI0: exactly XenosGPU's Info.plist differs (XFI1's).
# Verdict "fi1 g5 check: PASS" or "FAIL". Leaves G5DIR with the archives and the unpacked trees (gpusys's own folder).
set -u
O=${1:-}; G=${2:-}
[ -n "$G" ] || { echo "usage: fi1-g5-check.sh OUT_DIR G5DIR"; exit 2; }
[ -f "$O/XFI0.MKE" ] && [ -f "$O/XFI1.MKE" ] || { echo "fi1-g5-check: no XFI0.MKE and XFI1.MKE in $O"; exit 2; }
echo "$G" | grep -qE '^[a-z0-9][a-z0-9-]*$' || { echo "fi1-g5-check: G5DIR must be a plain lower-case folder name"; exit 2; }
S="${FI1_SSH:-ssh} -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
M0=$(md5sum "$O/XFI0.MKE" | cut -d' ' -f1); M1=$(md5sum "$O/XFI1.MKE" | cut -d' ' -f1)
P0=$(md5sum "$O/k0/XenosGPU.kext/Contents/Info.plist" | cut -d' ' -f1); P1=$(md5sum "$O/k1/XenosGPU.kext/Contents/Info.plist" | cut -d' ' -f1)
$S g5 "cd ~/osx360-build/gpusys && [ ! -e $G ] && [ \"\$(md5 -q dc4/XDC2.MKE)\" = 4b0ddf8bb0b2d9393b06b758fbbde69e ] && mkdir $G" < /dev/null ||
  { echo "FI1 STOP: G5 $G exists, or dc4/XDC2.MKE is not 4b0ddf8b"; exit 1; }
for n in 0 1; do $S g5 "cat > ~/osx360-build/gpusys/$G/XFI$n.MKE" < "$O/XFI$n.MKE" || { echo "FI1 STOP: the copy of XFI$n failed"; exit 1; }; done
out=$({ printf 'G=%s\n' "$G"; cat <<'EOT'
cd ~/osx360-build/gpusys/$G || exit 1
echo "copy: $(md5 -q XFI0.MKE) $(md5 -q XFI1.MKE)"
mkdir u0 u1 ux
mkextunpack -d u0 XFI0.MKE > /dev/null 2>&1; echo "unpack XFI0: exit $?"
mkextunpack -d u1 XFI1.MKE > /dev/null 2>&1; echo "unpack XFI1: exit $?"
mkextunpack -d ux ../dc4/XDC2.MKE > /dev/null 2>&1; echo "unpack XDC2: exit $?"
for t in u0 u1 ux; do (cd $t && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $t.list; cut -d' ' -f1 $t.list > $t.names; done
echo "files: XFI0 $(wc -l < u0.list | tr -d ' '), XFI1 $(wc -l < u1.list | tr -d ' '), XDC2 $(wc -l < ux.list | tr -d ' ')"
echo "names the same: $(cmp -s u0.names ux.names && cmp -s u1.names ux.names && echo yes || echo NO)"
echo "XFI0 against XDC2:"; diff ux.list u0.list | grep '^>' | sed 's/^> /  /'
echo "XFI1 against XFI0:"; diff u0.list u1.list | grep '^>' | sed 's/^> /  /'
echo "end"
EOT
} | $S g5 'bash -s' 2>&1)
echo "$out" | sed 's#/Users/[^/ ]*#~#g'
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "G0 the copies' MD5s ($M0, $M1)" "^copy: $M0 $M1\$"
v "G1 XFI0 unpacked" '^unpack XFI0: exit 0$'
v "G1 XFI1 unpacked" '^unpack XFI1: exit 0$'
v "G1 XDC2 unpacked" '^unpack XDC2: exit 0$'
v "G2 20 files each" '^files: XFI0 20, XFI1 20, XDC2 20$'
v "G2 the same names" '^names the same: yes$'
a=$(echo "$out" | sed -n '/^XFI0 against XDC2:/,/^XFI1 against XFI0:/p' | grep '^  \./' | sort)
want=$(printf '  ./XenosGPU.kext/Contents/Info.plist %s\n  ./XenosGPU.kext/Contents/MacOS/XenosGPU 57540a3d7967e85e27fc93f1fdaa87b8' "$P0" | sort)
[ "$a" = "$want" ] && echo "PASS G3 XFI0 against XDC2: only XenosGPU's plist ($P0) and executable (57540a3d)" || { echo "FAIL G3 XFI0 against XDC2"; bad=1; }
b=$(echo "$out" | sed -n '/^XFI1 against XFI0:/,/^end$/p' | grep '^  \./' | sort)
[ "$b" = "  ./XenosGPU.kext/Contents/Info.plist $P1" ] && echo "PASS G4 XFI1 against XFI0: only XenosGPU's plist ($P1)" || { echo "FAIL G4 XFI1 against XFI0"; bad=1; }
[ $bad = 0 ] && echo "fi1 g5 check: PASS" || echo "fi1 g5 check: FAIL"
exit $bad
