#!/bin/bash
# Step 4.3, G3 "GPU alone", g3a to g3d: WindowServer with the WindowServer build for GPU alone (GLDriverXenos-alonews, on
# GLDriver) installed as GLDriverXenosLog, the null 2D plug-in, IOAccelRevision, AccelCaps, the settings file with 8, the
# surface client with shapes and the query client, and a limits file with one start (docs/gpu-driver-plan.md). Made from
# ws-surface.sh (s3 to s4b). From the computer, on the owner's OK only, the owner at the Xbox. Two GUI restarts: open programs
# close without saving.
#
#   ws-g3.sh [--dry] [--g3d] [--small-scene G5_PATH] [--wide-check G5_PATH MD5] GLD GLD_MD5 LIMITS KEXT_MD5 PLUGIN_DIR PLUGIN_MD5 CHECK_MD5 SCENE_MD5 RESULT_DIR [REFERENCE_DIR]
#     --g3d        five minutes of desktop use, then the tiny scene from --small-scene, with limits "show 2147483647 4400 1"
#     --lazy CAP   with --g3d (h4): the GLD with the lazy CPU path, limits "show 2147483647 CAP 1", logs judged by
#                  g3-log.py --g3d-lazy CAP
#     --direct CAP with --g3d (B-03): GLDriverXenos-direct, limits "direct 2147483647 CAP 1", logs judged by g3-log.py
#                  --g3d-direct CAP; needs the kernel build b01 loaded (~/b01/xenos-test screen-status answers 0). Direct
#                  checks (the screen surface read back by the GLD and compared with Tiger's framebuffer, criteria in the
#                  plan log "B-03 run prepared"): every minute of desktop use (taken if an update comes), and once with
#                  a second tiny scene after the compared one (must be taken).
#     --drive G5_PATH MD5  with --g3d (2026-12-04, runs without the owner): the five minutes of desktop use are played by
#                  desk-drive (the G5 binary at G5_PATH, its MD5) with tools/gpu/desk-use.txt, as the console user; it
#                  closes what it opens and parks the pointer at the right edge; its exit status must be 0
#     --scenes N   with --drive (A-02/B-10, 2026-12-07): instead of desk-use.txt, A-02's scenes (tools/gpu/scenes) are played
#                  N times each in the foreground, as tools/host/scenes.sh plays them (a "# warm-up" scene once unrecorded
#                  first), then ~/window-bench moves; RESULT_DIR/scenes.txt gets one line per run with wall and WindowServer
#                  CPU seconds, Finder windows before and after, desk-drive's exit and the display log's size before and
#                  after (tools/gpu/scene-split.py splits the log by it). A direct check is asked before each scene.
#     --cached     with --lazy (h8): every GPU-shown update must have been read through the cached target, and the
#                  slow-CPU latch may fire (g3-log.py --g3d-cached CAP); needs the opt-in XenosGPU of h5 loaded
#     --live-scanout G5_ARM ARM_MD5  G4e, one live WindowServer flip with the tiny scene and the same limits as g3d
#     --live-pair G5_ARM ARM_MD5     G4f, two live repaints before one flip, with the same limits
#     --live-repeat G5_ARM ARM_MD5   G4g, two checked and separately armed G4f-style frames
#     --wide-check G5_PATH MD5  lazy direct with a cap of 460800 to 1565839 (decision 22): the window check and the scene
#                  settle with the wide band (tools/gpu/settle-band.h); G5_PATH is a window-check with "settle-wide", copied
#                  to the Xbox's /tmp for the run; ~/window-check (CHECK_MD5) still does the check before anything is published
#     GLD          GLDriverXenos-alonews on the G5 (a path there); installed as GLDriverXenosLog, the name published
#     LIMITS       the limits file's line, MODE UPDATES PIXELS STARTS (g3a: "refuse 0 0 1"); /var/tmp/xenos-gld-limit, owned
#                  by windowserver, the user WindowServer runs as
#     KEXT_MD5     of /Library/OSX360Dev/XenosAccel.kext on the Xbox
#     PLUGIN_DIR   XenosNull2D.plugin on the G5 (a path there), PLUGIN_MD5 of its binary
#     CHECK_MD5    of ~/window-check on the Xbox; SCENE_MD5 of the G5 scene with --small-scene, otherwise of ~/g3/ws-scene
#     RESULT_DIR   new folder on this computer for the logs and ws-scene's copies (in RESULT_DIR/scene)
#     REFERENCE_DIR  g3a's scene copies. --small-scene captures its own reference before enabling the GLD.
# Needs on the Xbox: accel-probe, qe-probe, window-check, g3/ws-scene (home folder); screen saver off; XenosGPU loaded unless
# MODE is refuse; hands off mouse and keyboard and the pointer at the edge of the screen while the window check and
# ws-scene run; the backups of cg-config.sh. The way back always runs (Ctrl-C lets it finish), puts Apple's settings file
# back while the GUI is down and removes the limits file. Runs g3b to g3d need ~/xenos-test and ~/xenos-gpu for the GPU
# status, regression suite and heap checks. Stops at the first failure.
# Last lines: RESULT lines (what was seen), then VERDICT (whether what this script checks went as it must).
set -u
export LC_ALL=C          # numbers with a point everywhere (h4's first try: this computer's LC_NUMERIC=de_DE made mawk compare "8.8" with 60 as text)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRIVE=""; DRIVE_MD5=""; drive_binary=""; drive_script=""; drive_pid=""; SCENES=""
DRY=0; G3D=0; LAZY_CAP=""; DIRECT_CAP=""; CACHED=0; SMALL_SCENE=""; LIVE_ARM=""; LIVE_MD5=""
WIDE_CHECK=""; WIDE_CHECK_MD5=""; wide_binary=""; settle_suffix=""
LIVE_SCENE=--live-scanout; LIVE_BACKGROUND=--tiny-background; LIVE_TEST=G4e; LIVE_LOG_OPTIONS=(); LIVE_REPEAT=0
while [[ ${1:-} == --* ]]; do
  case "$1" in
    --dry) DRY=1; shift ;;
    --g3d) G3D=1; shift ;;
    --cached) CACHED=1; shift ;;
    --direct) DIRECT_CAP=${2:?pixel cap required}; [[ "$DIRECT_CAP" =~ ^[1-9][0-9]*$ ]] || { echo "--direct needs a pixel cap"; exit 2; }; shift 2 ;;
    --lazy) LAZY_CAP=${2:?pixel cap required}; [[ "$LAZY_CAP" =~ ^[1-9][0-9]*$ ]] || { echo "--lazy needs a pixel cap"; exit 2; }; shift 2 ;;
    --live-scanout|--live-pair|--live-repeat)
      [ -z "$LIVE_ARM" ] || { echo "specify one live scene"; exit 2; }
      LIVE_ARM=${2:?G5 g4e-arm path required}; LIVE_MD5=${3:?g4e-arm MD5 required}
      if [ "$1" != --live-scanout ]; then
        LIVE_SCENE=--live-pair; LIVE_BACKGROUND=--pair-background; LIVE_TEST=G4f; LIVE_LOG_OPTIONS=(--pair)
      fi
      if [ "$1" = --live-repeat ]; then LIVE_REPEAT=1; LIVE_TEST=G4g; LIVE_LOG_OPTIONS=(--repeat); fi
      shift 3 ;;
    --small-scene) SMALL_SCENE=${2:?G5 scene path required}; shift 2 ;;
    --drive) DRIVE=${2:?G5 desk-drive path required}; DRIVE_MD5=${3:?desk-drive MD5 required}; shift 3 ;;
    --scenes) SCENES=${2:?runs per scene required}; shift 2 ;;
    --wide-check) WIDE_CHECK=${2:?G5 window-check path required}; WIDE_CHECK_MD5=${3:?window-check MD5 required}
      [[ "$WIDE_CHECK_MD5" =~ ^[0-9a-f]{32}$ ]] || { echo "--wide-check needs an MD5"; exit 2; }; shift 3 ;;
    *) echo "unknown option $1"; exit 2 ;;
  esac
