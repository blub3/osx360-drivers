#!/bin/bash
# fake recorder (dry runs of l3v-soak.sh): as smp6r-rec.pl's lines, a line a second and a TEMP line every 10 s from
# the case's ioreg-smc.txt; the SMC's reply count stops when $DRYCASE/smc-silent exists; nothing while the fake Xbox
# is hung; ends after MIN minutes or at $DRYCASE/stopdry
out=$1; min=${2:-60}; end=$(( $(date +%s) + min * 60 )); rep=1000; k=0; next=$(date +%s)
while [ $(date +%s) -lt $end ] && [ ! -f "$DRYCASE/stopdry" ]; do
  if [ ! -f "$DRYCASE/dead" ]; then
    t=$(date +%T); k=$((k + 1))   # c0 to c5 as smp6r-rec.pl: decrementer counts of the three running (logical 0 to 2)
    echo "$t av=$(sysctl -n hw.availcpu) c0=$((k * 100))/$((k * 120)) c1=$((k * 90))/$((k * 110)) c2=$((k * 80))/$((k * 100)) c3=0/0 c4=0/0 c5=0/0 ss=0 kw=0" >> "$out"
    if [ $(date +%s) -ge $next ]; then   # every 10 s by its own clock (a test of "% 10 = 0" missed the second under load)
      next=$(( next + 10 ))
      [ -f "$DRYCASE/smc-silent" ] || rep=$((rep + 1))
      v=$(sed -n 's/.*"SMCTemp\([A-Za-z]*\)" = \([0-9]*\).*/\1=\2/p' "$DRYCASE/ioreg-smc.txt" | tr 'A-Z' 'a-z' | tr '\n' ' ')
      echo "TEMP $t ${v}fan=40 replies=$rep" >> "$out"
    fi
  fi
  /bin/sleep 1
done
echo "END $(date)" >> "$out"
