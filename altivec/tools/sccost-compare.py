#!/usr/bin/env python3
"""sccost-compare.py: QD4's system-call rule (docs/ALTIVEC-TO-DEFAULT.md, section 10).

Usage: python3 -I sccost-compare.py TEST.txt BASE.txt [--limit=1.05]

TEST is sccost's output on the entry under test (l3q), BASE on the entry it is measured against (l3t).
Like for like, or FAIL: both outputs complete (an M line, as many R lines as `I runs` says, at least 3),
and every `I` line equal in both (timebase, hw.vectorunit, hw.ncpu, hw.cpusubtype, calls, runs).
Then TEST's median divided by BASE's median must be at most the limit.
It prints one RESULT line: PASS or FAIL, and why.
"""
import sys


def read(path):
    info, runs, median = [], [], None
    with open(path) as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if parts[0] == "I":
                info.append("\t".join(parts[1:]))
            elif parts[0] == "R" and len(parts) == 3:
                runs.append(float(parts[2]))
            elif parts[0] == "M" and len(parts) == 3 and parts[1] == "median":
                median = float(parts[2])
            else:
                raise ValueError("%s: a line sccost does not write: %r" % (path, line[:60]))
    return info, runs, median


def main(argv):
    limit = 1.05
    files = []
    for a in argv[1:]:
        if a.startswith("--limit="):
            limit = float(a.split("=", 1)[1])
        else:
            files.append(a)
    if len(files) != 2:
        print(__doc__.strip().split("\n")[2])
        return 2
    try:
        t_info, t_runs, t_med = read(files[0])
        b_info, b_runs, b_med = read(files[1])
    except (OSError, ValueError) as e:
        print("RESULT FAIL: %s" % e)
        return 1
    for name, info, runs, med in (("test", t_info, t_runs, t_med), ("base", b_info, b_runs, b_med)):
        want = [i for i in info if i.startswith("runs\t")]
        if med is None or len(want) != 1 or int(want[0].split("\t")[1]) != len(runs) or len(runs) < 3:
            print("RESULT FAIL: the %s output is not complete (%d runs, median %s)" % (name, len(runs), med))
            return 1
        s = sorted(runs)
        n = len(s)
        own = s[n // 2] if n % 2 else (s[n // 2 - 1] + s[n // 2]) / 2.0
        if abs(own - med) > 0.051:
            print("RESULT FAIL: the %s output's median %.1f is not its runs' median %.1f" % (name, med, own))
            return 1
    if t_info != b_info:
        diff = [x for x in t_info if x not in b_info] + [x for x in b_info if x not in t_info]
        print("RESULT FAIL: not like for like: %s" % "; ".join(d.replace("\t", " ") for d in diff))
        return 1
    ratio = t_med / b_med
    verdict = "PASS" if ratio <= limit else "FAIL"
    print("RESULT %s: test median %.1f ns, base median %.1f ns, ratio %.4f, limit %.2f; runs test %s, base %s"
          % (verdict, t_med, b_med, ratio, limit,
             " ".join("%.1f" % x for x in t_runs), " ".join("%.1f" % x for x in b_runs)))
    return 0 if verdict == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
