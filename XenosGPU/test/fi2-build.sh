#!/bin/bash
# fi2-build.sh OUT_DIR   (2026-12-30, gpusys; the lead's order of 01:51, item (3), decision 138): the two flip-key archives
# of row 313's arms B and C rebased on pb3's archive, so that a stop there can show whether it is a panic. The mkext
# composition rule: pb3's archive (session-baseline/2026-12-30-pb2/XPB3.MKE, 47cca0a9, platform's: XDC2 with only
# XenonPlatform replaced, 0.0.5d34 with XenonPanicBuffer and XenonPanicScreenFront true) with only XenosGPU replaced by
# the test build 0.0.6d16 (gpusys/flip-idle-test 0d9b63a6; the G5's build 57540a3d, the VM's EQUAL), as fi1-build.sh:
#   XFP0.MKE: 0.0.6d16's executable, XPB3's XenosGPU plist (XDC2's, 3eca84a2) with only CFBundleVersion 0.0.6d16: the key
#             XenosGPUFullScreenFlipIdle absent (arm "off");
#   XFP1.MKE: the same with the key XenosGPUFullScreenFlipIdle true added before XenosGPUFullScreenTest (arm "on").
# Checks besides fi1-build.sh's: against XPB3 only XenosGPU's plist and executable differ; against XFI0 and XFI1
# (gpu-work/gpusys-fi1, 4b41c478 and cb619a54) only XenonPlatform's plist and executable; XenonPlatform is XPB3's (plist
# c376133f, executable 4c47b1f6); XenosGPU's plists equal XFI0's and XFI1's. The names are proposals (no file of that
# name in coordination/): the lead names the files on the stick. Not for the stick before pb3 has passed its own test
# (row 315), the G5 check (fi2-g5-check.sh) and Tiger's no-load link check, and only at a sitting.
# Runs on this computer only: nothing goes to the G5 or the Xbox. OUT_DIR is refused if it exists.
set -u
OUT=${1:-}
[ -n "$OUT" ] || { echo "usage: fi2-build.sh OUT_DIR"; exit 2; }
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd); repo=$(cd "$here/../.." && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
[ "$top" != / ] || { echo "fi2-build: no coordination folder above $here"; exit 1; }
X=$top/session-baseline/2026-12-30-pb2/XPB3.MKE; K=$top/gpu-work/gpusys-fi1-g5/XenosGPU.kext; F=$top/gpu-work/gpusys-fi1
[ -e "$OUT" ] && { echo "fi2-build: $OUT exists; give another folder"; exit 1; }
md5() { md5sum "$1" | cut -d' ' -f1; }
[ "$(md5 "$X")" = 47cca0a9d5efdb7460740af7e8690d0e ] || { echo "fi2-build: XPB3.MKE is not 47cca0a9"; exit 1; }
[ "$(md5 "$F/XFI0.MKE")" = 4b41c47878e3f79780119b8a7948a32e ] && [ "$(md5 "$F/XFI1.MKE")" = cb619a541f038901363d7637d9fb9535 ] || { echo "fi2-build: XFI0.MKE or XFI1.MKE is not 4b41c478, cb619a54"; exit 1; }
[ "$(md5 "$K/Contents/MacOS/XenosGPU")" = 57540a3d7967e85e27fc93f1fdaa87b8 ] || { echo "fi2-build: the executable is not 57540a3d"; exit 1; }
[ "$(md5 "$K/Contents/Info.plist")" = d4e958c61108aa6963900c284752e973 ] || { echo "fi2-build: the built plist is not d4e958c6"; exit 1; }
mkdir -p "$OUT/k0/XenosGPU.kext/Contents/MacOS" "$OUT/k1/XenosGPU.kext/Contents/MacOS" || exit 1
for k in k0 k1; do cp "$K/Contents/MacOS/XenosGPU" "$OUT/$k/XenosGPU.kext/Contents/MacOS/XenosGPU" || exit 1; done
RP=$repo/tools/host/repack_platform.py
# XPB3's XenosGPU plist (XDC2's), and the two new ones.
python3 -I - "$RP" "$X" "$OUT" <<'EOF' || { echo "fi2-build: the plists"; exit 1; }
import sys, hashlib
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
a = ns["read_archive"](Path(sys.argv[2]).read_bytes())
out = Path(sys.argv[3])
p = a["fish.goldfish64.osx360.XenosGPU"][1]
assert hashlib.md5(p).hexdigest() == "3eca84a2440ff5e924eba69dc9e43c03", "XPB3's XenosGPU plist is not 3eca84a2"
(out / "Info.plist.xpb3").write_bytes(p)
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
print("plists: XPB3's 3eca84a2; XFP0's %s; XFP1's %s" % (hashlib.md5(s0.encode()).hexdigest(), hashlib.md5(s1.encode()).hexdigest()))
EOF
echo "plist diff, XPB3's against XFP0's:"; diff "$OUT/Info.plist.xpb3" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" | sed 's/^/  /'
echo "plist diff, XFP0's against XFP1's:"; diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | sed 's/^/  /'
[ "$(diff "$OUT/Info.plist.xpb3" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" | grep -c '^[<>]')" = 2 ] || { echo "fi2-build: XFP0's plist differs from XPB3's in more than the version"; exit 1; }
[ "$(diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | grep -c '^<')" = 0 ] &&
  [ "$(diff "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" | grep -c '^>')" = 2 ] || { echo "fi2-build: XFP1's plist is not XFP0's with two lines added"; exit 1; }
echo "decision 34's keys, XPB3's against XFP0's (versions shown):"
python3 -I "$repo/tools/gpu/plist-keys.py" "$OUT/Info.plist.xpb3" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" --versions 2>&1 | sed 's/^/  /'
echo "decision 34's keys, XFP0's against XFP1's:"
python3 -I "$repo/tools/gpu/plist-keys.py" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" "$OUT/k1/XenosGPU.kext/Contents/Info.plist" 2>&1 | sed 's/^/  /'
echo "decision 34's keys, the build's own plist (the repository's, d4e958c6) against XFP0's: the archive's keys only"
python3 -I "$repo/tools/gpu/plist-keys.py" "$K/Contents/Info.plist" "$OUT/k0/XenosGPU.kext/Contents/Info.plist" 2>&1 | sed 's/^/  /'
for n in 0 1; do
  python3 -I "$repo/tools/host/repack_kext.py" "$X" fish.goldfish64.osx360.XenosGPU "$OUT/k$n/XenosGPU.kext" "$OUT/a$n.mkext" 2>&1 | sed "s/^/repack XFP$n: /"
  python3 -I "$repo/tools/host/repack_kext.py" "$X" fish.goldfish64.osx360.XenosGPU "$OUT/k$n/XenosGPU.kext" "$OUT/b$n.mkext" > /dev/null 2>&1
  cmp -s "$OUT/a$n.mkext" "$OUT/b$n.mkext" && echo "XFP$n: the second repack, the same bytes" || { echo "fi2-build: XFP$n's second repack differs"; exit 1; }
  rm -f "$OUT/b$n.mkext"
  python3 -I "$here/mkext-compact.py" "$OUT/a$n.mkext" "$OUT/XFP$n.MKE" 2>&1 | sed "s/^/compact XFP$n: /"
  [ -f "$OUT/XFP$n.MKE" ] || { echo "fi2-build: no XFP$n.MKE"; exit 1; }
done
python3 -I "$here/mkext-header-check.py" "$X" "$OUT/XFP0.MKE" "$OUT/XFP1.MKE" 2>&1 | sed 's/^/header: /'
[ "$(python3 -I "$here/mkext-header-check.py" "$OUT/XFP0.MKE" "$OUT/XFP1.MKE" 2>&1 | grep -c 'header check: PASS')" = 2 ] || { echo "fi2-build: a header check failed"; exit 1; }
python3 -I - "$RP" "$X" "$OUT/XFP0.MKE" "$OUT/XFP1.MKE" "$OUT" <<'EOF' || { echo "fi2-build: the content check failed"; exit 1; }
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
d = differ(x, f0); print("XFP0 against XPB3: %d kexts, differing: %s" % (len(x), ", ".join(d) or "none"))
assert d == ["XenosGPU plist", "XenosGPU executable"], d
d = differ(x, f1); print("XFP1 against XPB3: %d kexts, differing: %s" % (len(x), ", ".join(d) or "none"))
assert d == ["XenosGPU plist", "XenosGPU executable"], d
d = differ(f0, f1); print("XFP1 against XFP0: differing: %s" % (", ".join(d) or "none"))
assert d == ["XenosGPU plist"], d
for n, f in ((0, f0), (1, f1)):
    assert hashlib.md5(f[g][2]).hexdigest() == "57540a3d7967e85e27fc93f1fdaa87b8", "XFP%d's executable" % n
    assert f[g][1] == (out / ("k%d/XenosGPU.kext/Contents/Info.plist" % n)).read_bytes(), "XFP%d's plist" % n
print("XenosGPU in XFP0 and XFP1: the executable 57540a3d, the plists as written above")
EOF
python3 -I - "$RP" "$X" "$OUT/XFP0.MKE" "$OUT/XFP1.MKE" "$F/XFI0.MKE" "$F/XFI1.MKE" "$F" "$OUT" <<'EOF' || { echo "fi2-build: the check against XFI0, XFI1 and pb3's XenonPlatform failed"; exit 1; }
import sys, hashlib
from pathlib import Path
src = Path(sys.argv[1]).read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
x, p0, p1, f0, f1 = (ns["read_archive"](Path(a).read_bytes()) for a in sys.argv[2:7])
fdir, out = Path(sys.argv[7]), Path(sys.argv[8])
md5 = lambda b: hashlib.md5(b).hexdigest()
def differ(a, b):
    assert list(a.keys()) == list(b.keys()), "the kexts or their order differ"
    d = []
    for k in a:
        if a[k][1] != b[k][1]: d.append(k.rsplit(".", 1)[1] + " plist")
        if a[k][2] != b[k][2]: d.append(k.rsplit(".", 1)[1] + " executable")
    return d
for n, p, f in ((0, p0, f0), (1, p1, f1)):
    d = differ(f, p); print("XFP%d against XFI%d: differing: %s" % (n, n, ", ".join(d) or "none"))
    assert d == ["XenonPlatform plist", "XenonPlatform executable"], d
pl = "fish.goldfish64.osx360.XenonPlatform"
for n, p in ((0, p0), (1, p1)):
    assert md5(p[pl][1]) == "c376133f78eb24c80d22dd8fa9a6879f" and md5(p[pl][2]) == "4c47b1f62a1e4ea4156815d44923ff2e", "XFP%d's XenonPlatform" % n
    assert p[pl][1] == x[pl][1] and p[pl][2] == x[pl][2], "XFP%d's XenonPlatform is not XPB3's" % n
    assert b"<key>XenonPanicBuffer</key>" in p[pl][1] and b"<key>XenonPanicScreenFront</key>" in p[pl][1], "XFP%d: the two keys" % n
    assert (out / ("k%d/XenosGPU.kext/Contents/Info.plist" % n)).read_bytes() == (fdir / ("k%d/XenosGPU.kext/Contents/Info.plist" % n)).read_bytes(), "XFP%d's XenosGPU plist is not XFI%d's" % (n, n)
print("XenonPlatform in XFP0 and XFP1: XPB3's (plist c376133f with XenonPanicBuffer and XenonPanicScreenFront, executable 4c47b1f6)")
print("XenosGPU's plists in XFP0 and XFP1: XFI0's and XFI1's, byte for byte")
EOF
rm -f "$OUT/a0.mkext" "$OUT/a1.mkext"
for n in 0 1; do echo "XFP$n.MKE $(md5 "$OUT/XFP$n.MKE") $(wc -c < "$OUT/XFP$n.MKE" | tr -d ' ') bytes; XenosGPU plist $(md5 "$OUT/k$n/XenosGPU.kext/Contents/Info.plist"), executable $(md5 "$OUT/k$n/XenosGPU.kext/Contents/MacOS/XenosGPU")"; done
echo "XPB3.MKE 47cca0a9d5efdb7460740af7e8690d0e $(wc -c < "$X" | tr -d ' ') bytes (the base)"
echo "fi2-build: PASS"