done
USAGE="usage: ws-g3.sh [--dry] [--g3d [--lazy CAP [--cached] | --direct CAP] [--drive G5_PATH MD5] | {--live-scanout|--live-pair|--live-repeat} G5_ARM ARM_MD5] [--small-scene G5_PATH] [--wide-check G5_PATH MD5] GLD GLD_MD5 LIMITS KEXT_MD5 PLUGIN_DIR PLUGIN_MD5 CHECK_MD5 SCENE_MD5 RESULT_DIR [REFERENCE_DIR]"
GLD=${1:?$USAGE}; GLDMD5=${2:?$USAGE}; LIMITS=${3:?$USAGE}; KEXT=${4:?$USAGE}; PLUGIN=${5:?$USAGE}; PLUGINMD5=${6:?$USAGE}
CHECK=${7:?$USAGE}; SCENE=${8:?$USAGE}; OUT=${9:?$USAGE}; REFERENCE=${10:-}
LIMITFILE=/var/tmp/xenos-gld-limit
MODE=${LIMITS%% *}
# After a direct limits line, optional words in this order: "paced" (B-09, b05: the GLD waits for the scanout before each
# direct update), "cache" (B-06: GPU copies of the copy sources kept between updates), "lazy" (b06) and "shrink" (B-04:
# shrinking nearest stretched copies taken) and "pictures" (B-05: drawings not understood as copies of the CPU picture); the
# last two also after check or show; then "alphazero" (decision 16, route 1; used after direct only); the checks below use
# the line without them.
PACED=$(printf '%s\n' "$LIMITS" | sed -nE 's/^(refuse|check|show|direct) [0-9]+ [0-9]+ 1(( paced)?( cache)?( lazy)?( private)?( shrink)?( pictures)?( alphazero)?( texlog)?( doubles)?( stagetime)?( reuse)?( quick)?( part)?)$/\2/p')
case "$MODE:$PACED" in direct:*|*:|check:\ shrink|show:\ shrink|check:\ pictures|show:\ pictures|check:\ shrink\ pictures|show:\ shrink\ pictures) ;; *) echo "LIMITS: \"$PACED\" only after direct"; exit 2 ;; esac
LIMITS_BASE=${LIMITS%"$PACED"}
echo "$LIMITS_BASE" | grep -Eq '^(refuse|check|show|direct) [0-9]+ [0-9]+ 1$' || { echo "LIMITS must be MODE UPDATES PIXELS 1 [paced] [cache] [lazy] [private] [shrink] [pictures] [alphazero] [texlog] [doubles] [stagetime] [reuse] [quick] [part]"; exit 2; }
full_checks=0; comparison_option=(); window_check_args=
[ "$MODE" != check ] || full_checks=1
if [ -n "$SMALL_SCENE" ]; then
  [ "$MODE" != refuse ] && [ -z "$REFERENCE" ] || { echo '--small-scene requires check or show mode and captures its own reference'; exit 2; }
  REFERENCE="$OUT/reference-scene"
  full_checks=1
  if [ "$MODE" = check ]; then comparison_option=(--require-comparison); else comparison_option=(--g3c); fi
fi
[ -z "$LAZY_CAP" ] || [ $G3D = 1 ] || { echo "--lazy needs --g3d"; exit 2; }
[ $CACHED = 0 ] || [ -n "$LAZY_CAP" ] || { echo "--cached needs --lazy"; exit 2; }
[ -z "$DIRECT_CAP" ] || { [ $G3D = 1 ] && [ -z "$LAZY_CAP" ]; } || { echo "--direct needs --g3d and no --lazy"; exit 2; }
[ -z "$DRIVE" ] || [ $G3D = 1 ] || { echo "--drive needs --g3d"; exit 2; }
[ -z "$SCENES" ] || { [ -n "$DRIVE" ] && [[ "$SCENES" =~ ^[1-9]$ ]]; } || { echo "--scenes needs --drive and 1 to 9 runs"; exit 2; }
WINDOW_BENCH_MD5=70e2d4b977cf72dd098325c917cd95cf   # ~/window-bench on the Xbox (built 2026-11-30, phase 3's figures)
[ "$MODE" != direct ] || [ -n "$DIRECT_CAP" ] || { echo "direct mode needs --direct"; exit 2; }
if [ -n "$LIVE_ARM" ]; then
  [ $G3D = 0 ] && [ -n "$SMALL_SCENE" ] && [ "$LIMITS" = 'show 2147483647 4400 1' ] &&
    [[ "$LIVE_MD5" =~ ^[0-9a-f]{32}$ ]] || { echo "invalid $LIVE_TEST arguments"; exit 2; }
elif [ $G3D = 1 ]; then
  g3d_cap=${LAZY_CAP:-${DIRECT_CAP:-4400}}; g3d_mode=show; [ -z "$DIRECT_CAP" ] || g3d_mode=direct
  [ -n "$SMALL_SCENE" ] && [ "$LIMITS_BASE" = "$g3d_mode 2147483647 $g3d_cap 1" ] || {
    echo "--g3d needs --small-scene and '$g3d_mode 2147483647 $g3d_cap 1'"; exit 2;
  }
  if [ -n "$DIRECT_CAP" ] && [[ " $PACED " == *" lazy "* ]]; then
    comparison_option=(--g3d-direct-lazy "$DIRECT_CAP" "$OUT/scene-steps.log" "$OUT/scene")   # B-03's next form (b07)
    # Tiger's framebuffer is stale on purpose: the window check settles it with a band window the GLD must refuse (b07-6)
    # The band must be larger than the cap, so the GLD refuses it (tools/gpu/settle-band.h; decision 22 added the wide one)
    if [ "$DIRECT_CAP" -lt 460800 ]; then
      window_check_args=" settle"
      [ -z "$WIDE_CHECK" ] || { echo "--wide-check is for caps of 460800 and more; under them the band of window-check settle"; exit 2; }
    elif [ "$DIRECT_CAP" -lt 1565840 ]; then
      window_check_args=" settle-wide"; settle_suffix=-wide
      [ -n "$WIDE_CHECK" ] || { echo "--direct with lazy and a cap of 460800 or more needs --wide-check (the wide settle band)"; exit 2; }
    else
      echo "--direct with lazy needs a cap under 1565840 (the wide settle band, tools/gpu/settle-band.h)"; exit 2
    fi
  elif [ -n "$DIRECT_CAP" ]; then comparison_option=(--g3d-direct "$DIRECT_CAP" "$OUT/scene-steps.log" "$OUT/scene")
  elif [ -n "$LAZY_CAP" ] && [ $CACHED = 1 ]; then comparison_option=(--g3d-cached "$LAZY_CAP" "$OUT/scene-steps.log" "$OUT/scene")
  elif [ -n "$LAZY_CAP" ]; then comparison_option=(--g3d-lazy "$LAZY_CAP" "$OUT/scene-steps.log" "$OUT/scene")
  else comparison_option=(--g3d "$OUT/scene-steps.log" "$OUT/scene"); fi
