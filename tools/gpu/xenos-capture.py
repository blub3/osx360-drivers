#!/usr/bin/env python3
"""xenos-capture: reads the capture files of xenos-test capture (libxenos/xenos_capture.h, GPU plan step 2.3).

  xenos-capture.py info FILE        what the file holds
  xenos-capture.py words FILE       the command words as hex, for pm4-decode.py and xenos-shader.py extract
  xenos-capture.py memory FILE before|after [OFFSET [BYTES]]   memory as hex words

Exit status 1 for a file that is damaged or not a capture.
"""
import struct
import sys

HEADER = 80


def load(path):
    data = open(path, "rb").read()
    if len(data) < HEADER or struct.unpack(">2I", data[:8]) != (0x58434150, 1):
        raise ValueError("not a capture")
    seed, gpu, size, offset, count = struct.unpack(">5I", data[12:32])
    name = data[32:64].split(b"\0")[0].decode("ascii", "replace")
    ignore = struct.unpack(">2I", data[64:72])
    if len(data) != HEADER + 2 * size or offset + 4 * count > size:
        raise ValueError("wrong length")
    value = 2166136261
    for i, byte in enumerate(data):
        if 8 <= i < 12:
            continue
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    if struct.unpack(">I", data[8:12])[0] != value:
        raise ValueError("checksum")
    return {"name": name, "seed": seed, "gpu": gpu, "bytes": size, "offset": offset, "count": count, "ignore": ignore,
            "before": data[HEADER:HEADER + size], "after": data[HEADER + size:]}


def words(block, offset, count):
    return struct.unpack(">%dI" % count, block[offset:offset + 4 * count])


def main(argv):
    if len(argv) < 2 or argv[0] not in ("info", "words", "memory"):
        print(__doc__)
        return 2
    try:
        c = load(argv[1])
        if argv[0] == "info":
            print("%s seed %d: GPU address 0x%08x, %d KiB, %d command words at 0x%x, ignored after the batch: %d bytes at 0x%x" %
                  (c["name"], c["seed"], c["gpu"], c["bytes"] // 1024, c["count"], c["offset"], c["ignore"][1], c["ignore"][0]))
            changed = sum(a != b for a, b in zip(words(c["before"], 0, c["bytes"] // 4), words(c["after"], 0, c["bytes"] // 4)))
            print("%d of %d words changed by the batch" % (changed, c["bytes"] // 4))
        elif argv[0] == "words":
            print("\n".join("%08x" % w for w in words(c["before"], c["offset"], c["count"])))
        else:
            block = c["before" if argv[2] == "before" else "after"]
            offset = int(argv[3], 0) if len(argv) > 3 else 0
            count = (int(argv[4], 0) if len(argv) > 4 else c["bytes"] - offset) // 4
            for i in range(0, count, 8):
                line = words(block, offset + 4 * i, min(8, count - i))
                print("%06x: %s" % (offset + 4 * i, " ".join("%08x" % w for w in line)))
    except (ValueError, OSError, struct.error) as error:
        print("xenos-capture: %s: %s" % (argv[1], error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
