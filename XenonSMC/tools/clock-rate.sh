#!/bin/bash
# clock-rate.sh: how fast the Xbox's clock runs against the PC's (SC-4). A look only: each sample is
# one SSH command that reads the time (perl's Time::HiRes, in Tiger's base system) and the boot time.
# Never while another thread's claim says quiet=yes: the desk is checked right before each sample,
# and a sample under such a claim is skipped, not delayed.
#   clock-rate.sh [-n SAMPLES] [-i SECONDS] [-t THREAD] OUT_FILE
#     -n SAMPLES  samples to take (default 7: one hour at the default pace)
#     -i SECONDS  time between samples (default 600)
#     -t THREAD   the thread running this, which may look under its own quiet claim (default platform)
# Each sample line: PC time before, Xbox time, PC time after (seconds since 1970, 3 decimals), the
# round trip, the offset (Xbox time minus the PC's midpoint) and the Xbox's boot time. At the end,
# for each boot with two samples or more: the offset's slope over PC time in ppm and percent
# (negative: the Xbox's clock runs slow) and the largest residual of the fit.
# The PC's own clock is the reference; it should be kept by NTP (timedatectl shows it).
# Exit 0 with a rate, 1 without (fewer than two samples in one boot), 2 on a bad option.
set -u
export LC_ALL=C   # decimal points, not the PC's decimal commas
DESK=$(cd "$(dirname "$0")/../../../.." 2>/dev/null && pwd)/coordination/xbox
[ -f "$DESK/desk.sh" ] || DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
samples=7; interval=600; me=platform
while getopts n:i:t: o; do
  case $o in n) samples=$OPTARG ;; i) interval=$OPTARG ;; t) me=$OPTARG ;; *) exit 2 ;; esac
done
shift $((OPTIND - 1))
out=${1:?usage: clock-rate.sh [-n SAMPLES] [-i SECONDS] [-t THREAD] OUT_FILE}
field() { sed -n "s/^$1=//p" "$DESK/HOLDER" 2>/dev/null; }
echo "# clock-rate.sh, started $(date '+%F %T') on the PC; PC clock: $(timedatectl show -p NTPSynchronized --value 2>/dev/null | sed 's/^/NTP synchronized=/')" | tee -a "$out"
for ((k = 1; k <= samples; k++)); do
  if [ -f "$DESK/HOLDER" ] && [ "$(field quiet)" = yes ] && [ "$(field thread)" != "$me" ]; then
    echo "# sample $k skipped at $(date '+%T'): '$(field thread)' holds the Xbox with quiet=yes" | tee -a "$out"
  else
    t0=$(date +%s.%N)
    reply=$($S -n xbox 'perl -MTime::HiRes=time -e "printf q(%.3f), time"; echo " $(sysctl -n kern.boottime | sed "s/.*sec = \([0-9]*\).*/\1/")"' 2>/dev/null)
    t1=$(date +%s.%N)
    if [ -z "$reply" ]; then
      echo "# sample $k at $(date '+%T'): no answer over SSH" | tee -a "$out"
    else
      set -- $reply
      awk -v k=$k -v a="$t0" -v x="$1" -v b="$t1" -v boot="${2:-0}" 'BEGIN {
        printf "sample %d pc0 %.3f xbox %.3f pc1 %.3f rtt %.3f offset %+.3f boot %s\n", k, a, x, b, b - a, x - (a + b) / 2, boot }' | tee -a "$out"
    fi
  fi
  [ $k -lt $samples ] && sleep "$interval"
done
awk '/^sample / { boot = $14; n[boot]++; t = ($4 + $8) / 2; o = $12
                  T[boot, n[boot]] = t; O[boot, n[boot]] = o }
     END { found = 0
       for (b in n) { if (n[b] < 2) continue
         st = so = stt = sto = 0
         for (i = 1; i <= n[b]; i++) { st += T[b, i]; so += O[b, i] }
         mt = st / n[b]; mo = so / n[b]
         for (i = 1; i <= n[b]; i++) { stt += (T[b, i] - mt)^2; sto += (T[b, i] - mt) * (O[b, i] - mo) }
         slope = sto / stt; worst = 0
         for (i = 1; i <= n[b]; i++) { r = O[b, i] - (mo + slope * (T[b, i] - mt)); if (r < 0) r = -r; if (r > worst) worst = r }
         printf "rate boot %s: %d samples over %.0f s, slope %+.1f ppm (%+.4f %%), largest residual %.3f s\n",
                b, n[b], T[b, n[b]] - T[b, 1], slope * 1e6, slope * 100, worst
         found = 1 }
       exit found ? 0 : 1 }' "$out" | tee -a "$out"
exit "${PIPESTATUS[0]}"