elif [ $full_checks = 1 ]; then
  [ "$LIMITS" = "$MODE 20 32768 1" ] && [ -n "$REFERENCE" ] || { echo "$MODE mode needs '$MODE 20 32768 1' and a scene reference"; exit 2; }
  if [ -z "$SMALL_SCENE" ]; then
    for n in 0 1 2 3 4; do
      [ -s "$REFERENCE/step$n" ] || { echo "missing reference copy $REFERENCE/step$n"; exit 2; }
    done
  fi
fi
DIR=/Library/OSX360Dev/XenosAccel.kext
ID=fish.goldfish64.osx360.XenosAccel
TARGET=/System/Library/Extensions/XenosNull2D.plugin
BUNDLE=/System/Library/Extensions/GLDriverXenosLog.bundle
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else $shield timeout 90 ssh $S xbox "$1"; fi; }
step() { echo "== $*"; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else $shield timeout 120 "$@"; fi; }
[ $DRY = 1 ] || { [ ! -e "$OUT" ] || { echo "$OUT exists"; exit 2; }; mkdir -p "$OUT"; }
ws_command='ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1'
ws() { xbox "$ws_command"; }
crashlogs='ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep -c crash'
paniclog='if [ -f /Library/Logs/panic.log ]; then md5 -q /Library/Logs/panic.log; else echo absent; fi'

installed=0; gldin=0; edited=0; loaded=0; limited=0; ending=0; interrupted=0; shield=""; verdict="NOT FINISHED"; server=""
[ -z "$WIDE_CHECK" ] || [ "$window_check_args" = " settle-wide" ] || { echo "--wide-check needs --g3d, --direct with lazy and a cap of 460800 or more"; exit 2; }
scene_binary=""; scene_directory=""; scene_program='./g3/ws-scene'; live_binary=""

drop_scene_copies() {
  [ -z "$scene_directory" ] || xbox "cd '$scene_directory' && for n in 0 1 2 3 4; do [ ! -e step\$n ] || rm step\$n || exit 1; done && cd / && rmdir '$scene_directory'" || return 1
  scene_directory=""
}

