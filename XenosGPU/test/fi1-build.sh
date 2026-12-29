#!/bin/bash
# fi1-build.sh OUT_DIR   (2026-12-29, gpusys; decision 135 (2)): the two test archives of XenosGPU 0.0.6d16, the test
# build of decision 135 (gpusys/flip-idle-test 0d9b63a6; the G5's build 57540a3d and Info.plist d4e958c6, the VM's
# EQUAL, decision 132's count 1 of 5). The mkext composition rule: dc2's archive (gpu-work/gpusys-xdc2/XDC2.MKE,
# 4b0ddf8b, the stick's candidate) with only XenosGPU replaced:
#   XFI0.MKE: 0.0.6d16's executable, XDC2's XenosGPU plist (3eca84a2) with only CFBundleVersion 0.0.6d16: the key
#             XenosGPUFullScreenFlipIdle absent (arms "off");
#   XFI1.MKE: the same with the key XenosGPUFullScreenFlipIdle true added before XenosGPUFullScreenTest (arm "on").
# Each by one tools/host/repack_kext.py of XDC2 (repeated for equal bytes), then XenosGPU/test/mkext-compact.py (XDC2's
# layout without unused payloads), then XenosGPU/test/mkext-header-check.py. The keys compared (decision 34,
# tools/gpu/plist-keys.py). Entry by entry (repack_platform.py's reader): against XDC2 only XenosGPU's plist and
# executable differ; XFI0 against XFI1 only XenosGPU's plist. The names are proposals: the lead names the files on the
# stick. Not for the stick before the G5 check (mkextunpack) and Tiger's no-load link check, and only at a sitting.
# Runs on this computer only: nothing goes to the G5 or the Xbox. OUT_DIR is refused if it exists.
set -u
OUT=${1:-}
[ -n "$OUT" ] || { echo "usage: fi1-build.sh OUT_DIR"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); repo=$(cd "$here/../.." && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
[ "$top" != / ] || { echo "fi1-build: no coordination folder above $here"; exit 1; }
X=$top/gpu-work/gpusys-xdc2/XDC2.MKE; K=$top/gpu-work/gpusys-fi1-g5/XenosGPU.kext
[ -e "$OUT" ] && { echo "fi1-build: $OUT exists; give another folder"; exit 1; }
md5() { md5sum "$1" | cut -d' ' -f1; }
[ "$(md5 "$X")" = 4b0ddf8bb0b2d9393b06b758fbbde69e ] || { echo "fi1-build: XDC2.MKE is not 4b0ddf8b"; exit 1; }
[ "$(md5 "$K/Contents/MacOS/XenosGPU")" = 57540a3d7967e85e27fc93f1fdaa87b8 ] || { echo "fi1-build: the executable is not 57540a3d"; exit 1; }
[ "$(md5 "$K/Contents/Info.plist")" = d4e958c61108aa6963900c284752e973 ] || { echo "fi1-build: the built plist is not d4e958c6"; exit 1; }
mkdir -p "$OUT/k0/XenosGPU.kext/Contents/MacOS" "$OUT/k1/XenosGPU.kext/Contents/MacOS" || exit 1
for k in k0 k1; do cp "$K/Contents/MacOS/XenosGPU" "$OUT/$k/XenosGPU.kext/Contents/MacOS/XenosGPU" || exit 1; done
RP=$repo/tools/host/repack_platform.py
# XDC2's XenosGPU plist, and the two new ones.
python3 -I - "$RP" "$X" "$OUT" <<'EOF' || { echo "fi1-build: the plists"; exit 1; }
import sys, hashlib
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
a = ns["read_archive"](Path(sys.argv[2]).read_bytes())
out = Path(sys.argv[3])
p = a["fish.goldfish64.osx360.XenosGPU"][1]
assert hashlib.md5(p).hexdigest() == "3eca84a2440ff5e924eba69dc9e43c03", "XDC2's XenosGPU plist is not 3eca84a2"
(out / "Info.plist.xdc2").write_bytes(p)
s = p.decode()
old = "<key>CFBundleVersion</key>\n\t<string>0.0.6d15</string>\n"
assert s.count(old) == 1, "CFBundleVersion 0.0.6d15"
s0 = s.replace(old, old.replace("0.0.6d15", "0.0.6d16"))
t = "\t\t\t"
anchor = t + "<key>XenosGPUFullScreenTest</key>\n"
assert s0.count(anchor) == 1 and s0.count("XenosGPUFullScreenFlipIdle") == 0
s1 = s0.replace(anchor, t + "<key>XenosGPUFullScreenFlipIdle</key>\n" + t + "<true/>\n" + anchor)
(out / "k0/XenosGPU.kext/Contents/Info.plist").write_text(s0)
(out / "k1/XenosGPU.kext/Contents/Info.plist").write_text(s1)
print("plists: XDC2's 3eca84a2; XFI0's %s; XFI1's %s" % (hashlib.md5(s0.encode()).hexdigest(), hashlib.md5(s1.encode()).hexdigest()))
EOF
echo "plist diff, XDC2's against XFI0's:"; diff "$OUT/Info.plist.xdc2" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" | sed 's/^/  /'
echo "plist diff, XFI0's against XFI1's:"; diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | sed 's/^/  /'
[ "$(diff "$OUT/Info.plist.xdc2" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" | grep -c '^[<>]')" = 2 ] || { echo "fi1-build: XFI0's plist differs from XDC2's in more than the version"; exit 1; }
[ "$(diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | grep -c '^<')" = 0 ] &&
  [ "$(diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | grep -c '^>')" = 2 ] || { echo "fi1-build: XFI1's plist is not XFI0's with two lines added"; exit 1; }
echo "decision 34's keys, XDC2's against XFI0's (versions shown):"
python3 -I "$repo/tools/gpu/plist-keys.py" "$OUT/Info.plist.xdc2" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" --versions 2>&1 | sed 's/^/  /'
echo "decision 34's keys, XFI0's against XFI1's:"
python3 -I "$repo/tools/gpu/plist-keys.py" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" 2>&1 | sed 's/^/  /'
echo "decision 34's keys, the build's own plist (the repository's, d4e958c6) against XFI0's: the archive's keys only"
python3 -I "$repo/tools/gpu/plist-keys.py" "$K/Contents/Info.plist" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" 2>&1 | sed 's/^/  /'
for n in 0 1; do
  python3 -I "$repo/tools/host/repack_kext.py" "$X" fish.goldfish64.osx360.XenosGPU "$OUT/k$n/XenosGPU.kext" "$OUT/a$n.mkext" 2>&1 | sed "s/^/repack XFI$n: /"
  python3 -I "$repo/tools/host/repack_kext.py" "$X" fish.goldfish64.osx360.XenosGPU "$OUT/k$n/XenosGPU.kext" "$OUT/b$n.mkext" > /dev/null 2>&1
  cmp -s "$OUT/a$n.mkext" "$OUT/b$n.mkext" && echo "XFI$n: the second repack, the same bytes" || { echo "fi1-build: XFI$n's second repack differs"; exit 1; }
  rm -f "$OUT/b$n.mkext"
  python3 -I "$here/mkext-compact.py" "$OUT/a$n.mkext" "$OUT/XFI$n.MKE" 2>&1 | sed "s/^/compact XFI$n: /"
  [ -f "$OUT/XFI$n.MKE" ] || { echo "fi1-build: no XFI$n.MKE"; exit 1; }
done
python3 -I "$here/mkext-header-check.py" "$X" "$OUT/XFI0.MKE" "$OUT/XFI1.MKE" 2>&1 | sed 's/^/header: /'
[ "$(python3 -I "$here/mkext-header-check.py" "$OUT/XFI0.MKE" "$OUT/XFI1.MKE" 2>&1 | grep -c 'header check: PASS')" = 2 ] || { echo "fi1-build: a header check failed"; exit 1; }
python3 -I - "$RP" "$X" "$OUT/XFI0.MKE" "$OUT/XFI1.MKE" "$OUT" <<'EOF' || { echo "fi1-build: the content check failed"; exit 1; }
import sys, hashlib
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
x, f0, f1 = (ns["read_archive"](Path(p).read_bytes()) for p in sys.argv[2:5])
out = Path(sys.argv[5])
def differ(a, b):
    assert list(a.keys()) == list(b.keys()), "the kexts or their order differ"
    d = []
    for k in a:
        if a[k][1] != b[k][1]: d.append(k.rsplit(".", 1)[1] + " plist")
        if a[k][2] != b[k][2]: d.append(k.rsplit(".", 1)[1] + " executable")
    return d
g = "fish.goldfish64.osx360.XenosGPU"
d = differ(x, f0); print("XFI0 against XDC2: %d kexts, differing: %s" % (len(x), ", ".join(d) or "none"))
assert d == ["XenosGPU plist", "XenosGPU executable"], d
d = differ(x, f1); print("XFI1 against XDC2: %d kexts, differing: %s" % (len(x), ", ".join(d) or "none"))
assert d == ["XenosGPU plist", "XenosGPU executable"], d
d = differ(f0, f1); print("XFI1 against XFI0: differing: %s" % (", ".join(d) or "none"))
assert d == ["XenosGPU plist"], d
for n, f in ((0, f0), (1, f1)):
    assert hashlib.md5(f[g][2]).hexdigest() == "57540a3d7967e85e27fc93f1fdaa87b8", "XFI%d's executable" % n
    assert f[g][1] == (out / ("k%d/XenosGPU.kext/Contents/Info.plist" % n)).read_bytes(), "XFI%d's plist" % n
print("XenosGPU in XFI0 and XFI1: the executable 57540a3d, the plists as written above")
EOF
rm -f "$OUT/a0.mkext" "$OUT/a1.mkext"
for n in 0 1; do echo "XFI$n.MKE $(md5 "$OUT/XFI$n.MKE") $(wc -c < "$OUT/XFI$n.MKE" | tr -d ' ') bytes; XenosGPU plist $(md5 "$OUT/k$n/XenosGPU.kext/Contents/Info.plist"), executable $(md5 "$OUT/k$n/XenosGPU.kext/Contents/MacOS/XenosGPU")"; done
echo "XDC2.MKE 4b0ddf8bb0b2d9393b06b758fbbde69e $(wc -c < "$X" | tr -d ' ') bytes (the base)"
echo "fi1-build: PASS"
