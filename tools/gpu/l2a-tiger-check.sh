#!/bin/bash
# l2a-tiger-check.sh: Tiger's checks of the level-2 archive before it goes on the stick (the mkext composition rule;
# docs/gpu-c05-boot-plan.md, 6.3). On any running Tiger boot, under a claim by gpu: copy XL2A.MKE to /tmp on the Xbox, unpack
# it and the stick's XRSN.MKE with Tiger's mkextunpack, compare the 8 kexts of XRSN file by file, check the two added ones by
# MD5, and run Tiger's no-load link check (kextload -n -t -z, and the no-load link kextload -n -z -A -s against the loaded families) on each added kext. Loads nothing; the stick and /System are only
# read. About 2 minutes.
#   l2a-tiger-check.sh XL2A.MKE_ON_THIS_COMPUTER [--dry]
# Decision 34 (2026-12-12): the added kexts' plists come back to this computer and are compared key by key with the tested
# configuration's (tools/gpu/plist-keys.py): L2_REF_PLISTS=DIR with XenosGPU.plist and XenosAccel.plist, the Info.plists the
# record runs loaded. Without it the check refuses to start.
set -u
mkext=${1:?XL2A.MKE}; dry=${2:-}
top=$(cd "$(dirname "$0")/../../.." && pwd); desk=$top/coordination/xbox/desk.sh; out=$top/gpu-work/l2a-tiger-check
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
# WANT: XL2A, or XL2B (l2b-build.sh, 2026-12-12) given as L2_MKEXT_MD5=361bead61d9500889da49485064d13cf
WANT=${L2_MKEXT_MD5:-852dac4bf0d01aec4afc99c5d3f0bc97}; XRSN=92025222f2581801b7bb043fd36d4149
case $WANT in 852dac4bf0d01aec4afc99c5d3f0bc97|361bead61d9500889da49485064d13cf) ;; *) echo "FAIL: not a level-2 archive: $WANT"; exit 1;; esac
[ "$(md5sum < "$mkext" | cut -c1-32)" = $WANT ] || { echo "FAIL: $mkext is not $WANT"; exit 1; }
[ $WANT = 852dac4bf0d01aec4afc99c5d3f0bc97 ] || out=$out-$WANT
ref=${L2_REF_PLISTS:-}
for k in XenosGPU XenosAccel; do [ -n "$ref" ] && [ -f "$ref/$k.plist" ] || { echo "FAIL: no tested plist $k.plist (L2_REF_PLISTS=DIR; decision 34)"; exit 1; }; done
if [ "$dry" = --dry ]; then echo "DRY: would claim, copy $mkext to xbox:/tmp/l2a-check, unpack it and the stick's XRSN.MKE ($XRSN), compare, kextload -n -t XenosGPU and XenosAccel, release"; exit 0; fi
"$desk" status | head -1 | grep -q '^free' || { echo "the desk is not free"; "$desk" status | head -3; exit 1; }
"$desk" claim gpu "XL2A.MKE Tiger checks (mkextunpack, kextload -n -t); loads nothing; stick and /System only read; about 2 min" | tail -1
mkdir -p "$out"
$S -n xbox 'rm -rf /tmp/l2a-check && mkdir /tmp/l2a-check' && cat "$mkext" | $S xbox 'cat > /tmp/l2a-check/XL2A.MKE'
$S -n xbox "cd /tmp/l2a-check && echo \"XL2A \$(md5 -q XL2A.MKE)\"
  X=\$(ls /Volumes/OSX360BOOT/XRSN.MKE 2>/dev/null || ls /Volumes/OSX360BOOT/*/XRSN.MKE 2>/dev/null | head -1)
  echo \"stick XRSN: \$X \$(md5 -q \$X)\"; cp \$X XRSN.MKE
  mkdir u r && mkextunpack -d u XL2A.MKE >/dev/null 2>&1 && mkextunpack -d r XRSN.MKE >/dev/null 2>&1
  echo \"unpacked: \$(ls u | tr '\n' ' ')\"
  for k in \$(ls r); do n=\${k%.kext}; if cmp -s r/\$k/Contents/MacOS/\$n u/\$k/Contents/MacOS/\$n && cmp -s r/\$k/Contents/Info.plist u/\$k/Contents/Info.plist; then echo \"same \$n\"; else echo \"DIFFERENT \$n\"; fi; done
  echo \"XenosGPU \$(md5 -q u/XenosGPU.kext/Contents/MacOS/XenosGPU) plist \$(md5 -q u/XenosGPU.kext/Contents/Info.plist)\"
  echo \"XenosAccel \$(md5 -q u/XenosAccel.kext/Contents/MacOS/XenosAccel) plist \$(md5 -q u/XenosAccel.kext/Contents/Info.plist)\"
  sudo chown -R root:wheel u; loaded=\$(kextstat | awk 'NR > 1 && \$3 != \"0x0\" {printf \" -a %s@%s\", \$6, \$3}'); echo \"loaded kexts given: \$(echo \$loaded | wc -w | awk '{print \$1 / 2}')\"
  mkdir sym; for k in XenosGPU XenosAccel; do echo \"== link check \$k\"; sudo kextload -n -t -z u/\$k.kext 2>&1 | grep -v sudo: | tail -3
    id=\$(defaults read \$PWD/u/\$k.kext/Contents/Info CFBundleIdentifier)   # the kext's own pretend address; the loaded ones' from kextstat (-A cannot be given with -a)
    others=\$(echo \$loaded | sed \"s/ *-a \$id@[^ ]*//\")   # a level-2 boot has the kext itself loaded: not given twice
    sudo kextload -n -z \$others -a \$id@0x5a000000 -s sym u/\$k.kext > sym/\$k.out 2>&1; echo \"no-load link \$k (\$id): exit \$?\"; tail -3 sym/\$k.out; done
  ls sym | sed 's/^/symbol file: /'
  kextstat | grep -c -i xenos | sed 's/^/xenos kexts loaded: /'
  for k in XenosGPU XenosAccel; do echo \"== plist \$k\"; openssl base64 < u/\$k.kext/Contents/Info.plist; echo \"== end\"; done
  cd /tmp && sudo rm -rf /tmp/l2a-check" | tee "$out/check-raw.txt" | awk '/^== plist /{skip=1} !skip{print} /^== end$/{skip=0}' | tee "$out/check.txt"
"$desk" release gpu "XL2A.MKE Tiger checks done; nothing loaded; /tmp/l2a-check removed" | tail -1
for k in XenosGPU XenosAccel; do        # decision 34: the personality keys, by name
  awk -v k="$k" '$0 == "== plist " k {on=1; next} /^== end$/ {on=0} on' "$out/check-raw.txt" | base64 -d > "$out/$k.plist" 2>/dev/null
  python3 -I "$top/osx360-drivers/tools/gpu/plist-keys.py" "$ref/$k.plist" "$out/$k.plist" | sed "s/^/$k /" | tee -a "$out/check.txt"
done

r=PASS
[ "$(grep -c '^same ' "$out/check.txt")" = 8 ] || r=FAIL
grep -q '^DIFFERENT' "$out/check.txt" && r=FAIL
grep -q "stick XRSN: .* $XRSN" "$out/check.txt" || r=FAIL
plist=0767ea638278e16e3ec5d2592f870c50; [ $WANT = 852dac4bf0d01aec4afc99c5d3f0bc97 ] || plist=0855491ee2f74a1638e383c4478186c5   # XL2B: the tested plist
grep -q "^XenosGPU d4c6b686855f5c47e60455b89e2bf21a plist $plist$" "$out/check.txt" || r=FAIL
grep -q "^XenosAccel 2b786aec6763345e1e13cecca0a19d36 plist 9b9abc70894e52cd31f4577b91787a24" "$out/check.txt" || r=FAIL
[ "$(grep -ci 'appears to be valid\|appears to be loadable\|no problems' "$out/check.txt")" -ge 2 ] || r=FAIL
[ "$(grep -c '^no-load link Xenos[A-Za-z]* (.*): exit 0$' "$out/check.txt")" = 2 ] || r=FAIL
grep -qi "error\|undefined\|not valid" "$out/check.txt" && r=FAIL
[ "$(grep -c '^Xenos[A-Za-z]* plist keys: SAME' "$out/check.txt")" = 2 ] || r=FAIL
grep -q '^Xenos[A-Za-z]* KEY ' "$out/check.txt" && r=FAIL
echo "l2a Tiger check: $r"
