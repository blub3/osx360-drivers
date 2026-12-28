#!/bin/bash
# r64-part0.sh --dry | --run   (2026-12-27, gpusys; from fs7-part0.sh; decision 73): Tiger's own checks of XR64.MKE and
# XR32.MKE, the two test archives of XenosGPU 0.0.6d10 (the 64 KiB ring behind the key XenosGPURing64K, and 0.0.6d9's two
# fixes): XFT6.MKE (row 176's archive) with only XenosGPU replaced by the same build, its full-screen keys kept; XR64 adds
# the key XenosGPURing64K true, XR32 does not. On the boot that runs (no restart). --run only when the desk is free.
# It opens no GPU client on any boot (no fs-test run), so it may run on ft6 as on l3t.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies XR64.MKE, XR32.MKE (G5 ~/osx360-build/gpusys/r64) and XFT6.MKE (fs6) to /tmp/osx360-gpusys-r64check.
# - Unpacks the three with Tiger's mkextunpack and compares every file against XFT6: only XenosGPU's executable and plist
#   may differ, with the expected MD5s (the same executable in both).
# - Runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of both new XenosGPU.kext;
#   loads nothing.
# - Brings the three plists back for plist-keys.py (decision 34): XR64 differs from XFT6 by CFBundleVersion and the extra
#   key XenosGPURing64K (true), XR32 by CFBundleVersion only; both keep XenosGPUScreenTest, XenosGPUFullScreenTest and
#   XenosGPUFullScreenUser true.
# - kextstat's project kexts before = after; removes the folder. Results in gpu-work/gpusys-r64-part0 (never committed).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-r64-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-r64check
G5=osx360-build/gpusys
XR64=2f095bc85b5122aece3072c2c9de1d33; XR32=a6305be83dc8d5e8098a290f87564b02; XFT6=c6a94100a6d5a250771861de5d7754b8
NEW_EXE=119482a14b5a91fa6001aa3fb89e1cbb; PLIST64=3291ab78b9c16925bcf300bae936dd8e; PLIST32=db878ceebf9c2d9f3fe7023853df1f6d

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/r64/XR64.MKE ($XR64), r64/XR32.MKE ($XR32), fs6/XFT6.MKE ($XFT6) to xbox:$D"
    echo "DRY: Tiger's mkextunpack of the three; every file against XFT6; only XenosGPU's executable ($NEW_EXE) and plist ($PLIST64 / $PLIST32) differ"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of both new XenosGPU.kext"
    echo "DRY: the plists back, plist-keys.py: XR64 CFBundleVersion and XenosGPURing64K, XR32 CFBundleVersion only; the full-screen keys true (decision 34)"
    echo "DRY: no GPU client opened (no fs-test); kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: r64-part0.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "R64 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "R64 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "R64 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "r64 part 0: Tiger's checks of XR64.MKE and XR32.MKE, XenosGPU 0.0.6d10's test archives (mkextunpack, kextload -n); loads nothing, opens no GPU client; about 3 min; kextload -n may show as UWAIT in the stall logger, as on 12-26" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "r64 part 0 done; nothing loaded or unloaded; no GPU client opened; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "R64 STOP: no answer from the Xbox"; exit 1; }
