#!/usr/bin/env python3
"""pm4-decode: prints Xenos PM4 command words as readable packets (GPU plan step 2.3).

Register and opcode names come from the headers in the tree (XenonCoreGraphics/src/a2xx.xml.h,
adreno_pm4.xml.h). Input: hex words, one or more per line ("#" starts a comment), from a file or stdin.

  pm4-decode.py [--quiet] [FILE]      --quiet prints only a summary and errors
  pm4-decode.py --selftest

Exit status 1 if the stream is malformed.
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "XenonCoreGraphics", "src")
# Registers the Xenos headers do not name, from the tests and XenosCommandCheck.c.
EXTRA = {0x0A2F: "COHER_SIZE_HOST", 0x0A30: "COHER_BASE_HOST", 0x0A31: "COHER_STATUS_HOST", 0x05C8: "WAIT_UNTIL",
         0x0E00: "TC_CNTL_STATUS", 0x2203: "RB_HIZCONTROL", 0x231D: "RB_DEPTH_CLEAR", 0x231E: "RB_COLOR_CLEAR",
         0x231F: "RB_COLOR_CLEAR_LO"}
CONSTANT_TYPES = {0: "ALU", 1: "FETCH", 2: "BOOL", 3: "LOOP", 4: "REGISTER"}


def load():
    registers, opcodes = {}, {}
    for line in open(os.path.join(ROOT, "a2xx.xml.h"), encoding="latin-1"):
        match = re.match(r"#define REG_A2XX_(\w+)\s+(0x[0-9a-fA-F]+)\s*$", line)
        if match:
            registers.setdefault(int(match.group(2), 16), match.group(1))
    for line in open(os.path.join(ROOT, "adreno_pm4.xml.h"), encoding="latin-1"):
        match = re.match(r"\s*CP_(\w+) = (\d+),", line)
        if match:
            opcodes.setdefault(int(match.group(2)), match.group(1))
    registers.update(EXTRA)
    return registers, opcodes


class Malformed(Exception):
    pass


def decode(words, registers, opcodes, out):
    """Calls out(index, text) for each packet. Raises Malformed. Returns (packets, draws)."""
    i = packets = draws = 0
    name = lambda r: registers.get(r, "0x%04x" % r)
    while i < len(words):
        start, header = i, words[i]
        kind = header >> 30
        packets += 1
        if kind == 2:
            out(start, "NOP (type 2)")
            i += 1
            continue
        if kind == 1:
            raise Malformed("type 1 packet at %d" % start)
        count = ((header >> 16) & 0x3FFF) + 1
        body = words[i + 1:i + 1 + count]
        if len(body) != count:
            raise Malformed("packet at %d wants %d words, %d left" % (start, count, len(body)))
        i += 1 + count
        if kind == 0:
            first, one = header & 0x7FFF, header & 0x8000
            for k, value in enumerate(body):
                register = first if one else first + k
                out(start, "%-28s = 0x%08x" % (name(register), value))
            continue
        op, predicate = (header >> 8) & 0x7F, header & 0xFF
        title = opcodes.get(op, "opcode %d" % op)
        if predicate:
            title += " (predicate 0x%02x)" % predicate
        if op == 45 and count >= 2:             # SET_CONSTANT
            space, index = body[0] >> 16, body[0] & 0xFFFF
            label = CONSTANT_TYPES.get(space, "space %d" % space)
            if space == 4:
                for k, value in enumerate(body[1:]):
                    out(start, "%-28s = 0x%08x" % (name(0x2000 + index + k), value))
            else:
                out(start, "SET_CONSTANT %s[%d..%d]: %s" % (label, index, index + count - 2,
                                                          " ".join("%08x" % v for v in body[1:])))
        elif op == 34:                          # DRAW_INDX
            draws += 1
            value = body[1] if count > 1 else 0
            out(start, "DRAW_INDX prim %d, %d vertices, source %d" % (value & 0x3F, value >> 16, (value >> 6) & 3))
        elif op == 43:                          # IM_LOAD_IMMEDIATE
            out(start, "IM_LOAD_IMMEDIATE %s shader, %d words" % ("pixel" if body[0] else "vertex", count - 2))
        else:
            out(start, "%s %s" % (title, " ".join("%08x" % v for v in body)))
    return packets, draws


def selftest(registers, opcodes):
    failures = 0

    def check(condition, what):
        nonlocal failures
        if not condition:
            failures += 1
            print("FAIL", what)
    lines = []
    out = lambda i, t: lines.append((i, t))
    check(registers.get(0x2200) == "RB_DEPTHCONTROL", "register name")
    check(opcodes.get(34) == "DRAW_INDX" and opcodes.get(45) == "SET_CONSTANT", "opcode names")
    words = [0x00002201 | (1 << 16), 0x00010001, 7, 0xC0012200, 0, (3 << 16) | 8 | (2 << 6),
             0xC0022D00, (4 << 16) | 0x208, 4, 0]
    packets, draws = decode(words, registers, opcodes, out)
    check((packets, draws) == (3, 1), "packet count")
    text = "\n".join(t for _, t in lines)
    for part in ("RB_BLEND_CONTROL", "RB_COLORCONTROL", "DRAW_INDX prim 8, 3 vertices", "RB_MODECONTROL"):
        check(part in text, part)
    for bad, why in (([0xC0052200, 1], "truncated"), ([0x40000000], "type 1")):
        try:
            decode(bad, registers, opcodes, lambda i, t: None)
            check(False, why + " accepted")
        except Malformed:
            pass
    print("pm4-decode selftest:", "FAIL" if failures else "PASS")
    return 1 if failures else 0


def main(arguments):
    registers, opcodes = load()
    if "--selftest" in arguments:
        return selftest(registers, opcodes)
    quiet = "--quiet" in arguments
    files = [a for a in arguments if not a.startswith("--")]
    text = open(files[0]).read() if files else sys.stdin.read()
    words = [int(t, 16) for line in text.splitlines() for t in line.split("#")[0].split()]
    try:
        packets, draws = decode(words, registers, opcodes,
                                (lambda i, t: None) if quiet else (lambda i, t: print("%4d  %s" % (i, t))))
    except Malformed as error:
        print("malformed:", error)
        return 1
    print("%d words, %d packets, %d draws" % (len(words), packets, draws))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