capture_scene() {
  local destination=$1 display_log=${2:-} status n prefix=""
  if [ $DRY = 1 ]; then
    if [ -n "$LIVE_ARM" ] && [ -n "$display_log" ]; then prefix="sudo G4E_ARM WINDOWSERVER_PID && "; fi
    xbox "cd; $prefix$scene_program TEMP_DIR"
    return
  fi
  scene_directory=$(xbox 'mktemp -d /tmp/ws-g3-copies.XXXXXX') || return 2
  if [ -n "$display_log" ]; then
    if [ -n "$LIVE_ARM" ]; then prefix="sudo '$live_binary' '$server' && "; fi
    xbox "cd; $prefix$scene_program '$scene_directory' '$display_log'"
  else
    xbox "cd; $scene_program '$scene_directory'"
  fi
  status=$?
  if [ "$status" = 0 ]; then
    mkdir -p "$destination" || return 2
    for n in 0 1 2 3 4; do xbox "cat '$scene_directory/step$n'" > "$destination/step$n" || return 2; done
  fi
  drop_scene_copies || return 2
  return "$status"
}
capture_background() {
  if [ $DRY = 1 ]; then xbox "cd; '$scene_binary' $LIVE_BACKGROUND"; return; fi
  xbox "cd; '$scene_binary' $LIVE_BACKGROUND" > "$1"
}
run_scene() {
  local suffix=$1 display_log="" scene_status
  if [ $G3D = 1 ] || [ -n "$LIVE_ARM" ]; then display_log="/var/tmp/xenos-display.$server.log"; fi
  if [ $DRY = 0 ] && [ -n "$display_log" ]; then
    capture_scene "$OUT/scene$suffix" "$display_log" | tee "$OUT/scene-steps$suffix.log"
    scene_status=${PIPESTATUS[0]}
  else
    capture_scene "$OUT/scene$suffix" "$display_log"; scene_status=$?
  fi
  if [ "$scene_status" = 3 ]; then
    [ -z "$suffix" ] || stopped "the second scene was covered or the pointer was in the way"
    verdict="NOT STARTED: ws-scene window covered or pointer in the way"; exit 1
  fi
  [ "$scene_status" = 0 ] || stopped "ws-scene$suffix"
}
verify_live_restoration() {
  xbox 'cd; sudo ./xenos-gpu flip stats | grep -E "^flip: off, 1 flips, 0 late, [0-9]+ retries, 0 failed" &&
    for offset in 2840 6110; do sudo ./xenos-gpu read "$offset" | grep -Fx "0x$offset = 0x1f800000" || exit 1; done' ||
    stopped "$LIVE_TEST flip or desktop scanout restoration"
}
verify_scene_desktop() {
  if [ $DRY = 0 ]; then
    four=$(ws); [ "$four" = "$server" ] || stopped "WindowServer $server became $four"
    now=$(xbox "$crashlogs"); [ "$now" = "$crashes" ] || stopped "crash logs: $crashes before, $now now"
  fi
  state=$(xbox 'cd; ./qe-probe') || stopped "qe-probe"
  echo "$state"
  if [ $DRY = 0 ] && [ $full_checks = 1 ]; then
    grep -q '^server states: GL compositor (7) 1,' <<< "$state" && grep -q 'Quartz Extreme on$' <<< "$state" ||
      stopped "GL compositor or Quartz Extreme is off"
  fi
}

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
      for f in $(xbox 'cd /var/tmp && ls xenos-gld.*.log 2>/dev/null'); do xbox "sudo cat /var/tmp/$f" > "$OUT/$f"; done
      xbox 'sudo rm -f /var/tmp/xenos-gld.*.log'
    fi
  fi
  if [ $limited = 1 ]; then              # before the GUI starts again: no start for a WindowServer started later
    [ $DRY = 1 ] || xbox "echo \"limits file at the end: \$(sudo cat $LIMITFILE 2>&1)\"" | tee "$OUT/limits-after.txt"     # the GLD writes it 0600
    xbox "sudo rm -f $LIMITFILE $LIMITFILE.new /var/tmp/xenos-direct-check; ls $LIMITFILE $LIMITFILE.new 2>/dev/null && { echo 'FAIL limits file still there'; exit 1; }; echo 'limits file removed'" || good=1
  fi
  if [ $gldin = 1 ] && [ $DRY = 0 ]; then
    for f in $(xbox 'cd /var/tmp && ls xenos-display.*.log 2>/dev/null'); do xbox "sudo cat /var/tmp/$f" > "$OUT/$f"; done
    xbox 'sudo rm -f /var/tmp/xenos-display.*.log'
  fi
  if [ $edited = 1 ]; then              # before the GUI starts again
    tool "$HERE/tools/host/cg-config.sh" restore || { echo "FAIL restore of the settings file, once more"; good=1; tool "$HERE/tools/host/cg-config.sh" restore || echo "FAIL restore: use cg-config.sh restore, then xbox-gui.sh restart"; }
    tool "$HERE/tools/host/cg-config.sh" verify || good=1
  fi
  if [ $loaded = 1 ]; then
    if [ $DRY = 0 ]; then
      sleep 3                           # syslogd
      $shield ssh $S xbox "tail -n +\$((\$(cat /tmp/ws-g3.mark) + 1)) /var/log/system.log | grep -E 'kernel.*(XenosAccel|XenosGPU: (GPU hang|stall|live compositor scanout)|panic|kmod|kld)'" > "$OUT/kernel.log"
      $shield ssh $S xbox "n=\$(cat /tmp/ws-g3.wsmark); [ \$(grep -c '' /var/log/windowserver.log) -ge \$n ] || n=0; tail -n +\$((n + 1)) /var/log/windowserver.log" > "$OUT/windowserver.log"
      echo "kernel log $(wc -l < "$OUT/kernel.log") lines, windowserver.log $(wc -l < "$OUT/windowserver.log") lines, plug-in log $(wc -l < "$OUT/plugin.log" 2>/dev/null) lines"
    fi
    xbox 'cd; ./accel-probe --keys > probe-after; grep -v XenosWindowServerFramebufferPID probe-before > probe-b; grep -v XenosWindowServerFramebufferPID probe-after > probe-a; cmp probe-b probe-a && echo "state same (WindowServer number left out)"; s=$?; [ $s = 0 ] || diff probe-b probe-a; rm -f probe-a probe-b; exit $s' || { echo "FAIL state differs"; good=1; }
    tool "$HERE/tools/host/xbox-gui.sh" start || { echo "FAIL GUI start, once more"; good=1; tool "$HERE/tools/host/xbox-gui.sh" start || echo "FAIL GUI start: use xbox-gui.sh start again"; }
    tool "$HERE/tools/host/xbox-gui.sh" status
  fi
  loaded=0; installed=0; gldin=0; edited=0; limited=0; shield=""
  [ $ending = 1 ] || trap 'exit 130' INT TERM
  return $good
}
back() {
  local status=$?
  ending=1
  trap - EXIT
  trap 'interrupted=1' INT TERM
  [ $loaded$installed$gldin$edited$limited = 00000 ] || wayback || verdict="$verdict, and the way back was not clean"
  drop_scene_copies || { verdict="$verdict, temporary scene copies remain"; status=1; }
  [ -z "$scene_binary" ] || xbox "rm '$scene_binary'" || { verdict="$verdict, temporary scene binary remains"; status=1; }
  [ -z "$wide_binary" ] || xbox "rm '$wide_binary'" || { verdict="$verdict, temporary window-check remains"; status=1; }
  [ -z "$live_binary" ] || xbox "sudo rm -f '$live_binary'" || { verdict="$verdict, temporary arm helper remains"; status=1; }
  [ -z "${drive_pid:-}" ] || { kill $drive_pid 2>/dev/null; xbox "kill \$(ps -axwwo pid,command | awk '/ws-g3-desk-drive/ && !/awk/ {print \$1}') 2>/dev/null"; }
  [ -z "$drive_binary" ] || xbox "rm -rf '$drive_binary' '$drive_script'" || { verdict="$verdict, temporary desk-drive remains"; status=1; }
  xbox 'ls -la ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter | grep crash; ls /Library/Logs/panic.log 2>&1; ls /var/tmp; rm -f /tmp/ws-g3.mark /tmp/ws-g3.wsmark'
  echo "VERDICT $verdict"
  exit "$status"
}
trap back EXIT
trap 'exit 130' INT TERM
stopped() { verdict="FAIL $1"; echo "$verdict"; exit 1; }
DIRECT_CHECK=/var/tmp/xenos-direct-check
# B-03: asks the GLD to compare the screen surface with the framebuffer at its next update (the GLD, as windowserver, removes
# the file in the sticky /var/tmp, so the file is that user's)
direct_check() {
  [ -n "$DIRECT_CAP" ] || return 0
  xbox "sudo touch $DIRECT_CHECK && sudo chown windowserver:windowserver $DIRECT_CHECK" || stopped "direct check request"
}
direct_check_taken() {
  [ -n "$DIRECT_CAP" ] && [ $DRY = 0 ] || return 0
  xbox "for i in 1 2 3 4 5 6 7 8 9 10; do [ -e $DIRECT_CHECK ] || exit 0; sleep 1; done; exit 1" || stopped "no update took the direct check ($1)"
}

g3d_desktop_probe() {
  local command status
  command="current=\$($ws_command)
    if [ \"\$current\" != '$server' ]; then
      echo \"expected WindowServer $server, found \$current\"
      exit 3
    fi
    cd; ./xenos-test status || exit 4
    log=/var/tmp/xenos-display.$server.log; test -r \"\$log\" || exit 5
    grep -m 1 -E '^display: (given up|update [0-9]+: nothing shown|comparison [0-9]+: [0-9]+ pixels, ([1-9][0-9]* wrong|0 wrong, [1-9][0-9]* outside))' \"\$log\"
    [ \"\$?\" = 1 ] || exit 5"
  xbox "$command"; status=$?
  if [ "$status" = 255 ] || [ "$status" = 124 ]; then
    echo "SSH interrupted the read-only desktop check. Retrying once."
    sleep 1
    xbox "$command"; status=$?
  fi
  case "$status" in
    0) return 0 ;;
    3) stopped "WindowServer changed during desktop use" ;;
    4) stopped "GPU status during desktop use" ;;
    5) stopped "display log during desktop use" ;;
    *) stopped "could not verify desktop state over SSH" ;;
  esac
}

