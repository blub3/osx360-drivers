#!/bin/bash
# gs1-part0.sh: part 0 of the queue row of gs1 (A1, decision 50; docs/gpusys-larger-submission.md, section 10): Tiger's checks
# of XGS1.MKE on the running default (l3s), under gpusys's claim, without a restart. About 3 minutes.
#   gs1-part0.sh --dry    the plan; no connection to any machine, no desk entry
#   gs1-part0.sh --run    the checks; only in the slot the lead names
# What --run does:
# - refuses unless the desk is free and nobody's claim says quiet=yes; then claims for gpusys, and releases at the end in
#   every case;
# - copies XGS1.MKE, XL3S.MKE and gs1-submit from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-gs1check on the Xbox
#   and checks them by MD5; reads the stick's XL3S.MKE MD5 if the stick is mounted;
# - unpacks both archives with Tiger's mkextunpack and compares every file: only XenosGPU's executable and plist may
#   differ;
# - runs Tiger's link check (kextload -n -t -z) and the no-load link (kextload -n -z -a ... -s) of the new XenosGPU;
# - brings the two plists back and compares XenosGPU's personality keys (decision 34, tools/gpu/plist-keys.py);
# - runs gs1-submit on the default, where its own registry read must find XenosGPU without XenosGPUSubmitWords and it
#   must refuse (nothing submitted); Tiger's ioreg (-c XenosGPU -l) only as a note: Tiger's ioreg has no -r or -d, and it
#   stops at the IODTNVRAM entry before XenosGPU (gpu 2026-12-13; gpusys 2026-12-15, part 1);
# - compares the project's loaded kexts before and after, then removes the folder.
# It loads nothing, unloads nothing, restarts nothing, and touches neither the stick nor /System (both only read).
# For a test behind fakes: GS1_SSH=FAKE_SSH GS1_DESK=FAKE_DESK GS1_OUT=FOLDER gs1-part0.sh --run
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${GS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${GS1_SSH:-ssh}
OUT=${GS1_OUT:-$top/gpusys-work/gs1-part0}
KEYS=$here/../../tools/gpu/plist-keys.py
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-gs1check
G5=osx360-build/gpusys
XGS1=8721af6e66d8f89929d689a9f8e3ac17; XL3S=e50f827d36f222f33f2ea49710ba7617; TOOL=7ba5605ad321789e28e1dc8d737a8f57
NEW_EXE=1a9afae3892d9d6df0f184266ef4e36b; NEW_PLIST=0aef149c13b93344421d215bbed2972e

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; claim gpusys; release at the end in every case"
    echo "DRY: copy g5:~/$G5/gs1/XGS1.MKE ($XGS1), g5:~/$G5/xl3s/XL3S.MKE ($XL3S), g5:~/$G5/gs1/gs1-submit ($TOOL)"
    echo "DRY:   to xbox:$D; read the stick's XL3S.MKE MD5 if mounted"
    echo "DRY: Tiger's mkextunpack of both; every file compared; only XenosGPU's executable ($NEW_EXE) and plist ($NEW_PLIST) differ"
    echo "DRY: kextload -n -t -z and kextload -n -z -a <loaded> -a XenosGPU@0x5a000000 -s of the new XenosGPU.kext"
    echo "DRY: the two plists back, plist-keys.py (decision 34); gs1-submit --property: XenosGPUSubmitWords absent (0.6); gs1-submit refuses (exit 2), also --fences; ioreg -c XenosGPU -l a note"
    echo "DRY: kextstat's project kexts before = after; remove $D; results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: gs1-part0.sh --dry | --run   (--run only in the slot the lead names)"; exit 2;;
esac
[ -f "$KEYS" ] || { echo "GS1 STOP: no $KEYS"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "GS1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "GS1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
"$DESK" claim gpusys "gs1 part 0: Tiger's checks of XGS1.MKE (mkextunpack, kextload -n), gs1-submit's refusal on l3s; loads nothing; stick and /System only read; about 3 min" | tail -1
done_=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "gs1 part 0 done; nothing loaded or unloaded; $D removed" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "GS1 STOP: no answer from the Xbox"; exit 1; }
for f in gs1/XGS1.MKE xl3s/XL3S.MKE gs1/gs1-submit; do
  $S g5 "cat ~/$G5/$f" < /dev/null | $S xbox "cat > $D/$(basename $f)" || { echo "GS1 STOP: copy of $f failed"; exit 1; }
done

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
echo "uptime: $(uptime)"
echo "copies: XGS1 $(md5 -q XGS1.MKE) XL3S $(md5 -q XL3S.MKE) tool $(md5 -q gs1-submit)"
X=/Volumes/OSX360BOOT/XL3S.MKE
if [ -f "$X" ]; then echo "stick XL3S $(md5 -q "$X")"; else echo "stick XL3S: not mounted"; fi
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
mkdir u n
mkextunpack -d u XL3S.MKE > /dev/null 2>&1; echo "unpack XL3S: exit $?"
mkextunpack -d n XGS1.MKE > /dev/null 2>&1; echo "unpack XGS1: exit $?"
(cd u && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > u.list
(cd n && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > n.list
echo "files: XL3S $(wc -l < u.list | tr -d ' '), XGS1 $(wc -l < n.list | tr -d ' ')"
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
ioreg -c XenosGPU -l > ioreg.txt 2>&1; e=$?   # a note only; no word of ioreg's output goes into the checked lines
echo "ioreg note: exit $e, lines $(wc -l < ioreg.txt | tr -d ' '), XenosGPU objects $(grep -c 'class XenosGPU,' ioreg.txt), SubmitWords lines $(grep -c '"XenosGPUSubmitWords"' ioreg.txt), stops $(grep -c "can't obtain" ioreg.txt), usage $(grep -c '^usage:' ioreg.txt)"
chmod 755 gs1-submit
./gs1-submit --property; echo "gs1-submit --property: exit $?"
./gs1-submit; echo "gs1-submit: exit $?"
./gs1-submit --fences; echo "gs1-submit --fences: exit $?"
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
python3 -I "$KEYS" "$OUT/XenosGPU-old.plist" "$OUT/XenosGPU-new.plist" | sed 's/^/XenosGPU /' >> "$OUT/check.txt"
cat "$OUT/check.txt"

r=PASS; c() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; r=FAIL; fi; }
f=$OUT/check.txt
echo "== criteria"
c "0.1 copies by MD5" "grep -q '^copies: XGS1 $XGS1 XL3S $XL3S tool $TOOL\$' $f"
c "0.1 the stick's XL3S is the default's, or the stick is not mounted" "grep -q -e '^stick XL3S $XL3S\$' -e '^stick XL3S: not mounted\$' $f"
c "0.2 both unpacked, 20 files each" "grep -q '^unpack XL3S: exit 0\$' $f && grep -q '^unpack XGS1: exit 0\$' $f && grep -q '^files: XL3S 20, XGS1 20\$' $f"
c "0.2 only XenosGPU's executable and plist differ" "[ \$(grep -c '^differing: ' $f) = 2 ] && grep -q '^differing: ./XenosGPU.kext/Contents/MacOS/XenosGPU $NEW_EXE\$' $f && grep -q '^differing: ./XenosGPU.kext/Contents/Info.plist $NEW_PLIST\$' $f"
c "0.3 link check: valid" "sed -n '/^== link check/,/^no-load link/p' $f | grep -qi 'appears to be valid\|appears to be loadable\|no problems'"
c "0.4 no-load link: exit 0, a symbol file" "grep -q '^no-load link: exit 0\$' $f && grep -q '^symbol file: ' $f"
c "0.3/0.4 no error, no undefined symbol" "! grep -qi 'error\|undefined\|not valid' $f"
c "0.5 personality keys the same (decision 34)" "grep -q '^XenosGPU plist keys: SAME' $f && ! grep -q '^XenosGPU KEY ' $f"
c "0.6 XenosGPU without XenosGPUSubmitWords, by the tool's own registry read" "grep -q '^XenosGPUSubmitWords absent\$' $f && grep -q '^gs1-submit --property: exit 2\$' $f"
c "0.6 gs1-submit refuses on the default" "grep -q '^gs1-submit: REFUSED, nothing submitted' $f && grep -q '^gs1-submit: exit 2\$' $f && grep -q '^gs1-submit --fences: REFUSED, nothing submitted: XenosGPUSubmitWords absent\$' $f && grep -q '^gs1-submit --fences: exit 2\$' $f"
c "0.7 the project's kexts the same before and after" "grep -q '^kexts: same before and after' $f"
# ioreg only as a note: Tiger's ioreg stops at the IODTNVRAM entry before XenosGPU.
echo "  note $(grep -m1 '^ioreg note: ' $f || echo 'ioreg note: none')"
echo "gs1 part 0: $r" | tee -a "$f"
finish
[ $r = PASS ]
