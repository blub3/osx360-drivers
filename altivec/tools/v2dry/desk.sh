#!/bin/bash
# The desk's stub for the dry run.
case "$1" in
  check) [ -e "$DRY_HOME/NOCLAIM" ] && exit 1; exit 0 ;;
  note) echo "NOTE $2: $3" >> "$DRY_HOME/desk-notes" ;;
  state) echo "booted Sun Dec 27 10:40:00 2026 (fake), cache boot" ;;
esac
