#!/bin/bash
# q3-menu-check.sh (gpu, 2026-12-26, the lead's decision 68): Quake 3's menu with the App GLD on the running boot, windowed,
# without the full screen, unattended, under gpu's claim: are the menu's frames GPU frames with `begin draw` and `depth part`?
# Only while nobody uses the console (the screen saver runs, or keyboard and mouse idle at least 600 s); a running screen
# saver is ended by saver-wake's pointer move (never a kill). The user's q3config.cfg is copied before and put back byte for
# byte; the App GLD, the conf and the helpers are removed afterwards. No GUI stop or restart.
#
#   q3-menu-check.sh [--dry] APP_ON_G5 APP_MD5 [SECONDS]      results in gpu-work/menu-<time>
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
APP=${1:-}; APP_MD5=${2:-}; SEC=${3:-150}
case $APP_MD5 in [0-9a-f]*) [ ${#APP_MD5} = 32 ] || { echo "APP_MD5: 32 hex digits"; exit 2; };; *) echo "usage: q3-menu-check.sh [--dry] APP_ON_G5 APP_MD5 [SECONDS]"; exit 2;; esac
case $APP in ""|*[!A-Za-z0-9_./-]*) echo "APP_ON_G5: letters, digits, _ . / -"; exit 2;; esac
case $SEC in [6-9][0-9]|[1-2][0-9][0-9]) ;; *) echo "SECONDS 60 to 299"; exit 2;; esac
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "the desk is not held by gpu; nothing done"; exit 1; }
OUT=menu-$(date +%m%d-%H%M); out=$top/gpu-work/$OUT; [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 120 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]") || { log "the copy of $1 failed or its md5 differs: stopped"; exit 1; }; }
CFG='$HOME/Library/Application Support/Quake3/baseq3/q3config.cfg'
CONF="depth gpu;rows top;enter 2;textures on;zscale 1073741824;homogeneous on;background last;mipmaps gpu;border gpu;programs shared;constants keep;uploads once;convert tile;copy block;cache 32;margin 8;copiers 3;submit kernel;count on;lod gpu;present thread;raster pair;begin draw;depth part"
# Q3_MENU_OWNER (the lead, 2026-12-27 00:03): an attended run. The owner watches and says what the menu looked like; the
# owner's words and their time go here (logged); the idle condition is not asked, and the start is announced, then 5 s.
OWNER=${Q3_MENU_OWNER:-}
if [ -n "$OWNER" ]; then log "1) attended: the owner's word: $OWNER"
else
log "1) nobody at the console?"
idle=$(xbox 'ss=$(ps -axco command | grep -c "^ScreenSaverEngine$"); i=$(ioreg -c IOHIDSystem | awk "/HIDIdleTime/ {print int(\$NF/1000000000); exit}"); echo "$ss $i"'); echo "screen saver, idle s: $idle" | tee -a "$out/check.txt"
if [ $DRY = 0 ]; then set -- $idle; [ "${1:-0}" -ge 1 ] || [ "${2:-0}" -ge 600 ] || { log "the console is in use: nothing done"; exit 1; }; fi
fi
log "2) helpers, the settings file's copy"
xbox "mkdir -p /tmp/q3 /tmp/sw && ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: stopped'; exit 1; }; [ -f \"$CFG\" ] && cp -p \"$CFG\" /tmp/q3/q3config.before && md5 -q /tmp/q3/q3config.before | sed 's/^/q3config before: /'" | tee -a "$out/check.txt"
copy osx360-build/gpu/q3/pfcheck /tmp/q3/pfcheck befef6fa79614b20d23cb8da67d76c95
copy osx360-build/gpu/wake/saver-wake /tmp/sw/saver-wake 310a660e6e441394530be4fbfd6ec07c
log "3) the screen saver ended by a pointer move, if it runs"
xbox 'if ps -axco command | grep -qx ScreenSaverEngine; then /tmp/sw/saver-wake; for i in 1 2 3 4 5 6 7 8 9 10; do sleep 1; ps -axco command | grep -qx ScreenSaverEngine || break; done; fi; echo "screen saver now: $(ps -axco command | grep -c "^ScreenSaverEngine$")"' | tee -a "$out/check.txt"
log "4) q3.sh menu for $SEC s (windowed, no full screen)"
[ -n "$OWNER" ] && { log "ANNOUNCED: Quake 3 starts in a window in 5 s; its menu for $SEC s; please touch nothing until it has quit"; [ $DRY = 1 ] || sleep 5; }
if [ $DRY = 1 ]; then echo "DRY q3.sh Q3_MODE=menu Q3_SECONDS=$SEC Q3_OUT=$OUT Q3_APP=$APP Q3_CONF=$CONF" | cut -c1-240
else Q3_MODE=menu Q3_SECONDS=$SEC Q3_OUT=$OUT Q3_APP=$APP Q3_APP_MD5=$APP_MD5 Q3_CONF="$CONF" "$here/q3.sh" 2>&1 | tee -a "$out/check.txt"; fi
log "5) the settings file back, root's files, the install removed"
xbox "sleep 2; ps -axco command | grep -c -x Quake3 | sed 's/^/Quake3 running: /'; if [ -f /tmp/q3/q3config.before ]; then a=\$(md5 -q \"$CFG\"); echo \"q3config after the game: \$a\"; cmp -s /tmp/q3/q3config.before \"$CFG\" || cp -p /tmp/q3/q3config.before \"$CFG\"; cmp -s /tmp/q3/q3config.before \"$CFG\" && echo 'q3config equal to before' || echo 'q3config DIFFERS'; fi; echo \"root-owned in the game's folder: \$(find \"\$HOME/Library/Application Support/Quake3\" -user root 2>/dev/null | wc -l)\"; ls /Library/OSX360/XenosGLDApp.conf 2>&1 | grep -c 'No such' | sed 's/^/conf absent: /'; rm -rf /tmp/q3/f-app /tmp/q3/pfcheck /tmp/q3/q3config.before /tmp/sw; ls -d /tmp/q3/f-app 2>&1 | grep -c 'No such' | sed 's/^/App GLD removed: /'" | tee -a "$out/check.txt"
log "6) health"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
log "done: $out"
