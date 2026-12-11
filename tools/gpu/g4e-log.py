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


def check_repeat(pid, display, kernel):
    marker = "display: live scanout second grant ready\n"
    if display.count(marker) != 1:
        raise ValueError("expected one WindowServer handoff to the second grant")
    first_display, second_display = display.split(marker)
    grants = list(re.finditer(r"XenosGPU: live compositor scanout armed for PID \d+$", kernel, re.MULTILINE))
    if len(grants) != 2:
        raise ValueError("expected two grants for the same WindowServer")
    second_grant = grants[1].start()
    check(pid, first_display, kernel[:second_grant], pair=True)
    check(pid, second_display, kernel[second_grant:], pair=True)
    seeds = [int(fence) for fence in re.findall(r"live compositor scanout seeded for PID \d+, fence (\d+)$", kernel, re.MULTILINE)]
    shapes = [int(seq) for seq in re.findall(r"^display: live scanout attempt surface \d+, shape (\d+),", display, re.MULTILINE)]
    if seeds[1] != seeds[0] + 3 or any(a >= b for a, b in zip(shapes, shapes[1:])):
        raise ValueError("expected consecutive fences and new shape sequences for the second frame")
    return (f"G4g PASS: WindowServer {pid}, seed fences {seeds[0]} and {seeds[1]}, "
            f"flip fences {seeds[0] + 2} and {seeds[1] + 2}, both desktops restored")


def main(argv):
    mode = argv[1] if argv[1:2] in (["--pair"], ["--repeat"]) else ""
    args = argv[2:] if mode else argv[1:]
    if len(args) != 3:
        print("usage: g4e-log.py [--pair|--repeat] WINDOWSERVER_PID DISPLAY_LOG KERNEL_LOG", file=sys.stderr)
        return 2
    try:
        pid, display_path, kernel_path = args
        display, kernel = Path(display_path).read_text(), Path(kernel_path).read_text()
        print(check_repeat(pid, display, kernel) if mode == "--repeat" else check(pid, display, kernel, mode == "--pair"))
    except (ValueError, OSError) as exc:
        test = {"": "G4e", "--pair": "G4f", "--repeat": "G4g"}[mode]
        print(f"{test} FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
