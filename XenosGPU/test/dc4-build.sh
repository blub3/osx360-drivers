#!/bin/bash
# dc4-build.sh NAME.MKE BASE.MKE BASE_MD5 OUT_DIR   (2026-12-29, gpusys; the default candidate's step 4, the lead's order of
# 08:4x): the candidate archive = step 3's tested archive (BASE, XDC1.MKE 2ae80195 as row 274 has it, or the one row 276's
# outcome leads to) with only XenosAccel replaced by 0.0.5d1 exactly as XAK1.MKE carries it (rows 249 and 255): the
# executable 633a9d6d and XAK1's plist 1bdb6181 (XL3S's with only CFBundleVersion 0.0.5d1; XenosAccelSurfaceLog absent).
# One tools/host/repack_kext.py of BASE (the mkext composition rule: the tested archive, only the kext under test
# replaced), repeated for equal bytes. Then entry by entry (repack_platform.py's reader, as repack_kext.py uses it):
# - against BASE: only XenosAccel's plist and executable differ;
# - against XAK1.MKE: XenosAccel the same, only XenosGPU's plist and executable differ (BASE's XenosGPU).
# BASE's own XenosAccel must be XL3S's (0.0.5, the default's), so nothing else was changed in it.
# NAME is the lead's (a FAT 8.3 name, NAME.MKE); OUT_DIR is refused if it exists. Not for the stick before row 276's
# outcome and the lead's word. Runs on this computer only: nothing goes to the G5 or the Xbox.
set -u
NAME=${1:-}; BASE=${2:-}; BMD5=${3:-}; OUT=${4:-}
[ -n "$OUT" ] || { echo "usage: dc4-build.sh NAME.MKE BASE.MKE BASE_MD5 OUT_DIR"; exit 2; }
echo "$NAME" | grep -qE '^[A-Z0-9]{1,8}\.MKE$' || { echo "dc4-build: NAME must be a FAT 8.3 name ending .MKE (got $NAME)"; exit 2; }
echo "$BMD5" | grep -qE '^[0-9a-f]{32}$' || { echo "dc4-build: BASE_MD5 must be 32 hex digits"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); repo=$(cd "$here/../.." && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
[ "$top" != / ] || { echo "dc4-build: no coordination folder above $here"; exit 1; }
AK=$top/gpu-work/gpusys-xak1; XL3S=$AK/XL3S.MKE
[ -e "$OUT" ] && { echo "dc4-build: $OUT exists; give another folder"; exit 1; }
md5() { md5sum "$1" | cut -d' ' -f1; }
[ -f "$BASE" ] && [ "$(md5 "$BASE")" = "$BMD5" ] || { echo "dc4-build: BASE is not $BMD5"; exit 1; }
[ "$(md5 "$AK/XAK1.MKE")" = 68d2adb0d1598bb6ae4713babd69cae1 ] || { echo "dc4-build: XAK1.MKE is not 68d2adb0"; exit 1; }
[ "$(md5 "$XL3S")" = e50f827d36f222f33f2ea49710ba7617 ] || { echo "dc4-build: XL3S.MKE is not e50f827d"; exit 1; }
[ "$(md5 "$AK/XenosAccel.kext/Contents/MacOS/XenosAccel")" = 633a9d6d0deb443a008b0c8fef4f1916 ] || { echo "dc4-build: the executable is not 633a9d6d"; exit 1; }
[ "$(md5 "$AK/XenosAccel.kext/Contents/Info.plist")" = 1bdb61815d1e92ee4c35e08bf35cfaed ] || { echo "dc4-build: the plist is not XAK1's 1bdb6181"; exit 1; }
mkdir -p "$OUT/XenosAccel.kext/Contents/MacOS" || exit 1
cp "$AK/XenosAccel.kext/Contents/MacOS/XenosAccel" "$OUT/XenosAccel.kext/Contents/MacOS/XenosAccel" || exit 1
cp "$AK/XenosAccel.kext/Contents/Info.plist" "$OUT/XenosAccel.kext/Contents/Info.plist" || exit 1
python3 -I "$repo/tools/host/repack_kext.py" "$BASE" fish.goldfish64.osx360.XenosAccel "$OUT/XenosAccel.kext" "$OUT/$NAME" 2>&1 | sed 's/^/repack: /'
[ -f "$OUT/$NAME" ] || { echo "dc4-build: no archive written"; exit 1; }
python3 -I "$repo/tools/host/repack_kext.py" "$BASE" fish.goldfish64.osx360.XenosAccel "$OUT/XenosAccel.kext" "$OUT/again.mkext" > /dev/null 2>&1
cmp -s "$OUT/$NAME" "$OUT/again.mkext" && echo "second repack: the same bytes" || { echo "dc4-build: the second repack differs"; exit 1; }
rm -f "$OUT/again.mkext"
python3 -I - "$repo/tools/host/repack_platform.py" "$BASE" "$OUT/$NAME" "$AK/XAK1.MKE" "$XL3S" <<'EOF' || { echo "dc4-build: the content check failed"; exit 1; }
import sys
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
base, new, ak1, l3s = (ns["read_archive"](Path(p).read_bytes()) for p in sys.argv[2:6])
def differ(a, b):
    assert a.keys() == b.keys(), "the kexts differ"
    d = []
    for k in sorted(a):
        if a[k][1] != b[k][1]: d.append(k.rsplit(".", 1)[1] + " plist")
        if a[k][2] != b[k][2]: d.append(k.rsplit(".", 1)[1] + " executable")
    return d
acc = "fish.goldfish64.osx360.XenosAccel"
assert base[acc][1:] == l3s[acc][1:], "BASE's XenosAccel is not XL3S's"
print("BASE's XenosAccel: XL3S's (0.0.5)")
d = differ(base, new); print("against BASE: %d kexts, differing: %s" % (len(base), ", ".join(d) or "none"))
assert d == ["XenosAccel plist", "XenosAccel executable"], d
d = differ(ak1, new); print("against XAK1.MKE: %d kexts, differing: %s" % (len(ak1), ", ".join(d) or "none"))
assert d == ["XenosGPU plist", "XenosGPU executable"], d
EOF
echo "$NAME $(md5 "$OUT/$NAME") $(wc -c < "$OUT/$NAME" | tr -d ' ') bytes; BASE $BMD5; XenosAccel plist $(md5 "$OUT/XenosAccel.kext/Contents/Info.plist"), executable $(md5 "$OUT/XenosAccel.kext/Contents/MacOS/XenosAccel")"
