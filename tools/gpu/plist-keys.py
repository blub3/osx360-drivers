#!/usr/bin/env python3
"""plist-keys.py: compares a kext's personality keys with the tested configuration's (decision 34, 2026-12-12).

Level 2's start 1 showed no GPU update because XL2A.MKE's XenosGPU personality lacked XenosGPUScreen and three more keys
of the plist the record runs had loaded; Tiger's checks compare executables only. This names every difference:

    plist-keys.py TESTED_INFO_PLIST CANDIDATE_INFO_PLIST [--ignore KEY ...]

For each personality (IOKitPersonalities) of either file: a personality missing on one side, and in a personality present on
both, each key missing, extra or with another value. The bundle's own top-level keys are compared too, except
CFBundleVersion and CFBundleShortVersionString unless --versions is given (a new build may carry a new version). Exit 0 if
nothing differs, 1 if something does, 2 if a file cannot be read. Run with Python's -I; reads its two arguments only.
"""
import plistlib
import sys

VERSION_KEYS = {"CFBundleVersion", "CFBundleShortVersionString"}


def show(value):
    text = repr(value)
    return text if len(text) <= 60 else text[:57] + "..."


def compare_dicts(where, tested, candidate, ignore, out):
    for key in sorted(set(tested) | set(candidate)):
        if key in ignore:
            continue
        if key not in candidate:
            out.append("%s: %s missing (tested: %s)" % (where, key, show(tested[key])))
        elif key not in tested:
            out.append("%s: %s extra (%s)" % (where, key, show(candidate[key])))
        elif tested[key] != candidate[key]:
            out.append("%s: %s differs (tested %s, candidate %s)" % (where, key, show(tested[key]), show(candidate[key])))


def compare(tested, candidate, ignore=(), versions=False):
    out = []
    top_ignore = set(ignore) | {"IOKitPersonalities"} | (set() if versions else VERSION_KEYS)
    compare_dicts("bundle", tested, candidate, top_ignore, out)
    tp = tested.get("IOKitPersonalities", {}) or {}
    cp = candidate.get("IOKitPersonalities", {}) or {}
    for name in sorted(set(tp) | set(cp)):
        if name not in cp:
            out.append("personality %s missing" % name)
        elif name not in tp:
            out.append("personality %s extra" % name)
        else:
            compare_dicts("personality %s" % name, tp[name], cp[name], set(ignore), out)
    return out


def main(argv):
    args = [a for a in argv[1:]]
    versions = "--versions" in args
    args = [a for a in args if a != "--versions"]
    ignore = []
    while "--ignore" in args:
        i = args.index("--ignore")
        if i + 1 >= len(args):
            print(__doc__.strip().splitlines()[3].strip())
            return 2
        ignore.append(args[i + 1])
        del args[i:i + 2]
    if len(args) != 2:
        print(__doc__.strip().splitlines()[3].strip())
        return 2
    loaded = []
    for path in args:
        try:
            with open(path, "rb") as f:
                loaded.append(plistlib.load(f))
        except (OSError, plistlib.InvalidFileException, ValueError) as e:
            print("cannot read %s: %s" % (path, e))
            return 2
    out = compare(loaded[0], loaded[1], ignore, versions)
    for line in out:
        print("KEY " + line)
    names = sorted((loaded[0].get("IOKitPersonalities") or {}).keys())
    print("plist keys: %s (%d personalities in the tested plist: %s)" % ("SAME" if not out else "%d DIFFERENCES" % len(out),
                                                                       len(names), ", ".join(names)))
    return 1 if out else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
