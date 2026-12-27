#!/bin/sh
# a1-run.sh: G-07's first application frames, the Xbox's side (docs/gpu-app-frames.md, section 4). Started by
# tools/gpu/a1.sh over SSH as the console user, in /tmp/a1, which holds gl-check, ref/gl-check and GLDriverXenosApp; on a
# boot with XenosGPU loaded, the desktop on software (GPU-OFF), /Library/OSX360/XenosGLDApp.conf naming
# /private/tmp/a1/gl-check. gl-check runs twice with GL_RESOURCES=/tmp/a1/f-app/, a folder whose only renderer is
# GLDriverXenosApp (it wraps GLRendererFloat by its absolute path; Apple's GLRendererFloat bundle is left out so that no
# second renderer has the same ID) besides Apple's generic renderer:
#   ref/gl-check   not named: no slot taken, GLRendererFloat through the logging GLD (the control, first)
#   gl-check       named: its frames by the policy, on the GPU where G-03 takes them
# Nothing is installed in /System; the GLD's lines go to /var/tmp/xenos-gld.*.log as for every logging GLD.
# 2026-12-13 (run 3: GLRendererFloat alone, 0 formats; runs 1 and 2 had Apple's generic renderer too and kept float's
# format): Apple's GLDriver.bundle (the generic renderer, 0x20200) stays in f-app as it is, and both programs ask for
# 0x20400 alone (GL_CHECK_RENDERER, tools/gpu/gl-check.c), the renderer GLDriverXenosApp gives. A1_RENDERER= (empty)
# leaves the request as it was.
#   a1-run.sh [--dry]      results in /tmp/a1/r-*; --dry prints what it would do and touches nothing
apple=/System/Library/Frameworks/OpenGL.framework/Resources
if [ "${1:-}" = --dry ]; then
  echo "DRY a1-run: in /tmp/a1: f-app with links to $apple/*.bundle except GLRendererFloat and GLDriverXenos* bundles,"
  echo "DRY   plus GLDriverXenosApp.bundle; run ref/gl-check (control) then gl-check (app), 60 s each, GL_CHECK_RENDERER=${A1_RENDERER-0x20400};"
  echo "DRY   first a1-format-probe with f-app and with Apple's folder (r-probe.txt); collect the GLD's app lines"
  exit 0
fi
[ $# = 0 ] || { echo "a1-run: unknown argument $1"; exit 2; }
cd /tmp/a1 || exit 2
rm -rf f-app r-*; mkdir f-app
for b in $apple/*.bundle; do
  n=`basename $b`
  case $n in GLRendererFloat.bundle|GLDriverXenos*.bundle) ;; *) ln -s "$b" "f-app/$n";; esac
done
mkdir f-app/GLDriverXenosApp.bundle && cp GLDriverXenosApp f-app/GLDriverXenosApp.bundle/GLDriverXenosApp || exit 2
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > logs-before.txt
# the formats f-app's renderers accept (tools/gpu/a1-format-probe.c; a look, it creates no context), then Apple's own folder
for f in f-app $apple; do echo "== $f"; GL_RESOURCES=$f/ ./a1-format-probe 2>&1; done > r-probe.txt
grep -c "formats [1-9]" r-probe.txt | sed 's/^/probe: requests with formats: /'
run() {   # NAME PROGRAM: 60 s at most
  mkdir "r-$1"
  ( GL_RESOURCES=/tmp/a1/f-app/; GL_CHECK_RENDERER=${A1_RENDERER-0x20400}; export GL_RESOURCES GL_CHECK_RENDERER; "$2" "r-$1" > "r-$1.out" 2>&1; echo $? > "r-$1.status" ) &
  n=0
  while [ ! -s "r-$1.status" ] && [ $n -lt 60 ]; do sleep 1; n=$((n+1)); done
  [ -s "r-$1.status" ] || { kill -KILL $! 2>/dev/null; echo killed > "r-$1.status"; }
  echo "$1: exit `cat r-$1.status`, `ls r-$1 | wc -l | tr -d ' '` pictures, $n s"
}
run control /tmp/a1/ref/gl-check
run app /tmp/a1/gl-check
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 logs-before.txt - > logs.txt
for f in `cat logs.txt`; do echo "== $f"; head -1 "$f"; grep -a "app" "$f" | head -80; done > r-app-lines.txt
echo "new GLD logs: `wc -l < logs.txt | tr -d ' '`"
