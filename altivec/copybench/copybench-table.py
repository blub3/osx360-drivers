#!/usr/bin/env python3
"""Markdown tables from copybench outputs.

    copybench-table.py NAME=out.tsv [NAME=out.tsv ...]

For each output: the copy and fill tables (MB/s, MB = 10^6 bytes, best of the trials) by candidate, alignment
and size; then, with two or more outputs, the comparison at 64 KiB (in the caches) and 16 MiB (memory).
"""
import sys
from collections import OrderedDict


def read(path):
    info, rows, pf = OrderedDict(), OrderedDict(), []
    for line in open(path):
        f = line.rstrip("\n").split("\t")
        if f[0] == "I" and len(f) >= 3:
            info[f[1]] = f[2]
        elif f[0] == "R" and len(f) == 6:
            rows[(f[1], f[2], f[3], int(f[4]))] = float(f[5])
        elif f[0] == "P" and len(f) == 6:
            pf.append((f[1], f[2], int(f[3]), int(f[4]), float(f[5])))
    return info, rows, pf


def size_name(n):
    return "%d KiB" % (n >> 10) if n < (1 << 20) else "%d MiB" % (n >> 20)


def table(rows, kind):
    keys = [k for k in rows if k[0] == kind]
    sizes = sorted({k[3] for k in keys})
    groups = OrderedDict()
    for k in keys:
        groups.setdefault((k[1], k[2]), {})[k[3]] = rows[k]
    out = ["| Candidate | Alignment | " + " | ".join(size_name(n) for n in sizes) + " |",
           "| --- | --- | " + " | ".join("---:" for _ in sizes) + " |"]
    for (name, al), v in groups.items():
        out.append("| %s | %s | " % (name, al) + " | ".join("%.0f" % v[n] if n in v else "" for n in sizes) + " |")
    return "\n".join(out)


def main():
    outs = []
    for a in sys.argv[1:]:
        name, path = a.split("=", 1)
        outs.append((name,) + read(path))
    for name, info, rows, pf in outs:
        print("### %s\n" % name)
        print("`%s`, %s Hz, `hw.vectorunit` %s, commpage capabilities %s, Darwin %s.\n" % (
            info.get("hw.model", "?"), info.get("hw.cpufrequency", "?"), info.get("hw.vectorunit", "?"),
            info.get("commpage_capabilities", "?"), info.get("kern.osrelease", "?")))
        for kind in ("copy", "fill0", "fill5a"):
            if any(k[0] == kind for k in rows):
                print("**%s** (MB/s)\n" % {"copy": "Copy", "fill0": "Fill with 0", "fill5a": "Fill with 0x5A"}[kind])
                print(table(rows, kind) + "\n")
        if pf:
            print("**Touch distance** (aligned, %s; MB/s)\n" % size_name(pf[0][3]))
            dists = sorted({p[2] for p in pf})
            cands = OrderedDict(((p[0], p[1]), {}) for p in pf)
            for p in pf:
                cands[(p[0], p[1])][p[2]] = p[4]
            print("| Candidate | " + " | ".join("%d" % d for d in dists) + " |")
            print("| --- | " + " | ".join("---:" for _ in dists) + " |")
            for (kind, c), v in cands.items():
                print("| %s %s | " % (kind, c) + " | ".join("%.0f" % v.get(d, 0) for d in dists) + " |")
            print()
    if len(outs) >= 2:
        names = [o[0] for o in outs]
        for kind in ("copy", "fill0", "fill5a"):
            for n in (65536, 16777216):
                keys = OrderedDict()
                for o in outs:
                    for k in o[2]:
                        if k[0] == kind and k[3] == n:
                            keys[(k[1], k[2])] = 1
                if not keys:
                    continue
                print("**%s, %s** (MB/s; in brackets: against the system's routine on the same machine and "
                      "alignment)\n" % (kind, size_name(n)))
                print("| Candidate | Alignment | " + " | ".join(names) + " |")
                print("| --- | --- | " + " | ".join("---:" for _ in names) + " |")
                sysname = {"copy": "sys-memcpy", "fill0": "sys-bzero", "fill5a": "sys-memset"}[kind]
                for (c, al) in keys:
                    cells = []
                    for o in outs:
                        v = o[2].get((kind, c, al, n))
                        base = o[2].get((kind, sysname, al, n))
                        cells.append("" if v is None else ("%.0f (%.2f)" % (v, v / base) if base else "%.0f" % v))
                    print("| %s | %s | " % (c, al) + " | ".join(cells) + " |")
                print()


main()