step "state before"
scene_check="w=\$(md5 -q ./g3/ws-scene) && [ \"\$w\" = '$SCENE' ] && echo \"ws-scene \$w\" || exit 1"
[ -z "$SMALL_SCENE" ] || scene_check=:
xbox 'ioreg -p IODeviceTree -w0 -n chosen | grep -o "BootXCacheHits\" = <[0-9a-f]*>" | tr -d "\\\"" | sed "s/^/boot: /"'   # the kind of boot (CLAUDE.md s12)
xbox "date; cd; ls -d ./accel-probe ./qe-probe ./window-check || exit 1; kextstat | grep -i XenosAccel && exit 1
  k=\$(md5 -q $DIR/Contents/MacOS/XenosAccel); c=\$(md5 -q ./window-check); echo \"kext \$k, window-check \$c\"
  [ \$k = $KEXT ] && [ \$c = $CHECK ] || exit 1
  $scene_check
  kextstat | grep -q XenosGPU && echo 'XenosGPU loaded' || { echo 'XenosGPU not loaded'; [ $MODE = refuse ] || exit 1; }
  if [ $MODE = direct ]; then ./b01/xenos-test screen-status | grep '^screen-status: 0 after' || exit 1; fi
  ls -d $TARGET $BUNDLE $LIMITFILE 2>/dev/null && exit 1
  ls /var/tmp | grep -q '^xenos-' && exit 1
  ps -axco command | grep '^ScreenSaverEngine' && exit 1
  ./accel-probe --keys > probe-before; ./qe-probe
  ps -axww -o pid,lstart,command | grep -E '\.app/Contents|WindowServer -d' | grep -v grep | cut -c1-110; ls /var/tmp; exit 0" || { verdict="NOT STARTED: state not as expected"; exit 1; }
tool "$HERE/tools/host/cg-config.sh" verify || { verdict="NOT STARTED: the settings file"; exit 1; }
crashes=$(xbox "$crashlogs")
if [ $full_checks = 1 ]; then
  step "GPU and panic log before the run"
  xbox 'cd; md5 ./xenos-test ./xenos-gpu && ./xenos-test status && ./xenos-gpu mem stats' || { verdict="NOT STARTED: GPU or test tools unavailable"; exit 1; }
  panic_before=$(xbox "$paniclog") || { verdict="NOT STARTED: cannot read the panic log state"; exit 1; }
fi
if [ -n "$LIVE_ARM" ] && [ $DRY = 0 ]; then
  xbox 'cd; ./xenos-gpu mem stats' > "$OUT/g4e-heap-before.txt" || stopped "G4e initial heap"
fi

step "window check without anything published (hands off)"
xbox 'cd; ./window-check' || { verdict="NOT STARTED: the window check fails without anything published"; exit 1; }

if [ -n "$DRIVE" ] && [ $DRY = 0 ]; then
  step "stage desk-drive and its script"
  drive_binary=$(xbox 'mktemp /tmp/ws-g3-desk-drive.XXXXXX') && drive_script=$(xbox 'mktemp /tmp/ws-g3-desk-use.XXXXXX') ||
    stopped "reserve the desk-drive files"
  printf -v drive_source '%q' "$DRIVE"
  (set -o pipefail; timeout 60 ssh $S g5 "cat $drive_source" | xbox "cat > '$drive_binary' && chmod 700 '$drive_binary' && [ \"\$(md5 -q '$drive_binary')\" = '$DRIVE_MD5' ]") ||
    stopped "copy or checksum of desk-drive"
  if [ -n "$SCENES" ]; then
    # drive_script becomes the folder of the scenes (removed with -rf at the end)
    xbox "rm -f '$drive_script' && mkdir -m 700 '$drive_script'" || stopped "folder for the scenes"
    tar cf - -C "$HERE/tools/gpu/scenes" . | xbox "cd '$drive_script' && tar xf -" || stopped "copy of the scenes"
    xbox "[ \"\$(md5 -q ~/window-bench)\" = $WINDOW_BENCH_MD5 ]" || stopped "~/window-bench is not $WINDOW_BENCH_MD5"
    echo "desk-drive $DRIVE_MD5, scenes $(cat "$HERE"/tools/gpu/scenes/[0-9][0-9]-*.txt | md5sum | cut -c1-32), $SCENES runs each, window-bench $WINDOW_BENCH_MD5"
  else
    xbox "cat > '$drive_script'" < "$HERE/tools/gpu/desk-use.txt" || stopped "copy of desk-use.txt"
    echo "desk-drive $DRIVE_MD5, desk-use.txt $(md5sum < "$HERE/tools/gpu/desk-use.txt" | cut -c1-32)"
  fi
fi

if [ -n "$SMALL_SCENE" ]; then
  step "stage the small scene and capture its reference with GL off"
  if [ $DRY = 1 ]; then
    echo "DRY copy $SMALL_SCENE from the G5 and check its MD5"
    scene_binary=/tmp/ws-g3-small-scene.DRY
  else
    baseline=$(xbox 'cd; ./qe-probe') && grep -q '^server states: GL compositor (7) 0,' <<< "$baseline" && grep -q 'Quartz Extreme off$' <<< "$baseline" || stopped "the reference needs GL off"
    scene_binary=$(xbox 'mktemp /tmp/ws-g3-small-scene.XXXXXX') || stopped "reserve the scene binary"
    printf -v scene_source '%q' "$SMALL_SCENE"
    (set -o pipefail; timeout 60 ssh $S g5 "cat $scene_source" | xbox "cat > '$scene_binary' && chmod 700 '$scene_binary' && [ \"\$(md5 -q '$scene_binary')\" = '$SCENE' ]") || stopped "copy or checksum of the scene binary"
  fi
  if [ -n "$WIDE_CHECK" ]; then
    if [ $DRY = 1 ]; then
      echo "DRY copy $WIDE_CHECK from the G5 and check its MD5 $WIDE_CHECK_MD5"
      wide_binary=/tmp/ws-g3-window-check.DRY
    else
      wide_binary=$(xbox 'mktemp /tmp/ws-g3-window-check.XXXXXX') || stopped "reserve the wide window-check"
      printf -v wide_source '%q' "$WIDE_CHECK"
      (set -o pipefail; timeout 60 ssh $S g5 "cat $wide_source" | xbox "cat > '$wide_binary' && chmod 700 '$wide_binary' && [ \"\$(md5 -q '$wide_binary')\" = '$WIDE_CHECK_MD5' ]") || stopped "copy or checksum of the wide window-check"
    fi
  fi
  scene_program="'$scene_binary' --small"
  if [ -n "$LIVE_ARM" ]; then
    scene_program="'$scene_binary' $LIVE_SCENE"
    if [ $DRY = 1 ]; then
      echo "DRY copy $LIVE_ARM from the G5 and check its MD5"
    else
      live_binary=$(xbox 'mktemp /tmp/ws-g4e-arm.XXXXXX') || stopped "reserve the arm helper"
      printf -v arm_source '%q' "$LIVE_ARM"
      (set -o pipefail; timeout 60 ssh $S g5 "cat $arm_source" | xbox "cat > '$live_binary' && sudo chown root:wheel '$live_binary' && sudo chmod 755 '$live_binary' && [ \"\$(md5 -q '$live_binary')\" = '$LIVE_MD5' ]") ||
        stopped "copy or checksum of the arm helper"
    fi
    capture_background "$OUT/reference-background" || stopped "capture of the GL-off background"
  elif [ $G3D = 1 ]; then
    scene_program="'$scene_binary' --tiny"
    step "capture the tiny scene background with GL off"
    capture_background "$OUT/reference-background" || stopped "capture of the GL-off background"
  fi
  capture_scene "$REFERENCE" || { verdict="NOT STARTED: could not capture the small scene reference"; exit 1; }
  if [ $LIVE_REPEAT = 1 ]; then
    scene_program="'$scene_binary' --live-pair-next"
    capture_scene "$OUT/reference-scene-2" || { verdict="NOT STARTED: could not capture the second scene reference"; exit 1; }
    scene_program="'$scene_binary' $LIVE_SCENE"
  fi
  # lazy direct (b07-6c): the scene and its background read the shown picture through the band window (the reference is
  # captured above as always)
  if [ -n "$window_check_args" ] && [ $G3D = 1 ] && [ -z "$LIVE_ARM" ]; then
    scene_program="'$scene_binary' --tiny-settle$settle_suffix"; LIVE_BACKGROUND=--tiny-background-settle$settle_suffix
  fi
