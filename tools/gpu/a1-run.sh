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
#   a1-run.sh [--dry] [window]      results in /tmp/a1/r-*; --dry prints what it would do and touches nothing
# window (r23, 2026-12-14): the App GLD in /tmp/a1/GLDriverXenosApp wraps Apple's generic renderer (GLDriverXenosAppG), so the
# folder leaves out Apple's GLDriver.bundle in place of GLRendererFloat's; both programs run with GL_CHECK_WINDOW=1 (their
# scenes in a window) from the console session, each started by `open` on a wrapper application in /tmp/a1 (W-NAME.app),
# with no GL_CHECK_RENDERER (GLUT asks for the window).
apple=/System/Library/Frameworks/OpenGL.framework/Resources
if [ "${1:-}" = --dry ]; then
  echo "DRY a1-run: in /tmp/a1: f-app with links to $apple/*.bundle except GLRendererFloat and GLDriverXenos* bundles,"
  echo "DRY   plus GLDriverXenosApp.bundle; run ref/gl-check (control) then gl-check (app), 60 s each, GL_CHECK_RENDERER=${A1_RENDERER-0x20400};"
  echo "DRY   first a1-format-probe with f-app and with Apple's folder (r-probe.txt); collect the GLD's app lines"
  exit 0
fi
WINDOW=0; [ "${1:-}" = window ] && { WINDOW=1; shift; }
[ $# = 0 ] || { echo "a1-run: unknown argument $1"; exit 2; }
left=GLRendererFloat.bundle; [ $WINDOW = 1 ] && left=GLDriver.bundle
cd /tmp/a1 || exit 2
rm -rf f-app r-*; mkdir f-app
for b in $apple/*.bundle; do
  n=`basename $b`
  case $n in $left|GLDriverXenos*.bundle) ;; *) ln -s "$b" "f-app/$n";; esac
done
mkdir f-app/GLDriverXenosApp.bundle && cp GLDriverXenosApp f-app/GLDriverXenosApp.bundle/GLDriverXenosApp || exit 2
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > logs-before.txt
# the formats f-app's renderers accept (tools/gpu/a1-format-probe.c; a look, it creates no context), then Apple's own folder
for f in f-app $apple; do echo "== $f"; GL_RESOURCES=$f/ ./a1-format-probe 2>&1; done > r-probe.txt
grep -c "formats [1-9]" r-probe.txt | sed 's/^/probe: requests with formats: /'
run() {   # NAME PROGRAM: 60 s at most
  mkdir "r-$1"
  if [ $WINDOW = 1 ]; then          # a wrapper application, so that the window has the console session's window server
    mkdir -p "W-$1.app/Contents/MacOS"
    printf '#!/bin/sh\ncd /tmp/a1\nGL_RESOURCES=/tmp/a1/f-app/ GL_CHECK_WINDOW=1 %s r-%s > r-%s.out 2>&1\necho $? > r-%s.status\n' "$2" "$1" "$1" "$1" > "W-$1.app/Contents/MacOS/W-$1"
    chmod 755 "W-$1.app/Contents/MacOS/W-$1"
    printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>W-%s</string><key>CFBundleIdentifier</key><string>org.osx360.a1.%s</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' "$1" "$1" > "W-$1.app/Contents/Info.plist"
    open "/tmp/a1/W-$1.app"
  else
  ( GL_RESOURCES=/tmp/a1/f-app/; GL_CHECK_RENDERER=${A1_RENDERER-0x20400}; export GL_RESOURCES GL_CHECK_RENDERER; "$2" "r-$1" > "r-$1.out" 2>&1; echo $? > "r-$1.status" ) &
  fi
  n=0
  while [ ! -s "r-$1.status" ] && [ $n -lt 60 ]; do sleep 1; n=$((n+1)); done
  if [ ! -s "r-$1.status" ]; then
    if [ $WINDOW = 1 ]; then ps -axco pid,command | awk '$2 == "gl-check" {print $1}' | xargs kill -KILL 2>/dev/null; else kill -KILL $! 2>/dev/null; fi
    echo killed > "r-$1.status"
  fi
  echo "$1: exit `cat r-$1.status`, `ls r-$1 | wc -l | tr -d ' '` pictures, $n s"
}
run control /tmp/a1/ref/gl-check
run app /tmp/a1/gl-check
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 logs-before.txt - > logs.txt
for f in `cat logs.txt`; do echo "== $f"; head -1 "$f"; grep -a "app" "$f" | head -80; done > r-app-lines.txt
echo "new GLD logs: `wc -l < logs.txt | tr -d ' '`"
