#!/bin/sh
# q3-gpu-sample.sh (gpu, 2026-12-28, for gpusys's queue row 241 and its control row 236): copied to /tmp/gs on the Xbox by
# q3-demo-run.sh (Q3_DEMO_GPU_SAMPLE=1) with gpusys's xenos-gpu and fs-props beside it, and started in the background before the
# game. Once a second one line "T N S": T the time (date +%s), N the frames of `xenos-gpu status` (the desktop's presents, the
# priority presents included), S XenosGPUDrainSubmits from `fs-props` (published at most once a second); "-" for a value not
# read. Both tools only read (a regular client with no allocation and no submission; the registry). It ends when /tmp/gs/stop
# exists, or by itself after 600 samples.
cd /tmp/gs || exit 1
echo $$ > pid
i=0
while [ ! -f stop ] && [ $i -lt 600 ]; do
  T=$(date +%s)
  N=$(./xenos-gpu status 2>/dev/null | sed -n 's/^status: GPU running, \([0-9][0-9]*\) frames.*/\1/p')
  S=$(./fs-props XenosGPUDrainSubmits 2>/dev/null | sed -n 's/^counter: XenosGPUDrainSubmits \([0-9][0-9]*\).*/\1/p')
  echo "$T ${N:--} ${S:--}" >> samples.txt
  i=$((i + 1))
  sleep 1
done
