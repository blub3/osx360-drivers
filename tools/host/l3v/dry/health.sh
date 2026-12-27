#!/bin/bash
# stub health check for the dry runs: DRY_HEALTH=fail gives HEALTH FAIL
f=${!#}; if [ "${DRY_HEALTH:-pass}" = fail ]; then echo "HEALTH FAIL: Dock not running [dry stub]" > "$f"; exit 1; fi
echo "HEALTH PASS" > "$f"
echo "args $*" >> "${DRYCASE:-/dev/null}/health-args.txt"
