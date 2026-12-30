#!/bin/bash
# q3-play-stage.sh (gpu, 2026-12-26, r49c): the play install for a sitting, staged on the Xbox from this computer under gpu's
# claim. It copies the App GLD and the line buffer from the G5 (each checked by its md5), makes the renderer folder
# /tmp/q3/f-app as q3.sh does (links to Apple's OpenGL bundles but GLDriver.bundle, and GLDriverXenosApp.bundle), then runs
# q3-play-install.sh on the Xbox: the two desktop icons, the confs with `begin draw` and `depth part`, the game as the login
# user (Q3_PLAY_ROOT=0, for XenosGPU 0.0.6d6 and later) or as root (1, for 0.0.6d5). Everything is in /tmp (a restart
# removes it); `remove` takes the icons away again.
#
#   q3-play-stage.sh [--dry] APP_ON_G5 APP_MD5 [ROOT [STREAMS [SPLIT [TIMES [QUEUE [KEEP]]]]]]   KEEP 1: the owner's progress kept (q3config saved beside it, not put back);
#   TIMES 1: the confs get `times on`; QUEUE 0, same or full: `queue same|full`;   STREAMS 1: the confs get `streams shared` (r50d);
#   SPLIT N (r50f, 500 to 1000000; 0 off): the confs get `split N` (row 217's second step: 7680, a band split only over a submission); e.g. osx360-build/gpu/r49e-out/GLDriverXenosAppG 1c633d278b9fe755453df1e16af782b0 0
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
  if [ $DRY = 1 ]; then echo "DRY xbox: bash -s remove < q3-play-install.sh"; else timeout 120 ssh $S xbox 'bash -s remove' < "$here/q3-play-install.sh" || exit 1; fi
  xbox "ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: the renderer folder kept'; exit 1; }; rm -rf /tmp/q3/f-app /tmp/q3/linebuf.dylib; ls -d /tmp/q3/f-app 2>&1 | grep -c 'No such' | sed 's/^/App GLD removed: /'"
  exit $?
fi
APP=${1:-}; APP_MD5=${2:-}; ROOT=${3:-0}; STREAMS=${4:-0}; SPLIT=${5:-0}; TIMES=${6:-0}; QUEUE=${7:-0}; KEEP=${8:-0}; FSDROP=${9:-0}; DEPTHFREE=${10:-0}; ENTER=${11:-2}; INFLIGHT=${12:-1}; HIDE=${13:-}
case $APP_MD5 in [0-9a-f]*) [ ${#APP_MD5} = 32 ] || { echo "q3-play-stage: APP_MD5 is 32 hex digits"; exit 2; };; *) echo "usage: q3-play-stage.sh [--dry] APP_ON_G5 APP_MD5 [ROOT]"; exit 2;; esac
case $APP in ""|*[!A-Za-z0-9_./-]*) echo "q3-play-stage: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
case $ROOT in 0|1) ;; *) echo "q3-play-stage: ROOT 0 or 1"; exit 2;; esac
case $STREAMS in 0|1) ;; *) echo "q3-play-stage: STREAMS 0 or 1"; exit 2;; esac
case $TIMES in 0|1) ;; *) echo "q3-play-stage: TIMES 0 or 1"; exit 2;; esac
case $KEEP in 0|1) ;; *) echo "q3-play-stage: KEEP 0 or 1"; exit 2;; esac
case $FSDROP$DEPTHFREE in 00|01|10|11) ;; *) echo "q3-play-stage: FSDROP and DEPTHFREE 0 or 1"; exit 2;; esac
# ENTER (2026-12-29, decision 122 (b)): the confs' `enter N`, 1 or 2 (default 2, as before)
# INFLIGHT (2026-12-30, GLD r56 and later): 2: the confs get `inflight 2`; 1 (the default): no word, as before
# HIDE (2026-12-31, GLD r58b and later): cover: the play conf gets `hide cover`; empty (the default): the window in sight
case $HIDE in ""|cover) ;; *) echo "q3-play-stage: HIDE cover or empty"; exit 2;; esac
case $INFLIGHT in 1|2) ;; *) echo "q3-play-stage: INFLIGHT 1 or 2"; exit 2;; esac
case $ENTER in 1|2) ;; *) echo "q3-play-stage: ENTER 1 or 2"; exit 2;; esac
case $QUEUE in 0) QUEUE=;; same|full) ;; *) echo "q3-play-stage: QUEUE 0, same or full"; exit 2;; esac
case $SPLIT in 0|[5-9][0-9][0-9]|[1-9][0-9][0-9][0-9]|[1-9][0-9][0-9][0-9][0-9]) ;; *) echo "q3-play-stage: SPLIT 0, or 500 to 99999"; exit 2;; esac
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
copy osx360-build/gpu/q3/pfcheck /tmp/q3/pfcheck befef6fa79614b20d23cb8da67d76c95
echo "== $(date +%H:%M:%S) 1b) the pixel-format check with the renderer folder (no game; 12-27 00:06 on l3t: no pixel format)"
if [ $DRY = 1 ]; then echo "DRY xbox: chmod 755 /tmp/q3/pfcheck; GL_RESOURCES=/tmp/q3/f-app/ /tmp/q3/pfcheck"
else timeout 60 ssh $S -n xbox "chmod 755 /tmp/q3/pfcheck && GL_RESOURCES=/tmp/q3/f-app/ /tmp/q3/pfcheck 2>&1 | tail -3" | tee /dev/stderr | grep -q '^context made' || { echo "q3-play-stage: no context with the renderer folder: nothing installed (row 201 stops here)"; exit 1; }; fi
echo "== $(date +%H:%M:%S) 2) the icons (game as $([ $ROOT = 1 ] && echo root || echo the login user))"
if [ $DRY = 1 ]; then echo "DRY xbox: Q3_PLAY_APP_MD5=$APP_MD5 Q3_PLAY_ROOT=$ROOT Q3_PLAY_STREAMS=$STREAMS Q3_PLAY_SPLIT=$SPLIT Q3_PLAY_TIMES=$TIMES Q3_PLAY_QUEUE=$QUEUE Q3_PLAY_KEEP=$KEEP Q3_PLAY_ENTER=$ENTER Q3_PLAY_INFLIGHT=$INFLIGHT Q3_PLAY_HIDE=$HIDE Q3_PLAY_FSDROP=$FSDROP Q3_PLAY_DEPTHFREE=$DEPTHFREE bash -s < q3-play-install.sh"
else timeout 120 ssh $S xbox "Q3_PLAY_APP_MD5=$APP_MD5 Q3_PLAY_ROOT=$ROOT Q3_PLAY_STREAMS=$STREAMS Q3_PLAY_SPLIT=$SPLIT Q3_PLAY_TIMES=$TIMES Q3_PLAY_QUEUE=$QUEUE Q3_PLAY_KEEP=$KEEP Q3_PLAY_ENTER=$ENTER Q3_PLAY_INFLIGHT=$INFLIGHT Q3_PLAY_HIDE=$HIDE Q3_PLAY_FSDROP=$FSDROP Q3_PLAY_DEPTHFREE=$DEPTHFREE bash -s" < "$here/q3-play-install.sh" || exit 1; fi
echo "== $(date +%H:%M:%S) staged"
