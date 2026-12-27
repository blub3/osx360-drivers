#!/bin/bash
# stub desk.sh for the dry runs: DRY_CLAIM=1 means platform holds the desk
case $1 in check) [ "${DRY_CLAIM:-0}" = 1 ];; status) [ "${DRY_CLAIM:-0}" = 1 ] && echo "  thread=platform" || echo free; echo "  quiet=no";;
  state) echo "boot kind: driver cache used (BootXCacheHits 9) [dry stub]";; note) echo "$(date '+%F %T') ${*:2}" >> "${DRYCASE:-/dev/null}/desk-notes.txt";; esac
