#!/bin/sh
# Step 4.1b, first part: the logging GLD in one test program (criteria in docs/gpu-driver-plan.md).
# Runs on the Xbox as the logged-in user, no root. ~/gld-test holds gl-check, GLDriverXenosLog and
# GLDriverXenosRefuse (the build whose stock path does not exist).
#   run-on-tiger.sh prepare | control | links | ours COUNT | refuse | lone | time
# Each prints one line per run and stops at the first failure.
base=$HOME/gld-test
apple=/System/Library/Frameworks/OpenGL.framework/Resources
cd "$base" || exit 2

folder() { # name own-binary-or-empty with-apple's-driver(yes/no)
  rm -rf "f-$1"; mkdir "f-$1"
  for b in $apple/*.bundle; do
    n=`basename $b`
    [ "$n" = GLDriver.bundle ] && [ "$3" = no ] && continue
    ln -s "$b" "f-$1/$n"
  done
  if [ -n "$2" ]; then mkdir "f-$1/$2.bundle"; cp "$2" "f-$1/$2.bundle/$2"; fi
}

# run NAME FOLDER-or-empty: pictures in r-NAME, text in r-NAME/out.txt; ends after 30 s.
run() {
  rm -rf "r-$1" "status-$1"; mkdir "r-$1"
  (
    if [ -n "$2" ]; then GL_RESOURCES="$base/f-$2/"; export GL_RESOURCES; fi
    ./gl-check "r-$1" > "r-$1/out.txt" 2>&1
    echo $? > "status-$1"
  ) 2>/dev/null &
  shell=$!; n=0
  while [ ! -s "status-$1" ]; do
    n=$((n+1))
    if [ $n -gt 30 ]; then
      ps axo pid,ppid | awk -v p=$shell '$2 == p {print $1}' | xargs kill -9
      echo "$1: TIMEOUT"; return 99
    fi
    sleep 1
  done
  return `cat "status-$1"`
}

same() { # compare with the control
  cmp "r-control-1/out.txt" "r-$1/out.txt" || return 1
  for f in r-control-1/scene-*.raw; do cmp "$f" "r-$1/`basename $f`" || return 1; done
  [ `ls r-$1 | wc -l` = `ls r-control-1 | wc -l` ]
}

logs() { ls /var/tmp/xenos-gld.*.log 2>/dev/null | wc -l | tr -d ' '; }

case $1 in
prepare)
  folder links "" yes
  folder ours GLDriverXenosLog no
  folder refuse GLDriverXenosRefuse yes
  folder lone GLDriverXenosRefuse no
  ls f-links f-ours f-refuse f-lone ;;
control)
  for i in 1 2 3; do
    run control-$i "" || { echo "control $i: exit $?"; tail -3 r-control-$i/out.txt; exit 1; }
    [ $i = 1 ] || same control-$i || exit 1
    echo "control $i: ok, `ls r-control-$i/scene-*.raw | wc -l | tr -d ' '` pictures, `tail -1 r-control-$i/out.txt`"
  done ;;
links)
  run links links || { echo "links: exit $?"; tail -3 r-links/out.txt; exit 1; }
  same links || exit 1
  echo "links: equal to the control" ;;
ours)
  i=1
  while [ $i -le ${2:-1} ]; do
    before=`logs`
    run ours ours || { echo "ours $i: exit $?"; tail -3 r-ours/out.txt; exit 1; }
    same ours || { echo "ours $i: differs from the control"; exit 1; }
    after=`logs`
    [ $((after-before)) = 1 ] || { echo "ours $i: $((after-before)) new logs"; exit 1; }
    echo "ours $i: equal to the control, one log"
    i=$((i+1))
  done ;;
refuse)
  before=`logs`
  run refuse refuse || { echo "refuse: exit $?"; tail -3 r-refuse/out.txt; exit 1; }
  same refuse || exit 1
  echo "refuse: equal to the control, $((`logs`-before)) new log(s)" ;;
time)
  for f in "" ours; do
    i=0; while [ $i -lt 5 ]; do
      rm -rf r-time; mkdir r-time
      if [ -n "$f" ]; then ( time env GL_RESOURCES="$base/f-$f/" ./gl-check r-time >/dev/null ) 2>&1 | grep real | sed "s/^/${f}: /"
      else ( time ./gl-check r-time >/dev/null ) 2>&1 | grep real | sed "s/^/control: /"; fi
      i=$((i+1)); done
  done ;;
lone)
  run lone lone; status=$?
  echo "lone: exit $status"; tail -3 r-lone/out.txt ;;
*) echo "usage"; exit 2 ;;
esac
