#!/bin/bash
# sc1-look.sh OUTFILE [MAXMIN] (platform, 2026-12-14): the system controller's temperatures as a look for
# SC-1b (queue row 105) during gpu's level 2 eye session; the lead's yes of 10:15 on 2026-12-14.
# One `ioreg -c XenonSMC` every 10 s over SSH (XenonSMC/tools/smc-sensors.sh -n 1) and nothing else.
# Before each read: desk.sh status; no read while the holder's claim says quiet=yes.
# Every change of the holder or of quiet is written into OUTFILE with the claim's since= time.
# Ends: when gpu has held the desk and no longer does; when OUTFILE.stop exists; after MAXMIN minutes
# (default 120). Lines: "PC-date PC-time READ <smc-sensors.sh line>" / "DESK ..." / "SKIP ..." / "END ...".
# Dry run: DESK (a stub desk.sh), SENS (a stub smc-sensors.sh) and INTERVAL (seconds) may be set.
export LC_ALL=C; set -u
out=${1:?usage: sc1-look.sh OUTFILE [MAXMIN]}; max=${2:-120}
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
SENS=${SENS:-$here/../../../XenonSMC/tools/smc-sensors.sh}
iv=${INTERVAL:-10}
end=$(( $(date +%s) + max * 60 )); prev=none
log() { echo "$(date '+%F %T') $*" >> "$out"; }
log "START sc1-look: one ioreg every $iv s while the claim is not quiet; ends when gpu releases, at $out.stop, or at $(date -d @$end '+%F %T')"
while :; do
  t0=$(date +%s)
  [ -e "$out.stop" ] && { log "END: the stop file"; break; }
  [ "$t0" -ge "$end" ] && { log "END: $max min"; break; }
  s=$("$DESK" status 2>&1)
  h=$(echo "$s" | sed -n 's/^  thread=//p' | head -1); q=$(echo "$s" | sed -n 's/^  quiet=//p' | head -1)
  [ -n "$h" ] || h=free
  if [ "$h $q" != "$prev" ]; then
    log "DESK holder=$h quiet=${q:--} since=$(echo "$s" | sed -n 's/^  since=//p' | head -1)"
    case "$prev" in gpu\ *) [ "$h" != gpu ] && { log "END: gpu released (the holder is now $h)"; break; };; esac
    prev="$h $q"
  fi
  if [ "$q" = yes ]; then log "SKIP: the claim says quiet=yes"
  else log "READ $("$SENS" -n 1 2>&1 | head -1)"; fi
  left=$(( iv - ($(date +%s) - t0) )); [ $left -lt 1 ] && left=1
  sleep $left
done
