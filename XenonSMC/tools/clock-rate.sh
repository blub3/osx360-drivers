#!/bin/bash
# clock-rate.sh: how fast the Xbox's clock runs against the PC's (SC-4). A look only: each sample is
# one SSH session that reads the boot time, counts ntpd processes, reads ntpd's first peer line
# (ntpq -pn: tally code, reach, offset in ms, seconds since its last poll) and then reads the time
# (perl's Time::HiRes, in Tiger's base system), last, so the reply leaves right after the reading.
# Never while another thread's claim says quiet=yes: the desk is checked right before each sample,
# and a sample under such a claim is skipped, not delayed.
#   clock-rate.sh [-n SAMPLES] [-i SECONDS] [-t THREAD] [-f] OUT_FILE
#     -n SAMPLES  samples to take (default 7: one hour at the default pace)
#     -i SECONDS  time between samples (default 600)
#     -t THREAD   the thread running this, which may look under its own quiet claim (default platform)
#     -f          fit only: take no sample, fit the samples already in OUT_FILE
# Each sample line: PC time before, Xbox time, PC time after (seconds since 1970, 3 decimals), the
# round trip, the offset (Xbox time minus the PC's midpoint), the Xbox's boot time, the end offset
# (Xbox time minus the PC's time after; the reading is the last step before the reply), the number
# of ntpd processes and ntpd's peer line. At the end, for each boot with two samples or more, two
# least-squares fits of the offset over PC time, "midpoint" and "end": the slope in ppm and percent
# (negative: the Xbox's clock runs slow) and the largest residual. ntpd adjusts the clock only with
# a system peer (tally '*' or 'o'): if any look of a boot shows one, the fit says the slope may be
# ntpd's work.
# The PC's own clock is the reference; it should be kept by NTP (timedatectl shows it).
# Exit 0 with a rate, 1 without (fewer than two samples in one boot), 2 on a bad option.
set -u -f   # -f: no file globs (ntpq's tally code can be "*")
export LC_ALL=C   # decimal points, not the PC's decimal commas
DESK=$(cd "$(dirname "$0")/../../../.." 2>/dev/null && pwd)/coordination/xbox
[ -f "$DESK/desk.sh" ] || DESK=/home/bjorn/Documents/Development/osx360/coordination/xbox
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
samples=7; interval=600; me=platform; fitonly=0
while getopts n:i:t:f o; do
  case $o in n) samples=$OPTARG ;; i) interval=$OPTARG ;; t) me=$OPTARG ;; f) fitonly=1 ;; *) exit 2 ;; esac
done
shift $((OPTIND - 1))
out=${1:?usage: clock-rate.sh [-n SAMPLES] [-i SECONDS] [-t THREAD] [-f] OUT_FILE}
field() { sed -n "s/^$1=//p" "$DESK/HOLDER" 2>/dev/null; }
if [ $fitonly -eq 0 ]; then
  echo "# clock-rate.sh, started $(date '+%F %T') on the PC; PC clock: $(timedatectl show -p NTPSynchronized --value 2>/dev/null | sed 's/^/NTP synchronized=/')" | tee -a "$out"
  for ((k = 1; k <= samples; k++)); do
    if [ -f "$DESK/HOLDER" ] && [ "$(field quiet)" = yes ] && [ "$(field thread)" != "$me" ]; then
      echo "# sample $k skipped at $(date '+%T'): '$(field thread)' holds the Xbox with quiet=yes" | tee -a "$out"
    else
      t0=$(date +%s.%N)
      reply=$($S xbox 'bash -s' 2>/dev/null <<'LOOK'
b=$(sysctl -n kern.boottime | sed "s/.*sec = \([0-9]*\).*/\1/")
n=$(ps -ax | grep -c "[n]tpd")
p=$(ntpq -pn 2>/dev/null | awk 'NR > 2 && !d { t = substr($0, 1, 1); if (t == " ") t = "-"; print t, $7, $9, $5; d = 1 } END { if (!d) print "none 0 0 -" }')
echo "$b $n $p $(perl -MTime::HiRes=time -e 'printf "%.3f", time')"
LOOK
)
      t1=$(date +%s.%N)
      set -- $reply
      if [ $# -ne 7 ]; then
        echo "# sample $k at $(date '+%T'): no answer over SSH (or not seven words: '$reply')" | tee -a "$out"
      else
        awk -v k=$k -v a="$t0" -v x="$7" -v b="$t1" -v boot="$1" -v ntpd="$2" -v peer="$3" -v reach="$4" -v poff="$5" -v when="$6" 'BEGIN {
          printf "sample %d pc0 %.3f xbox %.3f pc1 %.3f rtt %.3f offset %+.3f boot %s end %+.3f ntpd %s peer %s reach %s peeroff_ms %s when %s\n",
                 k, a, x, b, b - a, x - (a + b) / 2, boot, x - b, ntpd, peer, reach, poff, when }' | tee -a "$out"
      fi
    fi
    [ $k -lt $samples ] && sleep "$interval"
  done
  echo "# PC clock at the end: $(timedatectl show -p NTPSynchronized --value 2>/dev/null | sed 's/^/NTP synchronized=/')" | tee -a "$out"
fi
awk 'function fit(T, O, b, m, label,   i, st, so, mt, mo, stt, sto, s, r, w) {
       st = so = stt = sto = 0
       for (i = 1; i <= m; i++) { st += T[b, i]; so += O[b, i] }
       mt = st / m; mo = so / m
       for (i = 1; i <= m; i++) { stt += (T[b, i] - mt)^2; sto += (T[b, i] - mt) * (O[b, i] - mo) }
       if (stt == 0) return
       s = sto / stt; w = 0
       for (i = 1; i <= m; i++) { r = O[b, i] - (mo + s * (T[b, i] - mt)); if (r < 0) r = -r; if (r > w) w = r }
       printf "rate boot %s, %-8s %d samples over %.0f s, slope %+.1f ppm (%+.4f %%), largest residual %.3f s\n",
              b, label ":", m, T[b, m] - T[b, 1], s * 1e6, s * 100, w }
     /^sample / { b = $14; i = ++n[b]
                  Tm[b, i] = ($4 + $8) / 2; Om[b, i] = $12
                  if ($15 == "end") { Te[b, i] = $8; Oe[b, i] = $16; ne[b]++ }
                  if ($19 == "peer" && ($20 == "*" || $20 == "o")) ntp[b]++ }
     END { found = 0
       for (b in n) { if (n[b] < 2) continue
         fit(Tm, Om, b, n[b], "midpoint")
         if (ne[b] == n[b]) fit(Te, Oe, b, n[b], "end")
         if (b in ntp) printf "boot %s: ntpd had a system peer in %d samples: the slope may be ntpd'"'"'s work\n", b, ntp[b]
         found = 1 }
       exit found ? 0 : 1 }' "$out" | tee -a "$out"
exit "${PIPESTATUS[0]}"
