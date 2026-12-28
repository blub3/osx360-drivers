#!/bin/bash
# mf3-part0.sh --dry | --run   (2026-12-27, gpusys; mf3-part0.sh for the main candidate of 0.0.6d11): Tiger's own checks of
# XMF3.MKE, the default's archive XL3S.MKE with only XenosGPU replaced by 0.0.6d11 (the executable that passed row 228 on
# fo11, built again from gpusys/main-d11) and none of the full-screen, ring and submission keys, on the boot that runs (no restart).
# --run only when the desk is free. It opens no GPU client on any boot (no fs-test run: on fo11 a login user's fs-test
# would attach), so it may run on fo11 as on l3t.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies XMF3.MKE, XL3S.MKE and XFO11.MKE from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-mf3check on the Xbox.
# - Unpacks the three with Tiger's mkextunpack and compares every file: against XL3S only XenosGPU's executable and plist
#   may differ, against XFO11 (the archive row 228 passed on) only XenosGPU's plist, with the expected MD5s.
# - Runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of the new XenosGPU;
#   loads nothing.
# - Brings the three plists back for plist-keys.py (decision 34): against XL3S's exactly CFBundleVersion differs; against
#   XFO11's exactly XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPURing64K and
#   XenosGPUSubmitWordsFullScreenOnly are missing; the new plist has no XenosGPUFullScreen*, XenosGPURing64K or
#   XenosGPUSubmitWords* key (XenosGPUScreenTest stays as the default has it: the full screen needs XenosGPUFullScreenTest too).
# - kextstat's project kexts before = after; removes the folder. Results in gpu-work/gpusys-mf3-part0 (never committed).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-mf3-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-mf3check
G5=osx360-build/gpusys
XMF3=59b61bd30686b70e73821f750738b858; XL3S=e50f827d36f222f33f2ea49710ba7617; XFO11=4833e58bf52a0189e098739c7df5bedd
NEW_EXE=c6f7879ed668145bdf90ed59f431b68a; NEW_PLIST=4011de8d407ffe5847cde226e3b60cee

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/mf3/XMF3.MKE ($XMF3), g5:~/$G5/xl3s/XL3S.MKE ($XL3S), g5:~/$G5/fo11/XFO11.MKE ($XFO11) to xbox:$D"
    echo "DRY: Tiger's mkextunpack of the three; every file compared; against XL3S only XenosGPU's executable ($NEW_EXE) and plist ($NEW_PLIST) differ, against XFO11 only the plist"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of the new XenosGPU.kext"
    echo "DRY: the three plists back, plist-keys.py: against XL3S's CFBundleVersion only; against XFO11's the four keys missing (decision 34)"
    echo "DRY: no GPU client opened (no fs-test); kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: mf3-part0.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "FS1 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FS1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "FS1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "mf3 part 0: Tiger's checks of XMF3.MKE, the main candidate (mkextunpack, kextload -n); loads nothing, opens no GPU client; about 2 min; kextload -n may show as UWAIT in the stall logger, as on 12-26" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "mf3 part 0 done; nothing loaded or unloaded; no GPU client opened; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "FS1 STOP: no answer from the Xbox"; exit 1; }
