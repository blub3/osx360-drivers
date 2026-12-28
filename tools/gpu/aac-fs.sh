#!/bin/bash
# aac-fs.sh (gpu, 2026-12-27, queue row 220 step 0, the lead's word for step 0 only): whether the second game's lists find a
# format through the App GLD with `accelerated 0x100`, windowed and with AGL_FULLSCREEN, under gpu's claim. agl-accel-check
# (the build with the `fs` argument) in /tmp/aac with a renderer folder holding the App GLD (AppG, r50e or later), the App
# GLD's conf naming only the check program (/private/tmp/aac/aac, its real path) with `accelerated 0x100`; depth 16, 24, 32,
# each without and with `fs` (chosen only, the screen is not switched); 30 s at most each. Then the conf, the check's GLD
# logs and /tmp/aac are removed and xbox-health.sh runs. No game is started, read or copied. Records in gpu-work/aacf-MMDD-HHMM.
#
#   aac-fs.sh [--dry] APP_ON_G5 APP_MD5     e.g. osx360-build/gpu/r50e-out/GLDriverXenosAppG 80cb5020a11d36e5e99c9c237bb8a0b9
# --dry: prints what it would do and calls neither ssh nor the desk.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${1:-}; APP_MD5=${2:-}
case $APP in *AppG) ;; *) echo "aac-fs: APP_ON_G5 must be a GLDriverXenosAppG build (never App)"; exit 2;; esac
case $APP in *[!A-Za-z0-9_./-]*) echo "aac-fs: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
[ ${#APP_MD5} = 32 ] || { echo "aac-fs: APP_MD5 is 32 hex digits"; exit 2; }
AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger2; AAC_MD5=45d8250fcca398e7554162b1dcb768ba
CONF=/Library/OSX360/XenosGLDApp.conf
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "aac-fs: the desk is not held by gpu; nothing done"; exit 1; }
out=$top/gpu-work/aacf-$(date +%m%d-%H%M); [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 300 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
cleanup() { xbox "sudo rm -f $CONF; rm -rf /tmp/aac; echo \"conf absent: \$([ -e $CONF ] && echo 0 || echo 1); /tmp/aac absent: \$([ -e /tmp/aac ] && echo 0 || echo 1)\"" | tee -a "$out/check.txt"; }
xbox "[ -e $CONF ] && { echo 'a conf is there already: nothing done'; exit 1; }; ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: nothing done'; exit 1; }; exit 0" | tee -a "$out/check.txt"; st=${PIPESTATUS[0]}
[ $DRY = 1 ] || [ "$st" = 0 ] || { log "stopped before anything"; exit 1; }
log "1) /tmp/aac (the check program, a renderer folder with $APP_MD5), the conf with accelerated 0x100"
xbox "rm -rf /tmp/aac && mkdir -p /tmp/aac/f/GLDriverXenosApp.bundle && for x in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$x\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$x\" /tmp/aac/f/\$n;; esac; done && echo folder" | tee -a "$out/check.txt"
copy "$AAC" /tmp/aac/aac "$AAC_MD5" || { log "the check program's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
copy "$APP" /tmp/aac/f/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5" || { log "the GLD's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
xbox "printf 'program \"/private/tmp/aac/aac\"\\nrows top\\naccelerated 0x100\\n' > /tmp/aac/conf && sudo cp /tmp/aac/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/check.txt"
log "2) depth 16, 24, 32, windowed and with fs"
xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/aac/logs-before; for d in 16 24 32; do for m in w fs; do echo \"-- depth \$d \$m\"; GL_RESOURCES=/tmp/aac/f/ perl -e 'alarm 30; exec @ARGV' /tmp/aac/aac \$d 0 \$m 2>&1; echo \"exit \$?\"; done; done; for l in \`ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/aac/logs-before -\`; do echo \"== log \$l\"; grep -E 'app on|app off|accelerated-' \$l | head -10; rm -f \$l; done" | tee -a "$out/check.txt"
log "3) the conf and /tmp/aac removed"
cleanup
log "4) health"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
log "done: $out"
