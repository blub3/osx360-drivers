#!/usr/bin/env python3
"""l3s-build.py: the R1 candidate archive XL3S.MKE (2026-12-14, the lead's request of 10:06): level 2 + three processors +
au11's sound driver. Built as XA3P.MKE plus exactly XL3P.MKE's XenosGPU and XenosAccel (mkext_add.py, in XL3P's order), then
checked both ways: (a) XA3P plus exactly those two kexts, byte-identical; (b) XL3P with only XenonAudio changed, to XAU11's.
Reads only the three archives; writes XL3S.MKE and the two kext folders under WORK. Nothing goes to the Xbox or the stick.
  l3s-build.py TOOLS_DIR WORK    (WORK/in holds XL3P.MKE 48c77e10, XA3P.MKE 67243c9d, XAU11.MKE 3b60369a)
"""
import hashlib, plistlib, subprocess, sys
from pathlib import Path
from pathlib import Path
tools = Path(sys.argv[1]); S = Path(sys.argv[2])
src = (tools / "host" / "repack_platform.py").read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}; exec(compile(src, "repack_platform.py", "exec"), ns)
read = lambda p: ns["read_archive"](Path(p).read_bytes())
md5 = lambda b: hashlib.md5(b).hexdigest()
l3p, a3p, au11 = read(S/"in/XL3P.MKE"), read(S/"in/XA3P.MKE"), read(S/"in/XAU11.MKE")
xenos = [i for i in l3p if i.split(".")[-1] in ("XenosGPU", "XenosAccel")]
print("Xenos kexts in XL3P:", xenos)
for ident in xenos:
    plist, binary = l3p[ident][1], l3p[ident][2]
    name = plistlib.loads(plist)["CFBundleExecutable"]
    d = S / "kexts" / (name + ".kext") / "Contents"; (d / "MacOS").mkdir(parents=True, exist_ok=True)
    (d / "Info.plist").write_bytes(plist); (d / "MacOS" / name).write_bytes(binary)
    print(f"  {ident}: plist {md5(plist)[:8]} exec {md5(binary)[:8]}")
r = subprocess.run([sys.executable, "-I", str(tools / "gpu" / "mkext_add.py"), str(S/"in/XA3P.MKE"), str(S/"XL3S.MKE")] +
                   [str(S/"kexts"/"XenosGPU.kext"), str(S/"kexts"/"XenosAccel.kext")], capture_output=True, text=True)
print(r.stdout[-600:], r.stderr[-600:]); assert r.returncode == 0
l3s = read(S/"XL3S.MKE")
print("order: XL3S", [i.split(".")[-1] for i in l3s][-2:], "XL3P", [i.split(".")[-1] for i in l3p if i in xenos])
# (a) XA3P plus exactly the two Xenos kexts
assert set(l3s) == set(a3p) | set(xenos) and not (set(a3p) & set(xenos))
for i in a3p: assert l3s[i][1:] == a3p[i][1:], i
for i in xenos: assert l3s[i][1:] == l3p[i][1:], i
print("(a) XL3S = XA3P.MKE plus exactly XenosGPU and XenosAccel (XL3P's): PASS")
# (b) XL3P with only XenonAudio changed
assert set(l3s) == set(l3p)
diff = [i for i in l3s if l3s[i][1:] != l3p[i][1:]]
print("(b) kexts that differ from XL3P:", diff)
assert len(diff) == 1 and diff[0].endswith("XenonAudio")
au = diff[0]
assert l3s[au][1:] == au11[au][1:], "XenonAudio is not XAU11's"
print(f"    XenonAudio = XAU11's: plist {md5(l3s[au][1])[:8]} exec {md5(l3s[au][2])[:8]}; XL3P's exec {md5(l3p[au][2])[:8]}")
print("(b) XL3S = XL3P.MKE with only XenonAudio changed, to XAU11's: PASS")
data = (S/"XL3S.MKE").read_bytes(); print(f"XL3S.MKE {md5(data)} {len(data)} bytes, {len(l3s)} kexts")
