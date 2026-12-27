#!/bin/bash
# l2a-build.sh: C-05's level-2 archive XL2A.MKE (H3, docs/gpu-c05-boot-plan.md, sections 2.1 and 6.2) on this computer from
# files on the G5: the default's archive XRSN.MKE (92025222...) with XenosGPU b23 (d4c6b686..., queue 52, its own plist with
# XenosGPUEdramInit) and XenosAccel (2b786aec..., the hand-loaded runs' build) added. XenosAccel's personality gets the eight
# keys the runs give it at load (gpu-dev.sh load: the same text, <key>K</key><true/> before IOMatchCategory). No other kext
# changes (tools/gpu/mkext_add.py checks it). Nothing goes to the Xbox or the stick.
#   l2a-build.sh OUT_DIR
set -eu
out=${1:?OUT_DIR}; mkdir -p "$out"
here=$(cd "$(dirname "$0")/../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
XRSN=osx360-build/gpu/fbswitch/xrsn/XRSN.MKE; GPU=osx360-build/gpu-b23/XenosGPU.kext
ACCEL=osx360-build/gpu/m1-src/XenosAccel/build_kext_tiger/XenosAccel.kext
want() { [ "$(md5sum "$1" | cut -c1-32)" = "$2" ] || { echo "FAIL: $1 is not $2"; exit 1; }; }
rm -rf "$out/XenosGPU.kext" "$out/XenosAccel.kext"
scp -q $S g5:$XRSN "$out/XRSN.MKE"
rsync -a -e "ssh $S" g5:$GPU g5:$ACCEL "$out/"
want "$out/XRSN.MKE" 92025222f2581801b7bb043fd36d4149
want "$out/XenosGPU.kext/Contents/MacOS/XenosGPU" d4c6b686855f5c47e60455b89e2bf21a
want "$out/XenosAccel.kext/Contents/MacOS/XenosAccel" 2b786aec6763345e1e13cecca0a19d36
grep -q '<key>XenosGPUEdramInit</key>' "$out/XenosGPU.kext/Contents/Info.plist" || { echo "FAIL: XenosGPU's plist has no XenosGPUEdramInit"; exit 1; }
insert=""
for key in XenosAccelPublish XenosAccelPlugIn XenosAccelRevision XenosAccelSurface XenosAccelSurfaceShape \
           XenosAccelSurfaceQuery XenosAccelLogGLD XenosAccelCaps; do
  insert="$insert<key>$key</key>\n\t\t\t<true/>\n\t\t\t"
done
P="$out/XenosAccel.kext/Contents/Info.plist"
[ "$(grep -c '<key>IOMatchCategory</key>' "$P")" = 1 ] || { echo "FAIL: IOMatchCategory not once in XenosAccel's plist"; exit 1; }
perl -0pi -e "s|(<key>IOMatchCategory</key>)|$insert\$1|" "$P"
python3 -I - "$P" <<'EOF'
import plistlib, sys
info = plistlib.load(open(sys.argv[1], 'rb'))
(name, personality), = info['IOKitPersonalities'].items()
keys = sorted(k for k in personality if k.startswith('XenosAccel') and personality[k] is True)
assert len(keys) == 8, keys
print(f"XenosAccel's personality {name}: {len(keys)} keys true: {' '.join(keys)}")
EOF
python3 "$here/tools/gpu/mkext_add.py" "$out/XRSN.MKE" "$out/XL2A.MKE" "$out/XenosGPU.kext" "$out/XenosAccel.kext"
echo "plists: XenosGPU $(md5sum < "$out/XenosGPU.kext/Contents/Info.plist" | cut -c1-32), XenosAccel $(md5sum < "$P" | cut -c1-32)"
echo "XL2A.MKE $(md5sum < "$out/XL2A.MKE" | cut -c1-32) $(stat -c %s "$out/XL2A.MKE") bytes"
