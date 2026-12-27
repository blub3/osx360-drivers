#!/bin/bash
# aac-bits.sh (gpu, 2026-12-27, queue row 219, the lead's word of 05:36 for step 2): the bit search for the second game's
# accelerated pixel format, under gpu's claim. For each candidate bit (three at most, in the order given): a renderer folder
# with the App GLD (AppG, r50e or later) in /tmp/aac, the App GLD's conf naming only the check program
# (/private/tmp/aac/aac, its real path) with `accelerated BIT`, agl-accel-check run once (depth 24, 30 s at most), its GLD
# log copied, then the conf, the log and /tmp/aac removed. It stops after the first bit whose list with AGL_ACCELERATED finds
# a format with accelerated 1, no recovery 1, stencil 8 and a context. No game is started, read or copied. Health at the end.
# Records in gpu-work/aacb-MMDD-HHMM.
#
#   aac-bits.sh [--dry] APP_ON_G5 APP_MD5 BIT [BIT [BIT]]     BIT one of 0x2 0x100 0x2000
# --dry: prints what it would do and calls neither ssh nor the desk.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${1:-}; APP_MD5=${2:-}; shift 2 2>/dev/null || { echo "usage: aac-bits.sh [--dry] APP_ON_G5 APP_MD5 BIT [BIT [BIT]]"; exit 2; }
case $APP in *AppG) ;; *) echo "aac-bits: APP_ON_G5 must be a GLDriverXenosAppG build (never App)"; exit 2;; esac
case $APP in *[!A-Za-z0-9_./-]*) echo "aac-bits: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
[ ${#APP_MD5} = 32 ] || { echo "aac-bits: APP_MD5 is 32 hex digits"; exit 2; }
[ $# -ge 1 ] && [ $# -le 3 ] || { echo "aac-bits: one to three bits"; exit 2; }
for b in "$@"; do case $b in 0x2|0x100|0x2000) ;; *) echo "aac-bits: BIT one of 0x2 0x100 0x2000"; exit 2;; esac; done
AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger; AAC_MD5=82498f284ef5dc4e7e825576bdd9e8a5
CONF=/Library/OSX360/XenosGLDApp.conf
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "aac-bits: the desk is not held by gpu; nothing done"; exit 1; }
out=$top/gpu-work/aacb-$(date +%m%d-%H%M); [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 150 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
cleanup() { xbox "sudo rm -f $CONF; rm -rf /tmp/aac; echo \"conf absent: \$([ -e $CONF ] && echo 0 || echo 1); /tmp/aac absent: \$([ -e /tmp/aac ] && echo 0 || echo 1)\"" | tee -a "$out/check.txt"; }
xbox "[ -e $CONF ] && { echo 'a conf is there already: nothing done'; exit 1; }; ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: nothing done'; exit 1; }; exit 0" | tee -a "$out/check.txt"; st=${PIPESTATUS[0]}
[ $DRY = 1 ] || [ "$st" = 0 ] || { log "stopped before anything"; exit 1; }
found=0
for b in "$@"; do
  log "try $b: /tmp/aac (the check program, a renderer folder with $APP_MD5), the conf with accelerated $b"
  xbox "rm -rf /tmp/aac && mkdir -p /tmp/aac/f/GLDriverXenosApp.bundle && for x in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$x\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$x\" /tmp/aac/f/\$n;; esac; done && echo folder" | tee -a "$out/check.txt"
  copy "$AAC" /tmp/aac/aac "$AAC_MD5" || { log "the check program's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
  copy "$APP" /tmp/aac/f/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5" || { log "the GLD's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
  xbox "printf 'program \"/private/tmp/aac/aac\"\\nrows top\\naccelerated $b\\n' > /tmp/aac/conf && sudo cp /tmp/aac/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/check.txt"
  log "try $b: agl-accel-check with the folder, depth 24"
  r=$(xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/aac/logs-before; GL_RESOURCES=/tmp/aac/f/ perl -e 'alarm 30; exec @ARGV' /tmp/aac/aac 24 2>&1; echo \"exit \$?\"; for l in \`ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/aac/logs-before -\`; do echo \"== log \$l\"; grep -E 'app on|app off|accelerated|gldGetRendererInfo|gldChoosePixelFormat' \$l | head -40; rm -f \$l; done")
  echo "$r" | tee -a "$out/check.txt" > "$out/try-$b.txt"
  cleanup
  if echo "$r" | grep -q '^accelerated, no recovery: pixel format found, .*accelerated 1, no recovery 1, .*stencil 8, context made'; then log "try $b: FOUND"; found=$b; break; fi
  log "try $b: not found"
done
log "health"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
log "done: found ${found} ($out)"
