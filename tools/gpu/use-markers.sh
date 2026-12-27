#!/bin/bash
# use-markers.sh: the use session's read-only marker loop (2026-12-12, level 2 start 4). Every 5 s one line: the time from
# this computer's date and the byte size of the GLD's display log on the Xbox, so that the log can be cut afterwards by the
# times the owner's actions began. Reads only; runs until stopped (or 30 minutes). Needs gpu's claim.
#   use-markers.sh DISPLAY_LOG OUT_FILE
set -u
log=${1:?DISPLAY_LOG}; out=${2:?OUT_FILE}
top=$(cd "$(dirname "$0")/../../.." && pwd)
"$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "use-markers: the desk is not held by gpu"; exit 1; }
case "$log" in /var/tmp/xenos-display.[0-9]*.log) ;; *) echo "use-markers: not a display log: $log"; exit 2;; esac
end=$(( $(date +%s) + 1800 ))
while [ "$(date +%s)" -lt $end ]; do
  size=$(timeout 10 ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5 -n xbox "stat -f %z $log" 2>/dev/null)
  echo "$(date +%H:%M:%S) ${size:-?}" >> "$out"
  sleep 5
done
