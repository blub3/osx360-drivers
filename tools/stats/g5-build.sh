#!/bin/bash
# XenonStats: from the PC, copy this folder to the G5 and build there.
#
# usage: tools/stats/g5-build.sh [make target ...]     (default: rebuild)
#
# The copy goes to ~/osx360-build/stats/src/ on the G5, the `stats` thread's
# own folder (osx360/coordination/THREADS.md, section 4); the G5's build/
# folder is kept. Nothing else on the G5 is touched.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
if [ "$(basename "$here")" != stats ] || [ ! -f "$here/Makefile" ]; then
  echo "g5-build.sh: run it from its own folder tools/stats" >&2
  exit 2
fi

ssh_cmd="ssh -o IgnoreUnknown=UseKeychain"
$ssh_cmd g5 'mkdir -p osx360-build/stats/src'
rsync -a --delete --exclude build/ -e "$ssh_cmd" "$here/" g5:osx360-build/stats/src/
$ssh_cmd g5 "cd osx360-build/stats/src && make ${*:-rebuild}"