for f in mf3/XMF3.MKE xl3s/XL3S.MKE fo11/XFO11.MKE; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "FS1 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XMF3 $(md5 -q XMF3.MKE) XL3S $(md5 -q XL3S.MKE) XFO11 $(md5 -q XFO11.MKE)"
echo "this boot: $(kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print $6, $7}')"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u t n
mkextunpack -d u XL3S.MKE > /dev/null 2>&1; echo "unpack XL3S: exit $?"
mkextunpack -d t XFO11.MKE > /dev/null 2>&1; echo "unpack XFO11: exit $?"
mkextunpack -d n XMF3.MKE > /dev/null 2>&1; echo "unpack XMF3: exit $?"
for x in u t n; do (cd $x && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $x.list; cut -d' ' -f1 $x.list > $x.names; done
echo "files: XL3S $(wc -l < u.list | tr -d ' '), XFO11 $(wc -l < t.list | tr -d ' '), XMF3 $(wc -l < n.list | tr -d ' '), names $(cmp -s u.names n.names && cmp -s t.names n.names && echo same || echo DIFFERENT)"
echo "executables: $(find n -path '*/MacOS/*' -type f | wc -l | tr -d ' ')"
diff u.list n.list | grep '^>' | sed 's/^> /differing: /'
diff t.list n.list | grep '^>' | sed 's/^> /from XFO11: /'
sudo chown -R root:wheel n/XenosGPU.kext
echo "== link check"
sudo kextload -n -t -z n/XenosGPU.kext 2>&1 | grep -v sudo: | tail -3
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")      # XenosGPU is loaded on this boot: not given twice
mkdir sym
sudo kextload -n -z $others -a $id@0x5a000000 -s sym n/XenosGPU.kext > sym.out 2>&1; echo "no-load link: exit $?"
tail -3 sym.out
ls -l sym | awk 'NR > 1 {print "symbol file: " $5 " " $9}'
echo "== plist new"; openssl base64 < n/XenosGPU.kext/Contents/Info.plist; echo "== end"
echo "== plist old"; openssl base64 < u/XenosGPU.kext/Contents/Info.plist; echo "== end"
echo "== plist tested"; openssl base64 < t/XenosGPU.kext/Contents/Info.plist; echo "== end"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
EOT
} | $S xbox 'bash -s' > "$OUT/check-raw.txt" 2>&1
awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' "$OUT/check-raw.txt" > "$OUT/check.txt"
for w in new old tested; do
  awk -v w="$w" '$0 == "== plist " w {on=1; next} /^== end$/ {on=0} on' "$OUT/check-raw.txt" | base64 -d > "$OUT/XenosGPU-$w.plist" 2>/dev/null
done
python3 -I "$KEYS" "$OUT/XenosGPU-old.plist" "$OUT/XenosGPU-new.plist" --versions | sed 's/^/against XL3S: /' >> "$OUT/check.txt"
python3 -I "$KEYS" "$OUT/XenosGPU-tested.plist" "$OUT/XenosGPU-new.plist" --versions | sed 's/^/against XFO11: /' >> "$OUT/check.txt"
cat "$OUT/check.txt"

# The criteria.
c=$OUT/check.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fail=1; fi; }
crit "copies"        "grep -q 'copies: XMF3 $XMF3 XL3S $XL3S XFO11 $XFO11' $c"
crit "unpack"        "grep -q 'unpack XL3S: exit 0' $c && grep -q 'unpack XFO11: exit 0' $c && grep -q 'unpack XMF3: exit 0' $c"
crit "20 files each" "grep -q 'files: XL3S 20, XFO11 20, XMF3 20, names same' $c && grep -q 'executables: 10' $c"
crit "two differ from XL3S" "[ \$(grep -c '^differing: ' $c) = 2 ] && grep -q 'differing: ./XenosGPU.kext/Contents/Info.plist $NEW_PLIST' $c && grep -q 'differing: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c"
crit "one differs from XFO11" "[ \$(grep -c '^from XFO11: ' $c) = 1 ] && grep -q 'from XFO11: ./XenosGPU.kext/Contents/Info.plist $NEW_PLIST' $c"
crit "link check"    "grep -q 'XenosGPU.kext appears to be valid' $c"
crit "no-load link"  "grep -q 'no-load link: exit 0' $c && grep -q '^symbol file: ' $c"
crit "plist keys against XL3S" "grep -q 'against XL3S: plist keys: 1 DIFFERENCES' $c && grep -q 'against XL3S: KEY bundle: CFBundleVersion differs' $c"
crit "plist keys against XFO11" "grep -q 'against XFO11: plist keys: 4 DIFFERENCES' $c && for k in XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do grep -q \"against XFO11: KEY personality XenosGPU: \$k missing\" $c || exit 1; done"
crit "no full-screen, ring or submission key" "[ -s $OUT/XenosGPU-new.plist ] && ! grep -qE 'XenosGPUFullScreen|XenosGPURing64K|XenosGPUSubmitWords' $OUT/XenosGPU-new.plist"
crit "kexts unchanged"              "grep -q 'kexts: same before and after' $c"
echo "mf3 part 0: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
