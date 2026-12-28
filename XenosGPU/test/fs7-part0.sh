#!/bin/bash
# fs7-part0.sh --dry | --run   (2026-12-27, gpusys; from mf2-part0.sh): Tiger's own checks of XFT7.MKE, the test archive
# of XenosGPU 0.0.6d9 (the fence wait's limit by the time base; a present after the full screen's end logged): XFT6.MKE
# (row 176's archive) with only XenosGPU replaced, its full-screen keys kept. On the boot that runs (no restart).
# --run only when the desk is free. It opens no GPU client on any boot (no fs-test run), so it may run on ft6 as on l3t.
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies XFT7.MKE and XFT6.MKE from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-fs7check on the Xbox.
# - Unpacks both with Tiger's mkextunpack and compares every file: only XenosGPU's executable and plist may differ, with
#   the expected MD5s.
# - Runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of the new XenosGPU;
#   loads nothing.
# - Brings both plists back for plist-keys.py (decision 34): exactly CFBundleVersion differs from XFT6's; the new plist
#   keeps XenosGPUScreenTest, XenosGPUFullScreenTest and XenosGPUFullScreenUser true.
# - kextstat's project kexts before = after; removes the folder. Results in gpu-work/gpusys-fs7-part0 (never committed).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-fs7-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-fs7check
G5=osx360-build/gpusys
XFT7=7f93cd49f8695ceafdf17d20a1822c8c; XFT6=c6a94100a6d5a250771861de5d7754b8
NEW_EXE=dd78af355674dd74ee73c95f7a91ed1c; NEW_PLIST=89448790549c8a76d6a9d73e20b5ea68

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/fs7/XFT7.MKE ($XFT7), g5:~/$G5/fs6/XFT6.MKE ($XFT6) to xbox:$D"
    echo "DRY: Tiger's mkextunpack of both; every file compared; only XenosGPU's executable ($NEW_EXE) and plist ($NEW_PLIST) differ"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of the new XenosGPU.kext"
    echo "DRY: both plists back, plist-keys.py: against XFT6's CFBundleVersion only; the three full-screen keys true (decision 34)"
    echo "DRY: no GPU client opened (no fs-test); kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: fs7-part0.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "FS1 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FS1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "FS1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "fs7 part 0: Tiger's checks of XFT7.MKE, XenosGPU 0.0.6d9's test archive (mkextunpack, kextload -n); loads nothing, opens no GPU client; about 2 min; kextload -n may show as UWAIT in the stall logger, as on 12-26" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "fs7 part 0 done; nothing loaded or unloaded; no GPU client opened; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "FS1 STOP: no answer from the Xbox"; exit 1; }
for f in fs7/XFT7.MKE fs6/XFT6.MKE; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "FS1 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XFT7 $(md5 -q XFT7.MKE) XFT6 $(md5 -q XFT6.MKE)"
echo "this boot: $(kextstat | awk '/fish.goldfish64.osx360.XenosGPU/ {print $6, $7}')"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u n
mkextunpack -d u XFT6.MKE > /dev/null 2>&1; echo "unpack XFT6: exit $?"
mkextunpack -d n XFT7.MKE > /dev/null 2>&1; echo "unpack XFT7: exit $?"
for x in u n; do (cd $x && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $x.list; cut -d' ' -f1 $x.list > $x.names; done
echo "files: XFT6 $(wc -l < u.list | tr -d ' '), XFT7 $(wc -l < n.list | tr -d ' '), names $(cmp -s u.names n.names && echo same || echo DIFFERENT)"
echo "executables: $(find n -path '*/MacOS/*' -type f | wc -l | tr -d ' ')"
diff u.list n.list | grep '^>' | sed 's/^> /differing: /'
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
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
EOT
} | $S xbox 'bash -s' > "$OUT/check-raw.txt" 2>&1
awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' "$OUT/check-raw.txt" > "$OUT/check.txt"
for w in new old; do
  awk -v w="$w" '$0 == "== plist " w {on=1; next} /^== end$/ {on=0} on' "$OUT/check-raw.txt" | base64 -d > "$OUT/XenosGPU-$w.plist" 2>/dev/null
done
python3 -I "$KEYS" "$OUT/XenosGPU-old.plist" "$OUT/XenosGPU-new.plist" --versions | sed 's/^/against XFT6: /' >> "$OUT/check.txt"
cat "$OUT/check.txt"

# The criteria.
c=$OUT/check.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fail=1; fi; }
crit "copies"        "grep -q 'copies: XFT7 $XFT7 XFT6 $XFT6' $c"
crit "unpack"        "grep -q 'unpack XFT6: exit 0' $c && grep -q 'unpack XFT7: exit 0' $c"
crit "20 files each" "grep -q 'files: XFT6 20, XFT7 20, names same' $c && grep -q 'executables: 10' $c"
crit "two differ"    "[ \$(grep -c '^differing: ' $c) = 2 ] && grep -q 'differing: ./XenosGPU.kext/Contents/Info.plist $NEW_PLIST' $c && grep -q 'differing: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c"
crit "link check"    "grep -q 'XenosGPU.kext appears to be valid' $c"
crit "no-load link"  "grep -q 'no-load link: exit 0' $c && grep -q '^symbol file: ' $c"
crit "plist keys"    "grep -q 'against XFT6: plist keys: 1 DIFFERENCES' $c && grep -q 'against XFT6: KEY bundle: CFBundleVersion differs' $c"
crit "the full-screen keys kept" "[ -s $OUT/XenosGPU-new.plist ] && ( for k in XenosGPUScreenTest XenosGPUFullScreenTest XenosGPUFullScreenUser; do grep -A1 \"<key>\$k</key>\" $OUT/XenosGPU-new.plist | grep -q '<true/>' || exit 1; done )"
crit "kexts unchanged"              "grep -q 'kexts: same before and after' $c"
echo "fs7 part 0: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
