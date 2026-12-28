#!/bin/bash
# a1.sh: run A1 (G-07's first application frames, docs/gpu-app-frames.md section 4) in its safe form, from this computer,
# under gpu's claim, on a boot with XenosGPU loaded (l2b): the desktop on software first (GPU-OFF + GUI restart), so the app
# is XenosGPU's only client; the control half first; then everything taken away again and the desktop back on the GPU.
#   1. stage /tmp/a1 on the Xbox from the G5 (GLDriverXenosApp, gl-check twice, a1-run.sh), checksums checked
#   2. GPU-OFF + GUI restart: qe-probe off
#   3. /Library/OSX360/XenosGLDApp.conf (root:wheel 644): program /private/tmp/a1/gl-check, rows top, depth off
#   4. a1-run.sh (control, then app) as the console user; results to gpu-work/a1/
#   5. always, also after a failure from step 2 on: the conf and /tmp/a1/f-app removed, GPU-OFF removed, GUI restart,
#      qe-probe on and the new display log's updates (criterion 6)
#   6. a1-compare.py over the two picture sets
#   a1.sh [--dry]      --dry prints every step and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
[ $# = 0 ] || { echo "a1: unknown argument $1"; exit 2; }
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/${A1_OUT:-a1}
# 2026-12-13 (A1b): run alone, not only inside a qNN-run.sh, so it checks gpu's claim itself
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "a1: the desk is not held by gpu; nothing done"; exit 1; }
[ $DRY = 1 ] || "$(dirname "$0")/one-cpu.sh" || exit 1
SO="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${A1_APP:-osx360-build/gpu/gapp3/out/GLDriverXenosApp}; APP_MD5=${A1_APP_MD5:-8a9abebe4c2583bb7b7765a432844914}
# queue 78 and later: A1_APP / A1_APP_MD5 name another App GLD build, A1_OUT another folder under gpu-work (defaults: run 4's)
case $APP in *[!A-Za-z0-9._/-]*|/*) echo "a1: A1_APP is a plain path under ~"; exit 2;; esac
# A1b (r17, 2026-12-13): A1_EXTRA adds configuration items after "depth off" (words and spaces only, ';' between items:
# e.g. "textures on;enter 1;backoff 1"); A1_CORNER the corner's limit per channel in a1-compare.py (default 0: exact)
EXTRA=${A1_EXTRA:-}; CORNER=${A1_CORNER:-0}
case $EXTRA in *[!a-z0-9\ \;]*) echo "a1: A1_EXTRA is words, numbers, spaces and ';'"; exit 2;; esac
case $CORNER in [0-9]) ;; *) echo "a1: A1_CORNER is one digit"; exit 2;; esac
# A1_FILTERED: scenes judged by D-01 (e.g. 03,05); A1_TIES=1: scene 2's texel-boundary ties (a1-compare.py says how)
FILTERED=${A1_FILTERED:-}; TIES=${A1_TIES:-0}
# A1_WINDOW=1 (r23, 2026-12-14): a1-run.sh's window mode (gl-check's scenes in a window, the App GLD wrapping Apple's generic
# renderer: A1_APP names a GLDriverXenosAppG build, A1_CHECK a gl-check with GL_CHECK_WINDOW)
WINDOW_WORD=; [ "${A1_WINDOW:-0}" = 1 ] && WINDOW_WORD=window
case $FILTERED in *[!0-9,]*) echo "a1: A1_FILTERED is scene numbers and commas"; exit 2;; esac
CMPX=""; [ -n "$FILTERED" ] && CMPX="filtered=$FILTERED"; [ "$TIES" = 1 ] && CMPX="$CMPX ties"
EXTRA_LINES=$(printf '%s' "$EXTRA" | tr ';' '\n' | sed 's/$/\\n/' | tr -d '\n')
case ${A1_OUT:-a1} in *[!A-Za-z0-9._-]*) echo "a1: A1_OUT is a plain folder name"; exit 2;; esac
# 2026-12-13: gl-check with GL_CHECK_RENDERER (tools/gpu/gl-check.c), built alone in the gpu folder on the G5 with make-gld.sh's
# flags (-arch ppc, the 10.4u SDK; without them run 4 at 07:43 got "Bad CPU type in executable")
CHECK=${A1_CHECK:-osx360-build/gpu/a1probe/gl-check}; CHECK_MD5=${A1_CHECK_MD5:-77eea232536943d9114a6edf50d0f3ce}   # A1_CHECK: decision 37's gl-check with scene 15
case $CHECK in *[!A-Za-z0-9._/-]*|/*) echo "a1: A1_CHECK is a plain path under ~"; exit 2;; esac
PROBE=osx360-build/gpu/a1probe/a1-format-probe; PROBE_MD5=7fa51d023f529f59d5f9cf718ddd682b   # tools/gpu/a1-format-probe.c
CONF=/Library/OSX360/XenosGLDApp.conf; OFF=/Library/OSX360/GPU-OFF
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -2; else timeout 180 ssh $SO -n xbox "$1"; fi; }
pipe() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; else
  (set -o pipefail; timeout 60 ssh $SO -n g5 "cat $1" | timeout 60 ssh $SO xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
gui() {   # NAME: GUI restart, then qe-probe and the newest display log's last limits line and update counts
  xbox 'touch /tmp/a1-mark'
  if [ $DRY = 1 ]; then echo "DRY xbox-gui.sh restart; qe-probe"; return 0; fi
  "$here/tools/host/xbox-gui.sh" restart > "$out/$1-gui.txt" 2>&1 || return 1
  sleep 20
  xbox 'cd; ./qe-probe 2>&1' > "$out/$1-qe.txt"
  # 2026-12-13: with no new log, "ls -t" without names listed the home folder (run 3: "cat: osx360-lead: Is a directory");
  # find alone, then only a name of the expected form (r11 adds .PID.N.log)
  log=$(xbox 'find /var/tmp -maxdepth 1 -type f -name "xenos-display.*.log" -newer /tmp/a1-mark 2>/dev/null' |
        grep -E '^/var/tmp/xenos-display\.[0-9]+(\.[0-9])?\.log$' | tail -1)
  [ -n "$log" ] && xbox "cat '$log'" > "$out/$1-display.log"
  echo "$1: $(grep -o 'Quartz Extreme o[nf]*' "$out/$1-qe.txt" | head -1); log ${log:-none}; $(grep -a -m1 'display: limits' "$out/$1-display.log" 2>/dev/null)" | tee -a "$out/steps.txt"
}
cleanup() {
  say "5) the way back: conf and f-app removed, GPU-OFF removed, GUI restart"
  xbox "sudo rm -f $CONF; rm -rf /tmp/a1/f-app; sudo rm -f $OFF; ls $CONF $OFF 2>&1 | grep -c 'No such' | sed 's/^/absent: /'"
  gui back || echo "the way back: GUI restart failed" | tee -a "$out/steps.txt"
  [ $DRY = 1 ] && return
  grep -q 'Quartz Extreme on$' "$out/back-qe.txt" || echo "criterion 6: Quartz Extreme not on" | tee -a "$out/steps.txt"
  sleep 15; [ -n "${log:-}" ] && xbox "cat $log" > "$out/back-display.log"
  echo "criterion 6: GPU shown $(grep -a -c 'GPU shown (ok)' "$out/back-display.log" 2>/dev/null), software $(grep -a -c 'software shown' "$out/back-display.log" 2>/dev/null)" | tee -a "$out/steps.txt"
}

if [ $DRY = 0 ]; then
  "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "a1: the desk is not held by gpu; nothing done"; exit 1; }
  [ ! -e "$out" ] || { echo "a1: $out exists; nothing done"; exit 1; }
  [ "$(xbox 'ps -ax | grep "[S]creenSaverEngine" | wc -l' | tr -d ' ')" = 0 ] || { echo "a1: the screen saver runs; nothing done"; exit 1; }
  xbox 'kextstat | grep -q XenosGPU' || { echo "a1: XenosGPU is not loaded; nothing done"; exit 1; }
fi
if [ $DRY = 1 ]; then out=$(mktemp -d); else mkdir -p "$out"; fi
say "1) stage /tmp/a1"
xbox 'rm -rf /tmp/a1 && mkdir -p /tmp/a1/ref' || exit 1
pipe $APP /tmp/a1/GLDriverXenosApp $APP_MD5 || { echo "a1: GLDriverXenosApp copy"; exit 1; }
pipe $CHECK /tmp/a1/gl-check $CHECK_MD5 && pipe $CHECK /tmp/a1/ref/gl-check $CHECK_MD5 || { echo "a1: gl-check copy"; exit 1; }
pipe $PROBE /tmp/a1/a1-format-probe $PROBE_MD5 || { echo "a1: a1-format-probe copy"; exit 1; }
if [ $DRY = 1 ]; then echo "DRY copy a1-run.sh to xbox:/tmp/a1/a1-run.sh"; else
  timeout 60 ssh $SO xbox 'cat > /tmp/a1/a1-run.sh && chmod 755 /tmp/a1/a1-run.sh' < "$here/tools/gpu/a1-run.sh" || exit 1; fi
say "2) GPU-OFF + GUI restart (the desktop on software)"
trap cleanup EXIT
xbox "sudo touch $OFF" || exit 1
gui off || exit 1
[ $DRY = 1 ] || grep -q 'Quartz Extreme off$' "$out/off-qe.txt" || { echo "a1: Quartz Extreme not off after GPU-OFF"; exit 1; }
say "3) the configuration"
xbox "printf 'program /private/tmp/a1/gl-check\nrows top\ndepth off\n$EXTRA_LINES' > /tmp/a1/conf && sudo mkdir -p /Library/OSX360 &&
  sudo cp /tmp/a1/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && ls -l $CONF && cat $CONF" | tee -a "$out/steps.txt"
say "4) a1-run.sh (control first)"
xbox "cd /tmp/a1 && ./a1-run.sh $WINDOW_WORD" | tee -a "$out/steps.txt"
if [ $DRY = 0 ]; then
  timeout 120 ssh $SO -n xbox 'cd /tmp/a1 && tar cf - r-*' | (cd "$out" && tar xf -)
  ls "$out"/r-control | wc -l | sed 's/^/control pictures: /'; ls "$out"/r-app | wc -l | sed 's/^/app pictures: /'
fi
cleanup; trap - EXIT
say "6) compare"
[ $DRY = 1 ] && { echo "DRY a1-compare.py $out/r-control $out/r-app $CORNER $CMPX"; exit 0; }
[ -s "$out/r-control.out" ] && [ -s "$out/r-app.out" ] || { echo "a1: no output of the runs fetched"; exit 1; }
cmp -s <(grep -v "^scene" "$out/r-control.out") <(grep -v "^scene" "$out/r-app.out") && echo "text (without the hash lines): equal" || echo "text: differs"
python3 -I "$here/tools/gpu/a1-compare.py" "$out/r-control" "$out/r-app" "$CORNER" $CMPX | tee "$out/compare.txt"
echo "the app's lines:"; grep -a -c "app " "$out/r-app-lines.txt"; grep -a "app on\|app off\|app client\|app drawable\|failed\|refused" "$out/r-app-lines.txt" | head -12
