#!/bin/bash
# smc-sensors.sh: print the system controller's temperatures as XenonSMC shows them in the device
# registry (XenonSMC 0.0.5d2 or later, booted with the personality key XenonSMCSensorPoll = true).
# A look only: it runs `ioreg` over SSH and sends nothing to the system controller.
#   smc-sensors.sh [-n COUNT] [-i SECONDS]
#     -n COUNT    lines to print (default 1)
#     -i SECONDS  time between lines (default 10, the driver's default pace)
# One line per read: the Xbox's time, CPU, GPU, eDRAM and chassis temperatures in degrees Celsius,
# the byte XenonSMCTempStatus calls the fan's target speed (as it is, unit unknown), the driver's
# counters, and the raw reply.
# Exit 0 when every line had the values; 1 when the driver showed none (poll off, or no reply yet);
# 2 on an SSH failure or a bad option.
set -u
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
count=1; interval=10
while getopts n:i: o; do
  case $o in n) count=$OPTARG ;; i) interval=$OPTARG ;; *) exit 2 ;; esac
done
status=0
for ((line = 1; line <= count; line++)); do
  # Tiger's ioreg has no -r; -c lists properties only for objects of that class.
  out=$($S -n xbox 'date "+%F %T"; ioreg -c XenonSMC -w 0') || { echo "SSH failed"; exit 2; }
  echo "$out" | awk '
    NR == 1 { when = $0; next }
    /"SMC[A-Za-z]*" = / {
      key = $0; sub(/^[^"]*"/, "", key); sub(/".*$/, "", key)
      value = $0; sub(/^[^=]*= /, "", value); v[key] = value
    }
    function c(k) { return (k in v) ? sprintf("%d.%02d", v[k] / 100, v[k] % 100) : "-" }
    function n(k) { return (k in v) ? v[k] : "-" }
    END {
      printf "%s cpu %s gpu %s edram %s chassis %s C; fan target raw %s; requests %s replies %s write failures %s; every %s s; reply %s\n",
        when, c("SMCTempCPU"), c("SMCTempGPU"), c("SMCTempEDRAM"), c("SMCTempChassis"), n("SMCFanTargetRaw"),
        n("SMCSensorRequests"), n("SMCSensorReplies"), n("SMCSensorWriteFailures"), n("SMCSensorSeconds"), n("SMCTempReply")
      exit ("SMCTempCPU" in v) ? 0 : 1
    }' || status=1
  [ "$line" -lt "$count" ] && sleep "$interval"
done
exit $status
