#!/usr/bin/env python3
"""Receive the panic text that a panic sink sends over UDP, and keep it in a file (CP-6, NW-4).

Runs on the owner's PC during a test sitting. It only listens: it sends nothing to the console.

    panic-listen.py [--port 6666] [--bind 0.0.0.0] [--out DIR] [--once] [--timeout SECONDS]
    panic-listen.py --selftest

Frames as proposed in coordination/notes/network.md (2026-12-06): one header line
"XPNC <part>/<parts> <timebase in hexadecimal>" and a newline, then up to 1400 bytes of text.
The frames of one panic share the timebase. When all parts of a panic have arrived, the text is
written to DIR/panic-<PC time>-<timebase>.txt. Every datagram is also appended, as it came, to
DIR/datagrams-<PC time of start>.log, so nothing is lost if the format differs.

Exit 0 after --once wrote a panic, 1 on --timeout without a complete panic, 2 on a bad argument.
"""
import argparse
import os
import socket
import sys
import time

HEADER = b"XPNC "


def parse(datagram):
    """Returns (timebase, part, parts, text) for an XPNC frame, or None."""
    if not datagram.startswith(HEADER):
        return None
    end = datagram.find(b"\n")
    if end < 0:
        return None
    fields = datagram[len(HEADER):end].split()
    if len(fields) != 2 or b"/" not in fields[0]:
        return None
    try:
        part, parts = (int(x) for x in fields[0].split(b"/", 1))
        timebase = fields[1].decode("ascii").lower()
        int(timebase, 16)
    except ValueError:
        return None
    if parts < 1 or part < 1 or part > parts:
        return None
    return timebase, part, parts, datagram[end + 1:]


class Collector:
    def __init__(self, out):
        self.out = out
        self.pending = {}
        os.makedirs(out, exist_ok=True)
        self.raw = open(os.path.join(out, time.strftime("datagrams-%Y%m%d-%H%M%S.log")), "ab")

    def add(self, datagram, sender):
        stamp = time.strftime("%Y-%m-%d %H:%M:%S")
        self.raw.write(("%s from %s:%d, %d bytes\n" % (stamp, sender[0], sender[1], len(datagram))).encode())
        self.raw.write(datagram + b"\n")
        self.raw.flush()
        frame = parse(datagram)
        if frame is None:
            print("%s datagram of %d bytes from %s, not an XPNC frame (kept in the log)" % (stamp, len(datagram), sender[0]))
            return None
        timebase, part, parts, text = frame
        record = self.pending.setdefault(timebase, {"parts": parts, "got": {}, "first": time.time()})
        record["got"][part] = text
        print("%s frame %d/%d of panic %s from %s, %d bytes of text" % (stamp, part, parts, timebase, sender[0], len(text)))
        if len(record["got"]) < record["parts"]:
            return None
        whole = b"".join(record["got"][i] for i in range(1, record["parts"] + 1))
        name = os.path.join(self.out, "panic-%s-%s.txt" % (time.strftime("%Y%m%d-%H%M%S"), timebase))
        with open(name, "wb") as handle:
            handle.write(whole)
        spread = time.time() - record["first"]
        del self.pending[timebase]
        print("%s panic %s complete: %d parts, %d bytes, %.3f s from the first frame to the last, written to %s"
              % (stamp, timebase, parts, len(whole), spread, name))
        return name


def listen(args):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    sock.bind((args.bind, args.port))
    collector = Collector(args.out)
    print("listening on %s:%d, writing to %s" % (args.bind, args.port, os.path.abspath(args.out)))
    deadline = time.time() + args.timeout if args.timeout else None
    while True:
        if deadline is not None:
            left = deadline - time.time()
            if left <= 0:
                print("timeout after %d s without a complete panic" % args.timeout)
                return 1
            sock.settimeout(left)
        try:
            datagram, sender = sock.recvfrom(65535)
        except socket.timeout:
            continue
        if collector.add(datagram, sender) and args.once:
            return 0


def selftest():
    """Sends three frames of a made-up panic to itself over the loopback address and checks the file."""
    import tempfile
    text = ("panic(cpu 0 caller 0x00000000): selftest of panic-listen.py, no console involved.\n" * 60).encode()
    chunks = [text[i:i + 1400] for i in range(0, len(text), 1400)]
    timebase = "0000001234abcdef"
    with tempfile.TemporaryDirectory() as out:
        receiver = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        receiver.bind(("127.0.0.1", 0))
        receiver.settimeout(2)
        port = receiver.getsockname()[1]
        sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sender.sendto(b"not a panic frame", ("127.0.0.1", port))
        for index in reversed(range(len(chunks))):  # out of order on purpose
            header = ("XPNC %d/%d %s\n" % (index + 1, len(chunks), timebase)).encode()
            sender.sendto(header + chunks[index], ("127.0.0.1", port))
        collector = Collector(out)
        written = None
        for _ in range(len(chunks) + 1):
            datagram, source = receiver.recvfrom(65535)
            written = collector.add(datagram, source) or written
        ok = written is not None and open(written, "rb").read() == text
        print("selftest %s: %d bytes in %d frames, file %s" % ("PASS" if ok else "FAIL", len(text), len(chunks),
                                                               "matches" if ok else "missing or different"))
        return 0 if ok else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", type=int, default=6666)
    parser.add_argument("--bind", default="0.0.0.0")
    parser.add_argument("--out", default="panic-records")
    parser.add_argument("--once", action="store_true", help="exit after the first complete panic")
    parser.add_argument("--timeout", type=int, default=0, help="give up after this many seconds")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    return listen(args)


if __name__ == "__main__":
    sys.exit(main())
