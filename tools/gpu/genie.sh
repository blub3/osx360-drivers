#!/bin/bash
# genie.sh: a scripted Dock genie on the Xbox for measuring by numbers (2026-12-13, the owner's frame of 19:00): one new
# Finder window, minimised into the Dock and brought back N times (Finder's "collapsed", which runs the genie both ways),
# then closed. Prints "HH:MM:SS start" and "HH:MM:SS end" from the Xbox's clock for dock-cut.py. Needs gpu's claim.
#   genie.sh [--dry] [N]      N cycles (default 5), about 5 s each
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
N=${1:-5}
case $N in [1-9]|[1-4][0-9]) ;; *) echo "genie: N is 1 to 49"; exit 2;; esac
top=$(cd "$(dirname "$0")/../../.." && pwd)
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "genie: the desk is not held by gpu; nothing done"; exit 1; }
SCRIPT="tell application \"Finder\"
  set w to make new Finder window
  delay 2
  do shell script \"date +%H:%M:%S\"
  set t0 to result
  repeat $N times
    set collapsed of w to true
    delay 2.5
    set collapsed of w to false
    delay 2.5
  end repeat
  do shell script \"date +%H:%M:%S\"
  set t1 to result
  close w
  return t0 & \" start\" & return & t1 & \" end\"
end tell"
if [ $DRY = 1 ]; then echo "DRY xbox: osascript ($N cycles)"; echo "$SCRIPT" | head -3; exit 0; fi
printf '%s\n' "$SCRIPT" | timeout $((N * 8 + 60)) ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15 xbox 'cat > /tmp/genie.applescript && osascript /tmp/genie.applescript' | tr '\r' '\n'
