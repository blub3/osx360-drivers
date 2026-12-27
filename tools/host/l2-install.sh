#!/bin/bash
# l2-install.sh: C-05's install on the Xbox's Tiger disk (docs/gpu-c05-boot-plan.md, sections 2 and 3, H4). What a level-2
# boot entry needs on the disk besides its mkext: the GLD as GLDriverXenosLog.bundle and the 2D plug-in in
# /System/Library/Extensions, CoreGraphics' Configuration.plist with GLCompositorMinimumVRAM 8 (cg-config.sh), and the GLD's
# permanent configuration /Library/OSX360/XenosGLD.conf (root:wheel 644; read by GLD r10 and later only). The Extensions
# folder's time is put back to what it was, so that the default's next start still uses the driver cache (next-boot.sh).
# Running install or remove changes the default's disk: it needs the owner's go and the desk (a claim by gpu). --dry
# touches neither the Xbox nor the G5 (the folder's time is shown as 202612071056.32).
#
#   l2-install.sh [--dry] install GLD_G5_PATH GLD_MD5 PLUGIN_G5_DIR PLUGIN_MD5 'CONF LINE'
#   l2-install.sh [--dry] remove
#   l2-install.sh verify [GLD_MD5 PLUGIN_MD5 'CONF LINE']   read only: what is installed now
#
# install refuses if any piece is already there (remove first). remove takes away whatever of the four is there and puts
# Apple's file back (cg-config.sh restore). Both end with verify and the folder's time. The off switch
# (/Library/OSX360/GPU-OFF) is not touched by either.
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
desk_held() {   # 2026-12-12: no Xbox step without gpu's claim (a dry run is the only exception)
  [ $DRY = 1 ] || "$(cd "$(dirname "$0")/../../.." && pwd)/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "$(basename "$0"): the desk is not held by gpu; nothing done"; exit 1; }
}
EXT=/System/Library/Extensions
BUNDLE=$EXT/GLDriverXenosLog.bundle; GLDBIN=$BUNDLE/Contents/MacOS/GLDriverXenosLog
PLUGIN=$EXT/XenosNull2D.plugin; PLUGBIN=$PLUGIN/Contents/MacOS/XenosNull2D
CONFDIR=/Library/OSX360; CONF=$CONFDIR/XenosGLD.conf
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $*"; else timeout 120 ssh $S -n xbox "$@"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else "$@"; fi; }
stop() { echo "STOP: $*"; exit 1; }
folder_time() { if [ $DRY = 1 ]; then echo 202612071056.32; else timeout 60 ssh $S -n xbox "stat -f %Sm -t %Y%m%d%H%M.%S $EXT"; fi; }

