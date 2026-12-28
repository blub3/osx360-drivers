#!/bin/bash
# aac-run.sh (gpu, 2026-12-27, queue row 218, the lead's word of 05:36): the second game's pixel format asked of Tiger's
# renderers by agl-accel-check (built for Tiger on the G5), under gpu's claim. No game is started, read or copied.
# (a) Apple's renderers alone, (b) with GL_RESOURCES set to a renderer folder made as q3-demo-run.sh makes it, with the
# App GLD given (AppG only). Each with depth 16 and 24. Each run is ended after 30 s at most (perl's alarm: Tiger has no
# timeout). Then /tmp/aac is removed and xbox-health.sh runs. Records in gpu-work/aac-MMDD-HHMM.
#
#   aac-run.sh [--dry] APP_ON_G5 APP_MD5     e.g. osx360-build/gpu/r50d-out/GLDriverXenosAppG 7773c39cf409af18df5d2fd433d5a387
# --dry: prints what it would do and calls neither ssh nor the desk.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${1:-}; APP_MD5=${2:-}
case $APP in *AppG) ;; *) echo "aac-run: APP_ON_G5 must be a GLDriverXenosAppG build (never App)"; exit 2;; esac
case $APP in *[!A-Za-z0-9_./-]*) echo "aac-run: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
[ ${#APP_MD5} = 32 ] || { echo "aac-run: APP_MD5 is 32 hex digits"; exit 2; }
AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger; AAC_MD5=82498f284ef5dc4e7e825576bdd9e8a5
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "aac-run: the desk is not held by gpu; nothing done"; exit 1; }
out=$top/gpu-work/aac-$(date +%m%d-%H%M); [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 150 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
log "1) /tmp/aac: the check program and a renderer folder with $APP_MD5"
xbox "rm -rf /tmp/aac && mkdir -p /tmp/aac/f/GLDriverXenosApp.bundle && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" /tmp/aac/f/\$n;; esac; done && echo folder" | tee -a "$out/check.txt"
copy "$AAC" /tmp/aac/aac "$AAC_MD5" || { log "the check program's copy failed or its md5 differs: stopped"; xbox "rm -rf /tmp/aac"; exit 1; }
copy "$APP" /tmp/aac/f/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5" || { log "the GLD's copy failed or its md5 differs: stopped"; xbox "rm -rf /tmp/aac"; exit 1; }
for d in 16 24; do
  log "2a) Apple's renderers alone, depth $d"
  xbox "perl -e 'alarm 30; exec @ARGV' /tmp/aac/aac $d 2>&1; echo \"exit \$?\"" | tee -a "$out/check.txt"
  log "2b) with the App GLD's folder (GL_RESOURCES), depth $d"
  xbox "GL_RESOURCES=/tmp/aac/f/ perl -e 'alarm 30; exec @ARGV' /tmp/aac/aac $d 2>&1; echo \"exit \$?\"" | tee -a "$out/check.txt"
done
log "3) /tmp/aac removed"
xbox "rm -rf /tmp/aac; ls -d /tmp/aac 2>&1 | grep -c 'No such' | sed 's/^/removed: /'" | tee -a "$out/check.txt"
log "4) health"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
log "done: $out"
