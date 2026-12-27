#!/bin/bash
# l3v-sample.sh OUTFILE [SECONDS] [STEP]: one line every STEP seconds (default 2) for SECONDS (default 300) from the
# running Xbox, reads only, for the owner's repeats of Preview (the same picture: zoom in, zoom out, rotate) and a
# movie on l3v and on l3t (queue row 224's desktop part; AV-7: is the slowness the emulation's cost?). Needs
# platform's claim (refuses without it). Each line, the Xbox's clock first:
#   S HH:MM:SS | EU= EmulatedUser EC= EmulatedCold CC= ColdClaimed HT= HookTicks R= the sum of every Mismatch,
#   Refused* and ColdRefused* counter but RefusedNotMine, NM= RefusedNotMine (all absent where XenonPlatform has no
#   hook, as on l3t) | for Preview, QuickTime Player, WindowServer, Dock (exact names): name:pid:%cpu:cpu time
# Judged afterwards, between the owner's marks: the emulated words a second, the hook's share of a processor
# (HookTicks / 49,875,000 per second), and each program's cpu seconds.
# The Xbox side is sent to sh on stdin (no quoting inside quotes). Dry run: SSH and DESK may name stubs.
set -u
out=${1:?usage: l3v-sample.sh OUTFILE [SECONDS] [STEP]}; secs=${2:-300}; step=${3:-2}
SSH=${SSH:-ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10}
DESK=${DESK:-$(dirname "$0")/../../../../coordination/xbox/desk.sh}
case "$secs$step" in ''|*[!0-9]*) echo "l3v-sample: SECONDS and STEP must be numbers" >&2; exit 2;; esac
bash "$DESK" check platform || { echo "l3v-sample: platform does not hold the desk" >&2; exit 3; }
[ -e "$out" ] && { echo "l3v-sample: $out exists" >&2; exit 2; }
echo "# l3v-sample $(date '+%F %T') for $secs s, every $step s" > "$out"
timeout $((secs + 60)) $SSH -T xbox "S=$secs P=$step sh -s" >> "$out" 2>&1 <<'XBOX'
end=$(( $(date +%s) + S ))
while [ $(date +%s) -lt $end ]; do
  a=$(ioreg -c XenonPE -w0 | awk -F'"' '
    $2 ~ /^XenonAltiVec/ { n = substr($2, 13); v = $3; sub(/^ *= */, "", v); v += 0
      if (n == "EmulatedUser") eu = v; else if (n == "EmulatedCold") ec = v
      else if (n == "ColdClaimed") cc = v; else if (n == "HookTicks") ht = v
      else if (n == "RefusedNotMine") nm = v
      else if (n == "Mismatch" || n ~ /^Refused/ || n ~ /^ColdRefused/) { r += v; seen = 1 } }
    END { if (eu != "") printf "EU=%s EC=%s CC=%s HT=%.0f R=%s NM=%s ", eu, ec, cc, ht, (seen ? r : "?"), nm }')
  p=$(ps -axwwco pid,pcpu,time,command | awk '
    NR > 1 { n = $4; for (i = 5; i <= NF; i++) n = n " " $i; sub(/.*\//, "", n)
      if (n == "Preview" || n == "QuickTime Player" || n == "WindowServer" || n == "Dock")
        printf "%s:%s:%s:%s  ", n, $1, $2, $3 }')
  echo "S $(date +%T) | $a| $p"
  sleep $P
done
echo "END $(date +%T)"
XBOX
rc=$?
echo "# exit $rc $(date '+%T')" >> "$out"
exit $rc
