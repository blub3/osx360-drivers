#!/bin/bash
# fo11-part0.sh --dry | --run   (2026-12-27, gpusys; from r64-part0.sh; row 228): Tiger's own checks of XFO11.MKE, the
# test archive of XenosGPU 0.0.6d11 (the 15,360 words only for the attached full-screen client, behind the key
# XenosGPUSubmitWordsFullScreenOnly): XR64.MKE (row 215's archive) with only XenosGPU replaced. On the boot that runs (no
# restart). --run only when the desk is free, on the lead's word. It opens no GPU client (no fs-test run).
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies XFO11.MKE (G5 ~/osx360-build/gpusys/fo11) and XR64.MKE (r64) to /tmp/osx360-gpusys-fo11check.
# - Unpacks both with Tiger's mkextunpack and compares every file against XR64: only XenosGPU's executable and plist may
#   differ, with the expected MD5s.
# - Runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of the new XenosGPU.kext;
#   loads nothing.
# - Brings both plists back for plist-keys.py (decision 34): XFO11 differs from XR64 by CFBundleVersion and the extra key
#   XenosGPUSubmitWordsFullScreenOnly (true); XenosGPURing64K, XenosGPUScreenTest, XenosGPUFullScreenTest and
#   XenosGPUFullScreenUser stay true.
# - kextstat's project kexts before = after; removes the folder. Results in gpu-work/gpusys-fo11-part0 (never committed).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-fo11-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-fo11check
G5=osx360-build/gpusys
XFO11=4833e58bf52a0189e098739c7df5bedd; XR64=2f095bc85b5122aece3072c2c9de1d33
NEW_EXE=c6f7879ed668145bdf90ed59f431b68a; PLIST=d6b88a559bd5f73176b7821a3c789b16

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/fo11/XFO11.MKE ($XFO11) and r64/XR64.MKE ($XR64) to xbox:$D"
    echo "DRY: Tiger's mkextunpack of both; every file against XR64; only XenosGPU's executable ($NEW_EXE) and plist ($PLIST) differ"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of the new XenosGPU.kext"
    echo "DRY: the plists back, plist-keys.py: CFBundleVersion and XenosGPUSubmitWordsFullScreenOnly; Ring64K and the full-screen keys true (decision 34)"
    echo "DRY: no GPU client opened (no fs-test); kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: fo11-part0.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "FO11 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FO11 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "FO11 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "fo11 part 0 (row 228): Tiger's checks of XFO11.MKE, XenosGPU 0.0.6d11's test archive (mkextunpack, kextload -n); loads nothing, opens no GPU client; about 2 min; kextload -n may show as UWAIT in the stall logger" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "fo11 part 0 done; nothing loaded or unloaded; no GPU client opened; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "FO11 STOP: no answer from the Xbox"; exit 1; }
for f in fo11/XFO11.MKE r64/XR64.MKE; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "FO11 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XFO11 $(md5 -q XFO11.MKE) XR64 $(md5 -q XR64.MKE)"
echo "this boot: $(kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print $6, $7}')"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u XFO11
mkextunpack -d u XR64.MKE > /dev/null 2>&1; echo "unpack XR64: exit $?"
for x in XFO11; do mkextunpack -d $x $x.MKE > /dev/null 2>&1; echo "unpack $x: exit $?"; done
for x in u XFO11; do (cd $x && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $x.list; cut -d' ' -f1 $x.list > $x.names; done
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")      # XenosGPU is loaded on this boot: not given twice
for x in XFO11; do
  echo "files $x: XR64 $(wc -l < u.list | tr -d ' '), $x $(wc -l < $x.list | tr -d ' '), names $(cmp -s u.names $x.names && echo same || echo DIFFERENT)"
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
for x in XFO11 u; do echo "== plist $x"; openssl base64 < $x/XenosGPU.kext/Contents/Info.plist; echo "== end"; done
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
EOT
} | $S xbox 'bash -s' > "$OUT/check-raw.txt" 2>&1
awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' "$OUT/check-raw.txt" > "$OUT/check.txt"
for w in XFO11 u; do
  awk -v w="$w" '$0 == "== plist " w {on=1; next} /^== end$/ {on=0} on' "$OUT/check-raw.txt" | base64 -d > "$OUT/XenosGPU-$w.plist" 2>/dev/null
done
for w in XFO11; do
  python3 -I "$KEYS" "$OUT/XenosGPU-u.plist" "$OUT/XenosGPU-$w.plist" --versions | sed "s/^/$w against XR64: /" >> "$OUT/check.txt"
done
cat "$OUT/check.txt"

# The criteria.
c=$OUT/check.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fail=1; fi; }
crit "copies"        "grep -q 'copies: XFO11 $XFO11 XR64 $XR64' $c"
crit "unpack"        "grep -q 'unpack XR64: exit 0' $c && grep -q 'unpack XFO11: exit 0' $c"
crit "20 files"      "grep -q 'files XFO11: XR64 20, XFO11 20, names same' $c && grep -q 'executables XFO11: 10' $c"
crit "two differ"    "[ \$(grep -c '^differing XFO11: ' $c) = 2 ] && grep -q 'differing XFO11: ./XenosGPU.kext/Contents/Info.plist $PLIST' $c && grep -q 'differing XFO11: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c"
crit "link check"    "grep -q 'XFO11: .*XenosGPU.kext appears to be valid' $c"
crit "no-load link"  "grep -q 'no-load link XFO11: exit 0' $c && grep -q '^symbol file XFO11: ' $c"
crit "plist keys"    "grep -q 'XFO11 against XR64: plist keys: 2 DIFFERENCES' $c && grep -q 'XFO11 against XR64: KEY bundle: CFBundleVersion differs' $c && grep -q 'XFO11 against XR64: KEY personality XenosGPU: XenosGPUSubmitWordsFullScreenOnly extra (True)' $c"
crit "Ring64K and the full-screen keys kept" "( [ -s $OUT/XenosGPU-XFO11.plist ] || exit 1; for k in XenosGPURing64K XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPUSubmitWordsFullScreenOnly; do grep -A1 \"<key>\$k</key>\" $OUT/XenosGPU-XFO11.plist | grep -q '<true/>' || exit 1; done )"
crit "kexts unchanged"              "grep -q 'kexts: same before and after' $c"
echo "fo11 part 0: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
