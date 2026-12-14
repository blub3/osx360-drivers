#!/usr/bin/env python3
"""devirq-check.py (platform, 2026-12-13): judges I1's steps from the text `xhwbeat devirq` prints (XenonPlatform
0.0.5d25, XenonDeviceInterruptState; xenon_devirq.c's xdi_format) and the "exit N" line the runner appends.

  devirq-check.py d0   DEVPIR D0          one processor, before the start: device PIR 0, permitted DEVPIR, open only
                                          PIR 0, no move or refusal yet; every enabled word targets thread 0; the
                                          read line present. The read-back (read == shadow) is printed, not judged.
  devirq-check.py d1a  DEVPIR MOVE D0     the move: exit 0, device PIR DEVPIR, last "moved", open[DEVPIR] 1, one move;
                                          every enabled word targets DEVPIR, the enabled set and the masked set equal
                                          D0's enabled set.
  devirq-check.py d1b  DEVPIR SHOW1 SHOW2 30 s with five up and no load: handled on DEVPIR +60 or more, on every other
                                          PIR +0; vector 0x58 +0 everywhere.
  devirq-check.py d1c  DEVPIR READ D0     the read-back after the move: read == shadow, each enabled word to DEVPIR;
                                          NOT JUDGED (exit 0) if D0's read differed from its shadow.
  devirq-check.py d2   DEVPIR SHOW2 SHOW3 HEALTH
                                          the health check: "HEALTH PASS"; handled on DEVPIR rose, every other PIR +0.
  devirq-check.py back DEVPIR BACK        the way back: exit 0, device PIR 0, every enabled word to thread 0; after a
                                          move also last "moved back" and open[DEVPIR] still 1 (open until it parks).
d26 (2026-12-14, I2: XenonPlatform 0.0.5d26): the text may have "; from the bridge ..." after the 0x58 counts and a
"proof:" line; texts without them (d25) are judged as before. With a proof line: d1a also wants the last proof
proved ("last took N tb"); back also takes the kernel's own way back ("moved back: no device vector ...", shown
by `devirq show` after a D1a whose proof found none).
Prints one line, "PASS ...", "NOT JUDGED ..." or "FAIL ..."; exit 0 for PASS and NOT JUDGED, 1 for FAIL."""
import re
import sys

ENABLED, TARGET = 0x00800000, 0x00003F00


def parse(path):
    text = open(path, errors="replace").read()
    s = {"text": text}
    m = re.search(r"devirq: device PIR (\d+); permitted (\d+); open want (\d+); open ([\d,]+); moves (\d+), "
                  r"refused (\d+); open took (\d+) tb; masked 0x([0-9a-f]+); last: ([^\n]*)", text)
    if not m:
        return None
    s["pir"], s["permitted"], s["want"] = int(m.group(1)), int(m.group(2)), int(m.group(3))
    s["open"] = [int(x) for x in m.group(4).split(",")]
    s["moves"], s["refused"], s["took"] = int(m.group(5)), int(m.group(6)), int(m.group(7))
    s["masked"], s["last"] = int(m.group(8), 16), m.group(9).strip()
    m = re.search(r"\nhandled ([\d,]+); of them 0x58 ([\d,]+)", text)
    s["handled"] = [int(x) for x in m.group(1).split(",")] if m else None
    s["gpu"] = [int(x) for x in m.group(2).split(",")] if m else None
    m = re.search(r"\nshadow((?: [0-9a-f]{8}){16})", text)
    s["shadow"] = [int(x, 16) for x in m.group(1).split()] if m else None
    m = re.search(r"\nread  ((?: [0-9a-f]{8}){16})", text)
    s["read"] = [int(x, 16) for x in m.group(1).split()] if m else None
    m = re.search(r"; from the bridge ([\d,]+)", text)   # d26
    s["bridge"] = [int(x) for x in m.group(1).split(",")] if m else None
    m = re.search(r"\nproof: within (\d+) tb; last took (no proof yet|none|(\d+) tb); proved (\d+), moved back (\d+)", text)
    s["proof"] = None if not m else {"limit": int(m.group(1)), "took": m.group(2),
                                      "tb": int(m.group(3)) if m.group(3) else None,
                                      "proved": int(m.group(4)), "back": int(m.group(5))}
    m = re.search(r"^exit (\d+)$", text, re.M)
    s["exit"] = int(m.group(1)) if m else None
    return s


def enabled(words):
    return [i for i, w in enumerate(words) if w & ENABLED]


def targets_ok(words, pir):
    return all((words[i] & TARGET) == ((1 << pir) << 8) for i in enabled(words))


def out(ok, line):
    print(("PASS " if ok else "FAIL ") + line)
    sys.exit(0 if ok else 1)