fi

step "install the plug-in"
if [ $DRY = 1 ]; then echo "DRY copy $PLUGIN from the G5"; else
  installed=1
  timeout 60 ssh $S g5 "cd '$PLUGIN/..' && tar cf - XenosNull2D.plugin" | timeout 60 ssh $S xbox "cd /tmp && tar xf - 2>/dev/null &&
    sudo cp -R XenosNull2D.plugin /System/Library/Extensions/ && rm -rf XenosNull2D.plugin && sudo chown -R root:wheel $TARGET &&
    sudo chmod -R go-w $TARGET && [ \$(md5 -q $TARGET/Contents/MacOS/XenosNull2D) = $PLUGINMD5 ]" || stopped "install"
fi

keys="--key XenosAccelPublish --key XenosAccelPlugIn --key XenosAccelRevision --key XenosAccelSurface --key XenosAccelSurfaceShape"
keys="$keys --key XenosAccelSurfaceQuery --key XenosAccelLogGLD --key XenosAccelCaps"
what="shapes accepted, query client; AccelCaps and the GLD for GPU alone, limits \"$LIMITS\""
step "install the GLD for GPU alone as GLDriverXenosLog"
if [ $DRY = 1 ]; then echo "DRY copy $GLD from the G5"; else
  gldin=1
  timeout 60 ssh $S g5 "cat '$GLD'" | timeout 60 ssh $S xbox "cat > /tmp/gld-binary && sudo mkdir -p $BUNDLE/Contents/MacOS &&
    sudo cp /tmp/gld-binary $BUNDLE/Contents/MacOS/GLDriverXenosLog && sudo chown -R root:wheel $BUNDLE &&
    sudo chmod -R go-w $BUNDLE && sudo chmod 755 $BUNDLE/Contents/MacOS/GLDriverXenosLog && rm /tmp/gld-binary &&
    [ \$(md5 -q $BUNDLE/Contents/MacOS/GLDriverXenosLog) = $GLDMD5 ]" || stopped "GLD install"
