#!/usr/bin/env python3
"""NW-4 listener: receives the panic text XenonEthernet's panic sink broadcasts.

Usage: python3 -I nw4-listen.py OUT-FILE [SECONDS]   (default 600 s)

Binds UDP port 6666 on all addresses (broadcasts included) and waits for frames whose
payload starts with "XPNC <part>/<parts> <time base>\\n". Frames of one panic share the time
base. When every part of one panic has arrived, the text is written to OUT-FILE and the
script ends with status 0; after SECONDS without a complete text it ends with status 1.
Prints one line per frame with the time it arrived and the sender's address.
"""
import re
import socket
import sys
import time

out_file = sys.argv[1]
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 600.0
header = re.compile(rb'XPNC ([1-9])/([1-9]) ([0-9a-f]{16})\n')

s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
s.bind(('', 6666))
s.settimeout(1.0)
print(time.strftime('%H:%M:%S') + f' listening on UDP 6666 for {seconds:.0f} s', flush=True)

panics = {}       # time base -> {part: text}
end = time.time() + seconds
while time.time() < end:
    try:
        data, sender = s.recvfrom(2048)
    except socket.timeout:
        continue
    t = time.time()
    m = header.match(data)
    if not m:
        print(f'{time.strftime("%H:%M:%S")} {sender[0]}: {len(data)} bytes, not an XPNC frame', flush=True)
        continue
    part, parts, tb = int(m.group(1)), int(m.group(2)), m.group(3).decode()
    text = data[m.end():]
    got = panics.setdefault(tb, {})
    got[part] = text
    print(f'{time.strftime("%H:%M:%S")}.{int(t % 1 * 1000):03d} {sender[0]}: part {part}/{parts} of {tb}, '
          f'{len(text)} bytes of text', flush=True)
    if len(got) == parts and all(p in got for p in range(1, parts + 1)):
        whole = b''.join(got[p] for p in range(1, parts + 1))
        with open(out_file, 'wb') as f:
            f.write(whole)
        print(f'{time.strftime("%H:%M:%S")} complete: {parts} parts, {len(whole)} bytes of text, written to {out_file}',
              flush=True)
        sys.exit(0)
print(time.strftime('%H:%M:%S') + ' no complete text; parts seen: '
      + ', '.join(f'{tb}: {sorted(p)}' for tb, p in panics.items()), flush=True)
sys.exit(1)
