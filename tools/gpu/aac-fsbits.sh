#!/bin/bash
# aac-fsbits.sh (gpu, 2026-12-27, queue row 227 X1): the bit search for the second game's FULL-SCREEN pixel format, under
# gpu's claim. Row 220: the game asks only double buffer, depth 32, stencil 8, AGL_FULLSCREEN, and Apple's renderer finds no
# format with AGL_FULLSCREEN. With r50i's `fsformat BIT` the App GLD drops AGL_FULLSCREEN (54) from the list and ORs BIT
# into the formats' and the renderer's flags (with `accelerated 0x100`, row 219). For each candidate bit (twelve at most,
# in the order given): a renderer folder with the App GLD (AppG, r50i or later) in /tmp/aac, the conf naming only the check
# program (/private/tmp/aac/aac) with `accelerated 0x100` and `fsformat BIT`, agl-accel-check run once (depth 32, fs: every
# list with AGL_FULLSCREEN; chosen and a context made, the screen is NOT switched: no aglSetFullScreen), its GLD log copied,
# then the conf, the log and /tmp/aac removed. It stops after the first bit whose accelerated list finds a format with a
# context. No game is started, read or copied. Health at the end. Records in gpu-work/aacs-MMDD-HHMM.
#
#   aac-fsbits.sh [--dry] APP_ON_G5 APP_MD5 BIT [BIT ...]     BIT one bit, 0x1 to 0x80000000
# --dry: prints what it would do and calls neither ssh nor the desk.
# AAC_SET=1 (row 227 X1b, r50j and later): the check program agl-accel-check-tiger3 (d53d0ac4) with 'fs set': the first
# list's context is put on the full screen in the display's current mode (aglSetFullScreen(ctx, 0, 0, 0, 0): no resolution
# change), two cleared frames are swapped (dark blue 2 s, dark green 1 s), aglSetDrawable NULL; one bit only. THE SCREEN
# SHOWS THE TWO COLOURS FOR ABOUT 3 S. FOUND then also needs "aglSetFullScreen: true" and the display back to its size.
# AAC_SIZE=WxH (with AAC_SET=1, row 227 X1c): aglSetFullScreen with that size (AGL's own mode switch), the program
# agl-accel-check-tiger4 (31e1afe6; tiger3's set step plus the size and a read-only 'modes' list).
# AAC_CONTROL=1 (row 227's control, the lead's condition 1): no bit tries; the conf with `accelerated 0x100` only, and
# agl-accel-check-tiger5 (d9fd2f3a) 'offscreen' through the folder: four off-screen lists on buffers of the program's own,
# a red clear read back; no screen change. FOUND = the plain list and the game's list without double buffer read back
# non-zero words. Give one BIT (it is not used). AAC_SET=1 uses tiger5 too (the same set step).
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${1:-}; APP_MD5=${2:-}; shift 2 2>/dev/null || { echo "usage: aac-fsbits.sh [--dry] APP_ON_G5 APP_MD5 BIT [BIT [BIT]]"; exit 2; }
case $APP in *AppG) ;; *) echo "aac-fsbits: APP_ON_G5 must be a GLDriverXenosAppG build (never App)"; exit 2;; esac
case $APP in *[!A-Za-z0-9_./-]*) echo "aac-fsbits: APP_ON_G5: a path of letters, digits, _ . / -"; exit 2;; esac
[ ${#APP_MD5} = 32 ] || { echo "aac-fsbits: APP_MD5 is 32 hex digits"; exit 2; }
[ $# -ge 1 ] && [ $# -le 12 ] || { echo "aac-fsbits: one to twelve bits"; exit 2; }
for b in "$@"; do case $b in 0x[0-9a-f]|0x[0-9a-f]*[0-9a-f]) v=$((b)); [ $v -gt 0 ] && [ $((v & (v - 1))) = 0 ] && [ $v -le $((0x80000000)) ] || { echo "aac-fsbits: $b is not one bit"; exit 2; };; *) echo "aac-fsbits: BIT in hex, 0x1 to 0x80000000"; exit 2;; esac; done
AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger2; AAC_MD5=45d8250fcca398e7554162b1dcb768ba; SET=
case ${AAC_SIZE:-} in "") SIZE=;; [1-9][0-9][0-9]x[1-9][0-9][0-9]|[1-9][0-9][0-9][0-9]x[1-9][0-9][0-9]|[1-9][0-9][0-9][0-9]x[1-9][0-9][0-9][0-9]) SIZE=" ${AAC_SIZE%x*} ${AAC_SIZE#*x}";;
  *) echo "aac-fsbits: AAC_SIZE WIDTHxHEIGHT, e.g. 800x600"; exit 2;; esac