verify() {   # GLD_MD5 PLUGIN_MD5 LINE, or nothing: then only what is there
  timeout 60 ssh $S -n xbox "
    printf 'GLD:     '; [ -f $GLDBIN ] && md5 -q $GLDBIN || echo absent
    printf 'plug-in: '; [ -f $PLUGBIN ] && md5 -q $PLUGBIN || echo absent
    printf 'conf:    '; [ -f $CONF ] && { stat -f '%Su:%Sg %Lp' $CONF | tr '\n' ' '; cat $CONF; } || echo absent
    printf 'off:     '; [ -e $CONFDIR/GPU-OFF ] && echo PRESENT || echo absent
    printf 'folder:  '; stat -f %Sm -t %Y%m%d%H%M.%S $EXT" > /tmp/l2-verify.$$ || stop "verify: no answer from the Xbox"
  cat /tmp/l2-verify.$$
  "$HERE/tools/host/cg-config.sh" status | sed 's/^/settings: /'
  if [ $# = 3 ]; then
    grep -qx "GLD:     $1" /tmp/l2-verify.$$ && grep -qx "plug-in: $2" /tmp/l2-verify.$$ &&
      grep -qx "conf:    root:wheel 644 $3" /tmp/l2-verify.$$ && grep -qx "off:     absent" /tmp/l2-verify.$$ &&
      "$HERE/tools/host/cg-config.sh" status | grep -q 88859988d2cf76d52a0c2a6fd92bf276 &&
      { echo "VERIFY: installed as named"; rm -f /tmp/l2-verify.$$; return 0; }
    echo "VERIFY: NOT as named"; rm -f /tmp/l2-verify.$$; return 1
  fi
  rm -f /tmp/l2-verify.$$
}

case "${1:-}" in
install)
  desk_held
  [ $# = 6 ] || { sed -n '2,15p' "$0"; exit 2; }
  GLD=$2; GLDMD5=$3; PLUGDIR=$4; PLUGMD5=$5; LINE=$6
  case "$LINE" in direct\ *) ;; *) stop "the line must be a direct line";; esac
  [ ${#LINE} -lt 120 ] || stop "the line is too long for the GLD (at most 126 bytes)"
  before=$(folder_time) || stop "the folder's time"
  echo "Extensions folder before: $before"
  xbox "[ ! -e $BUNDLE ] && [ ! -e $PLUGIN ] && [ ! -e $CONF ]" || stop "a piece is already installed: remove first"
  tool "$HERE/tools/host/cg-config.sh" verify > /dev/null || stop "Apple's settings file is not the original"
  if [ $DRY = 1 ]; then echo "DRY copy $GLD ($GLDMD5) and $PLUGDIR ($PLUGMD5) from the G5"; else
    timeout 60 ssh $S g5 "cat '$GLD'" | timeout 60 ssh $S xbox "cat > /tmp/l2-gld && [ \$(md5 -q /tmp/l2-gld) = $GLDMD5 ] &&
      sudo mkdir -p $BUNDLE/Contents/MacOS && sudo cp /tmp/l2-gld $GLDBIN && rm /tmp/l2-gld &&
      sudo chown -R root:wheel $BUNDLE && sudo chmod -R go-w $BUNDLE && sudo chmod 755 $GLDBIN" || stop "GLD"
    timeout 60 ssh $S g5 "cd '$PLUGDIR/..' && tar cf - XenosNull2D.plugin" | timeout 60 ssh $S xbox "cd /tmp && rm -rf XenosNull2D.plugin &&
      tar xf - 2>/dev/null && sudo cp -R XenosNull2D.plugin $EXT/ && rm -rf XenosNull2D.plugin && sudo chown -R root:wheel $PLUGIN &&
      sudo chmod -R go-w $PLUGIN && [ \$(md5 -q $PLUGBIN) = $PLUGMD5 ]" || stop "plug-in"
  fi
  xbox "echo '$LINE' > /tmp/l2-conf && sudo mkdir -p $CONFDIR && sudo chown root:wheel $CONFDIR && sudo chmod 755 $CONFDIR &&
    sudo cp /tmp/l2-conf $CONF && rm /tmp/l2-conf && sudo chown root:wheel $CONF && sudo chmod 644 $CONF" || stop "conf"
  tool "$HERE/tools/host/cg-config.sh" edit || stop "Apple's settings file"
  xbox "sudo touch -t $before $EXT && [ \$(stat -f %Sm -t %Y%m%d%H%M.%S $EXT) = $before ]" || stop "the folder's time"
  [ $DRY = 1 ] && { echo "DRY verify $GLDMD5 $PLUGMD5 '$LINE'"; exit 0; }
  verify "$GLDMD5" "$PLUGMD5" "$LINE" ;;
remove)
  desk_held
  before=$(folder_time) || stop "the folder's time"
  echo "Extensions folder before: $before"
  xbox "sudo rm -rf $BUNDLE $PLUGIN $CONF; [ ! -e $BUNDLE ] && [ ! -e $PLUGIN ] && [ ! -e $CONF ]" || stop "remove"
  tool "$HERE/tools/host/cg-config.sh" restore || stop "Apple's settings file back"
  xbox "sudo touch -t $before $EXT && [ \$(stat -f %Sm -t %Y%m%d%H%M.%S $EXT) = $before ]" || stop "the folder's time"
  [ $DRY = 1 ] && exit 0
  verify ;;
verify)
  desk_held
  shift; verify "$@" ;;
*) sed -n '2,15p' "$0"; exit 2 ;;
esac
