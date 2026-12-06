#!/bin/sh
# Runs ON THE XBOX during a network test: once a second it appends the driver's counts, en3's
# packet counts, mbuf clusters and the load to FILE, then calls sync, so a dead link or a
# frozen console still leaves the record on the disk (and sync also writes system.log's
# newest lines). A gap in the seconds means user processes did not run.
#
# Usage: eth-trace.sh SECONDS FILE      (stops early when FILE.stop exists)
# Started by the test scripts before the first flood, with
#   sudo nohup nice -n -10 sh eth-trace.sh 900 FILE > /dev/null 2>&1 < /dev/null &
# The cost of one sample is logged at the start (the first line's "sample took").
secs=${1:-900}
out=${2:-$HOME/osx360-network/eth-trace.log}
end=$(( $(date +%s) + secs ))
rm -f "$out.stop"

sample() {
  echo "T $(date '+%F %T') load $(sysctl -n vm.loadavg | tr -d '{}')"
  ioreg -c XenonEthernet -w0 | sed -n 's/.*"XenonEth\([A-Za-z]*\)" = \([0-9][0-9]*\).*/\1=\2/p' | tr '\n' ' '
  echo
  netstat -in -I en3 | awk '$3 ~ /^<Link/ { print "en3 ipkts=" $5 " ierrs=" $6 " opkts=" $7 " oerrs=" $8 }'
  netstat -m | sed -n 's#^\([0-9]*\)/\([0-9]*\) mbuf clusters in use.*#clusters=\1/\2#p'
}

t0=$(perl -MTime::HiRes=time -e 'printf "%.3f", time')
sample >> "$out"
t1=$(perl -MTime::HiRes=time -e 'printf "%.3f", time')
echo "trace start: pid $$, $secs s, sample took $(perl -e "printf '%.3f', $t1 - $t0") s" >> "$out"
sync
while [ "$(date +%s)" -lt "$end" ] && [ ! -e "$out.stop" ]; do
  sleep 1
  sample >> "$out"
  sync
done
echo "trace end: $(date '+%F %T')" >> "$out"
sync
rm -f "$out.stop"
