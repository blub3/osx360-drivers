#!/usr/bin/env python3
"""Match the selected live WindowServer updates to one seeded frame and a timed restoration."""

import re
import sys
from pathlib import Path


def one(pattern, text, label):
    matches = re.findall(pattern, text, re.MULTILINE)
    if len(matches) != 1:
        raise ValueError(f"expected one {label}, found {len(matches)}")
    return matches[0]


def check(pid, display, kernel, pair=False):
    if re.search(r"^display: live scanout failed\b", display, re.MULTILINE):
        raise ValueError("WindowServer reported a live scanout failure")
    prefixes = ("armed for PID", "seeded for PID", "test on", "test shown", "test off")
    events = ["XenosGPU: live compositor scanout " + prefix for prefix in prefixes]
    expected_draws = 2 if pair else 1
    if any(kernel.count(event) != 1 for event in events) or display.count("display: live scanout attempt ") != expected_draws:
        raise ValueError(f"expected {expected_draws} draw attempts and one of each kernel transition")
    order = [kernel.index(event) for event in events]
    if order != sorted(order):
        raise ValueError("kernel transitions are out of order")
    attempts = list(re.finditer(r"^display: live scanout attempt surface (\d+), shape (\d+), \((\d+),540\) 48 x 40$",
                                display, re.MULTILINE))
    if [m[3] for m in attempts] != (["300", "388"] if pair else ["300"]):
        raise ValueError("expected the live 48 × 40 regions in scene order")
    fence, shown_surface, shown_shape = one(r"^display: live scanout armed fence (\d+) for surface (\d+), shape (\d+)$",
                                            display, "WindowServer flip request")
    if pair:
        first_fence, first_surface, first_shape = one(
            r"^display: live scanout deferred fence (\d+) for surface (\d+), shape (\d+)$",
            display, "first draw deferred without a flip")
        deferred = display.index(f"display: live scanout deferred fence {first_fence} ")
        if (first_surface, first_shape) != attempts[0].groups()[:2] or first_shape == shown_shape or not (
            attempts[0].start() < deferred < attempts[1].start()
        ) or int(first_fence) + 1 != int(fence):
            raise ValueError("expected the first draw to complete before the second")
    request = display.index("display: live scanout armed fence ")
    if request < attempts[-1].start():
        raise ValueError("flip request precedes the final draw")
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
    if attempts[-1].groups()[:2] != (shown_surface, shown_shape) or pid != arm_pid or pid != seed_pid:
        raise ValueError("surface, shape or WindowServer PID differs across the records")
    if fence != shown_fence or int(fence) != int(seed) + expected_draws or not 1080 <= int(line) < 1092:
        raise ValueError(f"expected {expected_draws} draw fences after the seed and a flip in early VBlank")
    test = "G4f" if pair else "G4e"
    return (f"{test} PASS: WindowServer {pid}, final shape {shown_shape}, seed fence {seed}, "
            f"final draw fence {fence}, line {line}, desktop restored")


def main(argv):
    pair = argv[1:2] == ["--pair"]
    args = argv[2:] if pair else argv[1:]
    if len(args) != 3:
        print("usage: g4e-log.py [--pair] WINDOWSERVER_PID DISPLAY_LOG KERNEL_LOG", file=sys.stderr)
        return 2
    try:
        pid, display, kernel = args
        print(check(pid, Path(display).read_text(), Path(kernel).read_text(), pair))
    except (ValueError, OSError) as exc:
        print(f"{'G4f' if pair else 'G4e'} FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
