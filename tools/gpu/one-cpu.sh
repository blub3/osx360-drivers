#!/bin/bash
# one-cpu.sh: the guard for gpu's scripts that use XenosGPU or put a GLD on it (since 2026-12-14 the stick's default is a3p
# with three processors; CLAUDE.md, section 12: more than one processor needs the owner's words for that run, and level 2
# on more than one is not cleared). Succeeds only if the Xbox runs exactly one processor and XenosGPU is loaded (the l2b
# start); with --cpu-only (the tools/host scripts that load XenosGPU by hand) only the processor count is checked.
# A look only (sysctl, kextstat); prints one line. ONE_CPU_OK=1 skips it, for a run the owner's words cleared.
mode=${1:-}
[ "${ONE_CPU_OK:-0}" = 1 ] && { echo "one-cpu: skipped (ONE_CPU_OK=1)"; exit 0; }
r=$(timeout 30 ssh -o IgnoreUnknown=UseKeychain -n xbox 'echo $(sysctl -n hw.availcpu) $(kextstat | grep -c "XenosGPU ")') || { echo "one-cpu: no answer from the Xbox"; exit 1; }
set -- $r
[ "$1" = 1 ] || { echo "one-cpu: $1 processors running, not 1; nothing done"; exit 1; }
[ "$mode" = --cpu-only ] && { echo "one-cpu: 1 processor"; exit 0; }
[ "$2" -ge 1 ] 2>/dev/null || { echo "one-cpu: XenosGPU is not loaded (not an l2b start); nothing done"; exit 1; }
echo "one-cpu: 1 processor, XenosGPU loaded"
