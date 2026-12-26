#!/bin/bash
# q3-play-stage.sh (gpu, 2026-12-26, r49c): the play install for a sitting, staged on the Xbox from this computer under gpu's
# claim. It copies the App GLD and the line buffer from the G5 (each checked by its md5), makes the renderer folder
# /tmp/q3/f-app as q3.sh does (links to Apple's OpenGL bundles but GLDriver.bundle, and GLDriverXenosApp.bundle), then runs
# q3-play-install.sh on the Xbox: the two desktop icons, the confs with `begin draw` and `depth part`, the game as the login
# user (Q3_PLAY_ROOT=0, for XenosGPU 0.0.6d6 and later) or as root (1, for 0.0.6d5). Everything is in /tmp (a restart
# removes it); `remove` takes the icons away again.
#
#   q3-play-stage.sh [--dry] APP_ON_G5 APP_MD5 [ROOT]     e.g. osx360-build/gpu/r49d-out/GLDriverXenosApp 9e0dc9be5196acfcc618cd0a22bf9d13 0
#   q3-play-stage.sh [--dry] remove
# --dry: prints what it would do and calls neither ssh nor the desk.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 120 ssh $S -n xbox "$1"; fi; }
held() { [ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q3-play-stage: the desk is not held by gpu; nothing done"; exit 1; }; }
if [ "${1:-}" = remove ]; then
  held
  if [ $DRY = 1 ]; then echo "DRY xbox: bash -s remove < q3-play-install.sh"; else timeout 120 ssh $S xbox 'bash -s remove' < "$here/q3-play-install.sh"; fi
  exit $?
fi
APP=${1:-}; APP_MD5=${2:-}; ROOT=${3:-0}
case $APP_MD5 in [0-9a-f]*) [ ${#APP_MD5} = 32 ] || { echo "q3-play-stage: APP_MD5 is 32 hex digits"; exit 2; };; *) echo "usage: q3-play-stage.sh [--dry] APP_ON_G5 APP_MD5 [ROOT]"; exit 2;; esac
case $APP in ""|*[!A-Za-z0-9_./-]*) echo "q3-play-stage: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
case $ROOT in 0|1) ;; *) echo "q3-play-stage: ROOT 0 or 1"; exit 2;; esac
LINEBUF=osx360-build/gpu/q3/linebuf.dylib; LINEBUF_MD5=2f8d400dee582527097c21de51f02272
held
copy() {   # $1 G5 path, $2 Xbox path, $3 md5
  if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && [ \$(md5 -q $2) = $3 ]") || { echo "q3-play-stage: the copy of $1 failed or its md5 differs"; exit 1; }
}
echo "== $(date +%H:%M:%S) 1) the renderer folder /tmp/q3/f-app"
xbox "ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: nothing staged'; exit 1; }; mkdir -p /tmp/q3 && cd /tmp/q3 && rm -rf f-app && mkdir f-app && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-app/\$n;; esac; done && mkdir f-app/GLDriverXenosApp.bundle && echo folder made" || exit 1
copy "$APP" /tmp/q3/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5"
copy "$LINEBUF" /tmp/q3/linebuf.dylib "$LINEBUF_MD5"
echo "== $(date +%H:%M:%S) 2) the icons (game as $([ $ROOT = 1 ] && echo root || echo the login user))"
if [ $DRY = 1 ]; then echo "DRY xbox: Q3_PLAY_APP_MD5=$APP_MD5 Q3_PLAY_ROOT=$ROOT bash -s < q3-play-install.sh"
else timeout 120 ssh $S xbox "Q3_PLAY_APP_MD5=$APP_MD5 Q3_PLAY_ROOT=$ROOT bash -s" < "$here/q3-play-install.sh" || exit 1; fi
echo "== $(date +%H:%M:%S) staged"
