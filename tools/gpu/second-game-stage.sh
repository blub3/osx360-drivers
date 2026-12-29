#!/bin/bash
# second-game-stage.sh (gpu, 2026-12-27, queue row 220): stages the second game's first start for the owner, under gpu's claim, on
# the running boot. The App GLD (AppG only, its md5 compared) in /tmp/second-game/f-app with links to Apple's bundles; a pixel-format
# check with it (agl-accel-check, the conf naming only the check program, `accelerated 0x100`: the list the game asks for,
# windowed, must be found with a context); then second-game-install.sh as the login user (the settings and saves copied aside, the
# icon, the conf written only while the game runs). The game is not started, read or copied: the owner starts it.
#
#   second-game-stage.sh [--dry] APP_ON_G5 APP_MD5 [WINDOW]     e.g. osx360-build/gpu/r50e-out/GLDriverXenosAppG 80cb5020a11d36e5e99c9c237bb8a0b9
#   WINDOW 1 (the owner's word, row 220 B3): the four window keys into the settings file [Graphics Options] after the copy aside.
#   second-game-stage.sh [--dry] APP_ON_G5 APP_MD5 0 fs   (row 227, r50k or later): the conf gets `fsformat 0x2`, the check asks the
#   full-screen list (agl-accel-check-tiger2 'fs', chosen and a context, no screen switch); no window keys.
#   second-game-stage.sh [--dry] remove        the icon, /tmp/second-game and the conf removed (the settings stay)
#   second-game-stage.sh [--dry] restore       the settings file and the plist put back from the copies aside, byte for byte
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
# The game's own names come from outside the repository: a names file (default gpu-work/second-game.names, never committed)
# with the lines SG_NAME=..., SG_INI=..., SG_PLIST=..., SG_ASIDE=... (letters, digits, space . _ / - only).
NAMES=${SG_NAMES:-$top/gpu-work/second-game.names}
[ -f "$NAMES" ] || { echo "second-game-stage: no names file $NAMES: nothing done"; exit 2; }
SG_NAME=; SG_INI=; SG_PLIST=; SG_ASIDE=
while IFS='=' read -r k v; do case $k in SG_NAME|SG_INI|SG_PLIST|SG_ASIDE) eval "$k=\$v";; esac; done < "$NAMES"
for v in "$SG_NAME" "$SG_INI" "$SG_PLIST" "$SG_ASIDE"; do case $v in ''|*[!A-Za-z0-9\ ._/-]*) echo "second-game-stage: the names file needs SG_NAME, SG_INI, SG_PLIST and SG_ASIDE: letters, digits, space . _ / -"; exit 2;; esac; done
SGV="SG_NAME='$SG_NAME' SG_INI='$SG_INI' SG_PLIST='$SG_PLIST' SG_ASIDE='$SG_ASIDE'"
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "second-game-stage: the desk is not held by gpu; nothing done"; exit 1; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 120 ssh $S -n xbox "$1"; fi; }
install() { if [ $DRY = 1 ]; then echo "DRY xbox: $1 bash -s $2 < second-game-install.sh"; else timeout 180 ssh $S xbox "$1 bash -s $2" < "$here/second-game-install.sh"; fi; }
case ${1:-} in remove|restore) install "$SGV" "$1"; exit $?;; esac
APP=${1:-}; APP_MD5=${2:-}; WINDOW=${3:-0}; FS=0; [ "${4:-}" = fs ] && FS=1; [ $# -le 3 ] || [ $FS = 1 ] || { echo "second-game-stage: the fourth word is fs or nothing"; exit 2; }
case $APP in *AppG) ;; *) echo "second-game-stage: APP_ON_G5 must be a GLDriverXenosAppG build (never App)"; exit 2;; esac
case $APP in *[!A-Za-z0-9_./-]*) echo "second-game-stage: APP_ON_G5: letters, digits, _ . / -"; exit 2;; esac
[ ${#APP_MD5} = 32 ] || { echo "second-game-stage: APP_MD5 is 32 hex digits"; exit 2; }
case $WINDOW in 0|1) ;; *) echo "second-game-stage: WINDOW 0 or 1"; exit 2;; esac
AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger2; AAC_MD5=45d8250fcca398e7554162b1dcb768ba
CONF=/Library/OSX360/XenosGLDApp.conf
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
log() { echo "== $(date +%H:%M:%S) $*"; }
log "0) nothing of the game running, no conf"
xbox "ps -axo command | grep -F '/Contents/MacOS/$SG_NAME' | grep -vq grep && { echo 'the game runs: nothing done'; exit 1; }; [ -e $CONF ] && { echo 'a conf is there already: nothing done'; exit 1; }; exit 0" || { [ $DRY = 1 ] || exit 1; }
log "1) the renderer folder /tmp/second-game/f-app with $APP_MD5"
xbox "rm -rf /tmp/second-game && mkdir -p /tmp/second-game/f-app/GLDriverXenosApp.bundle && for x in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$x\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$x\" /tmp/second-game/f-app/\$n;; esac; done && echo folder"
copy "$APP" /tmp/second-game/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5" || { log "the GLD's copy failed or its md5 differs: stopped"; xbox "rm -rf /tmp/second-game"; exit 1; }
log "1b) the pixel-format check: the game's list, windowed, through this folder (the conf names only the check program)"
copy "$AAC" /tmp/second-game/aac "$AAC_MD5" || { log "the check program's copy failed: stopped"; xbox "rm -rf /tmp/second-game"; exit 1; }
FSW=; FSA=; [ $FS = 1 ] && { FSW='fsformat 0x2\n'; FSA=' 0 fs'; }
pf=$(xbox "printf 'program \"/private/tmp/second-game/aac\"\\nrows top\\naccelerated 0x100\\n$FSW' > /tmp/second-game/aac.conf && sudo cp /tmp/second-game/aac.conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/second-game/logs-before; GL_RESOURCES=/tmp/second-game/f-app/ perl -e 'alarm 30; exec @ARGV' /tmp/second-game/aac 32$FSA 2>&1 | grep -v '^all lists' | head -1; sudo rm -f $CONF; for l in \`ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/second-game/logs-before -\`; do rm -f \$l; done; rm -f /tmp/second-game/aac /tmp/second-game/aac.conf /tmp/second-game/logs-before; echo \"conf absent: \$([ -e $CONF ] && echo 0 || echo 1)\"")
echo "$pf"
[ $DRY = 1 ] || echo "$pf" | grep -q '^accelerated, no recovery: pixel format found, .*accelerated 1, no recovery 1, .*stencil 8, context made' || { log "the game's list found no format with this GLD: nothing installed"; xbox "rm -rf /tmp/second-game"; exit 1; }
log "2) the install as the login user (the settings and saves aside first; window keys: $WINDOW)"
install "$SGV SG_APP_MD5=$APP_MD5 SG_WINDOW=$WINDOW SG_FS=$FS" "" || exit 1
log "staged"
