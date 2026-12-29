#!/bin/bash
# dc1-build.sh WATCHDOG_MS [OUT_DIR]   (2026-12-29, gpusys; the default candidate's step 3, entry dc1, decisions 116 and 117)
# Builds XDC1.MKE: XST1.MKE's content (row 258's archive, XenosGPU 0.0.6d15) with only XenosGPU's Info.plist changed.
# Five keys are added to XenosGPU's personality: XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPURing64K and
# XenosGPUSubmitWordsFullScreenOnly true (the four of fo11's tested play configuration), and XenosGPUFullScreenWatchdogMS
# = WATCHDOG_MS (decision 117: 25000, which replaced decision 116's 10000; the kernel clamps it to 500..30000, XenosFullScreen.h). The executable stays
# XST1's (af75aaad), so every executable of the archive is XST1's.
# Made as XST1 was: from XH13.MKE (5cf6d9f6) by one tools/host/repack_kext.py, which appends the new payload and leaves
# the old one in the file unused. From XST1.MKE it would carry two unused copies (783,520 bytes, a size no boot has
# had); from XH13 it has XST1's layout (one unused copy) and XST1's content but the plist, which the script checks entry
# by entry against XST1.MKE.
# Inputs (never changed): gpu-work/gpusys-h13/XH13.MKE, gpu-work/gpusys-xst1/XST1.MKE and gpu-work/gpusys-xst1/XenosGPU.kext.
# Output: OUT_DIR (default gpu-work/gpusys-xdc1; refused if it exists) with XenosGPU.kext, XDC1.MKE and a second repack compared.
# Runs on this computer only: nothing goes to the G5 or the Xbox.
set -u
N=${1:?usage: dc1-build.sh WATCHDOG_MS [OUT_DIR]}
case $N in ''|*[!0-9]*) echo "dc1-build: WATCHDOG_MS must be a whole number of milliseconds"; exit 2;; esac
if [ "$N" -lt 500 ] || [ "$N" -gt 30000 ]; then echo "dc1-build: $N is outside the kernel's clamp 500..30000"; exit 2; fi
here=$(cd "$(dirname "$0")" && pwd); repo=$(cd "$here/../.." && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
[ "$top" != / ] || { echo "dc1-build: no coordination folder above $here"; exit 1; }
IN=$top/gpu-work/gpusys-xst1; BASE=$top/gpu-work/gpusys-h13/XH13.MKE; OUT=${2:-$top/gpu-work/gpusys-xdc1}
[ -e "$OUT" ] && { echo "dc1-build: $OUT exists; give another folder"; exit 1; }
md5() { md5sum "$1" | cut -d' ' -f1; }
[ "$(md5 "$IN/XST1.MKE")" = eecc3c4e7a80e1003e6726d72e591a4d ] || { echo "dc1-build: XST1.MKE is not eecc3c4e"; exit 1; }
[ "$(md5 "$BASE")" = 5cf6d9f69d9cab4a0f67a3edf2ee8d93 ] || { echo "dc1-build: XH13.MKE is not 5cf6d9f6"; exit 1; }
[ "$(md5 "$IN/XenosGPU.kext/Contents/MacOS/XenosGPU")" = af75aaad62b3d706b0ed57ec8c5458fb ] || { echo "dc1-build: the executable is not af75aaad"; exit 1; }
[ "$(md5 "$IN/XenosGPU.kext/Contents/Info.plist")" = 5152654b09f5c1ff201356a6b89a4129 ] || { echo "dc1-build: the plist is not XST1's 5152654b"; exit 1; }
mkdir -p "$OUT/XenosGPU.kext/Contents/MacOS" || exit 1
cp "$IN/XenosGPU.kext/Contents/MacOS/XenosGPU" "$OUT/XenosGPU.kext/Contents/MacOS/XenosGPU" || exit 1
cp "$IN/XenosGPU.kext/Contents/Info.plist" "$OUT/Info.plist.xst1" || exit 1
python3 -I - "$OUT/Info.plist.xst1" "$OUT/XenosGPU.kext/Contents/Info.plist" "$N" <<'EOF' || exit 1
import sys
src, dst, n = sys.argv[1], sys.argv[2], int(sys.argv[3])
s = open(src).read()
t = "\t\t\t"
def key(name, value):
    return t + "<key>" + name + "</key>\n" + t + value + "\n"
# Each new key goes before the existing key that follows it in sorted order; every existing line stays as it is.
inserts = [
    ("XenosGPUScreen", key("XenosGPUFullScreenTest", "<true/>") + key("XenosGPUFullScreenUser", "<true/>") +
                       key("XenosGPUFullScreenWatchdogMS", "<integer>%d</integer>" % n) + key("XenosGPURing64K", "<true/>")),
]
for before, text in inserts:
    anchor = t + "<key>" + before + "</key>\n"
    assert s.count(anchor) == 1, before
    s = s.replace(anchor, text + anchor, 1)
anchor = t + "<key>XenosGPUScreenTest</key>\n" + t + "<true/>\n"
assert s.count(anchor) == 1
s = s.replace(anchor, anchor + key("XenosGPUSubmitWordsFullScreenOnly", "<true/>"), 1)
for k in ("XenosGPUFullScreenTest", "XenosGPUFullScreenUser", "XenosGPUFullScreenWatchdogMS", "XenosGPURing64K",
          "XenosGPUSubmitWordsFullScreenOnly"):
    assert s.count("<key>" + k + "</key>") == 1, k
open(dst, "w").write(s)
EOF
echo "plist diff against XST1's (lines added, none removed):"
diff "$OUT/Info.plist.xst1" "$OUT/XenosGPU.kext/Contents/Info.plist" | sed 's/^/  /'
[ "$(diff "$OUT/Info.plist.xst1" "$OUT/XenosGPU.kext/Contents/Info.plist" | grep -c '^<')" = 0 ] || { echo "dc1-build: a line of XST1's plist changed"; exit 1; }
python3 -I "$repo/tools/gpu/plist-keys.py" "$OUT/Info.plist.xst1" "$OUT/XenosGPU.kext/Contents/Info.plist" --versions 2>&1 | sed 's/^/plist-keys: /'
python3 -I "$repo/tools/host/repack_kext.py" "$BASE" fish.goldfish64.osx360.XenosGPU "$OUT/XenosGPU.kext" "$OUT/XDC1.MKE" 2>&1 | sed 's/^/repack (from XH13): /'
python3 -I "$repo/tools/host/repack_kext.py" "$BASE" fish.goldfish64.osx360.XenosGPU "$OUT/XenosGPU.kext" "$OUT/XDC1-again.MKE" > /dev/null 2>&1
cmp -s "$OUT/XDC1.MKE" "$OUT/XDC1-again.MKE" && echo "second repack: the same bytes" || { echo "dc1-build: the second repack differs"; exit 1; }
rm -f "$OUT/XDC1-again.MKE"
# Entry by entry against XST1.MKE (repack_platform.py's reader, as repack_kext.py uses it): every plist and executable the
# same but XenosGPU's plist.
python3 -I - "$repo/tools/host/repack_platform.py" "$IN/XST1.MKE" "$OUT/XDC1.MKE" <<'EOF2' || { echo "dc1-build: the content differs from XST1's beyond XenosGPU's plist"; exit 1; }
import sys
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
a = ns["read_archive"](Path(sys.argv[2]).read_bytes()); b = ns["read_archive"](Path(sys.argv[3]).read_bytes())
assert a.keys() == b.keys(), "the kexts differ"
differ = []
for k in sorted(a):
    if a[k][1] != b[k][1]: differ.append(k.rsplit(".", 1)[1] + " plist")
    if a[k][2] != b[k][2]: differ.append(k.rsplit(".", 1)[1] + " executable")
print("against XST1.MKE: %d kexts, differing: %s" % (len(a), ", ".join(differ) or "none"))
assert differ == ["XenosGPU plist"], differ
EOF2
echo "XDC1.MKE $(md5 "$OUT/XDC1.MKE") $(wc -c < "$OUT/XDC1.MKE" | tr -d ' ') bytes; XenosGPU plist $(md5 "$OUT/XenosGPU.kext/Contents/Info.plist"); executable $(md5 "$OUT/XenosGPU.kext/Contents/MacOS/XenosGPU"); watchdog $N ms"