# Row 229 (the crash check): AAC_QUAD=1 with AAC_SET=1 and AAC_SIZE draws frame 3 (an RGBA textured quad) and frame 4 (DXT1)
# after the cleared frames (agl-accel-check-tiger6 1a94a222); AAC_CONTROL=2 runs 'offscreen quad' (the same quads on a buffer
# of the program's own, no screen change). Both use tiger6.
CONTROL=${AAC_CONTROL:-0}; case $CONTROL in 0|1|2) ;; *) echo "aac-fsbits: AAC_CONTROL 0, 1 or 2"; exit 2;; esac
QUAD=${AAC_QUAD:-0}; case $QUAD in 0|1) ;; *) echo "aac-fsbits: AAC_QUAD 0 or 1"; exit 2;; esac
[ $CONTROL != 0 ] && { [ "${AAC_SET:-0}" = 0 ] && [ -z "$SIZE" ] && [ $# = 1 ] || { echo "aac-fsbits: AAC_CONTROL=1 alone, with one BIT"; exit 2; }; AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger5; AAC_MD5=d9fd2f3a513500a6c570083981573b9f; }
case ${AAC_SET:-0} in 0) [ -z "$SIZE" ] || { echo "aac-fsbits: AAC_SIZE needs AAC_SET=1"; exit 2; }; [ $QUAD = 0 ] || { echo "aac-fsbits: AAC_QUAD needs AAC_SET=1 and AAC_SIZE"; exit 2; };; 1) AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger5; AAC_MD5=d9fd2f3a513500a6c570083981573b9f; SET=" set$SIZE"
  [ $# = 1 ] || { echo "aac-fsbits: AAC_SET=1 takes one bit"; exit 2; };; *) echo "aac-fsbits: AAC_SET 0 or 1"; exit 2;; esac
if [ $QUAD = 1 ]; then [ -n "$SIZE" ] || { echo "aac-fsbits: AAC_QUAD needs AAC_SIZE"; exit 2; }; SET="$SET quad"; fi
if [ $QUAD = 1 ] || [ $CONTROL = 2 ]; then AAC=osx360-build/gpu/aglcheck/agl-accel-check-tiger6; AAC_MD5=1a94a222a89d489b41bb694a71f4c513; fi
CONF=/Library/OSX360/XenosGLDApp.conf
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "aac-fsbits: the desk is not held by gpu; nothing done"; exit 1; }
out=$top/gpu-work/aacs-$(date +%m%d-%H%M%S); [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 150 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
cleanup() { xbox "sudo rm -f $CONF; rm -rf /tmp/aac; echo \"conf absent: \$([ -e $CONF ] && echo 0 || echo 1); /tmp/aac absent: \$([ -e /tmp/aac ] && echo 0 || echo 1)\"" | tee -a "$out/check.txt"; }
xbox "[ -e $CONF ] && { echo 'a conf is there already: nothing done'; exit 1; }; ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: nothing done'; exit 1; }; exit 0" | tee -a "$out/check.txt"; st=${PIPESTATUS[0]}
[ $DRY = 1 ] || [ "$st" = 0 ] || { log "stopped before anything"; exit 1; }
found=0
for b in "$@"; do
  FSLINE="fsformat $b\\n"; [ $CONTROL != 0 ] && FSLINE=
  log "try $b: /tmp/aac (the check program, a renderer folder with $APP_MD5), the conf with accelerated 0x100 and fsformat $b"
  xbox "rm -rf /tmp/aac && mkdir -p /tmp/aac/f/GLDriverXenosApp.bundle && for x in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$x\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$x\" /tmp/aac/f/\$n;; esac; done && echo folder" | tee -a "$out/check.txt"
  copy "$AAC" /tmp/aac/aac "$AAC_MD5" || { log "the check program's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
  copy "$APP" /tmp/aac/f/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5" || { log "the GLD's copy failed or its md5 differs: stopped"; cleanup; exit 1; }
  xbox "printf 'program \"/private/tmp/aac/aac\"\\nrows top\\naccelerated 0x100\\n$FSLINE' > /tmp/aac/conf && sudo cp /tmp/aac/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/check.txt"
  RUNARGS="32 0 fs$SET"; [ $CONTROL = 1 ] && RUNARGS=offscreen; [ $CONTROL = 2 ] && RUNARGS="offscreen quad"
  log "try $b: agl-accel-check with the folder: $RUNARGS"
  k0=; [ -n "$SET" ] && k0=$(xbox 'sudo grep -c "kernel\[0\]" /var/log/system.log')   # (c): the kernel lines of the mode switch
  r=$(xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/aac/logs-before; GL_RESOURCES=/tmp/aac/f/ perl -e 'alarm 30; exec @ARGV' /tmp/aac/aac $RUNARGS 2>&1; echo \"exit \$?\"; for l in \`ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/aac/logs-before -\`; do echo \"== log \$l\"; grep -E 'app on|app off|accelerated|gldGetRendererInfo|gldChoosePixelFormat|gldCreateContext|gldAttach|fs-|app drawable' \$l | head -60; rm -f \$l; done")
  [ -n "$k0" ] && [ $DRY = 0 ] && r="$r
$(xbox "sleep 2; sudo grep 'kernel\[0\]' /var/log/system.log | tail -n +$((k0 + 1)) | cut -c1-200 | tail -20 | sed 's/^/K /'")"
  echo "$r" | tee -a "$out/check.txt" > "$out/try-$b.txt"
  cleanup
  if [ $CONTROL = 2 ]; then
    if echo "$r" | grep -q '^off-screen quad: done' && echo "$r" | grep -q '^frame 3 (RGBA quad) drawn: pixel .* (gl error 0)' && echo "$r" | grep -q '^frame 4 (DXT1 quad) drawn'; then log "control quad: DONE (both quads drawn, no crash)"; found=quad; else log "control quad: NOT DONE"; fi
    break
  fi
  if [ $CONTROL = 1 ]; then
    if echo "$r" | grep -q '^plain off-screen: .*aglSetOffScreen true, gl error 0, words [0-9a-f]* 0*[1-9a-f]' && echo "$r" | grep -q "^the game's list without double buffer: .*aglSetOffScreen true, gl error 0, words [0-9a-f]* 0*[1-9a-f]"; then log "control: FOUND (both off-screen lists attach and read back)"; found=control; else log "control: NOT FOUND"; fi
    break
  fi
  if echo "$r" | grep -q '^accelerated.*: pixel format found, .*accelerated 1, .*stencil 8, context made'; then
    if [ -z "$SET" ]; then log "try $b: FOUND"; found=$b; break; fi
    b0=$(echo "$r" | grep '^display before' | cut -d: -f2); b1=$(echo "$r" | grep '^display after' | cut -d: -f2)
    if echo "$r" | grep -q '^aglSetFullScreen: true' && [ -n "$b0" ] && [ "$b0" = "$b1" ]; then log "try $b: FOUND with the full screen set and left ($b0)"; found=$b; break; fi
    log "try $b: format and context, but the full-screen step failed or the display changed (before$b0, after$b1)"
  fi
  log "try $b: not found"
done
log "health"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
log "done: found ${found} ($out)"
