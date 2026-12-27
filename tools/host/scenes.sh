#!/bin/bash
# A-02 (2026-12-04): the desktop scenes of the test strategy (section 6), played by program with desk-drive, each a number of
# times, with what can be recorded on any desktop: wall time, WindowServer's CPU time, the Finder window count before and
# after (a scene leaves nothing open), desk-drive's exit status. Composite-mode figures (updates, refusals, update times)
# come from the GLD's display log when a run under ws-g3.sh plays the same scripts.
#   scenes.sh [--times N] [--only LIST] DESK_DRIVE_G5_PATH DESK_DRIVE_MD5 OUT_FILE
#     --times N   runs of each scene (default 3)
#     --only LIST scene numbers, comma-separated (default all of tools/gpu/scenes)
# A scene whose script has the line "# warm-up" is played once unrecorded first (scene 9: Dashboard's first openings in a
# session take longer, run A1). Needs on the Xbox: the GUI up, the console user logged in. Leaves the pointer at the right edge.
set -u
HERE=$(cd "$(dirname "$0")/../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
TIMES=3; ONLY=""
while [[ ${1:-} == --* ]]; do
  case "$1" in
    --times) TIMES=${2:?}; shift 2 ;;
    --only) ONLY=${2:?}; shift 2 ;;
    *) echo "unknown option $1"; exit 2 ;;
  esac
done
DRIVE=${1:?usage: scenes.sh [--times N] [--only LIST] DESK_DRIVE_G5_PATH MD5 OUT_FILE}; MD5=${2:?}; OUT=${3:?}
[ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }
xbox() { timeout 300 ssh $S xbox "$1"; }
remote=$(xbox 'mktemp -d /tmp/scenes.XXXXXX') || { echo "no temporary folder on the Xbox"; exit 1; }
trap 'xbox "rm -rf $remote"' EXIT
(set -o pipefail; timeout 60 ssh $S g5 "cat '$DRIVE'" | xbox "cat > $remote/desk-drive && chmod 700 $remote/desk-drive && [ \$(md5 -q $remote/desk-drive) = $MD5 ]") ||
  { echo "copy or checksum of desk-drive"; exit 1; }
tar cf - -C "$HERE/tools/gpu/scenes" . | xbox "cd $remote && tar xf -" || { echo "copy of the scenes"; exit 1; }
{
  echo "scenes.sh $(date '+%Y-%m-%d %H:%M:%S'), desk-drive $MD5, $TIMES runs each"
  echo "scene run seconds ws_cpu_seconds finder_windows_before after exit"
} | tee "$OUT"
failed=0
for file in "$HERE"/tools/gpu/scenes/[0-9][0-9]-*.txt; do
  name=$(basename "$file" .txt); number=$((10#${name%%-*}))
  if [ -n "$ONLY" ] && ! [[ ",$ONLY," == *",$number,"* ]]; then continue; fi
  if grep -qx '# warm-up' "$file"; then
    xbox "cd $remote && ./desk-drive < $name.txt > $name.warm-up.log 2>&1" || echo "$name warm-up: desk-drive not 0 (not counted)" | tee -a "$OUT"
  fi
  for run in $(seq 1 "$TIMES"); do
    line=$(xbox "cd $remote
      cpu() { ps -axwwo time,command | awk '\$2 ~ /WindowServer\$/ {print \$1}' | tail -1 | awk -F: '{ if (NF == 3) print \$1 * 3600 + \$2 * 60 + \$3; else print \$1 * 60 + \$2 }'; }
      windows() { osascript -e 'tell application \"Finder\" to count Finder windows'; }
      w0=\$(windows); c0=\$(cpu); t0=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time')
      ./desk-drive < $name.txt > $name.$run.log 2>&1; status=\$?
      t1=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time'); c1=\$(cpu); w1=\$(windows)
      echo \"\$(echo \"\$t1 - \$t0\" | bc) \$(echo \"\$c1 - \$c0\" | bc) \$w0 \$w1 \$status\"")
    echo "$name $run $line" | tee -a "$OUT"
    set -- $line
    if [ "${5:-1}" != 0 ] || [ "${3:-x}" != "${4:-y}" ]; then failed=$((failed + 1)); fi
  done
done
echo "scenes: $failed runs failed (desk-drive not 0, or windows left open)" | tee -a "$OUT"
[ $failed = 0 ]
