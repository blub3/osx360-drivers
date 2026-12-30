#!/bin/sh
# q3-profile.sh (gpu, 2026-12-28, the lead's yes for the sample round): copied to /tmp/qp on the Xbox by q3-demo-run.sh
# (Q3_DEMO_PROFILE=N) and started in the background before the game, as the ssh user. It waits up to 120 s for Quake3's pid,
# then N s, then runs Tiger's /usr/bin/sample on that pid (through sudo; it only reads the process) for 10 s at 10 ms into
# /tmp/qp/sample.txt. The pid and the start and end times go to /tmp/qp/pid and /tmp/qp/at.
# With a second word "attach" (2026-12-29, after row 273's window outlasted the map): the N s count from the kernel's own
# "full screen test attached" line, not from the pid: the count of that line in system.log (sudo, kernel lines only) is taken
# before the game, and after the pid the watcher waits up to 180 s for it to rise; the time it saw the rise goes to
# /tmp/qp/seen. Without the rise there is no sample ("no attach" in at).
cd /tmp/qp || exit 1
delay=$1
from=${2:-start}
attached() { sudo grep "kernel\[0\]" /var/log/system.log | grep -c "full screen test attached"; }
[ "$from" = attach ] && base=$(attached)
p=
i=0
while [ $i -lt 120 ]; do              # Tiger has no seq
  i=$((i + 1))
  p=$(ps -axco pid,command | awk '$2 == "Quake3" {print $1}' | head -1)
  [ -n "$p" ] && break
  sleep 1
done
[ -n "$p" ] || { echo "no Quake3" > at; exit 0; }
echo "$p" > pid
if [ "$from" = attach ]; then
  i=0
  while [ $i -lt 180 ]; do
    i=$((i + 1))
    [ "$(attached)" -gt "$base" ] && { date +%H:%M:%S > seen; break; }
    sleep 1
  done
  [ -s seen ] || { echo "no attach" > at; exit 0; }
fi
sleep "$delay"
date +%H:%M:%S > at
sudo /usr/bin/sample "$p" 10 10 -file /tmp/qp/sample.txt > out 2>&1
date +%H:%M:%S >> at
