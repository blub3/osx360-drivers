# stubnames.py FILE ADDR...: name the symbol behind each stub address (ppc slice). Python 2.5.
import sys, struct
d = open(sys.argv[1], 'rb').read()
off = 0
if struct.unpack('>I', d[:4])[0] == 0xcafebabe:
    n = struct.unpack('>I', d[4:8])[0]
    for i in range(n):
        ct, cs, o, sz, al = struct.unpack('>iiIII', d[8+20*i:28+20*i])
        if ct == 18: off = o
ncmds = struct.unpack('>I', d[off+16:off+20])[0]
p = off + 28; secs = []; sym = None; dys = None
for i in range(ncmds):
    cmd, size = struct.unpack('>II', d[p:p+8])
    if cmd == 1:
        ns = struct.unpack('>I', d[p+48:p+52])[0]; q = p + 56
        for j in range(ns):
            addr, sz = struct.unpack('>II', d[q+32:q+40]); flags, r1, r2 = struct.unpack('>III', d[q+56:q+68])
            secs.append((d[q:q+16].rstrip('\0'), addr, sz, flags, r1, r2)); q += 68
    elif cmd == 2: sym = struct.unpack('>IIII', d[p+8:p+24])
    elif cmd == 0xb: dys = struct.unpack('>II', d[p+56:p+64])
    p += size
for a in sys.argv[2:]:
    a = int(a, 16)
    for (nm, addr, sz, flags, r1, r2) in secs:
        if addr <= a < addr + sz and (flags & 0xff) == 8 and r2:
            k = r1 + (a - addr) // r2
            si = struct.unpack('>I', d[off+dys[0]+4*k:off+dys[0]+4*k+4])[0]
            strx = struct.unpack('>I', d[off+sym[0]+12*si:off+sym[0]+12*si+4])[0]
            s = off + sym[2] + strx
            print '%x %s %s' % (a, nm, d[s:d.index('\0', s)])
