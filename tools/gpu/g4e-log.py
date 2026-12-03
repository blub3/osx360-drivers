#!/usr/bin/env python3
"""Match one live WindowServer update to one seeded frame and a timed restoration."""

import re
import sys
from pathlib import Path


def one(pattern, text, label):
    matches = re.findall(pattern, text, re.MULTILINE)
    if len(matches) != 1:
        raise ValueError(f"expected one {label}, found {len(matches)}")
    return matches[0]


def check(pid, display, kernel):
    if re.search(r"^display: live scanout failed\b", display, re.MULTILINE):
        raise ValueError("WindowServer reported a live scanout failure")
    prefixes = ("armed for PID", "seeded for PID", "test on", "test shown", "test off")
    events = ["XenosGPU: live compositor scanout " + prefix for prefix in prefixes]
    if any(kernel.count(event) != 1 for event in events) or display.count("display: live scanout attempt ") != 1:
        raise ValueError("expected one attempt and one of each kernel transition")
    order = [kernel.index(event) for event in events]
    if order != sorted(order):
        raise ValueError("kernel transitions are out of order")
    surface, shape = one(r"^display: live scanout attempt surface (\d+), shape (\d+), \(300,540\) 48 x 40$",
                         display, "48 × 40 attempt")
    fence, shown_surface, shown_shape = one(r"^display: live scanout armed fence (\d+) for surface (\d+), shape (\d+)$",
                                            display, "WindowServer flip request")
    after_request = display.partition("display: live scanout armed fence ")[2]
    later_attaches = re.findall(r"^display: attach .*?: ([^;\n]+);", after_request, re.MULTILINE)
    if not later_attaches or any(reason != "mode" for reason in later_attaches):
        raise ValueError("expected later attaches to fall back to WindowServer software")
    arm_pid = one(r"XenosGPU: live compositor scanout armed for PID (\d+)$", kernel, "PID grant")
    seed_pid, seed = one(r"XenosGPU: live compositor scanout seeded for PID (\d+), fence (\d+)$", kernel, "desktop seed")
    shown_fence, line = one(r"XenosGPU: live compositor scanout test shown: fence (\d+), address 0x0f800000, line (\d+)$",
                            kernel, "VBlank flip")
    one(r"XenosGPU: live compositor scanout test on for (3) s, buffers 0x1f800000 and 0x0f800000$",
        kernel, "three-second timer")
    one(r"XenosGPU: live compositor scanout test off \((after the set time)\): 1 flips, 0 late, 0 failed,"
        r" display at 0x1f800000/0x1f800000$", kernel, "automatic desktop restoration")
    if (surface, shape) != (shown_surface, shown_shape) or pid != arm_pid or pid != seed_pid:
        raise ValueError("surface, shape or WindowServer PID differs across the records")
    if fence != shown_fence or int(fence) != int(seed) + 1 or not 1080 <= int(line) < 1092:
        raise ValueError("expected one draw fence after the seed and a flip in early VBlank")
    return f"G4e PASS: WindowServer {pid}, shape {shape}, seed fence {seed}, draw fence {fence}, line {line}, desktop restored"


def main(argv):
    if len(argv) != 4:
        print("usage: g4e-log.py WINDOWSERVER_PID DISPLAY_LOG KERNEL_LOG", file=sys.stderr)
        return 2
    try:
        print(check(argv[1], Path(argv[2]).read_text(), Path(argv[3]).read_text()))
    except (ValueError, OSError) as exc:
        print(f"G4e FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
