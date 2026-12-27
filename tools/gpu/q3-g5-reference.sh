#!/bin/bash
# G5 reference (the lead's decision 63 (4), the owner's GO through the lead 20:3x): Quake 3 (the same Quake3.app 1.32c bundle name as
# on the Xbox) on the G5 in the owner's session, in a window, r_mode 3, the same demo (four) as a timedemo with com_speeds 1; the game
# ends itself (+set nextdemo quit). q3config.cfg copied before and put back byte for byte after each run; the key file never read;
# Punkbuster untouched; nothing of the game copied off the G5 (only our console text is read back).
# Run 1: Apple's driver for the Quadro (accelerated). Run 2: GL_RESOURCES names a folder with links to OpenGL.framework's bundles
# except the hardware ones, to try Apple's software renderer (the console's GL_RENDERER line says which one ran).
# Runs on the G5 (bash -s); prints its results.
set -u
APP="/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3"
CFG="$HOME/Library/Application Support/Quake3/baseq3/q3config.cfg"
W=/tmp/q3g5
echo "== $(date +%H:%M:%S) G5 load: $(uptime | sed 's/.*load averages*: //')"
ps -axco command | grep -E -x 'Quake3|gcc|cc1|raster-replay|make' | sort | uniq -c | sed 's/^/running before: /'
ps -axco command | grep -q -x Quake3 && { echo "Quake3 already runs: nothing done"; exit 1; }
[ -x "$APP" ] || { echo "no $APP: nothing done"; exit 1; }
[ -f "$CFG" ] || { echo "no q3config.cfg: nothing done"; exit 1; }
rm -rf "$W"; mkdir -p "$W/soft" || exit 1
for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do ln -s "$b" "$W/soft/$(basename "$b")"; done
ls "$W/soft" | sed 's/^/software folder: /'
for run in hw soft; do
  echo "#### run $run ($(date +%H:%M:%S))"
  cp -p "$CFG" "$W/q3config.before" || exit 1
  before=$(md5 -q "$CFG"); echo "q3config before $before $(stat -f '%Su:%Sg %Lp' "$CFG")"
  ENV=; [ $run = soft ] && ENV="GL_RESOURCES=$W/soft/"
  mkdir -p "$W/Q3Run-$run.app/Contents/MacOS"
  printf '<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Q3Run</string><key>CFBundleIdentifier</key><string>org.osx360.q3run.%s</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' $run > "$W/Q3Run-$run.app/Contents/Info.plist"
  printf '#!/bin/sh\n%s exec "%s" +set r_fullscreen 0 +set r_mode 3 +set r_smp 0 +set com_speeds 1 +set nextdemo quit +set timedemo 1 +demo four > %s/console-%s.txt 2>&1\n' "$ENV" "$APP" "$W" $run > "$W/Q3Run-$run.app/Contents/MacOS/Q3Run"
  chmod 755 "$W/Q3Run-$run.app/Contents/MacOS/Q3Run"
  open "$W/Q3Run-$run.app"
  t=0; while [ $t -lt 240 ]; do sleep 5; t=$((t + 5)); grep -q 'frames, .* seconds' "$W/console-$run.txt" 2>/dev/null && break; [ $t -gt 20 ] && ! ps -axco command | grep -q -x Quake3 && { echo "the game ended at $t s"; break; }; done
  echo "waited $t s"
  for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do ps -axco command | grep -q -x Quake3 || break; sleep 1; done
  pid=$(ps -axco pid,command | awk '$2 == "Quake3" {print $1}')
  [ -n "$pid" ] && { echo "still running after the demo: kill $pid"; kill $pid; sleep 2; }
  echo "Quake3 running: $(ps -axco command | grep -c -x Quake3)"
  after=$(md5 -q "$CFG"); [ "$after" = "$before" ] && echo "q3config unchanged" || { cp -p "$W/q3config.before" "$CFG" && echo "q3config put back $(md5 -q "$CFG")"; }
  echo "q3config owner $(stat -f '%Su:%Sg %Lp' "$CFG")"
  grep -a -E 'GL_RENDERER|GL_VENDOR|frames, .* seconds' "$W/console-$run.txt"
  python -c '
import re,sys
rows=[tuple(int(x) for x in m) for m in re.findall(r"frame:\s*(\d+)\s+all:\s*(\d+)\s+sv:\s*(\d+)\s+ev:\s*(\d+)\s+cl:\s*(\d+)\s+gm:\s*(\d+)\s+rf:\s*(\d+)\s+bk:\s*(\d+)", open(sys.argv[1]).read())]
def med(v):
    v=sorted(v); return v[len(v)//2] if v else -1
for lo,hi in ((31,1260),(300,1260)):
    r=[x for x in rows if lo<=x[0]<=hi]
    print("frames %d to %d: %d rows; medians all %d cl %d rf %d bk %d" % (lo,hi,len(r),med([x[1] for x in r]),med([x[4] for x in r]),med([x[6] for x in r]),med([x[7] for x in r])))
' "$W/console-$run.txt"
done
echo "== $(date +%H:%M:%S) end; G5 load: $(uptime | sed 's/.*load averages*: //')"
