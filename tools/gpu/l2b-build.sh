#!/bin/bash
# l2b-build.sh: C-05's level-2 archive XL2B.MKE (2026-12-12, after level 2's start 1 FAIL). XL2A.MKE's XenosGPU personality
# had only XenosGPUEdramInit, so the kernel refused WindowServer's screen attach (XenosGPUClient.cpp, B-01: XenosGPUScreen)
# and every update was shown in software. XL2B is XL2A (l2a-build.sh) with XenosGPU's plist made the one queue 51 and 52
# loaded b23 with (/Library/OSX360Dev/xenos-b23, 0855491e...): XenosGPUEdramInit plus XenosGPUCursorTest, XenosGPUScreen,
# XenosGPUScreenTest and XenosGPUCachedReadbackWindowServer, true. No binary changes; mkext_add.py checks the rest.
# Nothing goes to the Xbox or the stick.
#   l2b-build.sh OUT_DIR
set -eu
out=${1:?OUT_DIR}
here=$(cd "$(dirname "$0")/../.." && pwd)
"$here/tools/gpu/l2a-build.sh" "$out"
P="$out/XenosGPU.kext/Contents/Info.plist"
[ "$(md5sum < "$P" | cut -c1-32)" = 0767ea638278e16e3ec5d2592f870c50 ] || { echo "FAIL: XenosGPU's plist is not b23's own"; exit 1; }
[ "$(grep -c '<key>IOMatchCategory</key>' "$P")" = 1 ] || { echo "FAIL: IOMatchCategory not once in XenosGPU's plist"; exit 1; }
insert=""
for key in XenosGPUCursorTest XenosGPUScreen XenosGPUScreenTest XenosGPUCachedReadbackWindowServer; do
  insert="$insert<key>$key</key>\n\t\t\t<true/>\n\t\t\t"
done
perl -0pi -e "s|(<key>IOMatchCategory</key>)|$insert\$1|" "$P"
[ "$(md5sum < "$P" | cut -c1-32)" = 0855491ee2f74a1638e383c4478186c5 ] || { echo "FAIL: XenosGPU's plist is not the tested one (0855491e)"; exit 1; }
python3 "$here/tools/gpu/mkext_add.py" "$out/XRSN.MKE" "$out/XL2B.MKE" "$out/XenosGPU.kext" "$out/XenosAccel.kext"
echo "plists: XenosGPU $(md5sum < "$P" | cut -c1-32), XenosAccel $(md5sum < "$out/XenosAccel.kext/Contents/Info.plist" | cut -c1-32)"
echo "XL2B.MKE $(md5sum < "$out/XL2B.MKE" | cut -c1-32) $(stat -c %s "$out/XL2B.MKE") bytes"
