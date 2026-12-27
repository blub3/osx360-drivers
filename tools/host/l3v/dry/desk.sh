#!/bin/bash
# stub desk.sh for the dry runs: DRY_CLAIM=1 means platform holds the desk
case $1 in check) [ "${DRY_CLAIM:-0}" = 1 ];; status) [ "${DRY_CLAIM:-0}" = 1 ] && echo "  thread=platform" || echo free; echo "  quiet=no";;
  state) [ "${DRY_KIND:-cache}" = one ] && echo "booted [dry stub]; drivers loaded one by one, cache was out of date (BootXCacheHits 0x1fff)" || echo "booted [dry stub]; driver cache used (BootXCacheHits 0x9)";; note) echo "$(date '+%F %T') ${*:2}" >> "${DRYCASE:-/dev/null}/desk-notes.txt";; esac
