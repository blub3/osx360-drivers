#!/bin/bash
# fs5-steps.sh --dry | freeze | STEP   (2026-12-26, gpusys): queue row 176 on the entry ft5 (XFT5.MKE, XenosGPU 0.0.6d7).
# Every step is fs1-run.sh's, with ft5's values pinned, run from a frozen copy (a running script is never edited).
#   freeze   once before the sitting: copies fs1-run.sh and tools/host/xbox-health.sh to gpu-work/gpusys-fs5-frozen/
#            and prints their MD5s; refuses to overwrite an existing frozen copy
#   STEP     boot | user | again | memcpy | memcpyh | wait | stall | short | kill | end: the frozen fs1-run.sh STEP with
#            FS1_VERSION=0.0.6d7 FS1_TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d FS1_TOOLPATH=fs4/fs-test; results in
#            gpu-work/gpusys-fs5 (never committed). Under gpusys's claim (fs1-run.sh checks it and claims nothing itself).
# The order of the row: boot, user*, again*, memcpy*, memcpyh*, wait, stall, short, kill, end (* = the owner watches:
# announced through the lead, started 5 s later by hand; this script waits for no one).
# Fakes for the dry tests: FS1_SSH, FS1_DESK, FS1_OUT, FS1_HEALTH, FS5_FROZEN.
set -u
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
FROZEN=${FS5_FROZEN:-$top/gpu-work/gpusys-fs5-frozen}
export FS1_VERSION=0.0.6d7 FS1_TOOL=b35b264bc2fa3cfe695ab6c5abc0be9d FS1_TOOLPATH=fs4/fs-test
export FS1_DESK=${FS1_DESK:-$top/coordination/xbox/desk.sh}
export FS1_OUT=${FS1_OUT:-$top/gpu-work/gpusys-fs5}
export FS1_HEALTH=${FS1_HEALTH:-$FROZEN/xbox-health.sh}
case ${1:-} in
  --dry)
    echo "DRY: ft5: XenosGPU $FS1_VERSION, fs-test $FS1_TOOL (g5:~/osx360-build/gpusys/$FS1_TOOLPATH), results in $FS1_OUT"
    echo "DRY: freeze: fs1-run.sh and xbox-health.sh to $FROZEN; every step runs $FROZEN/fs1-run.sh"
    bash "$here/fs1-run.sh" --dry
    exit 0;;
  freeze)
    [ -e "$FROZEN/fs1-run.sh" ] && { echo "FS5 STOP: $FROZEN/fs1-run.sh exists (one frozen copy per sitting)"; exit 1; }
    mkdir -p "$FROZEN" && cp "$here/fs1-run.sh" "$FROZEN/fs1-run.sh" && cp "$here/../../tools/host/xbox-health.sh" "$FROZEN/xbox-health.sh" || exit 1
    (cd "$FROZEN" && md5sum fs1-run.sh xbox-health.sh 2>/dev/null || md5 -r fs1-run.sh xbox-health.sh)
    exit 0;;
  boot|user|again|memcpy|memcpyh|wait|stall|short|kill|end)
    [ -f "$FROZEN/fs1-run.sh" ] && [ -f "$FROZEN/xbox-health.sh" ] || { echo "FS5 STOP: no frozen copy (run: fs5-steps.sh freeze)"; exit 1; }
    exec bash "$FROZEN/fs1-run.sh" "$1";;
  *) echo "usage: fs5-steps.sh --dry | freeze | boot | user | again | memcpy | memcpyh | wait | stall | short | kill | end"; exit 2;;
esac
