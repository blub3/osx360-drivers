#!/bin/sh
# a1-run.sh: G-07's first application frames, the Xbox's side (docs/gpu-app-frames.md, section 5). Run as the console user
# on a boot with XenosGPU loaded (an l2a boot), with /Library/OSX360/XenosGLDApp.conf naming /private/tmp/a1/gl-check (put
# there by hand under the run's go, root's, mode 644; removed after). Not run yet: nothing of it has reached the Xbox.
# gl-check runs twice through GLDriverXenosApp on GLRendererFloat, as GL_RESOURCES gives it:
#   ref/gl-check   not named: no slot taken, Apple's GLRendererFloat alone (the control)
#   gl-check       named: its frames by the policy, on the GPU where G-03 takes them
# Nothing is installed in /System; the GLD log lines go to /var/tmp/xenos-gld.*.log as for every logging GLD.
#   a1-run.sh      in /tmp/a1, which holds gl-check, ref/gl-check and GLDriverXenosApp; results in /tmp/a1/r-*
apple=/System/Library/Frameworks/OpenGL.framework/Resources
cd /tmp/a1 || exit 2
rm -rf f-app r-*; mkdir f-app
for b in $apple/*.bundle; do
  n=`basename $b`
  [ "$n" = GLDriver.bundle ] || ln -s "$b" "f-app/$n"
done
mkdir f-app/GLDriverXenosApp.bundle && cp GLDriverXenosApp f-app/GLDriverXenosApp.bundle/GLDriverXenosApp || exit 2
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > logs-before.txt
run() {   # NAME PROGRAM: 60 s at most
  mkdir "r-$1"
  ( GL_RESOURCES=/tmp/a1/f-app/; export GL_RESOURCES; "$2" "r-$1" > "r-$1.out" 2>&1; echo $? > "r-$1.status" ) &
  n=0
  while [ ! -s "r-$1.status" ] && [ $n -lt 60 ]; do sleep 1; n=$((n+1)); done
  [ -s "r-$1.status" ] || { kill -KILL $! 2>/dev/null; echo killed > "r-$1.status"; }
  echo "$1: exit `cat r-$1.status`, `ls r-$1 | wc -l | tr -d ' '` pictures"
}
run control /tmp/a1/ref/gl-check
run app /tmp/a1/gl-check
ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 logs-before.txt - > logs.txt
for f in `cat logs.txt`; do echo "== $f"; grep -a "app" "$f" | head -60; done > r-app-lines.txt
cat r-app-lines.txt | head -80
