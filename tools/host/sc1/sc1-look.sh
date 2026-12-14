#!/bin/bash
# sc1-look.sh OUTFILE [MAXMIN] (platform, 2026-12-14): the system controller's temperatures as a look for
# SC-1b (queue row 105) during gpu's level 2 eye session; the lead's yes of 10:15 on 2026-12-14.
# One `ioreg -c XenonSMC` every 10 s over SSH (XenonSMC/tools/smc-sensors.sh -n 1) and nothing else.
# Before each read: desk.sh status; no read while the holder's claim says quiet=yes.
# Every change of the holder or of quiet is written into OUTFILE with the claim's since= time.
# Ends: when gpu has held the desk and no longer does; when OUTFILE.stop exists; after MAXMIN minutes
# (default 120). Lines: "PC-date PC-time READ <smc-sensors.sh line>" / "DESK ..." / "SKIP ..." / "END ...".
# Dry run: DESK (a stub desk.sh), SENS (a stub smc-sensors.sh) and INTERVAL (seconds) may be set.
# 2026-12-14 10:4x (the lead's yes of 10:42 for gpu's whole session on l3s, several claims):
#   KEEP=1     do not end at gpu's release; end when gpu has not held the desk for IDLEEND minutes (default 30)
#              after it held it once, at the stop file, or at MAXMIN
#   LIMITS=1   row 105's stop limits on every read: CPU 80.00, GPU 76.00, eDRAM 71.00, chassis 50.00 C; a rise of
#              more than 5.00 C within 60 s on any sensor; no good read for 60 s. At the first crossing: a LIMIT
#              line, a desk note (desk.sh note platform), and exit 4, so that the caller tells the lead and gpu.
#              Nothing else is done: the look sends nothing to the Xbox beyond its reads.
export LC_ALL=C; set -u
out=${1:?usage: sc1-look.sh OUTFILE [MAXMIN]}; max=${2:-120}
here=$(cd "$(dirname "$0")" && pwd)
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
SENS=${SENS:-$here/../../../XenonSMC/tools/smc-sensors.sh}
iv=${INTERVAL:-10}; keep=${KEEP:-0}; limits=${LIMITS:-0}; idleend=${IDLEEND:-30}
end=$(( $(date +%s) + max * 60 )); prev=none; gpuheld=0; gpulast=0; lastok=$(date +%s); hist=()
log() { echo "$(date '+%F %T') $*" >> "$out"; }
limit() { log "LIMIT: $1"; "$DESK" note platform "SC-1b temperature look: LIMIT $1 (nothing else done; the lead and gpu are told)" > /dev/null 2>&1; log "END: a limit (exit 4)"; exit 4; }
log "START sc1-look: one ioreg every $iv s while the claim is not quiet; keep $keep (idle end $idleend min), limits $limits; ends $([ "$keep" = 1 ] && echo "$idleend min after gpu's last release" || echo "when gpu releases"), at $out.stop, or at $(date -d @$end '+%F %T')"
while :; do
  t0=$(date +%s)
  [ -e "$out.stop" ] && { log "END: the stop file"; break; }
  [ "$t0" -ge "$end" ] && { log "END: $max min"; break; }
  s=$("$DESK" status 2>&1)
  h=$(echo "$s" | sed -n 's/^  thread=//p' | head -1); q=$(echo "$s" | sed -n 's/^  quiet=//p' | head -1)
  [ -n "$h" ] || h=free
  if [ "$h $q" != "$prev" ]; then
    log "DESK holder=$h quiet=${q:--} since=$(echo "$s" | sed -n 's/^  since=//p' | head -1)"
    if [ "$keep" != 1 ]; then case "$prev" in gpu\ *) [ "$h" != gpu ] && { log "END: gpu released (the holder is now $h)"; break; };; esac; fi
    prev="$h $q"
  fi
  if [ "$h" = gpu ]; then gpuheld=1; gpulast=$t0; fi
  if [ "$keep" = 1 ] && [ $gpuheld = 1 ] && [ $(( t0 - gpulast )) -ge $(( idleend * 60 )) ]; then
    log "END: gpu has not held the desk for $idleend min (its last claim seen at $(date -d @$gpulast +%T))"; break; fi
  if [ "$q" = yes ]; then log "SKIP: the claim says quiet=yes"; lastok=$t0
  else
    l=$("$SENS" -n 1 2>&1 | head -1); log "READ $l"
    if [ "$limits" = 1 ]; then
      v=$(echo "$l" | sed -n 's/.* cpu \([0-9]*\)\.\([0-9][0-9]\) gpu \([0-9]*\)\.\([0-9][0-9]\) edram \([0-9]*\)\.\([0-9][0-9]\) chassis \([0-9]*\)\.\([0-9][0-9]\) C;.*/\1\2 \3\4 \5\6 \7\8/p')
      now=$(date +%s)
      if [ -n "$v" ]; then
        lastok=$now; set -- $v
        c=$((10#$1)); g=$((10#$2)); e=$((10#$3)); k=$((10#$4))
        [ $c -ge 8000 ] && limit "CPU $1 (hundredths of a degree) at or above 80.00 C"
        [ $g -ge 7600 ] && limit "GPU $2 at or above 76.00 C"
        [ $e -ge 7100 ] && limit "eDRAM $3 at or above 71.00 C"
        [ $k -ge 5000 ] && limit "chassis $4 at or above 50.00 C"
        hist+=("$now $c $g $e $k"); keepn=()
        for x in "${hist[@]}"; do set -- $x; [ $(( now - $1 )) -le 60 ] && keepn+=("$x"); done; hist=("${keepn[@]}")
        for x in "${hist[@]}"; do set -- $x
          [ $(( c - $2 )) -gt 500 ] && limit "CPU rose $(( c - $2 )) hundredths within 60 s"
          [ $(( g - $3 )) -gt 500 ] && limit "GPU rose $(( g - $3 )) hundredths within 60 s"
          [ $(( e - $4 )) -gt 500 ] && limit "eDRAM rose $(( e - $4 )) hundredths within 60 s"
          [ $(( k - $5 )) -gt 500 ] && limit "chassis rose $(( k - $5 )) hundredths within 60 s"
        done
      fi
      [ $(( now - lastok )) -ge 60 ] && limit "no good read for $(( now - lastok )) s"
    fi
  fi
  left=$(( iv - ($(date +%s) - t0) )); [ $left -lt 1 ] && left=1
  sleep $left
done
