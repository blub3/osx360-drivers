#!/bin/sh
# G-01, the reading part (2026-12-04): three programs on Apple's software renderer with GLDriverXenosSlots in front of it
# (the logging GLD that also counts the dispatch slots; nothing is drawn differently): gl-check (14 off-screen scenes),
# gl-cube (a textured spinning cube in a window) and the Flurry screen saver. Run on the Xbox as the console user, no root,
# nothing installed: the programs find the GLD through GL_RESOURCES, as in step 4.1b. No GPU is involved.
#   g01-run.sh DIR     DIR holds gl-check, gl-cube and GLDriverXenosSlots; results in DIR/r-*, the new logs listed in
#                      DIR/logs.txt
# Prints one line per step; exit 0 when every step went as its criterion says (docs/gpu-driver-plan.md, "G-01 reading run").
base=${1:?usage: g01-run.sh DIR}
apple=/System/Library/Frameworks/OpenGL.framework/Resources
saver=/System/Library/Frameworks/ScreenSaver.framework/Resources/ScreenSaverEngine.app/Contents/MacOS/ScreenSaverEngine
cd "$base" || exit 2
bad=0
fail() { echo "FAIL: $*"; bad=1; }

rm -rf f-slots; mkdir f-slots
for b in $apple/*.bundle; do
  n=`basename $b`
  [ "$n" = GLDriver.bundle ] || ln -s "$b" "f-slots/$n"
done
mkdir f-slots/GLDriverXenosSlots.bundle && cp GLDriverXenosSlots f-slots/GLDriverXenosSlots.bundle/GLDriverXenosSlots || exit 2
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > logs-before.txt

# limited SECONDS NAME WITH-GLD COMMAND...: the command in the background, stopped after SECONDS (TERM, then KILL after 3 s);
# its exit status in r-NAME.status, or "killed"
limited() {
  seconds=$1; name=$2; with=$3; shift 3
  rm -f "r-$name.status"
  (
    if [ "$with" = yes ]; then GL_RESOURCES="$base/f-slots/"; export GL_RESOURCES; fi
    "$@" > "r-$name.out" 2>&1
    echo $? > "r-$name.status"
  ) &
  n=0
  while [ ! -s "r-$name.status" ] && [ $n -lt $seconds ]; do sleep 1; n=$((n+1)); done
  if [ ! -s "r-$name.status" ]; then
    children $! | xargs kill -TERM 2>/dev/null
    sleep 3
    children $! | xargs kill -KILL 2>/dev/null
    wait $!
    echo killed > "r-$name.status"
  fi
}
children() { ps axo pid,ppid | awk -v p=$1 '$2 == p {print $1}'; }

# 1. gl-check: the pictures and the text must equal the control's
rm -rf r-control r-slots; mkdir r-control r-slots
limited 60 check-control no ./gl-check r-control
limited 60 check-slots yes ./gl-check r-slots
[ "`cat r-check-control.status`" = 0 ] || fail "gl-check control: `cat r-check-control.status`"
[ "`cat r-check-slots.status`" = 0 ] || fail "gl-check with the slots GLD: `cat r-check-slots.status`"
same=yes
cmp -s r-check-control.out r-check-slots.out || same=no
for f in r-control/scene-*.raw; do cmp -s "$f" "r-slots/`basename $f`" || same=no; done
[ `ls r-control | wc -l` = `ls r-slots | wc -l` ] || same=no
[ $same = yes ] || fail "gl-check: pictures or text differ"
echo "gl-check: control `cat r-check-control.status`, slots `cat r-check-slots.status`, `ls r-slots/scene-*.raw 2>/dev/null | wc -l | tr -d ' '` pictures, equal: $same"

# 2. gl-cube for 10 s, without and with: both "window shown", the same centre pixel
limited 40 cube-control no ./gl-cube 10
limited 40 cube-slots yes ./gl-cube 10
grep -q 'gl-cube: window shown' r-cube-control.out || fail "gl-cube control: `tail -1 r-cube-control.out`"
grep -q 'gl-cube: window shown' r-cube-slots.out || fail "gl-cube with the slots GLD: `tail -1 r-cube-slots.out`"
c1=`sed -n 's/.*from the renderer \(0x[0-9a-f]*\).*/\1/p' r-cube-control.out`
c2=`sed -n 's/.*from the renderer \(0x[0-9a-f]*\).*/\1/p' r-cube-slots.out`
[ -n "$c1" ] && [ "$c1" = "$c2" ] || fail "gl-cube: centre $c1 without, $c2 with"
echo "gl-cube: control `cat r-cube-control.status` ($c1), slots `cat r-cube-slots.status` ($c2); `grep frames r-cube-slots.out`"

# 3. Flurry for 20 s, then stopped (a screen saver runs until stopped): it must still run at 20 s and leave nothing behind
limited 20 flurry yes "$saver" -module Flurry
[ "`cat r-flurry.status`" = killed ] || fail "Flurry ended by itself: `cat r-flurry.status`"
sleep 2
if ps axww | grep -v grep | grep -q ScreenSaverEngine; then fail "ScreenSaverEngine still running"; fi
echo "flurry: `cat r-flurry.status` after 20 s"

ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 logs-before.txt - > logs.txt
echo "new logs: `wc -l < logs.txt | tr -d ' '`"
for f in `cat logs.txt`; do echo "  $f `head -1 $f | cut -d' ' -f3,5-`"; done
[ $bad = 0 ] && echo "g01-run: every step as its criterion says" || echo "g01-run: FAILED"
exit $bad
