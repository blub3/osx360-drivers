#!/bin/bash
# Step 4.4, s3 to s4b: WindowServer started with the null 2D plug-in, IOAccelRevision and XenosAccel's surface client,
# shapes refused (docs/gpu-driver-plan.md), or accepted with --shape (s4b; only with --gl). Without --gl (s3): no AccelCaps, no GLD, the original settings file.
# With --gl (s4a): AccelCaps 1, the hybrid GLD, and the settings file with 8 for the run. From the computer, on the
# owner's OK only, the owner at the Xbox. Two GUI restarts: open programs close without saving.
#
#   ws-surface.sh [--dry] [--gl GLD GLD_MD5 [--shape]] KEXT_MD5 PLUGIN_DIR PLUGIN_MD5 CHECK_MD5 RESULT_DIR
#     GLD          the hybrid's Mach-O on the G5 (a path there); installed as GLDriverXenosLog, the name published
#     KEXT_MD5     of /Library/OSX360Dev/XenosAccel.kext on the Xbox
#     PLUGIN_DIR   XenosNull2D.plugin on the G5 (a path there), PLUGIN_MD5 of its binary
#     CHECK_MD5    of ~/window-check on the Xbox
#     RESULT_DIR   new folder on this computer for the logs
# Needs on the Xbox: accel-probe, qe-probe, window-check (home folder); screen saver off; hands off mouse and keyboard
# while a window check runs; for --gl the backups of cg-config.sh. The way back always runs (Ctrl-C lets it finish) and
# puts Apple's settings file back while the GUI is down. Stops at the first failure.
# Last lines: RESULT lines (what was seen; either way is a result), then VERDICT (whether it went as it must).
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
GLD=""; GLDMD5=""; [ "${1:-}" = --gl ] && { GLD=${2:?GLD}; GLDMD5=${3:?GLD_MD5}; shift 3; }
SHAPE=0; [ -n "$GLD" ] && [ "${1:-}" = --shape ] && { SHAPE=1; shift; }
USAGE="usage: ws-surface.sh [--dry] [--gl GLD GLD_MD5 [--shape]] KEXT_MD5 PLUGIN_DIR PLUGIN_MD5 CHECK_MD5 RESULT_DIR"
KEXT=${1:?$USAGE}; PLUGIN=${2:?$USAGE}; PLUGINMD5=${3:?$USAGE}; CHECK=${4:?$USAGE}; OUT=${5:?$USAGE}
DIR=/Library/OSX360Dev/XenosAccel.kext
ID=fish.goldfish64.osx360.XenosAccel
TARGET=/System/Library/Extensions/XenosNull2D.plugin
BUNDLE=/System/Library/Extensions/GLDriverXenosLog.bundle
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else $shield timeout 90 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else $shield timeout 120 "$@"; fi; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }
ws() { xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1'; }
crashlogs='ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash'

installed=0; gldin=0; edited=0; loaded=0; ending=0; interrupted=0; shield=""; verdict="NOT FINISHED"; server=""
wayback() {
  local good=0
  trap 'interrupted=1' INT TERM         # not to be broken off half way: what it starts has its own session
  shield="setsid -w"
  step "way back"
  if [ $loaded = 1 ]; then
    tool "$HERE/tools/host/xbox-gui.sh" stop || { echo "FAIL GUI stop"; good=1; }
    if ! xbox "sudo kextunload -b $ID; s=\$?; echo \"kextunload at once: exit \$s\"; exit \$s"; then
      echo "FAIL the kext did not unload at once"; good=1
      tool "$HERE/tools/host/gpu-dev.sh" XenosAccel unload | tail -3
    fi
    xbox 'kextstat | grep -q XenosAccel && { echo "FAIL XenosAccel still loaded"; exit 1; }; echo "XenosAccel not loaded"' || good=1
  fi
  if [ $installed = 1 ]; then
    xbox "sudo rm -rf $TARGET; ls -d $TARGET 2>/dev/null && { echo 'FAIL plug-in still there'; exit 1; }; echo 'plug-in removed'" || good=1
    [ $DRY = 1 ] || xbox 'cat /var/tmp/xenos-2d.*.log 2>/dev/null; sudo rm -f /var/tmp/xenos-2d.*.log; exit 0' > "$OUT/plugin.log"
  fi
  if [ $gldin = 1 ]; then
    xbox "sudo rm -rf $BUNDLE; ls -d $BUNDLE 2>/dev/null && { echo 'FAIL GLD still there'; exit 1; }; echo 'GLD removed'" || good=1
    if [ $DRY = 0 ]; then
      for f in $(xbox 'cd /var/tmp && ls xenos-gld.*.log 2>/dev/null'); do xbox "cat /var/tmp/$f" > "$OUT/$f"; done
      xbox 'sudo rm -f /var/tmp/xenos-gld.*.log'
    fi
  fi
  if [ $edited = 1 ]; then              # before the GUI starts again
    tool "$HERE/tools/host/cg-config.sh" restore || { echo "FAIL restore of the settings file, once more"; good=1; tool "$HERE/tools/host/cg-config.sh" restore || echo "FAIL restore: use cg-config.sh restore, then xbox-gui.sh restart"; }
    tool "$HERE/tools/host/cg-config.sh" verify || good=1
  fi
  if [ $loaded = 1 ]; then
    if [ $DRY = 0 ]; then
      sleep 3                           # syslogd
      $shield ssh $S xbox "tail -n +\$((\$(cat /tmp/ws-surface.mark) + 1)) /var/log/system.log | grep -E 'kernel.*(XenosAccel|panic|kmod|kld)'" > "$OUT/kernel.log"
      $shield ssh $S xbox "n=\$(cat /tmp/ws-surface.wsmark); [ \$(grep -c '' /var/log/windowserver.log) -ge \$n ] || n=0; tail -n +\$((n + 1)) /var/log/windowserver.log" > "$OUT/windowserver.log"
      echo "kernel log $(wc -l < "$OUT/kernel.log") lines, windowserver.log $(wc -l < "$OUT/windowserver.log") lines, plug-in log $(wc -l < "$OUT/plugin.log" 2>/dev/null) lines"
    fi
    xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)"; s=$?; [ $s = 0 ] || diff probe-b probe-a; rm -f probe-a probe-b; exit $s' || { echo "FAIL state differs"; good=1; }
    tool "$HERE/tools/host/xbox-gui.sh" start || { echo "FAIL GUI start, once more"; good=1; tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"; }
    tool "$HERE/tools/host/xbox-gui.sh" status
  fi
  loaded=0; installed=0; gldin=0; edited=0; shield=""
  [ $ending = 1 ] || trap 'exit 130' INT TERM
  return $good
}
back() {
  ending=1
  trap - EXIT
  trap 'interrupted=1' INT TERM
  [ $loaded$installed$gldin$edited = 0000 ] || wayback || verdict="$verdict, and the way back was not clean"
  xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep crash; ls /Library/Logs/panic.log 2>&1; ls /var/tmp; rm -f /tmp/ws-surface.mark /tmp/ws-surface.wsmark'
  echo "VERDICT $verdict"
}
trap back EXIT
trap 'exit 130' INT TERM
stopped() { verdict="FAIL $1"; echo "$verdict"; exit 1; }

step "state before"
xbox "date; cd; ls -d ./accel-probe ./qe-probe ./window-check || exit 1; kextstat | grep -i XenosAccel && exit 1
  k=\$(md5 -q $DIR/Contents/MacOS/XenosAccel); c=\$(md5 -q ./window-check); echo \"kext \$k, window-check \$c\"
  [ \$k = $KEXT ] && [ \$c = $CHECK ] || exit 1
  ls -d $TARGET $BUNDLE 2>/dev/null && exit 1
  ps -axco command | grep '^ScreenSaverEngine' && exit 1
  ./accel-probe --keys > probe-before; ./qe-probe
  ps -axww -o pid,lstart,command | grep -E '\.app/Contents|WindowServer -d' | grep -v grep | cut -c1-110; ls /var/tmp; exit 0" || { verdict="NOT STARTED: state not as expected"; exit 1; }
tool "$HERE/tools/host/cg-config.sh" verify || { verdict="NOT STARTED: the settings file"; exit 1; }
crashes=$(xbox "$crashlogs")

step "window check without anything published (hands off)"
xbox 'cd; ./window-check' || { verdict="NOT STARTED: the window check fails without anything published"; exit 1; }

step "install the plug-in"
if [ $DRY = 1 ]; then echo "DRY copy $PLUGIN from the G5"; else
  installed=1
  timeout 60 ssh $S g5 "cd '$PLUGIN/..' && tar cf - XenosNull2D.plugin" | timeout 60 ssh $S xbox "cd /tmp && tar xf - 2>/dev/null &&
    sudo cp -R XenosNull2D.plugin /System/Library/Extensions/ && rm -rf XenosNull2D.plugin && sudo chown -R root:wheel $TARGET &&
    sudo chmod -R go-w $TARGET && [ \$(md5 -q $TARGET/Contents/MacOS/XenosNull2D) = $PLUGINMD5 ]" || stopped "install"
fi

keys="--key XenosAccelPublish --key XenosAccelPlugIn --key XenosAccelRevision --key XenosAccelSurface"
what="shapes refused; no AccelCaps, no GLD"
if [ -n "$GLD" ]; then
  keys="$keys --key XenosAccelLogGLD --key XenosAccelCaps"
  what="shapes refused; AccelCaps and the hybrid GLD"
  [ $SHAPE = 0 ] || { keys="$keys --key XenosAccelSurfaceShape"; what="shapes accepted; AccelCaps and the hybrid GLD"; }
  step "install the hybrid GLD as GLDriverXenosLog"
  if [ $DRY = 1 ]; then echo "DRY copy $GLD from the G5"; else
    gldin=1
    timeout 60 ssh $S g5 "cat '$GLD'" | timeout 60 ssh $S xbox "cat > /tmp/gld-binary && sudo mkdir -p $BUNDLE/Contents/MacOS &&
      sudo cp /tmp/gld-binary $BUNDLE/Contents/MacOS/GLDriverXenosLog && sudo chown -R root:wheel $BUNDLE &&
      sudo chmod -R go-w $BUNDLE && sudo chmod 755 $BUNDLE/Contents/MacOS/GLDriverXenosLog && rm /tmp/gld-binary &&
      [ \$(md5 -q $BUNDLE/Contents/MacOS/GLDriverXenosLog) = $GLDMD5 ]" || stopped "GLD install"
  fi
  step "settings file: 8"
  edited=1
  tool "$HERE/tools/host/cg-config.sh" edit || stopped "edit of the settings file"
fi

step "publish: accelerator, plug-in, revision, surface client; $what"
xbox "grep -c '' /var/log/system.log > /tmp/ws-surface.mark; grep -c '' /var/log/windowserver.log > /tmp/ws-surface.wsmark; exit 0" || stopped "mark"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load $keys --wait 1 || stopped "load"
xbox 'kextstat | grep XenosAccel || exit 1; cd; ./accel-probe | head -8' || stopped "not loaded"

step "GUI restart with the surface client published"
tool "$HERE/tools/host/xbox-gui.sh" restart || stopped "the desktop did not come up"
tool "$HERE/tools/host/xbox-gui.sh" status

step "watch (20 s), then a window check (hands off)"
if [ $DRY = 0 ]; then
  one=$(ws); sleep 10; two=$(ws); sleep 10; three=$(ws)
  echo "WindowServer $one, $two, $three"
  [ -n "$one" ] && [ "$one" = "$two" ] && [ "$two" = "$three" ] || stopped "WindowServer is not stable"
  server=$one
fi
xbox 'cd; ./window-check' || stopped "the picture does not change as it must"
if [ $DRY = 0 ]; then
  four=$(ws); [ "$four" = "$server" ] || stopped "WindowServer $server became $four"
  now=$(xbox "$crashlogs"); [ "$now" = "$crashes" ] || stopped "crash logs: $crashes before, $now now"
fi
state=$(xbox 'cd; ./qe-probe'); echo "$state"
wayback || stopped "the way back"

if [ $DRY = 0 ]; then
  step "what was seen (WindowServer was $server)"
  counted=$(sed -n 's/.*surface clients opened \([0-9]*\), closed \([0-9]*\).*/\1 \2/p' "$OUT/kernel.log")
  opens=$(grep -c "surface client for process $server\$" "$OUT/kernel.log")
  ids=$(grep "surface call .*ID " "$OUT/kernel.log" | sed 's/.*ID /ID /' | sort | uniq -c | tr '\n' ';')
  shapes=$(sed -n "s/.*surface of process $server, method 9: \([0-9]*\)\$/\1/p" "$OUT/kernel.log")
  caps=$(grep -F "[$server] Accel caps" "$OUT/windowserver.log")
  echo "RESULT clients opened and closed: ${counted:-no line}"
  echo "RESULT opened by WindowServer $server: $opens; IDs: ${ids:-none}"
  echo "RESULT shapes asked by it: ${shapes:-no line}"
  echo "RESULT all calls by it: $(sed -n "s/.*surface of process $server, \(method .*\)\$/\1/p" "$OUT/kernel.log" | tr '\n' ';')"
  echo "RESULT 'Accel caps' from it: ${caps:-none}"
  echo "RESULT WindowServer during the run: $(echo "$state" | tr '\n' ';')"
  if [ -n "$GLD" ]; then
    ls "$OUT" | grep '^xenos-gld' | while read f; do echo "GLD log $f: $(head -1 "$OUT/$f" | cut -d' ' -f3,5-), $(wc -l < "$OUT/$f") lines"; done
    check=--compositor; [ $SHAPE = 0 ] || check=--refused
    ls "$OUT/xenos-gld.$server."*.log > /dev/null 2>&1 || echo "RESULT no GLD log of WindowServer $server"
    for f in "$OUT/xenos-gld.$server."*.log; do
      [ -f "$f" ] && python3 "$HERE/tools/gpu/xenos-gld-log.py" $check "$server" "$f" 2>&1 | sed 's/^/RESULT GLD: /'
    done
  fi
  set -- $counted
  [ $# = 2 ] && [ "$1" = "$2" ] || stopped "clients opened and closed differ"
  grep -q panic "$OUT/kernel.log" && stopped "panic in the kernel log"
fi
[ $interrupted = 0 ] || { verdict="STOPPED by Ctrl-C, after the way back"; exit 130; }
if [ $DRY = 1 ]; then verdict="DRY, nothing done"; else verdict="PASS of what this script checks"; fi
