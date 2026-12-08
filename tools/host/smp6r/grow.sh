#!/bin/sh
# grow.sh OUT MINUTES: once a minute, what could grow per screen saver start (platform, 2026-12-08)
out=$1; n=0
while [ $n -lt $2 ]; do
  sfuc=$(/usr/sbin/ioreg -c IOFramebufferSharedUserClient | grep -c "<class IOFramebufferSharedUserClient")
  fuc=$(/usr/sbin/ioreg -c IOFramebufferUserClient | grep -c "<class IOFramebufferUserClient")
  ws=$(ps -axww -o rss,vsz,command | grep "[W]indowServer" | awk "{print \$1 \"/\" \$2}")
  tp=$(top -l 1 | grep -e " WindowServ " -e " loginwindo " | awk "{printf \"%s th=%s ports=%s rsize=%s vsize=%s \", \$2, \$5, \$6, \$10, \$11}")
  echo "$(date +%T) sharedUC=$sfuc fbUC=$fuc ws_rss/vsz=$ws $tp" >> $out
  n=$((n+1)); sleep 60
done
