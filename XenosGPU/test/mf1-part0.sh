#!/bin/bash
# mf1-part0.sh --dry | --run   (2026-12-26, gpusys; fs5-part0.sh for the merge's archive): Tiger's own checks of XMF1.MKE, the default's
# archive XL3S.MKE with only XenosGPU replaced by 0.0.6d7 from gpusys/main-fullscreen and none of the full-screen keys, on the boot that runs (no restart).
# --run only when the desk is free. On a boot without the full-screen keys (l3t, gs1) fs-test "short" runs as root and
# must refuse; on a boot
# with the full-screen keys (ft3) that run is skipped, since fs-test would attach there, and the other refusals are checked
# against that boot's keys (the lead's 18:47: the check may need a short slot on ft3).
# - Claims the desk for gpusys (refuses if a claim says quiet=yes or the desk is not free); releases at the end in every case.
# - Copies XMF1.MKE, XL3S.MKE and fs-test from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-mf1check on the Xbox.
# - Unpacks both archives with Tiger's mkextunpack and compares every file: only XenosGPU's executable and plist may
#   differ, with the expected MD5s.
# - Runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of the new XenosGPU;
#   loads nothing.
# - Brings both plists back for plist-keys.py (decision 34): exactly CFBundleVersion differs from XL3S's, and the new
#   plist has no XenosGPUFullScreen* key (XenosGPUScreenTest stays as the default has it: the full screen needs both).
# - fs-test on this boot: --property, then "short" as the login user and as root (only without the keys), and "user" as the login
#   user; each must refuse (exit 2) before any GPU client is opened, so nothing is attached.
# - kextstat's project kexts before = after; removes the folder. Results in gpu-work/gpusys-mf1-part0 (never committed).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT.
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${FS1_SSH:-ssh}
OUT=${FS1_OUT:-$top/gpu-work/gpusys-mf1-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-mf1check
G5=osx360-build/gpusys
XMF1=588f7714b112cbc1591f9d1a3940b462; XL3S=e50f827d36f222f33f2ea49710ba7617; TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d
NEW_EXE=1edecfe166bf05d63063a37e2b0e587e; NEW_PLIST=234e27fc57adba523e9a6696ab907724

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/mf1/XMF1.MKE ($XMF1), g5:~/$G5/xl3s/XL3S.MKE ($XL3S), g5:~/$G5/fs4/fs-test ($TOOL) to xbox:$D"
    echo "DRY: Tiger's mkextunpack of both; every file compared; only XenosGPU's executable ($NEW_EXE) and plist ($NEW_PLIST) differ"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of the new XenosGPU.kext"
    echo "DRY: the two plists back, plist-keys.py: CFBundleVersion only (decision 34, against XL3S's)"
    echo "DRY: fs-test --property, fs-test short (login user), sudo fs-test short (skipped where the full-screen keys are on), fs-test user (login user): each refuses, nothing attached"
    echo "DRY: kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: mf1-part0.sh --dry | --run   (--run only when the desk is free)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "FS1 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FS1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "FS1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "mf1 part 0: Tiger's checks of XMF1.MKE (mkextunpack, kextload -n), fs-test's refusals on this boot; loads nothing, attaches nothing; about 2 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "mf1 part 0 done; nothing loaded or unloaded; nothing attached; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "FS1 STOP: no answer from the Xbox"; exit 1; }
for f in mf1/XMF1.MKE xl3s/XL3S.MKE fs4/fs-test; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "FS1 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XMF1 $(md5 -q XMF1.MKE) XL3S $(md5 -q XL3S.MKE) tool $(md5 -q fs-test)"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u n
mkextunpack -d u XL3S.MKE > /dev/null 2>&1; echo "unpack XL3S: exit $?"
mkextunpack -d n XMF1.MKE > /dev/null 2>&1; echo "unpack XMF1: exit $?"
(cd u && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > u.list
(cd n && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > n.list
cut -d' ' -f1 u.list > u.names; cut -d' ' -f1 n.list > n.names
echo "files: XL3S $(wc -l < u.list | tr -d ' '), XMF1 $(wc -l < n.list | tr -d ' '), names $(cmp -s u.names n.names && echo same || echo DIFFERENT)"
diff u.list n.list | grep '^>' | sed 's/^> /differing: /'
sudo chown -R root:wheel n/XenosGPU.kext
echo "== link check"
sudo kextload -n -t -z n/XenosGPU.kext 2>&1 | grep -v sudo: | tail -3
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")      # the default has XenosGPU loaded: not given twice
mkdir sym
sudo kextload -n -z $others -a $id@0x5a000000 -s sym n/XenosGPU.kext > sym.out 2>&1; echo "no-load link: exit $?"
tail -3 sym.out
ls -l sym | awk 'NR > 1 {print "symbol file: " $5 " " $9}'
echo "== plist new"; openssl base64 < n/XenosGPU.kext/Contents/Info.plist; echo "== end"
echo "== plist old"; openssl base64 < u/XenosGPU.kext/Contents/Info.plist; echo "== end"
chmod 755 fs-test
./fs-test --property; prop=$?; echo "fs-test --property: exit $prop"
./fs-test short; echo "fs-test short (login user): exit $?"
if [ $prop = 0 ]; then echo "fs-test short (root): skipped: this boot has the full-screen keys"
else sudo ./fs-test short 2>&1 | grep -v sudo:; echo "fs-test short (root): exit ${PIPESTATUS[0]}"; fi
./fs-test user; echo "fs-test user (login user): exit $?"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
echo "on disk: $(ls -d /System/Library/Extensions/Xenos* /Library/OSX360Dev/Xenos* 2>/dev/null | tr '\n' ' ')"
EOT
} | $S xbox 'bash -s' > "$OUT/check-raw.txt" 2>&1
awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' "$OUT/check-raw.txt" > "$OUT/check.txt"
for w in new old; do
  awk -v w="$w" '$0 == "== plist " w {on=1; next} /^== end$/ {on=0} on' "$OUT/check-raw.txt" | base64 -d > "$OUT/XenosGPU-$w.plist" 2>/dev/null
done
python3 -I "$KEYS" "$OUT/XenosGPU-old.plist" "$OUT/XenosGPU-new.plist" --versions | sed 's/^/XenosGPU /' >> "$OUT/check.txt"
cat "$OUT/check.txt"

# The criteria.
c=$OUT/check.txt; fail=0
crit() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fail=1; fi; }
crit "copies"        "grep -q 'copies: XMF1 $XMF1 XL3S $XL3S tool $TOOL' $c"
crit "unpack"        "grep -q 'unpack XL3S: exit 0' $c && grep -q 'unpack XMF1: exit 0' $c"
crit "20 files each" "grep -q 'files: XL3S 20, XMF1 20, names same' $c"
crit "two differ"    "[ \$(grep -c '^differing: ' $c) = 2 ] && grep -q 'differing: ./XenosGPU.kext/Contents/Info.plist $NEW_PLIST' $c && grep -q 'differing: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE' $c"
crit "link check"    "grep -q 'XenosGPU.kext appears to be valid' $c"
crit "no-load link"  "grep -q 'no-load link: exit 0' $c && grep -q '^symbol file: ' $c"
crit "plist keys"    "grep -q 'plist keys: 1 DIFFERENCES' $c && grep -q 'CFBundleVersion differs' $c"
crit "no full-screen key" "[ -s $OUT/XenosGPU-new.plist ] && ! grep -q 'XenosGPUFullScreen' $OUT/XenosGPU-new.plist"
if grep -q 'fs-test --property: exit 0' $c; then     # a boot with the full-screen keys (ft3, 0.0.6d5: no user key)
  echo "this boot has the full-screen keys: fs-test's root run skipped"
  crit "fs-test --property: the keys of this boot" "grep -q 'XenosGPUFullScreenTest true, XenosGPUScreenTest true' $c"
  crit "fs-test refuses: login user"  "grep -q 'fs-test short (login user): exit 2' $c && grep -q 'REFUSED, nothing attached: needs root' $c"
  crit "fs-test root run skipped"     "grep -q 'fs-test short (root): skipped: this boot has the full-screen keys' $c"
  crit "fs-test refuses: user"        "grep -q 'fs-test user (login user): exit 2' $c && grep -q 'fs-test user: REFUSED, nothing attached: XenosGPUFullScreenUser is not true' $c"
else
crit "fs-test refuses: --property"  "grep -q 'fs-test --property: exit 2' $c && grep -q 'XenosGPUFullScreenTest absent' $c"
crit "fs-test refuses: login user"  "grep -q 'fs-test short (login user): exit 2' $c && grep -q 'REFUSED, nothing attached: needs root' $c"
crit "fs-test refuses: root"        "grep -q 'fs-test short (root): exit 2' $c && grep -q 'REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $c"
crit "fs-test refuses: user"        "grep -q 'fs-test user (login user): exit 2' $c && grep -q 'fs-test user: REFUSED, nothing attached: XenosGPUFullScreenTest is not true' $c"
fi
crit "kexts unchanged"              "grep -q 'kexts: same before and after' $c"
echo "mf1 part 0: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
