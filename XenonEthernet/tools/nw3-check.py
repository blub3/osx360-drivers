#!/usr/bin/env python3
"""NW-3 checks for nw3-test.sh (no network access; reads stdin).

  nw3-check.py hash "REGISTRY"     stdin: en3's link-layer multicast addresses, one per line,
                                   as Tiger's netstat -ian prints them (1:0:5e:0:0:fb)
    Computes the 64-bit hash table the driver should hold (bit = Ethernet CRC-32 of the
    address, most significant bit first, from all ones, not inverted, low 6 bits; as Linux's
    sis190) and compares it and the address count with REGISTRY, the "Name=value" words
    nw3-test.sh reads from the driver (MulticastHash=..., MulticastAddresses=...).
    Exit 0 when both match.

  nw3-check.py group "REGISTRY"
    Prints "GROUP MAC BIT" for the first group 239.255.78.N whose hash bit is not set in
    REGISTRY's MulticastHash (0 when the driver publishes none): a group the controller's
    filter must drop unless it is in promiscuous mode. Exit 1 when every candidate is set.

  nw3-check.py mdns XBOX-IP G5-IP PC-IP    stdin: tcpdump -n -tt lines of UDP port 5353
    Counts mDNS frames by sender and looks for queries of other hosts (a "?" in the line)
    that the Xbox answered (a line from the Xbox without "?") within 1 s.
    Prints "mdns: ..." lines; "mdns: answer ok ..." when at least one was answered.
    Exit 0 when frames of both the G5 and the PC were heard.
"""
import re
import sys


def crc_bit(mac):
    crc = 0xFFFFFFFF
    for byte in mac:
        for _ in range(8):
            top = crc >> 31
            crc = (crc << 1) & 0xFFFFFFFF
            if top ^ (byte & 1):
                crc ^= 0x04C11DB7
            byte >>= 1
    return crc & 0x3F


def number(text):
    text = text.strip()
    return int(text, 16) if text.lower().startswith('0x') else int(text)


def check_hash(registry):
    words = dict(w.split('=', 1) for w in registry.split() if '=' in w)
    addrs = []
    for line in sys.stdin:
        line = line.strip()
        if re.fullmatch(r'[0-9a-fA-F]{1,2}(:[0-9a-fA-F]{1,2}){5}', line):
            mac = bytes(int(p, 16) for p in line.split(':'))
            if mac[0] & 1:
                addrs.append(mac)
    want = 0
    for mac in addrs:
        want |= 1 << crc_bit(mac)
    have = number(words['MulticastHash']) if 'MulticastHash' in words else None
    count = number(words['MulticastAddresses']) if 'MulticastAddresses' in words else None
    print(f'hash: {len(addrs)} multicast addresses on en3, bits '
          + ' '.join(f'{m.hex(":")}={crc_bit(m)}' for m in addrs))
    print(f'hash: expected 0x{want:016x}, driver ' + ('none' if have is None else f'0x{have:016x}')
          + f'; address count expected {len(addrs)}, driver {count}')
    return 0 if (have == want and count == len(addrs)) else 1


def pick_group(registry):
    words = dict(w.split('=', 1) for w in registry.split() if '=' in w)
    have = number(words['MulticastHash']) if 'MulticastHash' in words else 0
    for n in range(1, 255):
        mac = bytes([0x01, 0x00, 0x5e, 0x7f, 0x4e, n])
        bit = crc_bit(mac)
        if not (have >> bit) & 1:
            print(f'239.255.78.{n} {mac.hex(":")} {bit}')
            return 0
    return 1


def check_mdns(xbox, g5, pc):
    line_re = re.compile(r'^(\d+\.\d+) IP (\d+\.\d+\.\d+\.\d+)\.5353 > ')
    frames = []
    other6 = 0
    for line in sys.stdin:
        m = line_re.match(line)
        if m:
            frames.append((float(m.group(1)), m.group(2), '?' in line))
        elif ' IP6 ' in line:
            other6 += 1
    by = {}
    for _, src, _ in frames:
        by[src] = by.get(src, 0) + 1
    print(f'mdns: {len(frames)} IPv4 frames: Xbox {by.get(xbox, 0)}, G5 {by.get(g5, 0)}, PC {by.get(pc, 0)}, '
          f'others {sum(v for k, v in by.items() if k not in (xbox, g5, pc))}; IPv6 lines {other6}')
    answered = []
    for t, src, query in frames:
        if src != xbox and query:
            later = [u - t for u, s, q in frames if s == xbox and not q and 0 < u - t <= 1.0]
            if later:
                answered.append((src, min(later)))
    queries = sum(1 for _, s, q in frames if s != xbox and q)
    if answered:
        print(f'mdns: answer ok: {len(answered)} of {queries} queries of others answered by the Xbox within 1 s, '
              f'fastest {min(a for _, a in answered) * 1000:.0f} ms')
    else:
        print(f'mdns: answer none: 0 of {queries} queries of others answered by the Xbox within 1 s')
    return 0 if (by.get(g5, 0) > 0 and by.get(pc, 0) > 0) else 1


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == 'hash':
        sys.exit(check_hash(sys.argv[2]))
    if len(sys.argv) == 3 and sys.argv[1] == 'group':
        sys.exit(pick_group(sys.argv[2]))
    if len(sys.argv) == 5 and sys.argv[1] == 'mdns':
        sys.exit(check_mdns(*sys.argv[2:5]))
    print(__doc__, file=sys.stderr)
    sys.exit(2)