for f in r64/XR64.MKE r64/XR32.MKE fs6/XFT6.MKE; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "R64 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XR64 $(md5 -q XR64.MKE) XR32 $(md5 -q XR32.MKE) XFT6 $(md5 -q XFT6.MKE)"
echo "this boot: $(kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print $6, $7}')"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u XR64 XR32
mkextunpack -d u XFT6.MKE > /dev/null 2>&1; echo "unpack XFT6: exit $?"
for x in XR64 XR32; do mkextunpack -d $x $x.MKE > /dev/null 2>&1; echo "unpack $x: exit $?"; done
for x in u XR64 XR32; do (cd $x && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $x.list; cut -d' ' -f1 $x.list > $x.names; done
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")      # XenosGPU is loaded on this boot: not given twice
for x in XR64 XR32; do
  echo "files $x: XFT6 $(wc -l < u.list | tr -d ' '), $x $(wc -l < $x.list | tr -d ' '), names $(cmp -s u.names $x.names && echo same || echo DIFFERENT)"
  echo "executables $x: $(find $x -path '*/MacOS/*' -type f | wc -l | tr -d ' ')"
  diff u.list $x.list | grep '^>' | sed "s/^> /differing $x: /"
  sudo chown -R root:wheel $x/XenosGPU.kext
  echo "== link check $x"
  sudo kextload -n -t -z $x/XenosGPU.kext 2>&1 | grep -v sudo: | tail -3 | sed "s/^/$x: /"
  mkdir sym-$x
  sudo kextload -n -z $others -a $id@0x5a000000 -s sym-$x $x/XenosGPU.kext > sym-$x.out 2>&1; echo "no-load link $x: exit $?"
  tail -3 sym-$x.out
  ls -l sym-$x | awk -v x=$x 'NR > 1 {print "symbol file " x ": " $5 " " $9}'
done
for x in XR64 XR32 u; do echo "== plist $x"; openssl base64 < $x/XenosGPU.kext/Contents/Info.plist; echo "== end"; done
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
EOT
} | $S xbox 'bash -s' > "$OUT/check-raw.txt" 2>&1
awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' "$OUT/check-raw.txt" > "$OUT/check.txt"
for w in XR64 XR32 u; do
  awk -v w="$w" '$0 == "== plist " w {on=1; next} /^== end$/ {on=0} on' "$OUT/check-raw.txt" | base64 -d > "$OUT/XenosGPU-$w.plist" 2>/dev/null
done
for w in XR64 XR32; do
  python3 -I "$KEYS" "$OUT/XenosGPU-u.plist" "$OUT/XenosGPU-$w.plist" --versions | sed "s/^/$w against XFT6: /" >> "$OUT/check.txt"
done
cat "$OUT/check.txt"

# The criteria.
c=$OUT/check.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fail=1; fi; }
crit "copies"        "grep -q 'copies: XR64 $XR64 XR32 $XR32 XFT6 $XFT6' $c"
crit "unpack"        "grep -q 'unpack XFT6: exit 0' $c && grep -q 'unpack XR64: exit 0' $c && grep -q 'unpack XR32: exit 0' $c"
crit "20 files each" "grep -q 'files XR64: XFT6 20, XR64 20, names same' $c && grep -q 'files XR32: XFT6 20, XR32 20, names same' $c && grep -q 'executables XR64: 10' $c && grep -q 'executables XR32: 10' $c"
crit "two differ in each" "[ \$(grep -c '^differing XR64: ' $c) = 2 ] && [ \$(grep -c '^differing XR32: ' $c) = 2 ] && grep -q 'differing XR64: ./XenosGPU.kext/Contents/Info.plist $PLIST64' $c && grep -q 'differing XR32: ./XenosGPU.kext/Contents/Info.plist $PLIST32' $c && grep -q 'differing XR64: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c && grep -q 'differing XR32: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c"
crit "link check"    "grep -q 'XR64: .*XenosGPU.kext appears to be valid' $c && grep -q 'XR32: .*XenosGPU.kext appears to be valid' $c"
crit "no-load link"  "grep -q 'no-load link XR64: exit 0' $c && grep -q 'no-load link XR32: exit 0' $c && grep -q '^symbol file XR64: ' $c && grep -q '^symbol file XR32: ' $c"
crit "plist keys XR64" "grep -q 'XR64 against XFT6: plist keys: 2 DIFFERENCES' $c && grep -q 'XR64 against XFT6: KEY bundle: CFBundleVersion differs' $c && grep -q 'XR64 against XFT6: KEY personality XenosGPU: XenosGPURing64K extra (True)' $c"
crit "plist keys XR32" "grep -q 'XR32 against XFT6: plist keys: 1 DIFFERENCES' $c && grep -q 'XR32 against XFT6: KEY bundle: CFBundleVersion differs' $c"
crit "the full-screen keys kept" "( for w in XR64 XR32; do [ -s $OUT/XenosGPU-\$w.plist ] || exit 1; for k in XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser; do grep -A1 \"<key>\$k</key>\" $OUT/XenosGPU-\$w.plist | grep -q '<true/>' || exit 1; done; done )"
crit "kexts unchanged"              "grep -q 'kexts: same before and after' $c"
echo "r64 part 0: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
