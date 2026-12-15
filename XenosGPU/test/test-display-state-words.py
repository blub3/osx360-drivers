#!/usr/bin/env python3
"""H3 of A1 (docs/gpusys-larger-submission.md, section 9): count the ring words XenosGPU::initDisplayState writes,
from the source, so the count XenosGPU logs at its start can be compared with it.

    python3 -I XenosGPU/test/test-display-state-words.py [EXPECTED]

Counts each call in the function's body: ring() 1 word, ringPacket0()/ringPacket3() 1, ringConstant() 3, and
setPresentTexture() by counting its own body the same way. Refuses any other call that could write the ring.
Prints the count; with EXPECTED, exits 1 unless they are equal.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RING_CPP = os.path.join(HERE, "..", "src", "XenosGPU_Ring.cpp")
WORDS = {"ring": 1, "ringPacket0": 1, "ringPacket3": 1, "ringConstant": 3}


def body(source, name):
    match = re.search(r"\nvoid XenosGPU::" + name + r"\([^)]*\) \{\n", source)
    if not match:
        sys.exit("no function " + name)
    depth, i = 1, match.end()
    while depth:
        depth += {"{": 1, "}": -1}.get(source[i], 0)
        i += 1
    return source[match.end():i - 1]


def count(source, name):
    text = re.sub(r"//[^\n]*", "", body(source, name))
    total = 0
    for call in re.findall(r"\b([A-Za-z_]\w*)\s*\(", text):
        if call in WORDS:
            total += WORDS[call]
        elif call == "setPresentTexture":
            total += count(source, "setPresentTexture")
        elif call.startswith("ring") or call in ("submit", "initDisplayState", "recordFence"):
            sys.exit("unknown ring writer %s in %s" % (call, name))
    return total


def main():
    with open(RING_CPP) as handle:
        source = handle.read()
    words = count(source, "initDisplayState")
    present = count(source, "setPresentTexture")
    print("initDisplayState: %d ring words (setPresentTexture %d of them)" % (words, present))
    if len(sys.argv) > 1:
        expected = int(sys.argv[1])
        print("expected %d: %s" % (expected, "PASS" if words == expected else "FAIL"))
        return 0 if words == expected else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
