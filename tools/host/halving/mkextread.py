#!/usr/bin/env python3
# mkextread.py MKEXT OUTDIR: unpacks a Tiger mkext (version 1, 'MKXT' 'MOSX', LZSS) into OUTDIR/NNN.plist and
# OUTDIR/NNN.bin, and prints one line per kext: index, bundle id, version, executable size and MD5.
import hashlib, os, plistlib, re, struct, sys, zlib

def lzss(src, size):
    N, F, TH = 4096, 18, 2
    win = bytearray(b' ' * (N - F)) + bytearray(F)
    r, flags, i, out = N - F, 0, 0, bytearray()
    while len(out) < size and i < len(src):
        flags >>= 1
        if not flags & 0x100:
            flags = src[i] | 0xFF00; i += 1
        if flags & 1:
            c = src[i]; i += 1; out.append(c); win[r] = c; r = (r + 1) & (N - 1)
        else:
            if i + 1 >= len(src): break
            a, b = src[i], src[i + 1]; i += 2
            a |= (b & 0xF0) << 4; b = (b & 0x0F) + TH
            for k in range(b + 1):
                c = win[(a + k) & (N - 1)]; out.append(c); win[r] = c; r = (r + 1) & (N - 1)
    return bytes(out[:size])

def piece(data, off, comp, real):
    if off == 0 and real == 0:
        return None
    return lzss(data[off:off + comp], real) if comp else data[off:off + real]

def main():
    data = open(sys.argv[1], 'rb').read()
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    magic, sig, length, adler, version, n, cpu, sub = struct.unpack('>4s4sIIIIii', data[:32])
    assert magic == b'MKXT' and sig == b'MOSX', (magic, sig)
    ok = (zlib.adler32(data[16:length]) & 0xffffffff) == adler
    print('# %s length %d (file %d) adler %s version 0x%x kexts %d cpu %d/%d' % (os.path.basename(sys.argv[1]), length, len(data), 'ok' if ok else 'BAD', version, n, cpu, sub))
    for k in range(n):
        po, pc, pr, pm, mo, mc, mr, mm = struct.unpack('>8I', data[32 + 32 * k:64 + 32 * k])
        pl = piece(data, po, pc, pr)
        mod = piece(data, mo, mc, mr)
        open(os.path.join(out, '%03d.plist' % k), 'wb').write(pl)
        d = plistlib.loads(pl) if pl else {}
        bid = d.get('CFBundleIdentifier', '?'); ver = d.get('CFBundleVersion', '?')
        if mod is not None:
            open(os.path.join(out, '%03d.bin' % k), 'wb').write(mod)
        print('%03d %-45s %-12s exe %7s %s plistmd5 %s' % (k, bid, ver, len(mod) if mod else '-', hashlib.md5(mod).hexdigest() if mod else '-', hashlib.md5(pl).hexdigest()))

main()