def main():
    mode, devpir = sys.argv[1], int(sys.argv[2])
    files = sys.argv[3:]
    st = [parse(f) for f in files if not f.endswith("health.txt")]
    if any(s is None for s in st):
        out(False, "%s: no XenonDeviceInterruptState text in %s" % (mode.upper(), " ".join(files)))
    bad = []
    if mode == "d0":
        s = st[0]
        if s["exit"] != 0: bad.append("exit %s" % s["exit"])
        if s["pir"] != 0: bad.append("device PIR %d" % s["pir"])
        if s["permitted"] != devpir: bad.append("permitted %d (want %d)" % (s["permitted"], devpir))
        if s["open"] != [1, 0, 0, 0, 0, 0]: bad.append("open %s" % s["open"])
        if s["moves"] or s["refused"]: bad.append("moves %d refused %d" % (s["moves"], s["refused"]))
        if s["shadow"] is None or not enabled(s["shadow"]): bad.append("no enabled source in the shadow")
        elif not targets_ok(s["shadow"], 0): bad.append("a word not to thread 0")
        if s["read"] is None: bad.append("no read line")
        rb = "no read line" if s["read"] is None else "read-back equal" if s["read"] == s["shadow"] else \
            "read-back DIFFERS at IRQs %s (not judged)" % [i for i in range(16) if s["read"][i] != s["shadow"][i]]
        out(not bad, "D0 device PIR %d, permitted %d, sources %s to thread 0, handled %s; %s%s" % (
            s["pir"], s["permitted"], enabled(s["shadow"] or [0] * 16), s["handled"], rb,
            "; bad: " + ", ".join(bad) if bad else ""))
    if mode == "d1a":
        s, d0 = st
        want_set = enabled(d0["shadow"])
        if s["exit"] != 0: bad.append("exit %s" % s["exit"])
        if s["pir"] != devpir: bad.append("device PIR %d" % s["pir"])
        if s["last"] != "moved": bad.append("last '%s'" % s["last"])
        if s["open"][devpir] != 1: bad.append("open %s" % s["open"])
        if s["moves"] != 1: bad.append("moves %d" % s["moves"])
        if enabled(s["shadow"]) != want_set: bad.append("enabled %s, D0 %s" % (enabled(s["shadow"]), want_set))
        if [i for i in range(16) if s["masked"] >> i & 1] != want_set: bad.append("masked 0x%04x" % s["masked"])
        if not targets_ok(s["shadow"], devpir): bad.append("a word not to PIR %d" % devpir)
        pf = s["proof"]   # d26
        if pf is not None and pf["tb"] is None: bad.append("proof: %s" % pf["took"])
        proof = "" if pf is None else ", proved after %s" % (
            "%d tb (%.3f ms)" % (pf["tb"], pf["tb"] / 50000.0) if pf["tb"] is not None else pf["took"])
        out(not bad, "D1a moved to PIR %d in %d tb (%.3f ms)%s, sources %s, masked 0x%04x%s" % (
            s["pir"], s["took"], s["took"] / 50000.0, proof, enabled(s["shadow"]), s["masked"],
            "; bad: " + ", ".join(bad) if bad else ""))
    if mode == "d1b":
        a, b = st
        dh = [y - x for x, y in zip(a["handled"], b["handled"])]
        dg = [y - x for x, y in zip(a["gpu"], b["gpu"])]
        if dh[devpir] < 60: bad.append("PIR %d +%d (want 60 or more)" % (devpir, dh[devpir]))
        others = [(p, d) for p, d in enumerate(dh) if p != devpir and d != 0]
        if others: bad.append("other PIRs %s" % others)
        if any(dg): bad.append("0x58 %s" % dg)
        if b["pir"] != devpir: bad.append("device PIR %d" % b["pir"])
        out(not bad, "D1b handled over the 30 s %s, 0x58 %s%s" % (dh, dg, "; bad: " + ", ".join(bad) if bad else ""))
    if mode == "d1c":
        s, d0 = st
        if d0["read"] != d0["shadow"]:
            print("NOT JUDGED D1c: D0's read-back differed from its shadow, so the read is no evidence; read %s" %
                  " ".join("%08x" % w for w in (s["read"] or [])))
            sys.exit(0)
        if s["exit"] != 0: bad.append("exit %s" % s["exit"])
        if s["read"] != s["shadow"]: bad.append("read differs at %s" % [i for i in range(16) if s["read"] and s["read"][i] != s["shadow"][i]])
        if s["read"] is None or not targets_ok(s["read"], devpir): bad.append("a word read not to PIR %d" % devpir)
        out(not bad, "D1c read back: %d enabled words, each to PIR %d%s" % (
            len(enabled(s["read"] or [0] * 16)), devpir, "; bad: " + ", ".join(bad) if bad else ""))
    if mode == "d2":
        a, b = st
        health = open(files[2], errors="replace").read()
        h = [l for l in health.splitlines() if l.startswith("HEALTH ")]
        dh = [y - x for x, y in zip(a["handled"], b["handled"])]
        if not h or h[-1] != "HEALTH PASS": bad.append(h[-1] if h else "no HEALTH line")
        if dh[devpir] <= 0: bad.append("PIR %d +%d" % (devpir, dh[devpir]))
        others = [(p, d) for p, d in enumerate(dh) if p != devpir and d != 0]
        if others: bad.append("other PIRs %s" % others)
        out(not bad, "D2 %s; handled during it %s%s" % (h[-1] if h else "no HEALTH line", dh,
                                                       "; bad: " + ", ".join(bad) if bad else ""))
    if mode == "back":
        s = st[0]
        if s["exit"] != 0: bad.append("exit %s" % s["exit"])
        if s["pir"] != 0: bad.append("device PIR %d" % s["pir"])
        if s["moves"] and not (s["last"] == "moved back" or s["last"].startswith("moved back: ")):   # d26: the kernel's own
            bad.append("last '%s'" % s["last"])
        if not targets_ok(s["shadow"], 0): bad.append("a word not to thread 0")
        if s["moves"] and s["open"][devpir] != 1: bad.append("PIR %d not open (it stays open until it parks)" % devpir)
        out(not bad, "BACK device PIR %d, sources %s to thread 0, handled %s%s" % (
            s["pir"], enabled(s["shadow"]), s["handled"], "; bad: " + ", ".join(bad) if bad else ""))
    out(False, "unknown mode " + mode)


main()
