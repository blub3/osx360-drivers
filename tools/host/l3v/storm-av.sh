#!/bin/sh
# storm-av.sh OUT [MIN] (Xbox side; platform, 2026-12-27, queue row 226): the load of l3v's night, started by
# smp6r-run.sh (LOAD=storm-av.sh) in ~/osx360-platform/smp6r: fork-storm.sh (six processes at once every 2 s, as
# a3p's night) into OUT, three cgbench loops (cg1.txt to cg3.txt) and one avmig loop (avmig.txt: 6 threads x
# 20,000, the G5's reference run, with a deadline of 1800 s), so that all three processors emulate and threads
# move between them. Each loop marks its runs (RUN n / EXIT n code, ROUND n start / ROUND n exit code) and ends at
# MIN minutes or when the file stopnow exists; storm.pids holds this script's, the loops' and fork-storm's pids
# (l3v-soak.sh kills them at a stop: Tiger has no pkill).
out=${1:?usage: storm-av.sh OUT [MIN]}; min=${2:-20}; w=0
end=$(( $(date +%s) + min * 60 ))
rm -f stopnow; echo $$ > storm.pids
while [ "$(sysctl -n hw.availcpu)" -lt 3 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO THREE after 600 s: no load" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) THREE UP: fork-storm, three cgbench loops and an avmig loop start ($min min)" >> "$out"; sync
for i in 1 2 3; do
  ( n=0; : > cg$i.txt
    while [ ! -f stopnow ] && [ $(date +%s) -lt $end ]; do
      n=$((n + 1)); echo "RUN $n $(date +%T)" >> cg$i.txt
      ./cgbench 5 >> cg$i.txt 2>&1; echo "EXIT $n $? $(date +%T)" >> cg$i.txt
    done
    echo "LOOP END $n $(date +%T)" >> cg$i.txt ) &
  echo $! >> storm.pids
done
( n=0; : > avmig.txt
  while [ ! -f stopnow ] && [ $(date +%s) -lt $end ]; do
    n=$((n + 1)); echo "ROUND $n start $(date +%T)" >> avmig.txt
    ./avmig -t 6 -n 20000 -D 1800 >> avmig.txt 2>&1; echo "ROUND $n exit $? $(date +%T)" >> avmig.txt
  done
  echo "LOOP END $n $(date +%T)" >> avmig.txt ) &
echo $! >> storm.pids
sh fork-storm.sh "$out" "$min" &
echo $! >> storm.pids
wait
echo "$(date +%T) LOAD END" >> "$out"; sync
