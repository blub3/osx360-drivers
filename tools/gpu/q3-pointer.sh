#!/bin/sh
# q3-pointer.sh (gpu, 2026-12-30, row 327): copied to /tmp/qm on the Xbox by q3-demo-run.sh (Q3_DEMO_POINTER=1) and started in
# the background before the game. It waits up to 200 s until the game has read the walk file (a line in this run's console
# file), then 15 s, then sweeps the pointer and clicks twice, and writes which program is in front after each. No key.
cd /tmp/qm || exit 1
: > out.txt; touch start; i=0
while [ $i -lt 200 ]; do
  i=$((i + 1))
  [ /tmp/q3/console.txt -nt start ] && grep -a -q 'execing osx360walk' /tmp/q3/console.txt && break
  sleep 1
done
[ $i -lt 200 ] || { echo "the walk file was not read: no pointer test" >> out.txt; exit 0; }
sleep 15
# the program in front by System Events, as q3.sh does (row 327: GetFrontProcess gives nothing over SSH)
front() { echo "$(date +%H:%M:%S) front $(osascript -e 'tell application "System Events" to get name of first process whose frontmost is true' 2>&1 | head -1 | cut -c1-80)" >> out.txt; }
say() { echo "$(date +%H:%M:%S) $(./pointer-try "$@" 2>&1); viewpos lines so far $(grep -a -c '^([-0-9]* [-0-9]* [-0-9]*) : ' /tmp/q3/console.txt)" >> out.txt; }
front; say sweep 200; sleep 5; front; say sweep -100; sleep 5
say click; sleep 2; front; say click; sleep 2; front; say sweep 200; sleep 4; front
echo end >> out.txt