fi
step "limits file: $LIMITS (WindowServer's user's, one start)"
# WindowServer runs as windowserver (uid 88), and the GLD uses the start by renaming a new file over this one: in /var/tmp
# (sticky) only the owner may do that, so the file is that user's (found 2026-12-02 before the first run).
limited=1
xbox "echo '$LIMITS' > /tmp/ws-g3.limit && sudo cp /tmp/ws-g3.limit $LIMITFILE && rm /tmp/ws-g3.limit && sudo chown windowserver:windowserver $LIMITFILE &&
  sudo chmod 644 $LIMITFILE && ls -l $LIMITFILE && [ \"\$(cat $LIMITFILE)\" = '$LIMITS' ]" || stopped "limits file"
step "settings file: 8"
edited=1
tool "$HERE/tools/host/cg-config.sh" edit || stopped "edit of the settings file"

step "publish: accelerator, plug-in, revision, surface client; $what"
xbox "grep -c '' /var/log/system.log > /tmp/ws-g3.mark; grep -c '' /var/log/windowserver.log > /tmp/ws-g3.wsmark; exit 0" || stopped "mark"
loaded=1
tool "$HERE/tools/host/gpu-dev.sh" XenosAccel load $keys --wait 1 || stopped "load"
xbox 'kextstat | grep XenosAccel || exit 1; cd; ./accel-probe | head -8' || stopped "not loaded"

step "GUI restart with the surface client published"
restart=$(tool "$HERE/tools/host/xbox-gui.sh" restart); restart_status=$?
echo "$restart"
[ $restart_status = 0 ] || stopped "the desktop did not come up"
if [ $DRY = 0 ] && [ $full_checks = 1 ]; then
  awk '/^desktop after / && $3 <= 60 { ok = 1 } END { exit !ok }' <<< "$restart" || stopped "desktop took more than 60 seconds or timing is missing"
fi
tool "$HERE/tools/host/xbox-gui.sh" status

step "watch (20 s), then a window check (hands off)"
if [ $DRY = 0 ]; then
  one=$(ws); sleep 10; two=$(ws); sleep 10; three=$(ws)
  echo "WindowServer $one, $two, $three"
  [ -n "$one" ] && [ "$one" = "$two" ] && [ "$two" = "$three" ] || stopped "WindowServer is not stable"
  server=$one
fi
if [ $full_checks = 1 ]; then xbox 'cd; ./xenos-test status' || stopped "GPU status after the GUI restart"; fi
if [ -n "$wide_binary" ]; then xbox "cd; '$wide_binary'$window_check_args" || stopped "the picture does not change as it must"
else xbox "cd; ./window-check$window_check_args" || stopped "the picture does not change as it must"; fi
if [ $full_checks = 1 ]; then xbox 'cd; ./xenos-test status' || stopped "GPU status after window-check"; fi
# A-02/B-10 (--scenes): one run of a scene (or window-bench moves) in an SSH session that stays open, as scenes.sh does;
# prints "NAME RUN SECONDS WS_CPU_SECONDS WINDOWS_BEFORE WINDOWS_AFTER EXIT LOG_BYTES_BEFORE LOG_BYTES_AFTER".
scene_run() {
  local name=$1 run=$2 play
  if [ "$name" = window-bench ]; then play="./window-bench moves > '$drive_script/window-bench.$run.txt' 2>&1"
  else play="'$drive_binary' < '$drive_script/$name.txt' > '$drive_script/$name.$run.log' 2>&1"; fi
  if [ $DRY = 1 ]; then echo "DRY scene $name run $run: $play"; return 0; fi
  $shield timeout 300 ssh $S xbox "cd; run=$run; log=/var/tmp/xenos-display.$server.log
    cpu() { ps -axwwo time,command | awk '\$2 ~ /WindowServer\$/ {print \$1}' | tail -1 | awk -F: '{ if (NF == 3) print \$1 * 3600 + \$2 * 60 + \$3; else print \$1 * 60 + \$2 }'; }
    windows() { osascript -e 'tell application \"Finder\" to count Finder windows'; }
    b0=\$(stat -f %z \$log); w0=\$(windows); c0=\$(cpu); t0=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time')
    $play; status=\$?
    t1=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time'); c1=\$(cpu); w1=\$(windows); b1=\$(stat -f %z \$log)
    echo \"$name $run \$(echo \"\$t1 - \$t0\" | bc) \$(echo \"\$c1 - \$c0\" | bc) \$w0 \$w1 \$status \$b0 \$b1\"" < /dev/null
}
play_scenes() {
  local file name number run line failed=0 table="$OUT/scenes.txt" warm="$OUT/scenes-warm-up.txt"
  [ $DRY = 0 ] || { table=/dev/null; warm=/dev/null; }
  echo "name run seconds ws_cpu_seconds finder_windows_before after exit log_bytes_before after" > "$table"
  for file in "$HERE"/tools/gpu/scenes/[0-9][0-9]-*.txt; do
    name=$(basename "$file" .txt); number=$((10#${name%%-*}))
    [ $number = 1 ] || direct_check
    if grep -qx '# warm-up' "$file"; then
      line=$(scene_run "$name" 0) || true; echo "$line (warm-up, not counted)" | tee -a "$warm"
    fi
    for run in $(seq 1 "$SCENES"); do
      line=$(scene_run "$name" "$run") || line="$name $run ssh-failed"
      echo "$line" | tee -a "$table"
      set -- $line
      if [ $DRY = 0 ] && { [ "${7:-1}" != 0 ] || [ "${5:-x}" != "${6:-y}" ]; }; then failed=$((failed + 1)); fi
    done
    g3d_desktop_probe
  done
  line=$(scene_run window-bench 1) || line="window-bench 1 ssh-failed"
  echo "$line" | tee -a "$table"
  [ $DRY = 1 ] || xbox "cat '$drive_script/window-bench.1.txt'" | tee "$OUT/window-bench.txt"
  [ $DRY = 1 ] || xbox "cd '$drive_script' && tar cf - *.log" > "$OUT/scene-drive-logs.tar"
  g3d_desktop_probe
  echo "RESULT scenes: $failed runs failed (desk-drive not 0, or Finder windows left open)"
}

if [ $G3D = 1 ]; then
 if [ -n "$SCENES" ]; then
  step "A-02's scenes, $SCENES times each, then window-bench moves (hands off)"
  xbox 'say "The scene test is starting now."' || stopped "scene test start cue"
  play_scenes
 else
  step "use the desktop for five minutes: open, move, scroll and close windows, use menus and the Dock"
  xbox 'say "The five minute desktop test is starting now."' || stopped "desktop test start cue"
  if [ $DRY = 0 ]; then
    if [ -n "$DRIVE" ]; then
      # From the host, in an SSH session that stays open: a process detached from its SSH session on Tiger loses the login's
      # bootstrap context, and every osascript it starts fails (b03-3: bootstrap_register failed 1100, 279 failures).
      timeout 420 ssh $S xbox "cd; '$drive_binary' < '$drive_script'; echo \"desk-drive exit \$?\"" > "$OUT/desk-drive.out" 2>&1 < /dev/null &
      drive_pid=$!
      echo "desk-drive started"
    fi
    started=$SECONDS
    minute=0
    while [ $((SECONDS - started)) -lt 300 ]; do
      sleep 10
      g3d_desktop_probe
      if [ $(( (SECONDS - started) / 60 )) -gt $minute ]; then minute=$(( (SECONDS - started) / 60 )); direct_check; fi
    done
    echo "RESULT desktop use: $((SECONDS - started)) seconds"
    if [ -n "$DRIVE" ]; then
      for i in $(seq 60); do kill -0 $drive_pid 2>/dev/null || break; sleep 1; done
      kill -0 $drive_pid 2>/dev/null && { kill $drive_pid; echo "desk-drive still running after 60 s more: stopped" >> "$OUT/desk-drive.out"; }
      wait $drive_pid
      drive_pid=""
      grep -v 'CFMessagePort\|bootstrap_defs\|CFLog' "$OUT/desk-drive.out" | tail -5
      grep -qx 'desk-drive exit 0' "$OUT/desk-drive.out" || stopped "desk-drive did not finish cleanly"
    fi
  fi
 fi
  step "close the test windows and put the pointer at the edge for the tiny scene (30 s)"
  xbox 'say "Desktop use is complete. Clear windows from the middle of the left side of the screen, and park the pointer."' || stopped "desktop test end cue"
  [ $DRY = 1 ] || sleep 30
  step "verify the tiny scene background before opening the window"
  capture_background "$OUT/show-background" || stopped "capture of the show-mode background"
  tool python3 "$HERE/tools/gpu/ws-scene.py" --background "$OUT/reference-background" "$OUT/show-background"
  background_status=$?
  if [ "$background_status" = 1 ]; then
    step "background differs (30 s to put the desktop back as it was before the test)"
    xbox 'say "A window or its shadow is in the tiny scene area. Please move it away from that area and park the pointer."' || stopped "tiny scene setup cue"
    sleep 30
    g3d_desktop_probe
    capture_background "$OUT/show-background-retry" || stopped "recapture of the show-mode background"
    tool python3 "$HERE/tools/gpu/ws-scene.py" --background "$OUT/reference-background" "$OUT/show-background-retry" ||
      stopped "tiny scene background differs from the GL-off reference"
  elif [ "$background_status" != 0 ]; then
    stopped "invalid tiny scene background capture"
  fi
fi
if [ -n "$LIVE_ARM" ]; then
  step "verify the $LIVE_TEST scene background and the 1080p scanout before arming"
  capture_background "$OUT/show-background" || stopped "capture of the $LIVE_TEST background"
  tool python3 "$HERE/tools/gpu/ws-scene.py" --background "$OUT/reference-background" "$OUT/show-background" ||
    stopped "$LIVE_TEST scene background differs from the GL-off reference"
  xbox 'cd; for pair in "2840 1f800000" "6110 1f800000" "6120 00000780" "6138 00000438"; do set -- $pair; sudo ./xenos-gpu read "$1" | grep -Fx "0x$1 = 0x$2" || exit 1; done' ||
    stopped "$LIVE_TEST initial scanout addresses or mode"
fi
step "ws-scene (hands off, the pointer at the edge of the screen)"
[ -z "$DIRECT_CAP" ] || xbox "sudo rm -f $DIRECT_CHECK"     # a request left from desktop use would stall the scene
# b07-4b: the menu bar clock's minute update fell into step 1 and WindowServer merged both into one update over the cap.
# The scene (a few seconds) starts early in a minute, by the Xbox's clock.
early_in_minute() {
  local sec; sec=$(xbox 'date +%S')
  [[ "$sec" =~ ^[0-9]+$ ]] || return 0
  sec=$((10#$sec))
  if [ "$sec" -gt 5 ]; then echo "waiting $((61 - sec)) s for the start of a minute (the clock's update)"; sleep $((61 - sec)); fi
}
early_in_minute
run_scene ""
[ -z "$LIVE_ARM" ] || verify_live_restoration
verify_scene_desktop
if [ $LIVE_REPEAT = 1 ]; then
  step "verify the first flip and captures before granting a second frame"
  if [ $DRY = 0 ]; then
    xbox "sudo cat '/var/tmp/xenos-display.$server.log'" > "$OUT/display-first.log" || stopped "G4g first display log"
    xbox 'tail -n +$(( $(cat /tmp/ws-g3.mark) + 1 )) /var/log/system.log | grep "kernel.*XenosGPU:"' > "$OUT/kernel-first.log" ||
      stopped "G4g first kernel log"
    grep -Eq 'XenosGPU: (GPU hang|stall)' "$OUT/kernel-first.log" && stopped "G4g first frame GPU hang or stall"
    [ "$(xbox "$paniclog")" = "$panic_before" ] || stopped "G4g first frame panic check"
    python3 "$HERE/tools/gpu/g4e-log.py" --pair "$server" "$OUT/display-first.log" "$OUT/kernel-first.log" ||
      stopped "G4g first scanout logs"
  fi
  tool python3 "$HERE/tools/gpu/ws-scene.py" "$REFERENCE" "$OUT/scene" || stopped "G4g first scene comparison"
  step "second scene in the same WindowServer"
  scene_program="'$scene_binary' --live-pair-next"
  run_scene "-2"
  verify_live_restoration
  verify_scene_desktop
fi
if [ -n "$DIRECT_CAP" ]; then
  step "direct check with the tiny scene once more (hands off; its pictures are not compared)"
  early_in_minute
  direct_check
  capture_scene "$OUT/scene-direct-check" || echo "the tiny scene for the direct check ended with $?"
  direct_check_taken "the second tiny scene"
fi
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
  echo "RESULT calls by method: $(sed -n "s/.*surface of process $server, \(method [0-9]*\):.*/\1/p" "$OUT/kernel.log" | sort | uniq -c | tr '\n' ';')"
  echo "RESULT 'Accel caps' from it: ${caps:-none}"
  echo "RESULT WindowServer during the run: $(echo "$state" | tr '\n' ';')"
  ls "$OUT" | grep '^xenos-' | while read f; do echo "RESULT log $f: $(wc -l < "$OUT/$f") lines"; done
  ls "$OUT/xenos-gld.$server."*.log > /dev/null 2>&1 || stopped "no GLD log of WindowServer $server"
  if [ -n "$LIVE_ARM" ]; then
    python3 "$HERE/tools/gpu/g4e-log.py" "${LIVE_LOG_OPTIONS[@]}" "$server" "$OUT/xenos-display.$server.log" "$OUT/kernel.log" ||
      stopped "$LIVE_TEST scanout logs"
  else
    python3 "$HERE/tools/gpu/g3-log.py" "${comparison_option[@]}" "$MODE" "$OUT/xenos-gld.$server."*.log "$OUT/xenos-display.$server.log" | sed 's/^/RESULT /'
    [ "${PIPESTATUS[0]}" = 0 ] || stopped "the GLD's logs are not as $MODE must leave them"
  fi
  grep -q "limits file at the end: ${LIMITS_BASE% 1} 0$PACED\$" "$OUT/limits-after.txt" || stopped "the start was not used: $(cat "$OUT/limits-after.txt")"
  set -- $counted
  [ $# = 2 ] && [ "$1" = "$2" ] || stopped "clients opened and closed differ"
  grep -q panic "$OUT/kernel.log" && stopped "panic in the kernel log"
  if [ -n "$DIRECT_CAP" ]; then
    xbox 'cd; ./b01/xenos-test screen-status 1000' | tee "$OUT/screen-after.txt"
    grep -q '^screen-status: 0 after' "$OUT/screen-after.txt" || stopped "the screen surface was not given up after WindowServer ended"
  fi
else
  if [ -n "$LIVE_ARM" ]; then echo "DRY $LIVE_TEST: g4e-log.py ${LIVE_LOG_OPTIONS[*]}"; else echo "DRY log checker ${comparison_option[*]} $MODE"; fi
fi
if [ $full_checks = 1 ]; then
  step "compare ws-scene with the five GL-off reference copies"
  tool python3 "$HERE/tools/gpu/ws-scene.py" "$REFERENCE" "$OUT/scene" || stopped "ws-scene comparison"
  if [ $LIVE_REPEAT = 1 ]; then
    tool python3 "$HERE/tools/gpu/ws-scene.py" "$OUT/reference-scene-2" "$OUT/scene-2" || stopped "G4g second scene comparison"
  fi
  step "GPU status, heap and regression checks after restoring the desktop"
  if [ $DRY = 0 ]; then
    now=$(xbox "$crashlogs") && [ "$now" = "$crashes" ] || stopped "crash log count after restoring the desktop"
    panic_after=$(xbox "$paniclog") && [ "$panic_after" = "$panic_before" ] || stopped "panic log state changed"
    grep -Eq 'XenosGPU: (GPU hang|stall)' "$OUT/kernel.log" && stopped "GPU hang or stall in the kernel log"
    xbox 'cd; ./xenos-test status && ./xenos-gpu mem stats' | tee "$OUT/gpu-after.log"
    [ "${PIPESTATUS[0]}" = 0 ] && grep -q ', 0 allocations,' "$OUT/gpu-after.log" || stopped "GPU status or heap after restoring the desktop"
    if [ -n "$LIVE_ARM" ]; then
      xbox 'cd; ./xenos-gpu mem stats; ./qe-probe' > "$OUT/g4e-desktop-after.txt" || stopped "G4e restored desktop status"
      grep '^heap:' "$OUT/g4e-desktop-after.txt" | cmp "$OUT/g4e-heap-before.txt" - || stopped "G4e heap baseline differs"
      grep -q '^server states: GL compositor (7) 0,' "$OUT/g4e-desktop-after.txt" &&
        grep -q '^display 0: 1920x1080, 32 bits, Quartz Extreme off$' "$OUT/g4e-desktop-after.txt" || stopped "G4e restored desktop mode"
    fi
    xbox 'cd; ./xenos-test run all' | tee "$OUT/run-all.log"
    [ "${PIPESTATUS[0]}" = 0 ] && grep -Fxq 'run: 31 runs, 0 failed, fence went backwards 0 times' "$OUT/run-all.log" || stopped "GPU regression suite"
  else
    xbox 'cd; ./xenos-test status && ./xenos-gpu mem stats && ./xenos-test run all'
  fi
  mib=8; [ -z "$LIVE_ARM" ] || mib=10
  step "Ethernet round trip ($mib MiB, MD5) and audio"
  if [ $DRY = 0 ]; then
    probe=$(mktemp "$OUT/ethernet.XXXXXX") || stopped "cannot create Ethernet sample"
    if dd if=/dev/urandom of="$probe" bs=1M count="$mib" status=none && expected=$(md5sum < "$probe"); then
      received=$(set -o pipefail; xbox 'cat' < "$probe" | md5sum); net_status=$?
    else
      net_status=1
    fi
    rm -f "$probe"
    [ $net_status = 0 ] && [ "$received" = "$expected" ] || stopped "Ethernet checksum"
    echo "RESULT Ethernet round trip: ${received%% *}" | tee "$OUT/ethernet.log"
  fi
  xbox 'say "The graphics driver check has ended and the desktop is restored."' || stopped "audio playback command"
fi
[ $interrupted = 0 ] || { verdict="STOPPED by Ctrl-C, after the way back"; exit 130; }
if [ $DRY = 1 ]; then verdict="DRY, nothing done"; else verdict="PASS of what this script checks"; fi
